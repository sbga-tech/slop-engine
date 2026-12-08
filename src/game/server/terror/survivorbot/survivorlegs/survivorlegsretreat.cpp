// SurvivorLegsRetreat.cpp	
// Author: Michael Booth, January 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "zombiebot/infected/infected.h"

#include "survivorbot/survivorbot.h"
#include "survivorlegsretreat.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar SurvivorBotDebugRetreat( "sb_debug_retreat", "0", FCVAR_CHEAT );

extern ConVar SurvivorBotPathLookAheadRange;


//------------------------------------------------------------------------------
SurvivorLegsRetreat::SurvivorLegsRetreat( CBaseEntity *threat )
{
	m_threat = (CBaseCombatCharacter *)threat;
}


//------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsRetreat::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	m_path.SetMinLookAheadDistance( SurvivorBotPathLookAheadRange.GetFloat() );
	m_path.Invalidate();

// 	CFmtStr modifiers( "Subject:%s", DescribeSubject( m_threat ) );
// 	me->SpeakIfAllowed( "SurvivorBotRetreating", SPEECH_PRIORITY_NORMAL, modifiers );

	return Continue();
}


//------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsRetreat::Update( SurvivorBot *me, float interval )
{
	IVision *vision = me->GetVisionInterface();

	if ( m_threat == NULL || !m_threat->IsAlive() )
	{
// 		CFmtStr modifiers( "Subject:%s", DescribeSubject( m_threat ) );
// 		me->SpeakIfAllowed( "SurvivorBotRetreatThreatDied", SPEECH_PRIORITY_NORMAL, modifiers );

		return Done( "Threat is gone" );
	}

	const float safeRange = 1.5f * me->GetAvoidRange( m_threat );
	if ( me->IsDistanceBetweenGreaterThan( m_threat, safeRange ) )
	{
// 		CFmtStr modifiers( "Subject:%s", DescribeSubject( m_threat ) );
// 		me->SpeakIfAllowed( "SurvivorBotRetreatedToSafeDistance", SPEECH_PRIORITY_NORMAL, modifiers );

		return Done( "Retreated a safe distance" );
	}

	if ( vision->IsAbleToSee( m_threat, IVision::DISREGARD_FOV ) )
	{
		m_threatHiddenTimer.Start();
	}
	else if ( m_threatHiddenTimer.IsGreaterThen( 1.0f ) )
	{
		CFmtStr modifiers( "Subject:%s", DescribeSubject( m_threat ) );
		me->SpeakIfAllowed( "SurvivorBotRetreatedOutOfSight", SPEECH_PRIORITY_NORMAL, modifiers );

		return Done( "Retreated out of sight of threat" );
	}


	// do we see a new m_threat?
	const RecognizedActor *newThreat = me->GetIntentionInterface()->GetThreat();
	if ( newThreat && newThreat->GetActor()->entindex() != m_threat->entindex() )
	{
		// is it a more dangerous m_threat?
		CBaseCombatCharacter *badThreat = me->GetIntentionInterface()->SelectMoreDangerousThreat( me, me, m_threat, newThreat->GetActor() );

		if ( badThreat == newThreat->GetActor() )
		{
			if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
			{
				ConColorMsg( Color( 255, 255, 0, 255 ), 
							 "%3.2f: %s: Changing retreat threat to more dangerous one\n",
							 gpGlobals->curtime, me->GetPlayerName() );
			}
			
			m_threat = newThreat->GetActor();
			m_path.Invalidate();
		}
	}

	// if m_threat moved too far, repath
	const float maxPathError = 50.0f;
	if ( !m_path.IsValid() ||
		( m_threat->GetAbsOrigin() - m_threatPathPos ).IsLengthGreaterThan( maxPathError ) )
	{
		ComputePath( me );
		m_threatPathPos = m_threat->GetAbsOrigin();
	}

	// approach
	m_path.Update( me );
	
	return Continue();
}


//------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsRetreat::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	return Continue();
}



//--------------------------------------------------------------------------------------------------------------
/**
 * Build a path away from retreatFromArea up to retreatRange in length.
 */
class RetreatPathBuilder
{
public:
	RetreatPathBuilder( INextBot *me, CBaseEntity *threat, float retreatRange = 500.0f )
	{
		m_me = me;
		m_mover = me->GetLocomotionInterface();
		
		m_threat = threat;
		m_retreatRange = retreatRange;

		m_fromThreatToMe = threat->GetAbsOrigin() - me->GetEntity()->GetAbsOrigin();
		m_fromThreatToMe.NormalizeInPlace();
	}

	CNavArea *ComputePath( void )
	{
		VPROF_BUDGET( "NavAreaBuildRetreatPath", "NextBot" );
		
		if ( m_mover == NULL )
			return NULL;
		
		CNavArea *startArea = m_me->GetEntity()->GetLastKnownArea();

		if ( startArea == NULL )
			return NULL;

		CNavArea *retreatFromArea = TheNavMesh->GetNearestNavArea( m_threat->GetAbsOrigin() );
		if ( retreatFromArea == NULL )
			return NULL;

		startArea->SetParent( NULL );

		CNavArea *threatArea = TheNavMesh->GetNavArea( m_threat, GETNAVAREA_CHECK_LOS );

		// start search
		CNavArea::ClearSearchLists();

		float initCost = Cost( startArea, NULL, NULL );
		if ( initCost < 0.0f )
			return NULL;

		int teamID = m_me->GetEntity()->GetTeamNumber();

		startArea->SetTotalCost( initCost );

		startArea->AddToOpenList();
		
		// keep track of the area farthest away from the m_threat
		CNavArea *farthestArea = NULL;
		float farthestRange = 0.0f;

		SurvivorBotPathCost reachable( m_me, SurvivorBotPathCost::IS_REACHABILITY_TEST );

		//
		// Dijkstra's algorithm (since we don't know our goal).
		// Build a path as far away from the retreat area as possible.
		// Minimize total path length and danger.
		// Maximize distance to m_threat of end of path.
		//
		while( !CNavArea::IsOpenListEmpty() )
		{
			// get next area to check
			CNavArea *area = CNavArea::PopOpenList();

			area->AddToClosedList();

			// don't consider blocked areas
			if ( area->IsBlocked( teamID ) )
			{
				continue;
			}

			// do not enter the threat's area, ever
			if ( threatArea && area->GetID() == threatArea->GetID() )
			{
				continue;
			}

			// build adjacent area array
			CollectAdjacentAreas( area );
			
			// search adjacent areas
			for( int i=0; i<m_adjAreaIndex; ++i )
			{
				CNavArea *newArea = m_adjAreaVector[ i ].area;
				
				// only visit each area once
				if ( newArea->IsClosed() )
					continue;
				
				// check new area is reachable from this one
				if ( reachable( newArea, area, NULL, NULL, 1.0f ) < 0.0f )
					continue;

				// don't use this area if it is out of range
				if ( ( newArea->GetCenter() - m_me->GetEntity()->GetAbsOrigin() ).IsLengthGreaterThan( m_retreatRange ) )
					continue;

				// don't use this area if it means dropping down a one-way dropoff
				if ( area->ComputeHeightChange( newArea ) < -m_me->GetLocomotionInterface()->GetMaxJumpHeight() )
					continue;

				// determine cost of traversing this area
				float newCost = Cost( newArea, area, m_adjAreaVector[ i ].ladder );
				
				// don't use adjacent area if cost functor says it is a dead-end
				if ( newCost < 0.0f )
					continue;

				// don't use areas on the other side of the threat (we'd have to walk through the threat to get there, most likely)
				Vector fromThreatToArea = newArea->GetCenter() - m_threat->GetAbsOrigin();
				if ( DotProduct( fromThreatToArea, m_fromThreatToMe ) > 0.0f )
					continue;
					
				if ( newArea->IsOpen() && newArea->GetTotalCost() <= newCost )
				{
					// we have already visited this area, and it has a better path
					continue;
				}
				else
				{
					// whether this area has been visited or not, we now have a better path
					newArea->SetParent( area, m_adjAreaVector[ i ].how );
					newArea->SetTotalCost( newCost );

					// tricky bit here - relying on OpenList being sorted by cost
					if ( newArea->IsOpen() )
					{
						// area already on open list, update the list order to keep costs sorted
						newArea->UpdateOnOpenList();
					}
					else
					{
						newArea->AddToOpenList();
					}

					// keep track of area farthest from m_threat
					float threatRange = ( newArea->GetCenter() - m_threat->GetAbsOrigin() ).Length();
					if ( threatRange > farthestRange )
					{
						farthestArea = newArea;
						farthestRange = threatRange;
					}
				}
			}
		}

		return farthestArea;
	}


	/**
	 * Build a vector of adjacent areas reachable from the given area
	 */
	void CollectAdjacentAreas( CNavArea *area )
	{
		m_adjAreaIndex = 0;			

		const NavConnectVector &adjNorth = *area->GetAdjacentAreas( NORTH );		
		FOR_EACH_VEC( adjNorth, it )
		{
			if ( m_adjAreaIndex >= MAX_ADJ_AREAS )
				break;

			m_adjAreaVector[ m_adjAreaIndex ].area = adjNorth[ it ].area;
			m_adjAreaVector[ m_adjAreaIndex ].how = GO_NORTH;
			m_adjAreaVector[ m_adjAreaIndex ].ladder = NULL;
			++m_adjAreaIndex;
		}

		const NavConnectVector &adjSouth = *area->GetAdjacentAreas( SOUTH );		
		FOR_EACH_VEC( adjSouth, it )
		{
			if ( m_adjAreaIndex >= MAX_ADJ_AREAS )
				break;

			m_adjAreaVector[ m_adjAreaIndex ].area = adjSouth[ it ].area;
			m_adjAreaVector[ m_adjAreaIndex ].how = GO_SOUTH;
			m_adjAreaVector[ m_adjAreaIndex ].ladder = NULL;
			++m_adjAreaIndex;
		}

		const NavConnectVector &adjWest = *area->GetAdjacentAreas( WEST );		
		FOR_EACH_VEC( adjWest, it )
		{
			if ( m_adjAreaIndex >= MAX_ADJ_AREAS )
				break;

			m_adjAreaVector[ m_adjAreaIndex ].area = adjWest[ it ].area;
			m_adjAreaVector[ m_adjAreaIndex ].how = GO_WEST;
			m_adjAreaVector[ m_adjAreaIndex ].ladder = NULL;
			++m_adjAreaIndex;
		}

		const NavConnectVector &adjEast = *area->GetAdjacentAreas( EAST );	
		FOR_EACH_VEC( adjEast, it )
		{
			if ( m_adjAreaIndex >= MAX_ADJ_AREAS )
				break;

			m_adjAreaVector[ m_adjAreaIndex ].area = adjEast[ it ].area;
			m_adjAreaVector[ m_adjAreaIndex ].how = GO_EAST;
			m_adjAreaVector[ m_adjAreaIndex ].ladder = NULL;
			++m_adjAreaIndex;
		}

		const NavLadderConnectVector &adjUpLadder = *area->GetLadders( CNavLadder::LADDER_UP );
		FOR_EACH_VEC( adjUpLadder, it )
		{
			CNavLadder *ladder = adjUpLadder[ it ].ladder;

			if ( ladder->m_topForwardArea && m_adjAreaIndex < MAX_ADJ_AREAS )
			{
				m_adjAreaVector[ m_adjAreaIndex ].area = ladder->m_topForwardArea;
				m_adjAreaVector[ m_adjAreaIndex ].how = GO_LADDER_UP;
				m_adjAreaVector[ m_adjAreaIndex ].ladder = ladder;
				++m_adjAreaIndex;
			}

			if ( ladder->m_topLeftArea && m_adjAreaIndex < MAX_ADJ_AREAS )
			{
				m_adjAreaVector[ m_adjAreaIndex ].area = ladder->m_topLeftArea;
				m_adjAreaVector[ m_adjAreaIndex ].how = GO_LADDER_UP;
				m_adjAreaVector[ m_adjAreaIndex ].ladder = ladder;
				++m_adjAreaIndex;
			}

			if ( ladder->m_topRightArea && m_adjAreaIndex < MAX_ADJ_AREAS )
			{
				m_adjAreaVector[ m_adjAreaIndex ].area = ladder->m_topRightArea;
				m_adjAreaVector[ m_adjAreaIndex ].how = GO_LADDER_UP;
				m_adjAreaVector[ m_adjAreaIndex ].ladder = ladder;
				++m_adjAreaIndex;
			}
		}

		const NavLadderConnectVector &adjDownLadder = *area->GetLadders( CNavLadder::LADDER_DOWN );
		FOR_EACH_VEC( adjDownLadder, it )
		{
			CNavLadder *ladder = adjDownLadder[ it ].ladder;

			if ( m_adjAreaIndex >= MAX_ADJ_AREAS )
				break;

			if ( ladder->m_bottomArea )
			{
				m_adjAreaVector[ m_adjAreaIndex ].area = ladder->m_bottomArea;
				m_adjAreaVector[ m_adjAreaIndex ].how = GO_LADDER_DOWN;
				m_adjAreaVector[ m_adjAreaIndex ].ladder = ladder;
				++m_adjAreaIndex;
			}
		}
	}
	
	/**
	 * Cost minimizes path length traveled thus far and "danger" (proximity to m_threat(s))
	 */
	float Cost( CNavArea *area, CNavArea *fromArea, const CNavLadder *ladder )
	{
		// check if we can use this area
		if ( !m_mover->IsAreaTraversable( area ) )
		{
			return -1.0f;
		}

		const float debugDeltaT = 3.0f;

		float cost;

		const float maxThreatRange = 500.0f;
		const float dangerDensity = 1000.0f;

		float size = ( area->GetSizeX() + area->GetSizeY() )/2.0f; // used later approximate density of teammates based on area, calculated here to avoid load hit store on PPC

		if ( fromArea == NULL )
		{
			cost = 0.0f;
			
			if ( area->Contains( m_threat->GetAbsOrigin() ) )
			{
				// maximum danger - m_threat is in the area with us
				cost += dangerDensity;
				
				if ( SurvivorBotDebugRetreat.GetBool() )
				{
					area->DrawFilled( 255, 0, 0, 128 );
				}
			}
			else
			{
				// danger proportional to range to us
				float rangeToThreat = ( m_threat->GetAbsOrigin() - m_me->GetEntity()->GetAbsOrigin() ).Length();

				if ( rangeToThreat < maxThreatRange )
				{
					cost += dangerDensity * ( 1.0f - ( rangeToThreat / maxThreatRange ) );

					if ( SurvivorBotDebugRetreat.GetBool() )
					{
						NDebugOverlay::Line( m_me->GetEntity()->GetAbsOrigin(), m_threat->GetAbsOrigin(), 255, 0, 0, true, debugDeltaT );
					}
				}				
			}

			// use 'cost so far' to hold cumulative danger cost
			area->SetCostSoFar( cost );

		}
		else
		{
			// compute distance traveled along path so far
			float dist;

			if ( ladder )
			{
				const float ladderCostFactor = 100.0f;
				dist = ladderCostFactor * ladder->m_length;
			}
			else
			{
				Vector to = area->GetCenter() - fromArea->GetCenter();

				dist = to.Length();

				float deltaZ = fromArea->GetZDeltaAtEdgeToArea( *area );

				if ( deltaZ > m_mover->GetMaxJumpHeight() )
				{
					// too high to jump
					return -1.0f;
				}
				else if ( -deltaZ > m_mover->GetDeathDropHeight() )
				{
					// too far down to drop
					return -1.0f;
				}

				// prefer to maintain our level
				const float climbCost = 10.0f;
				dist += climbCost * fabs( deltaZ );
			}

			cost = dist + fromArea->GetTotalCost();

			
			// Add in danger cost due to m_threat
			// Assume straight line between areas and find closest point
			// to the m_threat along that line segment. The distance between
			// the m_threat and closest point on the line is the danger cost.		
			
			// path danger is CUMULATIVE
			float dangerCost = fromArea->GetCostSoFar();
			
			Vector close;
			float t;
			CalcClosestPointOnLineSegment( m_threat->GetAbsOrigin(), area->GetCenter(), fromArea->GetCenter(), close, &t );
			if ( t < 0.0f )
			{
				close = area->GetCenter();
			}
			else if ( t > 1.0f )
			{
				close = fromArea->GetCenter();
			}

			float rangeToThreat = ( m_threat->GetAbsOrigin() - close ).Length();

			if ( rangeToThreat < maxThreatRange )
			{
				float dangerFactor = 1.0f - ( rangeToThreat / maxThreatRange );
				dangerCost = dangerDensity * dangerFactor;

				if ( SurvivorBotDebugRetreat.GetBool() )
				{
					NDebugOverlay::HorzArrow( fromArea->GetCenter(), area->GetCenter(), 5, 255 * dangerFactor, 0, 0, 255, true, debugDeltaT );

					Vector to = close - m_threat->GetAbsOrigin();
					to.NormalizeInPlace();

					NDebugOverlay::Line( close, close - 50.0f * to, 255, 0, 0, true, debugDeltaT );
				}
			}
			
			cost += dangerCost;
			
			area->SetCostSoFar( dangerCost );
		}			

		int nTeammates = area->GetPlayerCount( TEAM_ZOMBIE );
		if ( nTeammates ) 
		{
			// avoid Infected during our retreat - cost is proportional to the density of Infected in this area
			if ( size >= 1.0f )
			{
				const float costPerFriendPerUnit = 50000.0f;
				cost += costPerFriendPerUnit * (float)nTeammates / size;
			}
		}

		// uncleared areas should be costly, too

		return cost;
	}
	
private:	
	INextBot *m_me;
	ILocomotion *m_mover;
	Vector m_fromThreatToMe;
	
	CBaseEntity *m_threat;
	float m_retreatRange;

	enum { MAX_ADJ_AREAS = 64 };
	
	struct AdjInfo
	{
		CNavArea *area;
		CNavLadder *ladder;
		NavTraverseType how;		
	};
	
	AdjInfo m_adjAreaVector[ MAX_ADJ_AREAS ];
	int m_adjAreaIndex;
	
};


//------------------------------------------------------------------------------
void SurvivorLegsRetreat::ComputePath( SurvivorBot *me )
{
	// find a spot to retreat to
	RetreatPathBuilder retreat( me, m_threat, me->GetAvoidRange( m_threat ) );

	CNavArea *goalArea = retreat.ComputePath();

	if ( goalArea )
	{
		m_path.AssemblePrecomputedPath( me, goalArea->GetCenter(), goalArea );
	}	
	else
	{
		// all adjacent areas are too far away - just move directly away from m_threat
		Vector to = m_threat->GetAbsOrigin() - me->GetAbsOrigin();
		
		m_path.BuildTrivialPath( me, me->GetAbsOrigin() - to );
	}
}


//------------------------------------------------------------------------------
QueryResultType	SurvivorLegsRetreat::ShouldHurry( const INextBot *me ) const
{
	// we're not retreating for fun - get out of there!
	// NOTE: this will likely be overridden by the primary behavior
	return ANSWER_YES;
}


//------------------------------------------------------------------------------
QueryResultType SurvivorLegsRetreat::IsHindrance( const INextBot *me, CBaseEntity *blocker ) const
{
	// don't wait for blockers while retreating
	// NOTE: this will likely be overridden by the primary behavior
	return ANSWER_NO;
}


//------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLegsRetreat::OnCommandRetreat( SurvivorBot *me, CBaseEntity *threat, float range )
{
	// new retreat threat
	m_threat = (CBaseCombatCharacter *)threat;

	return TryToSustain();
}


