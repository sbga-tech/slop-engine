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

#include "../jockey.h"
#include "jockeyattack.h"
#include "jockeyassault.h"
#include "jockeyleap.h"
#include "nextbot/behavior/behaviormoveto.h"

#include "zombiebot/infected/infected.h"		// for path cost

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieAllowAIToUseAbilities;
extern ConVar ZombieJockeyLungeDistance;
extern ConVar ZombieAttackFlowRange;
extern ConVar z_jockey_debug;

extern ConVar JockeyLeapRange;
extern ConVar JockeyRideScanDistance;
extern ConVar JockeyRideScanInterval;

//----------------------------------------------------------------------------------------------
JockeyAssault::JockeyAssault( void ) : m_chasePath( ChasePath::LEAD_SUBJECT )
{
	m_victim = NULL;
	m_pTargetArea = NULL;
}


//----------------------------------------------------------------------------------------------
ActionResult< Jockey > JockeyAssault::OnStart( Jockey *me, Action< Jockey > *priorAction )
{
	IBody *body = me->GetBodyInterface();
	body->SetArousal( IBody::INTENSE );
	body->SetDesiredPosture( IBody::STAND );

	m_iTargetVisibilityFrame = 0;
	m_bCachedTargetVisibility = false;

	return Continue();
}


//----------------------------------------------------------------------------------------------
ActionResult< Jockey > JockeyAssault::Update( Jockey *me, float interval )
{
	// If we're mid-ride, giddyup
	if ( me->IsJockeyAttacker() )
	{
		bool bArrivedAtTarget = false;
		if ( m_pTargetArea )
		{
			if ( me->GetJockeyVictim()->GetAbsOrigin().DistToSqr( m_pTargetArea->GetCenter() ) < ( 40.0f * 40.0f ) )
			{
				bArrivedAtTarget = true;
			}
		}

		if ( !m_rescanRunTimer.HasStarted() || m_rescanRunTimer.IsElapsed() || bArrivedAtTarget || m_pTargetArea == NULL )
		{
			CNavArea *pNewTargetArea = NULL;

			// If that failed, try to find a location far from survivors
			if ( pNewTargetArea == NULL )
			{
				JockeyScan jockeyScan( me, m_pTargetArea );
				SearchSurroundingAreas( me->GetLastKnownArea(), me->GetAbsOrigin(), jockeyScan, JockeyRideScanDistance.GetFloat() );

				if ( jockeyScan.m_targetArea != NULL )
				{
					pNewTargetArea = jockeyScan.m_targetArea;
				}
			}

			// If we've found a new area to head towards, update our target
			if ( pNewTargetArea != NULL )
			{
				JockeyRidePathCost cost( me, true );
				m_followPath.Compute( me, pNewTargetArea->GetCenter(), cost );
				m_pTargetArea = pNewTargetArea;
			}

			m_rescanRunTimer.Start( JockeyRideScanInterval.GetFloat() );
		}

		// If we've found a place to head, head there
		if ( m_pTargetArea )
		{
			if ( z_jockey_debug.GetBool() )
			{
				NDebugOverlay::HorzArrow( me->GetJockeyVictim()->GetAbsOrigin(), m_pTargetArea->GetCenter(), 1.0f, 255, 255, 0, 255, true, 0.2f );
			}

			m_followPath.Update( me );
		}

		if ( !m_rescanRunTimer.HasStarted() )
		{
			m_rescanRunTimer.Start( JockeyRideScanInterval.GetFloat() );
		}

		return Continue();
	}

	// select our victim
	CTerrorPlayer *pNewTarget = me->ChooseVictim( m_victim, CHOOSE_VICTIM_IGNORE_INCAP );
	if ( m_victim != pNewTarget )
	{
		ClearTargetVisibleCache();
	}
	m_victim = pNewTarget;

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
		JockeyRidePathCost cost( me, false );
		m_chasePath.Update( me, m_victim, cost );
		return Continue();
	}

	// If we're close enough to the victim, see if we're clear for a direct leap at them
	if ( ability->IsAbilityReadyToFire() && me->IsRangeLessThan( m_victim, JockeyLeapRange.GetFloat() ) )
	{
		if ( IsTargetVisible( me ) )
		{
			me->GetBodyInterface()->AimHeadTowards( m_victim, IBody::IMPORTANT, 1.0f );
			return SuspendFor( new JockeyLeap( m_victim ), "Leaping!" );
		}
	}

	// If we're not leaping, just move towards the target
	JockeyRidePathCost cost( me, false );
	m_chasePath.Update( me, m_victim, cost );

	// If we don't have a valid path but have LoS, just move towards them.
	if ( !m_chasePath.IsValid() && IsTargetVisible( me ) )
	{
		// no valid path - just move directly towards them
		me->GetBodyInterface()->AimHeadTowards( m_victim, IBody::IMPORTANT, 1.0f );
		me->GetLocomotionInterface()->Approach( m_victim->GetAbsOrigin() );
	}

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
EventDesiredResult< Jockey > JockeyAssault::OnInjured( Jockey *me, const CTakeDamageInfo &info )
{
	// take it and attack anyway
	return TryToSustain( RESULT_IMPORTANT );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Jockey > JockeyAssault::OnContact( Jockey *me, CBaseEntity *other, CGameTrace *result )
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
EventDesiredResult< Jockey > JockeyAssault::OnShoved( Jockey *me, CBaseEntity *pusher )
{
	const CTerrorPlayer *attackingPlayer = ToTerrorPlayer( pusher );

	if ( attackingPlayer && m_victim.Get() && m_victim.Get()->IsImmobilized() )
	{
		// Send a jockey punched event
		IGameEvent *event = gameeventmanager->CreateEvent( "jockey_punched" );
		if ( event )
		{
			event->SetInt( "userid", attackingPlayer->GetUserID() );
			event->SetInt( "jockeyuserid", me->GetUserID() );
			event->SetBool( "islunging", false );
			gameeventmanager->FireEvent( event );
		}
	}

	return TryToSustain();
}


//----------------------------------------------------------------------------------------------

bool JockeyAssault::IsTargetVisible( Jockey *me )
{
	if ( m_iTargetVisibilityFrame != gpGlobals->framecount )
	{
		trace_t result;
		NextBotTraversableTraceFilter filter( me, ILocomotion::IMMEDIATELY );

		// use a small hull since we cannot simulate collision resolution and avoidance along the way
		const float probeSize = 0.25f * me->GetBodyInterface()->GetHullWidth();
		const float probeZ = me->GetLocomotionInterface()->GetStepHeight();

		Vector hullMin( -probeSize, -probeSize, probeZ );
		Vector hullMax( probeSize, probeSize, me->GetBodyInterface()->GetHullHeight() );
		UTIL_TraceHull( me->WorldSpaceCenter(), m_victim->WorldSpaceCenter(), hullMin, hullMax, me->GetBodyInterface()->GetSolidMask(), &filter, &result );

		m_bCachedTargetVisibility = !result.DidHit();
		m_iTargetVisibilityFrame = gpGlobals->framecount;
	}

	return m_bCachedTargetVisibility;
}