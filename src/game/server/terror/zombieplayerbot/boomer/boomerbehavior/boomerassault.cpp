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

#include "../boomer.h"
#include "boomerassault.h"
#include "boomervomitonvictim.h"
#include "boomerretreattocover.h"
#include "boomerselfdestruct.h"
#include "nextbot/behavior/behaviormoveto.h"

#include "particle_parse.h"

#include "zombiebot/infected/infected.h"		// for path cost

#include "director_scriptedevents.h"
#include "director_survival.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieAllowAIToUseAbilities;
extern ConVar ZombieVomitRange;


//----------------------------------------------------------------------------------------------
BoomerAssault::BoomerAssault( void ) : m_chasePath( ChasePath::LEAD_SUBJECT )
{
	m_victim = NULL;
}

//----------------------------------------------------------------------------------------------
ActionResult< Boomer > BoomerAssault::OnStart( Boomer *me, Action< Boomer > *priorAction )
{
	IBody *body = me->GetBodyInterface();
	body->SetArousal( IBody::INTENSE );
	body->SetDesiredPosture( IBody::STAND );

	return Continue();
}

//----------------------------------------------------------------------------------------------
ActionResult< Boomer > BoomerAssault::Update( Boomer *me, float interval )
{
	IBody *body = me->GetBodyInterface();
	ILocomotion *mover = me->GetLocomotionInterface();

	// select our victim
	m_victim = me->ChooseVictim( m_victim );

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
		InfectedPathCost cost( me );
		m_chasePath.Update( me, m_victim, cost );
		return Continue();
	}

	// watch our victim
	body->AimHeadTowards( m_victim, IBody::IMPORTANT, 1.0f );

	// vomit on them when we can
	if ( ZombieAllowAIToUseAbilities.GetBool() )
	{
		if ( me->GetVariantType() == VARIANT_NORMAL && ability->IsAbilityReadyToFire() && 
			 me->IsRangeLessThan( m_victim, ZombieVomitRange.GetFloat() ) && 
			 me->GetVisionInterface()->IsAbleToSee( m_victim, IVision::DISREGARD_FOV ) )
		{
			return SuspendFor( new BoomerVomitOnVictim( m_victim ), "Launching vomit attack!" );
		}
	}	

	// chase our victim
	const float chaseRange = 30.0f;
	if ( me->IsRangeGreaterThan( m_victim, chaseRange ) )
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
	if ( !mover->IsUsingLadder() )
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
EventDesiredResult< Boomer > BoomerAssault::OnInjured( Boomer *me, const CTakeDamageInfo &info )
{
	// keep on attacking
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Boomer > BoomerAssault::OnContact( Boomer *me, CBaseEntity *other, CGameTrace *result )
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
EventDesiredResult< Boomer > BoomerAssault::OnShoved( Boomer *me, CBaseEntity *pusher )
{
	// keep on attacking
	return TryToSustain();
}
