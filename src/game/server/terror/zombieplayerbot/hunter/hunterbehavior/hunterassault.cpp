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

#include "../hunter.h"
#include "hunterassault.h"
#include "hunterlungeatvictim.h"
#include "hunterleaptocover.h"
#include "nextbot/behavior/behaviormoveto.h"

#include "zombiebot/infected/infected.h"		// for path cost

#include "director_scriptedevents.h"
#include "director_survival.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieAllowAIToUseAbilities;
extern ConVar ZombieHunterLungeDistance;
extern ConVar ZombieAttackFlowRange;

extern ConVar HunterPounceReadyRange;

//----------------------------------------------------------------------------------------------
HunterAssault::HunterAssault( void ) : m_chasePath( ChasePath::LEAD_SUBJECT )
{
	m_victim = NULL;
}


//----------------------------------------------------------------------------------------------
ActionResult< Hunter > HunterAssault::OnStart( Hunter *me, Action< Hunter > *priorAction )
{
	IBody *body = me->GetBodyInterface();
	body->SetArousal( IBody::INTENSE );
	body->SetDesiredPosture( IBody::STAND );

	return Continue();
}


//----------------------------------------------------------------------------------------------
ActionResult< Hunter > HunterAssault::Update( Hunter *me, float interval )
{
	IBody *body = me->GetBodyInterface();
	ILocomotion *mover = me->GetLocomotionInterface();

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
		InfectedPathCost cost( me );
		m_chasePath.Update( me, m_victim, cost );
		return Continue();
	}

	// watch our victim
	body->AimHeadTowards( m_victim, IBody::IMPORTANT, 1.0f );

	// pounce on them when we can
	if ( ZombieAllowAIToUseAbilities.GetBool() )
	{
		// if the Survivors are near, crouch and get ready to Pounce, unless we are far behind them
		CTerrorPlayer *closeVictim = TheDirector->GetTacticalServices()->GetClosestSurvivor( me );
		
		// There are situations in which we won't pounce the closest victim. Like if they are being pummeled, carried or dragged.
		bool bCloseVictimIsDominated = false;

		if( closeVictim != NULL )
		{
			bCloseVictimIsDominated = closeVictim->IsCarryVictim() || closeVictim->IsPummelVictim() || closeVictim->IsTongueVictim();
		}
		
		if ( closeVictim && !bCloseVictimIsDominated && me->IsRangeLessThan( closeVictim, HunterPounceReadyRange.GetFloat() ) &&
			 me->GetFlowDistance() + 500.0f >= closeVictim->GetFlowDistance() )
		{
			me->PressCrouchButton();
		}
		else if ( closeVictim != NULL && !bCloseVictimIsDominated && me->IsRangeLessThan( closeVictim, ZombieHunterLungeDistance.GetFloat() ) &&
				  me->GetVisionInterface()->IsAbleToSee( m_victim, IVision::USE_FOV ) )
		{
			// in pounce range, and we can see our victim
			me->PressCrouchButton();
		}

		if ( me->IsDucked() &&
			 ability->IsAbilityReadyToFire() && 
			 me->IsRangeLessThan( m_victim, ZombieHunterLungeDistance.GetFloat() ) && 
			 me->GetVisionInterface()->IsAbleToSee( m_victim, IVision::USE_FOV ) )
		{
			// can't use potentially traversable because we can pounce much higher than we can jump
			trace_t result;
			NextBotTraversableTraceFilter filter( me, ILocomotion::IMMEDIATELY );

			// use a small hull since we cannot simulate collision resolution and avoidance along the way
			const float probeSize = 0.25f * me->GetBodyInterface()->GetHullWidth();
			const float probeZ = me->GetLocomotionInterface()->GetStepHeight();

			Vector hullMin( -probeSize, -probeSize, probeZ );
			Vector hullMax( probeSize, probeSize, me->GetBodyInterface()->GetCrouchHullHeight() );
			UTIL_TraceHull( me->GetAbsOrigin(), m_victim->EyePosition(), hullMin, hullMax, me->GetBodyInterface()->GetSolidMask(), &filter, &result );

			if ( !result.DidHit() )
			{
				return SuspendFor( new HunterLungeAtVictim( m_victim ), "Launching Lunge/Pounce attack!" );
			}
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
	if ( !mover->IsUsingLadder() && !me->IsPouncing() )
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
EventDesiredResult< Hunter > HunterAssault::OnInjured( Hunter *me, const CTakeDamageInfo &info )
{
	// take it and attack anyway
	return TryToSustain( RESULT_IMPORTANT );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Hunter > HunterAssault::OnContact( Hunter *me, CBaseEntity *other, CGameTrace *result )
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
EventDesiredResult< Hunter > HunterAssault::OnShoved( Hunter *me, CBaseEntity *pusher )
{
	const CTerrorPlayer *attackingPlayer = ToTerrorPlayer( pusher );

	if ( attackingPlayer && m_victim.Get() && m_victim.Get()->IsImmobilized() )
	{
		// Send a hunter punched event
		IGameEvent *event = gameeventmanager->CreateEvent( "hunter_punched" );
		if ( event )
		{
			event->SetInt( "userid", attackingPlayer->GetUserID() );
			event->SetInt( "hunteruserid", me->GetUserID() );
			event->SetBool( "islunging", false );
			gameeventmanager->FireEvent( event );
		}
	}

	return TryToSustain();
}
