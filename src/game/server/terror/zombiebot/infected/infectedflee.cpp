//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: Fleeing behavior for common infected
//
//=============================================================================

#include "cbase.h"

#include "infectedflee.h"
#include "infectedattack.h"
#include "infectedshoved.h"
#include "director.h"
#include "director_tactical.h"
#include "escaperoute.h"
#include "terrorfunctorutils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


ConVar z_Infected_debug( "z_Infected_debug", "0", FCVAR_CHEAT );

//--------------------------------------------------------------------------------------------------------------
/**
* Pathfinding cost functor for fleeing infected.  They want to be hidden, follow the flow, and don't like climbing.
*/
class InfectedFleePathCost : public IPathCost
{
public:
	InfectedFleePathCost( Infected* me )
	{
		m_me = me;
		m_mover = me->GetLocomotionInterface();
	}

	float operator() ( CNavArea *goal, CNavArea *fromArea, const CNavLadder *ladder, const CFuncElevator *elevator, float length ) const
	{
		// check if we can use this area
		if ( m_mover->IsAreaTraversable( goal ) )
		{
			if ( fromArea == NULL )
			{
				// first area in path, no cost
				return 0.0f;
			}
			else
			{
				// compute distance traveled along path so far
				float range;
				float flCostMultiplier = 1.f;
				TerrorNavArea *pGoalArea = (TerrorNavArea*)goal;

				if ( ladder )
				{
					// much slower to go down a ladder than to just jump
					if ( pGoalArea->GetCenter().z < fromArea->GetCenter().z )
					{
						flCostMultiplier *= 3.0f;
					}
					else
					{
						flCostMultiplier *= 20.f;
					}

					range = ladder->m_length;
				}
				else
				{
					if ( pGoalArea->GetDoor() )
					{
						return -1;
					}

					// Don't path through crouch areas
					if ( pGoalArea->HasAttributes( NAV_MESH_CROUCH ) )
					{
						return -1;
					}

					float deltaZ = fromArea->GetZDeltaAtEdgeToArea( *pGoalArea );
					if ( deltaZ > m_mover->GetMaxJumpHeight() )
					{
						// too high to jump
						return -1.0f;
					}

					// penalize climbing
					if ( deltaZ > m_mover->GetStepHeight() )
					{
						flCostMultiplier *= 20.0f;
					}

					// Try to break the survivors' sight-lines
					if ( pGoalArea->IsCompletelyVisibleToSurvivorTeam() )
					{
						flCostMultiplier *= 10.0f;
					}
					else if ( pGoalArea->IsPotentiallyVisibleToSurvivorTeam() )
					{
						flCostMultiplier *= 5.0f;
					}

					if ( pGoalArea->HasAvoidanceObstacle() )
					{
						flCostMultiplier *= 20.0f;
					}

					if ( pGoalArea->HasAttributes( TerrorNavArea::NAV_BREAKABLEWALL ) )
					{
						flCostMultiplier *= 10.0f;
					}

					// avoid nav areas marked to avoid
					if ( pGoalArea->HasAttributes( NAV_MESH_AVOID ) )
					{
						flCostMultiplier *= 10.0f;
					}

					// 'range' is cost of moving between these areas
					range = ( length > 0.0f ) ? length : ( pGoalArea->GetCenter() - fromArea->GetCenter() ).Length();

					// include between-area link cost
					range += fabs( deltaZ );
				}

				return range * flCostMultiplier + fromArea->GetCostSoFar();
			}
		}
		else
		{
			return -1.0f;
		}
	}

private:
	Infected *m_me;
	ILocomotion *m_mover;
};


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedFlee::OnStart( Infected *me, ZombieAction *priorAction )
{
	m_pTargetArea = NULL;
	m_followPath.Invalidate();
	m_bApproachingGoal = true;

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedFlee::Update( Infected *me, float interval )
{
	bool bArrivedAtTarget = false;
	if ( m_pTargetArea )
	{
		if ( me->GetAbsOrigin().DistToSqr( m_pTargetArea->GetCenter() ) < ( 500.0f * 500.0f ) )
		{
			bArrivedAtTarget = true;
		}
	}

	if ( ( bArrivedAtTarget || m_pTargetArea == NULL ) && TheEscapeRoute() )
	{
		// Try to find a location far from survivors. By default, flee toward the end of the map.
		float flCurrentFlowDistance = me->GetFlowDistance();
		float flGoalFlowDistance = RandomFloat( 1500.f, 3000.f );
		TerrorNavArea::FlowType flowType = TerrorNavArea::INCREASING_AWAY_FROM_START;

		// Find out where the active survivors are
		AverageFlowDistance averageSurvivorFlow( TEAM_SURVIVOR, AverageFlowDistance::IGNORE_INCAPACITATED );
		ForEachSurvivor( averageSurvivorFlow );

		// If the survivors are ahead of me or I'm near the end of the map, flee toward the start of the map instead
		float flFlowPercent = flCurrentFlowDistance / TheEscapeRoute()->GetPathLength();
		if ( flFlowPercent > 0.1f && ( flFlowPercent > .9f || flCurrentFlowDistance < averageSurvivorFlow.m_flow ) )
		{
			flGoalFlowDistance = -flGoalFlowDistance;
			flowType = TerrorNavArea::INCREASING_TOWARD_GOAL;	
		}

		// Only use nav areas along the escape route so we don't run into a dead-end.
		CNavArea *pNewTargetArea = TheEscapeRoute()->GetAreaFromFlow( flCurrentFlowDistance + flGoalFlowDistance, flowType );

		// If we've found a new area to head toward, update our target
		if ( pNewTargetArea != NULL )
		{
			InfectedFleePathCost cost( me );
			m_followPath.Compute( me, pNewTargetArea->GetCenter(), cost );
			m_pTargetArea = pNewTargetArea;
		}
	}

	// If we've found a place to head, head there
	if ( m_pTargetArea )
	{
		if ( z_Infected_debug.GetBool() )
		{
			NDebugOverlay::HorzArrow( me->GetAbsOrigin(), m_pTargetArea->GetCenter(), 1.0f, 255, 255, 0, 255, true, 0.2f );
		}

		m_followPath.Update( me );
	}

	AvoidNeighbors( me, NULL, &m_followPath );

	// set animation state	
	ZombieBotLocomotion *mover = me->GetLocomotionInterface();
	if ( !mover->IsClimbingOrJumping() && !mover->IsUsingLadder() && mover->IsOnGround() )
	{
		IBody *body = me->GetBodyInterface();
		if ( me->HasInfectedFlags( INFECTED_FLAG_CRAWL_MOVE ) )
		{
			if ( !body->IsActivity( ACT_TERROR_CRAWL_RUN ) )
			{
				body->StartActivity( ACT_TERROR_CRAWL_RUN );
			}
		}
		else if ( body->IsActualPosture( IBody::STAND ) )
		{
			if ( !body->IsActivity( ACT_TERROR_RUN_INTENSE ) )
			{
				body->StartActivity( ACT_TERROR_RUN_INTENSE );
			}
		}
		else if ( !body->IsActivity( ACT_TERROR_CROUCH_RUN_INTENSE ) )
		{
			body->StartActivity( ACT_TERROR_CROUCH_RUN_INTENSE );
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedFlee::OnContact( Infected *me, CBaseEntity *other, CGameTrace *result )
{
	if ( other->IsPlayer() )
	{
		ILocomotion *mover = me->GetLocomotionInterface();
		if ( mover->IsAttemptingToMove() )
		{
			return TryChangeTo( new InfectedAttack( other ) );
		}
	}

	// keep fleeing!
	return TryToSustain();
}

//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedFlee::OnShoved( Infected *me, CBaseEntity *pusher )
{
	return TrySuspendFor( new InfectedShoved( pusher ), RESULT_IMPORTANT );
}

//-----------------------------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedFlee::OnStuck( Infected *me )
{
	// we're stuck - make a new path
	m_pTargetArea = NULL;

	return TryToSustain( RESULT_TRY );
}
