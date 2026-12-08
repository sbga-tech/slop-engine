//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: backpack item, defibrillator
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "in_buttons.h"
#include "weapons/item_defibrillator.h"
#include "cs_gamerules.h"
#include "terrorshared.h"
#include "tier0/vprof.h"
#include "terroractivities.h"
#include "weaponactivities.h"
#include "viewmodelactivities.h"
#include "rumble_shared.h"

#if defined( CLIENT_DLL )
#include "clientterrorplayer.h"
#else
#include "terrorplayer.h"
#include "ammodef.h"
#include "particle_parse.h"
#endif // CLIENT_DLL

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar defibrillator_use_duration( "defibrillator_use_duration", "3", FCVAR_CHEAT | FCVAR_REPLICATED );

IMPLEMENT_NETWORKCLASS_ALIASED( ItemDefibrillator, DT_Defibrillator )

BEGIN_NETWORK_TABLE( CItemDefibrillator, DT_Defibrillator )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CItemDefibrillator )
END_PREDICTION_DATA()
#endif

LINK_ENTITY_TO_CLASS( weapon_defibrillator, CItemDefibrillator );
PRECACHE_WEAPON_REGISTER( weapon_defibrillator );

#ifndef CLIENT_DLL
BEGIN_DATADESC( CItemDefibrillator )
	DEFINE_FIELD( m_fNextFailMessageTime, FIELD_TIME )
END_DATADESC()
#endif

acttable_t CItemDefibrillator::m_acttable[] = 
{
	{ ACT_IDLE,								ACT_IDLE_ELITES,			false },
	{ ACT_CROUCHIDLE,						ACT_CROUCHIDLE_ELITES,		false },
	{ ACT_RUN_CROUCH,						ACT_RUN_CROUCH_ELITES,		false },
	{ ACT_WALK,								ACT_WALK_ELITES,			false },
	{ ACT_RUN,								ACT_RUN_ELITES,				false },
	{ ACT_IDLE_INJURED,						ACT_IDLE_INJURED_ELITES,	false },
	{ ACT_WALK_INJURED,						ACT_WALK_INJURED_ELITES,	false },
	{ ACT_RUN_INJURED,						ACT_RUN_INJURED_ELITES,		false },
	{ ACT_IDLE_CALM,						ACT_IDLE_CALM_ELITES,		false },
	{ ACT_WALK_CALM,						ACT_WALK_CALM_ELITES,		false },
	{ ACT_RUN_CALM,							ACT_RUN_CALM_ELITES,		false },
	{ ACT_JUMP,								ACT_JUMP_ITEM,				false }
};

IMPLEMENT_ACTTABLE( CItemDefibrillator );


void CItemDefibrillator::Precache( void )
{
	BaseClass::Precache();

	PrecacheScriptSound( "Defibrillator.UseStart" );
	PrecacheScriptSound( "Defibrillator.Use" );

	PrecacheModel( "models/w_models/weapons/w_eq_defibrillator_paddles.mdl" );
	PrecacheModel( "models/w_models/weapons/w_eq_defibrillator_no_paddles.mdl" );

	m_iPaddlesParticles = PrecacheParticleSystem( "item_defibrillator_paddle" );
	m_iPatientParticles = PrecacheParticleSystem( "item_defibrillator_body" );
}

//--------------------------------------------------------------------------------------------------
CBaseEntity *CItemDefibrillator::GetTargetEntity( CTerrorPlayer *pOwner, BackpackItemActionType actionType )
{
#if defined( GAME_DLL )

	// Find the closest survivor in my view cone, inside my use radius

	CSurvivorDeathModel *pBest = NULL;

	float flClosestDistSq = PLAYER_USE_RADIUS;
	flClosestDistSq *= flClosestDistSq;

	for ( int i=0; i< g_DeadSurvivors.Count(); i++ )
	{
		CSurvivorDeathModel *pDeadSurvivor = g_DeadSurvivors.Element(i);
		if ( !pDeadSurvivor )
			continue;

		if ( !pOwner->FInViewCone( pDeadSurvivor->GetAbsOrigin() ) )
			continue;

		Vector vecDist = pDeadSurvivor->GetAbsOrigin() - pOwner->GetAbsOrigin();
		float flDistSq = vecDist.LengthSqr();
		if ( flDistSq < flClosestDistSq )
		{
			flClosestDistSq = flDistSq;
			pBest = pDeadSurvivor;
		}
	}

	if ( pBest )
	{
		return pBest;
	}

#endif

	return pOwner->FindUseEntity();
}

//--------------------------------------------------------------------------------------------------
bool CItemDefibrillator::ShouldStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target )
{
#ifndef CLIENT_DLL
	// If the target is a live player, do nothing.  Note that here "action on other" confusingly translates 
	// into "melee attacked", which we ignore
	if ( target->IsPlayer() && actionType != PERFORM_ACTION_ON_OTHER )
	{
		if ( m_fNextFailMessageTime < gpGlobals->curtime )
		{
			IGameEvent *event = gameeventmanager->CreateEvent( "defibrillator_used_fail" );
			if( event )
			{
				event->SetInt( "userid", player->GetUserID() );
				event->SetInt( "subject", ToTerrorPlayer(target)->GetUserID() );
				gameeventmanager->FireEvent( event );
			}

			m_fNextFailMessageTime = gpGlobals->curtime + 5.0f;
		}

		return false;
	}

	CSurvivorDeathModel *pDeathModel = dynamic_cast< CSurvivorDeathModel * > ( target );
	if ( !pDeathModel )
	{
		return false;
	}
#endif

	return BaseClass::ShouldStartAction( actionType, player, target );
}

void CItemDefibrillator::OnStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target, float flActionDuration )
{
#ifndef CLIENT_DLL

	player->EmitSound( "Defibrillator.UseStart" );

	// tell others we're going to revive this person
	player->SpeakIfAllowed( "PlayerUsingDefibrillator", SPEECH_PRIORITY_NORMAL );

	CSurvivorDeathModel *pDeathModel = dynamic_cast< CSurvivorDeathModel * > ( target );
	CTerrorPlayer *pPlayerTarget = ( pDeathModel ) ? pDeathModel->GetPlayer() : NULL;
	if ( pPlayerTarget )
	{
		// emit event	
		IGameEvent *event = gameeventmanager->CreateEvent( "defibrillator_begin" );
		if( event )
		{
			event->SetInt( "userid", player->GetUserID() );
			event->SetInt( "subject", pPlayerTarget->GetUserID() );
			gameeventmanager->FireEvent( event );
		}
	}
	
#endif
}

#ifndef CLIENT_DLL

//--------------------------------------------------------------------------------------------------
TerrorPlayerUseAction CItemDefibrillator::GetUseAction( void ) const
{
	return USE_ACTION_DEFIBRILLATOR;
}

//--------------------------------------------------------------------------------------------------
bool CItemDefibrillator::ShouldContinueAction( CTerrorPlayer *player, CBaseEntity *target, int iButtonState )
{
	bool bShouldContinue = BaseClass::ShouldContinueAction( player, target, iButtonState );

	// any reason to stop as long as target is valid?
	if ( !bShouldContinue )
	{
		CSurvivorDeathModel *pDeathModel = dynamic_cast< CSurvivorDeathModel * > ( target );
		CTerrorPlayer *pPlayerTarget = ( pDeathModel ) ? pDeathModel->GetPlayer() : NULL;
		if ( pPlayerTarget )
		{
			IGameEvent * event = gameeventmanager->CreateEvent( "defibrillator_interrupted" );
			if( event )
			{
				event->SetInt( "userid", player->GetUserID() );
				event->SetInt( "subject", pPlayerTarget->GetUserID() );
				gameeventmanager->FireEvent( event );
			}
		}
	}

	return bShouldContinue;
}

//--------------------------------------------------------------------------------------------------
void CItemDefibrillator::OnActionComplete( CTerrorPlayer *player, CBaseEntity *target )
{
	CSurvivorDeathModel *pDeathModel = dynamic_cast< CSurvivorDeathModel * >( target );
	Assert( pDeathModel );

	if ( !pDeathModel )
		return;

	CTerrorPlayer *pTargetPlayer = pDeathModel->GetPlayer();

	if ( !pTargetPlayer )	// maybe the player left the server?
		return;

	pTargetPlayer->OnRevivedByDefibrillator( player, pDeathModel );

	// Send the shock through the controller
	player->RumbleEffect( RUMBLE_L4D_STINGER_MEDIUM, 0, RUMBLE_FLAG_RESTART );

	IGameEvent *event = gameeventmanager->CreateEvent( "defibrillator_used" );
	if( event )
	{
		event->SetInt( "userid", player->GetUserID() );
		event->SetInt( "subject", pTargetPlayer->GetUserID() );
		gameeventmanager->FireEvent( event );
	}
}

//--------------------------------------------------------------------------------------------------
void CItemDefibrillator::OnStopAction( CTerrorPlayer *player )
{
	BaseClass::OnStopAction( player );

	player->DoAnimationEvent( PLAYERANIMEVENT_HEAL_END );
	player->StopSound( "Defibrillator.UseStart" );
}

#endif

//--------------------------------------------------------------------------------------------------
float CItemDefibrillator::GetActionDuration( void )
{
	return defibrillator_use_duration.GetFloat();
}

//--------------------------------------------------------------------------------------------------
Activity CItemDefibrillator::TranslateViewmodelActivity( Activity vmActivity ) const
{
	return vmActivity;
}

//-----------------------------------------------------------------------------
bool CItemDefibrillator::Deploy( void )
{
	MDLCACHE_CRITICAL_SECTION();
	return DefaultDeploy( (char*)GetViewModel(), (char*)GetPlayerModel(), GetDrawActivity(), (char*)GetAnimPrefix() );
}

//--------------------------------------------------------------------------------------------------------
const char *CItemDefibrillator::GetWorldModel( void ) const
{
	return "models/w_models/weapons/w_eq_defibrillator.mdl";
}

//--------------------------------------------------------------------------------------------------------
const char *CItemDefibrillator::GetPlayerModel( void ) const
{
	// In addition we'll draw an addon model of the defib without paddles

	return "models/w_models/weapons/w_eq_defibrillator_paddles.mdl";
}

//--------------------------------------------------------------------------------------------------------
bool CItemDefibrillator::ShouldHideWeapon( void ) const
{
	return false;
}

//-----------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
void CItemDefibrillator::Operator_HandleAnimEvent( animevent_t *pEvent, CBaseCombatCharacter *pOperator )
{
	if ( pEvent->event == AE_DEFIBRILLATOR_SHOCK )
	{
		CDisablePredictionFiltering sendParticleToAllPlayers;

		// Particles on the paddles
		//DispatchParticleEffect( "item_defibrillator_paddle", PATTACH_POINT_FOLLOW, pOperator, "L_weapon_bone" );
		//DispatchParticleEffect( "item_defibrillator_paddle", PATTACH_POINT_FOLLOW, pOperator, "weapon_bone" );

		CTerrorPlayer * RESTRICT pTerrorPlayer = ToTerrorPlayer( pOperator );
		if ( !pTerrorPlayer )
			return;

		pTerrorPlayer->EmitSound( "Defibrillator.Use" );

		CBaseEntity * RESTRICT pTarget = pTerrorPlayer->GetEntityIAmPerformingActionOn();

		if ( !pTarget )
			return;

		variant_t emptyVariant;
		pTarget->AcceptInput( "Shock", this, this, emptyVariant, 0 );

		return;
	}

	BaseClass::Operator_HandleAnimEvent( pEvent, pOperator );
}
#endif // GAME_DLL

//--------------------------------------------------------------------------------------------------------
Activity CItemDefibrillator::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
		return ACT_MELEE_SWEEP_DEFIBRILLATOR;

	default:
		return ACT_PRIMARYATTACK_RIFLE;
	}
}
