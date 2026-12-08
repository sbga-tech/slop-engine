//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
//=============================================================================//

#include "cbase.h"

#include "obstacle_pushaway.h"	// for isbreakableentity()

#include "director.h"
#include "abilities/baseability.h"

#include "nextbot/nextbotbodyinterface.h"
#include "nextbot/nextbotvisioninterface.h"
#include "nextbot/nextbotlocomotioninterface.h"

#include "../smoker.h"
#include "smokerassault.h"
#include "smokertonguevictim.h"
#include "nextbot/behavior/behaviormoveto.h"

#include "zombiebot/infected/infected.h"		// for path cost
#include "director_survival.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieAllowAIToUseAbilities;
extern ConVar TongueRange;

//----------------------------------------------------------------------------------------------
SmokerAssault::SmokerAssault( void ) : m_chasePath( ChasePath::LEAD_SUBJECT )
{
	m_victim = NULL;
}


//----------------------------------------------------------------------------------------------
ActionResult< Smoker > SmokerAssault::OnStart( Smoker *me, Action< Smoker > *priorAction )
{
	IBody *body = me->GetBodyInterface();
	body->SetArousal( IBody::INTENSE );
	body->SetDesiredPosture( IBody::STAND );

	return Continue();
}


//----------------------------------------------------------------------------------------------
ActionResult< Smoker > SmokerAssault::Update( Smoker *me, float interval )
{
	IBody *body = me->GetBodyInterface();

	// select our victim
	m_victim = me->ChooseVictim( m_victim, CHOOSE_VICTIM_IGNORE_INCAP );

	if ( m_victim.Get() == NULL || !m_victim->IsAlive() )
	{
		return Continue();
	}

	CBaseAbility *ability = me->GetCustomAbility();
	if ( ability == NULL )
	{
		return Done( "No ability!" );
	}

	// if we're on a ladder, just follow our path until we're off of it
	if ( m_chasePath.IsValid() && me->GetLocomotionInterface()->IsUsingLadder() )
	{
		SmokerPathCost cost( me, m_victim );
		m_chasePath.Update( me, m_victim, cost );
		return Continue();
	}

	// watch our victim
	body->AimHeadTowards( m_victim, IBody::IMPORTANT, 1.0f );

 	// tongue them when we can
	if ( ability->HasAbilityTarget() && ability->IsAbilityReadyToFire() && ZombieAllowAIToUseAbilities.GetBool() )
	{
		// attack!
		return SuspendFor( new SmokerTongueVictim( m_victim ), "Victim is close, attack!" );
	}

	// chase our victim
	const float chaseRange = 0.9f * TongueRange.GetFloat();
	if ( me->IsRangeGreaterThan( m_victim, chaseRange ) || !me->GetVisionInterface()->IsAbleToSee( m_victim, IVision::DISREGARD_FOV ) )
	{
		// get them!
		InfectedPathCost cost( me );
		m_chasePath.Update( me, m_victim, cost );

		if ( !m_chasePath.IsValid() )
		{
			// no valid path - just move directly towards them
			me->GetLocomotionInterface()->Approach( m_victim->GetAbsOrigin() );
		}
	}

	// opportunistically swipe at victims
	// don't attack while climbing a ladder
	if ( !me->GetLocomotionInterface()->IsUsingLadder() )
	{
		// start swinging if we get close 
		const float attackRange = 50.0f;
		if ( me->IsRangeLessThan( m_victim, attackRange ) )
		{
			me->PressMeleeButton();
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Smoker > SmokerAssault::OnInjured( Smoker *me, const CTakeDamageInfo &info )
{
	// keep on attacking
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Smoker > SmokerAssault::OnContact( Smoker *me, CBaseEntity *other, CGameTrace *result )
{
	CTerrorPlayer *player = ToTerrorPlayer( other );
	if ( player && player->GetTeamNumber() == TEAM_SURVIVOR && !player->IsIncapacitated() )
	{
		// change targets
		m_victim = player;
	}

	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Smoker > SmokerAssault::OnShoved( Smoker *me, CBaseEntity *pusher )
{
	// keep on attacking
	return TryToSustain();
}
