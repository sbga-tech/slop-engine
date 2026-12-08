//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Ambient mob behavior, for 'decorative' mobs that run in down times.
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "vprof.h"

#include "infected.h"
#include "infectedambientmob.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//=========================================================
//=========================================================
class CAmbientMobMarker : public CPointEntity
{
public:
	DECLARE_CLASS( CAmbientMobMarker, CPointEntity );
};
LINK_ENTITY_TO_CLASS( info_ambient_mob_start, CAmbientMobMarker );
LINK_ENTITY_TO_CLASS( info_ambient_mob_end, CAmbientMobMarker );


class InfectedAmbientMobPathCost : public IPathCost
{
public:
	InfectedAmbientMobPathCost( INextBot *me )
	{
		m_me = me;
		m_mover = me->GetLocomotionInterface();
		m_climbPreference = RandomFloat( 0.0f, 0.75f );
	}

	float operator() ( CNavArea *area, CNavArea *fromArea, const CNavLadder *ladder, const CFuncElevator *elevator, float length ) const
	{
		// check if we can use this area
		if ( m_mover->IsAreaTraversable( area ) )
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
				float climbAversionFactor = 1.0f - m_climbPreference;

				if ( ladder )
				{
					float ladderCostFactor = 5.0f + climbAversionFactor * 5.0f;

					// much slower to go down a ladder than to just jump
					if ( area->GetCenter().z < fromArea->GetCenter().z )
					{
						ladderCostFactor *= 3.0f;
					}

					range = ladderCostFactor * ladder->m_length;
				}
				else
				{
					float deltaZ = fromArea->GetZDeltaAtEdgeToArea( *area );

					if ( deltaZ > m_mover->GetMaxJumpHeight() )
					{
						// too high to jump
						return -1.0f;
					}

					// 'range' is cost of moving between these areas
					//Assert( length < 0.0 || fabs( (area->GetCenter() - fromArea->GetCenter()).Length() - length ) < .1 );
					range = ( length > 0.0f ) ? length : (area->GetCenter() - fromArea->GetCenter()).Length();

					// dropping down is free
					// Note using fsel rather than floating point compare to avoid penalties on 360 [7/28/2008 tom]
					deltaZ = fsel( deltaZ, deltaZ, 0.0f );

					// jumping up to ledges takes time - incur additional cost
					const float minClimb = 24.0f;
					const float costAtMaxClimb = 1.0f + 3.0f * climbAversionFactor;
					deltaZ *= fsel( deltaZ - minClimb, costAtMaxClimb, 1.0f );

					// include between-area link cost
					float deltaZAbs = fabs( deltaZ );
					if( deltaZAbs > 3.0f )
					{
						range += deltaZAbs;
					}

					// Bias strongly against trying to walk through breakable walls.
					if ( area->HasAttributes( TerrorNavArea::NAV_BREAKABLEWALL ) )
					{
						range *= 10.0f;
					}
				}

				// Fiddle with the range a bit to break up the paths.
				range *= RandomFloat( 0.8f, 1.2f );

				float cost = range + fromArea->GetCostSoFar();

				return cost;
			}
		}
		else
		{
			return -1.0f;
		}
	}

private:
	INextBot *m_me;
	CTerrorPlayer *m_player;
	ILocomotion *m_mover;
	float m_climbPreference;
};



//----------------------------------------------------------------------------------------------
InfectedAmbientMob::InfectedAmbientMob( CBaseEntity *pGoalEntity )
{
	m_pGoalEntity = pGoalEntity;
	assert( m_pGoalEntity != NULL );
}

//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedAmbientMob::OnStart( Infected *me, ZombieAction *priorAction )
{
	m_path.Invalidate();

	// find a place
	InfectedAmbientMobPathCost cost( me );
	m_path.Compute( me, m_pGoalEntity->GetAbsOrigin(), cost );

	me->AddInfectedFlags( INFECTED_FLAG_AMBIENT_MOB );

	m_timer.Start( 1.0f );

	return Continue();
}


//---------------------------------------------------------------------------------
ZombieActionResult InfectedAmbientMob::Update( Infected *me, float interval )
{
	VPROF_BUDGET( "InfectedAmbientMob::Update", "NextBot" );

	ILocomotion *mover = me->GetLocomotionInterface();
	IBody *body = me->GetBodyInterface();

	if( m_path.IsValid() )
	{
		m_path.Update( me );

		// set animation state	
		if ( !mover->IsClimbingOrJumping() && !mover->IsUsingLadder() && mover->IsOnGround() )
		{	
			if ( !body->IsActivity( ACT_TERROR_RUN_INTENSE ) )
			{
				body->StartActivity( ACT_TERROR_RUN_INTENSE );
			}
		}

		// 2D check for reaching goal.
		Vector vecDiff = me->GetAbsOrigin() - m_pGoalEntity->GetAbsOrigin();
		if( vecDiff.Length2DSqr() <= Square( 24.0f ) )
		{
			UTIL_Remove( me );
		}
	}
	else if( m_timer.HasStarted() && m_timer.IsElapsed() )
	{
		InfectedAmbientMobPathCost cost( me );
		m_path.Compute( me, m_pGoalEntity->GetAbsOrigin(), cost );
		m_timer.Start( 2.0f );
	}
	else
	{
		DevWarning( "Ambient Mob has no path to the destination!\n");
	}

	return Continue();
}
