// WitchRetreat.cpp	
// Can't reach our attacker, so retreat to a safe place
// Author: Michael Booth, September 2006
// Copyright (c) 2005 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "activitylist.h"
#include "obstacle_pushaway.h"	// for isbreakableentity()

#include "music.h"
#include "terrornav.h"
#include "director_tactical.h"

#include "zombiebot/infected/infected.h"
#include "zombiebot/witch/witch.h"
#include "zombiebot/witch/behavior/witchangry.h"
#include "zombiebot/witch/behavior/witchretreat.h"
#include "zombiebot/infected/infectedblinded.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar WitchMinRetreatRange( "z_witch_min_retreat_range", "750", FCVAR_CHEAT );
ConVar WitchMaxRetreatRange( "z_witch_max_retreat_range", "2000", FCVAR_CHEAT );

ConVar WitchRetreatExitRange( "z_witch_retreat_exit_range", "1000", FCVAR_CHEAT );
ConVar WitchRetreatExitHiddenDuration( "z_witch_retreat_exit_hidden_duration", "10", FCVAR_CHEAT );
ConVar WitchRetreatMinDuration( "z_witch_retreat_min_duration", "10", FCVAR_CHEAT );

/**
 * The Retreat state replaces Attack. Since Attack is a SuspendFor action, 
 * so much Retreat be.
 */


//----------------------------------------------------------------------------------------------


//----------------------------------------------------------------------------------------------
class WitchSafeScan
{
public:
	WitchSafeScan( Infected *me )
	{
		m_me = me;
		m_safeArea = (TerrorNavArea *)me->GetLastKnownArea();
	}
	
	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;
		TerrorNavArea *fromArea = (TerrorNavArea *)baseArea->GetParent();

		const float witchHeight = 40.0f;		
		if ( TheDirector->GetTacticalServices()->IsVisibleToTeam( area->GetCenter() + Vector( 0, 0, witchHeight ), TEAM_SURVIVOR ) )
		{
			// visible to the survivors
			return true;
		}

		for( int c=0; c<NUM_CORNERS; ++c )
		{
			if ( TheDirector->GetTacticalServices()->IsVisibleToTeam( area->GetCorner( (NavCornerType)c ) + Vector( 0, 0, witchHeight ), TEAM_SURVIVOR ) )
			{
				// visible to the survivors
				return true;
			}
		}

		if ( ( m_me->GetPosition() - area->GetCenter() ).IsLengthLessThan( WitchMinRetreatRange.GetFloat() ) )
		{
			// too close - need to retreat farther away
			return true;
		}

		InfectedPathCost reachable( m_me );
		if ( reachable( area, fromArea, NULL, NULL, 1.0f ) < 0.0f )
		{
			// not reachable
			return true;
		}
		
		// found my safe area
		m_safeArea = area;
		
		// stop looking
		return false;
	}
	
	Infected *m_me;
	TerrorNavArea *m_safeArea;
};


//----------------------------------------------------------------------------------------------
/**
 * Find the first nav area farther along the flow that cannot be seen
 * by the Survivor team
 */
TerrorNavArea *WitchRetreat::FindSafeArea( Infected *me ) const
{
	WitchSafeScan safe( me );
	SearchSurroundingAreas( me->GetLastKnownArea(), me->GetPosition(), safe, WitchMaxRetreatRange.GetFloat() );
	return safe.m_safeArea;
}


//----------------------------------------------------------------------------------------------
bool WitchRetreat::BuildRetreatPath( Infected *me )
{
	// find a safe place
	TerrorNavArea *safeArea = FindSafeArea( me );

	// build a path there
	if ( safeArea )
	{
		InfectedPathCost cost( me );
		m_retreatPath.Compute( me, safeArea->GetCenter(), cost );
	}
	else
	{
		// nowhere to retreat
		return false;
	}

	return true;
}


//----------------------------------------------------------------------------------------------
ZombieActionResult WitchRetreat::OnStart( Infected *me, ZombieAction *priorAction )
{
	ZombieBotBody *body = me->GetBodyInterface();
	body->SetArousal( IBody::INTENSE );
	body->SetDesiredPosture( IBody::STAND );
	body->StartActivity( ACT_TERROR_WITCH_IDLE_PRE_RETREAT );

	if ( !BuildRetreatPath( me ) )
	{
		// nowhere to retreat
		return Done();
	}

	m_retreatTimer.Start();
	m_outOfSightTimer.Start();

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult WitchRetreat::Update( Infected *me, float interval )
{
	ILocomotion *mover = me->GetLocomotionInterface();
	IBody *body = me->GetBodyInterface();

	// if we're out of sight and far enough away, our performance is over
	if ( m_retreatTimer.IsGreaterThen( WitchRetreatMinDuration.GetFloat() ) )
	{
		if ( TheDirector->GetTacticalServices()->IsVisibleToTeam( me, TEAM_SURVIVOR ) )
		{
			m_outOfSightTimer.Start();
		}

		CTerrorPlayer *close = TheDirector->GetTacticalServices()->GetClosestSurvivor( me );
		if ( !close || 
			 ( me->IsRangeGreaterThan( close, WitchRetreatExitRange.GetFloat() ) && m_outOfSightTimer.IsGreaterThen( 1.0f ) ) || 
			 m_outOfSightTimer.IsGreaterThen( WitchRetreatExitHiddenDuration.GetFloat() ) )
		{
			UTIL_Remove( me );
			return Done();
		}
	}

	// cry in horror
	if ( m_vocalTimer.IsElapsed() )
	{
		m_vocalTimer.Start( RandomFloat( 1.5f, 2.5f ) );
		me->EmitSound( "WitchZombie.RetreatHorror" );
	}

	if ( body->IsActivity( ACT_TERROR_WITCH_IDLE_PRE_RETREAT ) )
	{
		// hold still while we look around in panic
		me->GetLocomotionInterface()->Stop();
		me->GetLocomotionInterface()->SetVelocity( vec3_origin );
		me->SetAbsVelocity( vec3_origin );
	}
	else
	{
		// follow our path
		m_retreatPath.Update( me );	

		// set animation state	
		if ( !mover->IsClimbingOrJumping() && !mover->IsUsingLadder() && mover->IsOnGround() )
		{	
			if ( body->IsActualPosture( IBody::STAND ) )
			{
				if ( !body->IsActivity( ACT_TERROR_WITCH_RETREAT ) )
				{
					body->StartActivity( ACT_TERROR_WITCH_RETREAT );
				}
			}
			else if (!body->IsActivity( ACT_TERROR_CROUCH_RUN_INTENSE ) )
			{
				body->StartActivity( ACT_TERROR_CROUCH_RUN_INTENSE );
			}
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
void WitchRetreat::OnEnd( Infected *me, ZombieAction *nextAction )
{

}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchRetreat::OnMoveToSuccess( Infected *me, const Path *path )
{
	if ( BuildRetreatPath( me ) )
	{
		// keep retreating
		return TryContinue();
	}
	
	return TryDone();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchRetreat::OnMoveToFailure( Infected *me, const Path *path, MoveToFailureType reason )
{
	if ( BuildRetreatPath( me ) )
	{
		// keep retreating
		return TryContinue();
	}

	return TryDone();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchRetreat::OnAnimationEvent( Infected *me, animevent_t *event )
{
	if ( event->event == AE_ATTACK_HIT )
	{
		// NULL means we can't hit any players - only non-player entities
		((Witch *)me)->DoAttack( NULL );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchRetreat::OnContact( Infected *me, CBaseEntity *other, CGameTrace *result )
{
	if ( other )
	{	
		if ( IsBreakableEntity( other, false, IS_MOB_RUSH ) || 
			 FClassnameIs( other, "prop_door*" ) || 
			 FClassnameIs( other, "func_door*" ) )
		{
			// smash through doors and other breakable props
			if ( !result || result->plane.normal.z < 0.8f )
			{
				if ( !me->IsPlayingGesture( ACT_TERROR_ATTACK ) )
				{
					me->AddGesture( ACT_TERROR_ATTACK );
				}
			}
		}
		else if ( other->IsPlayer() )
		{
			// knock players out of my way!
			CTerrorPlayer *player = ToTerrorPlayer( other );
			if ( !player->IsStaggering() )
			{
				if ( m_previousStaggers.Find( other ) == -1 )
				{
					player->OnStaggered( me->GetEntity() );
					m_previousStaggers.AddToTail( other );
				}
				else if ( !me->IsPlayingGesture( ACT_TERROR_ATTACK ) )
				{
					// attack player staggering a second time
					me->AddGesture( ACT_TERROR_ATTACK );

					// Assume will hit and reset stagger tracking
					m_previousStaggers.RemoveAll();
				}
			}
		}
		else if ( other->MyCombatCharacterPointer() != NULL )
		{
			if ( !me->IsPlayingGesture( ACT_TERROR_ATTACK ) )
			{
				// attack actors in our way
				me->AddGesture( ACT_TERROR_ATTACK );

				// Assume will hit and reset stagger tracking
				m_previousStaggers.RemoveAll();
			}			
		}
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchRetreat::OnInjured( Infected *me, const CTakeDamageInfo &info )
{
	// keep on retreating
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchRetreat::OnShoved( Infected *me, CBaseEntity *pusher )
{
	// keep on retreating
	return TryToSustain();
}


