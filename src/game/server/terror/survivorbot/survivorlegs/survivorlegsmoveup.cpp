// SurvivorLegsMoveUp.cpp	
// Author: Michael Booth, December 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivorlegsmoveup.h"
#include "survivorbot/survivorlegs/survivorlegsmoveup.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------------
SurvivorLegsMoveUp::SurvivorLegsMoveUp( void )
{
	m_path.Invalidate();
}


//-----------------------------------------------------------------------------------------------------------------
class SpotFinder
{
public:
	SpotFinder( SurvivorBot *me, float maxRange )
	{
		m_me = me;
		m_maxRange = maxRange;
		m_vision = me->GetVisionInterface();
	}

	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;

		if ( !m_vision )
			return false;

		const SurvivorTeamSituation &team = m_me->GetTeamSituation();

		if ( !team.m_leader )
		{
			return false;
		}

		const float flowRange = 250.0f;
		if ( team.m_leader->GetFlowDistance() > area->GetFlowDistance() + flowRange )
		{
			// don't pick spots far behind us
			return true;
		}

		TerrorNavArea *leaderArea = (TerrorNavArea *)team.m_leader->GetLastKnownArea();
		if ( leaderArea && !leaderArea->IsCompletelyVisible( area ) )
		{
			// don't pick areas out of sight
			return true;
		}

		IBody *body = m_me->GetBodyInterface();
		float margin = ( body ) ? body->GetHullWidth() / 2.0f : 10.0f;

		Extent extent;
		area->GetExtent( &extent );

		if ( area->GetAdjacentCount( NORTH ) == 0 )
		{
			Vector spot;
			spot.x = RandomFloat( extent.lo.x + margin, extent.hi.x - margin );
			spot.x = clamp( spot.x, extent.lo.x, extent.hi.x );
			spot.y = extent.lo.y + margin;
			spot.y = clamp( spot.y, extent.lo.y, extent.hi.y );
			spot.z = area->GetZ( spot.x, spot.y );

			if ( ( team.m_leader->GetAbsOrigin() - spot ).IsLengthLessThan( m_maxRange ) )
			{
				m_spotVector.AddToTail( spot );
			}
		}

		if ( area->GetAdjacentCount( SOUTH ) == 0 )
		{
			Vector spot;
			spot.x = RandomFloat( extent.lo.x + margin, extent.hi.x - margin );
			spot.x = clamp( spot.x, extent.lo.x, extent.hi.x );
			spot.y = extent.hi.y - margin;
			spot.y = clamp( spot.y, extent.lo.y, extent.hi.y );
			spot.z = area->GetZ( spot.x, spot.y );

			if ( ( team.m_leader->GetAbsOrigin() - spot ).IsLengthLessThan( m_maxRange ) )
			{
				m_spotVector.AddToTail( spot );
			}
		}

		if ( area->GetAdjacentCount( WEST ) == 0 )
		{
			Vector spot;
			spot.y = RandomFloat( extent.lo.y + margin, extent.hi.y - margin );
			spot.y = clamp( spot.y, extent.lo.y, extent.hi.y );
			spot.x = extent.lo.x + margin;
			spot.x = clamp( spot.x, extent.lo.x, extent.hi.x );
			spot.z = area->GetZ( spot.x, spot.y );

			if ( ( team.m_leader->GetAbsOrigin() - spot ).IsLengthLessThan( m_maxRange ) )
			{
				m_spotVector.AddToTail( spot );
			}
		}

		if ( area->GetAdjacentCount( EAST ) == 0 )
		{
			Vector spot;
			spot.y = RandomFloat( extent.lo.y + margin, extent.hi.y - margin );
			spot.y = clamp( spot.y, extent.lo.y, extent.hi.y );
			spot.x = extent.hi.x - margin;
			spot.x = clamp( spot.x, extent.lo.x, extent.hi.x );
			spot.z = area->GetZ( spot.x, spot.y );

			if ( ( team.m_leader->GetAbsOrigin() - spot ).IsLengthLessThan( m_maxRange ) )
			{
				m_spotVector.AddToTail( spot );
			}
		}

		return true;
	}

	SurvivorBot *m_me;
	float m_maxRange;
	IVision *m_vision;

	CUtlVector< Vector > m_spotVector;
};


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsMoveUp::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	const SurvivorTeamSituation &team = me->GetTeamSituation();

	if ( team.m_leader == NULL )
	{
		return Done( "No friend" );
	}

	m_friend = team.m_leader.Get();

	// find a spot to move up to
	const float maxRange = 300.0f;
	SpotFinder finder( me, maxRange );
	SearchSurroundingAreas( team.m_leader->GetLastKnownArea(), team.m_leader->GetAbsOrigin(), finder, maxRange );

	if ( finder.m_spotVector.Count() == 0 )
	{
		return Done( "Can't find a spot to move up to" );
	}

	int which = RandomInt( 0, finder.m_spotVector.Count()-1 );

	// plan a path to the spot
	SurvivorBotPathCost cost( me );
	m_path.Compute( me, finder.m_spotVector[ which ], cost );

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
class SpotOccupied
{
public:
	SpotOccupied( SurvivorBot *me, const Vector &spot )
	{
		m_me = me;
		m_spot = spot;
	}

	bool operator() ( CTerrorPlayer *survivor )
	{
		if ( survivor->IsAlive() && survivor != m_me )
		{
			const float tooClose = 75.0f;
			if ( ( survivor->GetAbsOrigin() - m_spot ).IsLengthLessThan( tooClose ) )
			{
				return false;
			}
		}
		return true;
	}

	SurvivorBot *m_me;
	Vector m_spot;
};


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsMoveUp::Update( SurvivorBot *me, float interval )
{
// 	SurvivorIntention *think = me->GetIntentionInterface();
// 
// 	if ( think && think->GetLegsTarget() != NULL )
// 	{
// 		return Done( "Pending approach target" );
// 	}
// 
// 	const SurvivorTeamSituation &team = me->GetTeamSituation();
// 
// 	if ( team.m_leader )
// 	{
// 		float rangeToLeader = me->GetDistanceBetween( team.m_leader );
// 
// 		me->PressWalkButton();
// 		
// 		if ( rangeToLeader > me->GetMaxFollowRange() )
// 		{
// 			return Done( "Too far from the team" );
// 		}
// 	}
// 	
// 	// if we are too close to a teammate, stop moving up
// 	CTerrorPlayer *close = TheDirector->GetTacticalServices()->GetClosestSurvivor( me );
// 	if ( close )
// 	{
// 		const float tooClose = 20.0f;
// 		if ( me->IsDistanceBetweenLessThan( close, tooClose ) )
// 		{
// 			return Done( "Too close to a teammate" );
// 		}
// 	}
// 
// 	if ( m_waitTimer.HasStarted() )
// 	{
// 		if ( m_waitTimer.IsElapsed() )
// 		{
// 			return Done();
// 		}
// 	}
// 	else
// 	{
// 		m_path.Update( me );
// 
// 		// if another Survivor is standing on our spot, give up
// 		SpotOccupied check( me, m_path.GetEndPosition() );
// 		if ( ForEachSurvivor( check ) == false )
// 		{
// 			return Done( "Someone is in my spot" );
// 		}
// 
// 		const float goalRange = 25.0f;
// 		if ( !m_path.IsValid() || me->IsDistanceBetweenLessThan( m_path.GetEndPosition(), goalRange ) )
// 		{
// 			m_waitTimer.Start( RandomFloat( 5.0f, 10.0f ) );
// 		}
// 	}

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsMoveUp::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLegsMoveUp::OnMoveToFailure( SurvivorBot *actor, const Path *path, MoveToFailureType reason )
{
	return TryDone( RESULT_CRITICAL, "Failed to reach goal" );
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLegsMoveUp::OnContact( SurvivorBot *me, CBaseEntity *other, CGameTrace *result )
{
	if ( other && other->IsPlayer() )
	{
		CTerrorPlayer *player = ToTerrorPlayer( other );

		if ( player->IsOnASurvivorTeam() )
		{
			return TryDone( RESULT_IMPORTANT, "Bumped into a teammate" );
		}
	}

	return TryContinue();
}
