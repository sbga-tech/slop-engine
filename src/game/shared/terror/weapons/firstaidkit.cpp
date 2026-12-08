// FirstAidKit.cpp
// Implementation of the First Aid Kit for Terror
// Author: Michael Booth, October 2005
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#include "in_buttons.h"
#include "weapons/firstaidkit.h"
#include "cs_gamerules.h"
#include "terrorshared.h"
#include "effect_dispatch_data.h"
#include "tier0/vprof.h"
#include "terroractivities.h"
#include "weaponactivities.h"
#include "viewmodelactivities.h"

#if defined( CLIENT_DLL )
	#include "clientterrorplayer.h"
#else
	#include "terrorplayer.h"
	#include "director.h"
	#include "terrorfunctorutils.h"
	#include "ai_criteria.h"
	#include "ai_speechqueue.h"
#endif // CLIENT_DLL

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


ConVar FirstAidKitUseDuration( "first_aid_kit_use_duration", "5", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar FirstAidKitMaxHeal( "first_aid_kit_max_heal", "100", FCVAR_CHEAT | FCVAR_REPLICATED );

#ifndef CLIENT_DLL
ConVar FirstAidKitHealPercent( "first_aid_heal_percent", "0.8", FCVAR_CHEAT, "Percent of injuries to heal", true, 0.0f, true, 1.0f );
#endif


IMPLEMENT_NETWORKCLASS_ALIASED( FirstAidKit, DT_WeaponFirstAidKit )

BEGIN_NETWORK_TABLE( CFirstAidKit, DT_WeaponFirstAidKit )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CFirstAidKit )
END_PREDICTION_DATA()
#endif

LINK_ENTITY_TO_CLASS( weapon_first_aid_kit, CFirstAidKit );
PRECACHE_WEAPON_REGISTER( weapon_first_aid_kit );

#ifndef CLIENT_DLL
	BEGIN_DATADESC( CFirstAidKit )
	END_DATADESC()
#endif

acttable_t CFirstAidKit::m_acttable[] = 
{
	{ ACT_IDLE,								ACT_IDLE_FIRSTAIDKIT,			false },
	{ ACT_CROUCHIDLE,						ACT_CROUCHIDLE_FIRSTAIDKIT,		false },
	{ ACT_RUN_CROUCH,						ACT_RUN_CROUCH_FIRSTAIDKIT,		false },
	{ ACT_WALK,								ACT_WALK_FIRSTAIDKIT,			false },
	{ ACT_RUN,								ACT_RUN_FIRSTAIDKIT,			false },
	{ ACT_IDLE_INJURED,						ACT_IDLE_INJURED_FIRSTAIDKIT,	false },
	{ ACT_WALK_INJURED,						ACT_WALK_INJURED_FIRSTAIDKIT,	false },
	{ ACT_RUN_INJURED,						ACT_RUN_INJURED_FIRSTAIDKIT,	false },
	{ ACT_IDLE_CALM,						ACT_IDLE_FIRSTAIDKIT,			false },
	{ ACT_WALK_CALM,						ACT_WALK_FIRSTAIDKIT,			false },
	{ ACT_RUN_CALM,							ACT_RUN_FIRSTAIDKIT,			false },
	{ ACT_JUMP,								ACT_JUMP_ITEM,					false },
};

IMPLEMENT_ACTTABLE( CFirstAidKit );

bool CFirstAidKit::ShouldStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target )
{
	if ( !target->IsPlayer() )
		return false;

	if ( target->GetHealth() >= FirstAidKitMaxHeal.GetInt() - 1 )
	{
		// don't heal if they are already fully healthy
		return false;
	}

	return BaseClass::ShouldStartAction( actionType, player, target );
}

void CFirstAidKit::OnStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target, float flActionDuration )
{
#ifndef CLIENT_DLL
	CTerrorPlayer *pTargetPlayer = ToTerrorPlayer( target );
	Assert( pTargetPlayer );

	// First Aid Specific
	player->EmitSound( "Player.BandagingWounds" );

	// tell others we're healing (unless we haven't left the checkpoint yet)
	if ( actionType == PERFORM_ACTION_ON_SELF )
	{
		if ( player->HasDoneOnLeavingCheckpoint() )
		{
			player->SpeakIfAllowed( "PlayerHealing", SPEECH_PRIORITY_NORMAL );
		}
	}
	else	//PERFORM_ACTION_ON_OTHER
	{
		player->SpeakIfAllowed( "PlayerHealingOther", SPEECH_PRIORITY_NORMAL );
		pTargetPlayer->SpeakIfAllowed( "PlayerBeingHealed", SPEECH_PRIORITY_NORMAL );
	}

	// emit event	
	IGameEvent *event = gameeventmanager->CreateEvent( "heal_begin" );
	if( event )
	{
		event->SetInt( "userid", player->GetUserID() );
		event->SetInt( "subject", pTargetPlayer->GetUserID() );
		gameeventmanager->FireEvent( event );
	}
#endif
}

#ifndef CLIENT_DLL

//--------------------------------------------------------------------------------------------------
TerrorPlayerUseAction CFirstAidKit::GetUseAction( void ) const
{
	return USE_ACTION_HEALING;
}

//--------------------------------------------------------------------------------------------------
bool CFirstAidKit::ShouldContinueAction( CTerrorPlayer *player, CBaseEntity *target, int iButtonState )
{
	bool bShouldContinue = BaseClass::ShouldContinueAction( player, target, iButtonState );
		
	if ( !bShouldContinue )
	{
		CTerrorPlayer *pTargetPlayer = ToTerrorPlayer( target );
		Assert( pTargetPlayer );

		IGameEvent * event = gameeventmanager->CreateEvent( "heal_interrupted" );
		if( event )
		{
			event->SetInt( "userid", player->GetUserID() );
			event->SetInt( "subject", pTargetPlayer->GetUserID() );
			gameeventmanager->FireEvent( event );
		}

		// fire a HealInterrupted concept on the aggrieved patient
		AI_CriteriaSet criteria;
		criteria.AppendCriteria( "Subject", SurvivorCharacterName( player->GetCharacter() ) );
		QueueSpeak( "HealMeInterrupted", pTargetPlayer, 0.0f, criteria, player );
	}

	return bShouldContinue;
}

//--------------------------------------------------------------------------------------------------
void CFirstAidKit::OnActionComplete( CTerrorPlayer *player, CBaseEntity *target )
{
	CTerrorPlayer *pTargetPlayer = ToTerrorPlayer( target );
	Assert( pTargetPlayer );

	float restored = GetProposedHealAmount( player, pTargetPlayer );

	pTargetPlayer->TakeHealth( restored, DMG_GENERIC );

	// clear any temporary health
	pTargetPlayer->SetHealthBuffer( 0.0f );

	IGameEvent *event = gameeventmanager->CreateEvent( "heal_success" );
	if( event )
	{
		event->SetInt( "userid", player->GetUserID() );
		event->SetInt( "subject", pTargetPlayer->GetUserID() );
		event->SetInt( "health_restored", (int)restored );
		gameeventmanager->FireEvent( event );
	}

	player->OnHealthKitUsed();

	pTargetPlayer->SpeakIfAllowed( "RelaxedSigh", SPEECH_PRIORITY_NORMAL );

	// queue up a "thank you" to play in one second
	if ( pTargetPlayer != player )
	{
		AI_CriteriaSet crit;
		crit.AppendCriteria( "Subject", SurvivorCharacterName( player->GetCharacter() ) );
		QueueSpeak( "HealedByFriend", pTargetPlayer, 1.0f, crit, player );
	}
}

//--------------------------------------------------------------------------------------------------
/**
* Returns the amount of health the kit would heal if used right now
* Server-side.
*/
float CFirstAidKit::GetProposedHealAmount( CTerrorPlayer *player, CTerrorPlayer *patient )
{
	float injury = FirstAidKitMaxHeal.GetFloat() - (float)patient->GetHealth();

	if ( injury <= 0.0 )
	{
		return 0;
	}

	float restored;

	// healing complete - give health to patient
	// heal most of their injury
	restored = injury * FirstAidKitHealPercent.GetFloat();

	return restored;
}

//--------------------------------------------------------------------------------------------------
void CFirstAidKit::OnStopAction( CTerrorPlayer *player )
{
	BaseClass::OnStopAction( player );

	player->DoAnimationEvent( PLAYERANIMEVENT_HEAL_END );
	player->StopSound( "Player.BandagingWounds" );

	// emit event	
	IGameEvent *event = gameeventmanager->CreateEvent( "heal_end" );
	if( event )
	{
		event->SetInt( "userid", player->GetUserID() );
		event->SetInt( "subject", player->GetUserID() );
		gameeventmanager->FireEvent( event );
	}
}

#endif

//--------------------------------------------------------------------------------------------------
float CFirstAidKit::GetActionDuration( void )
{
	return FirstAidKitUseDuration.GetFloat();
}

//--------------------------------------------------------------------------------------------------------
Activity CFirstAidKit::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
		return ACT_MELEE_SWEEP_FIRSTAIDKIT;

	default:
		return ACT_PRIMARYATTACK_RIFLE;
	}
}