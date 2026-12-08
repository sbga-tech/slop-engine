// PainPills.cpp
// Implementation of Pain Pills for Terror
// Author: Michael Booth, October 2005
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#include "weapons/painpills.h"
#include "terrorshared.h"
#include "effect_dispatch_data.h"
#include "terroractivities.h"
#include "weaponactivities.h"
#include "viewmodelactivities.h"
#include "igameevents.h"

#if defined( CLIENT_DLL )
	#include "clientterrorplayer.h"
#else
	#include "director_challenge.h"
	#include "terrorplayer.h"
	#include "eventlog.h"
	#include "fmtstr.h"
#endif // CLIENT_DLL

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

ConVar PainPillsHealthThreshold( "pain_pills_health_threshold", "99", FCVAR_CHEAT | FCVAR_REPLICATED, "Pills can't be used unless total health is less than this amount" );
ConVar PainPillsHealthValue( "pain_pills_health_value", "50", FCVAR_CHEAT | FCVAR_REPLICATED );	
ConVar PainPillsDecayRate( "pain_pills_decay_rate", "0.27", FCVAR_CHEAT | FCVAR_REPLICATED );	

IMPLEMENT_NETWORKCLASS_ALIASED( PainPills, DT_WeaponPainPills )

BEGIN_NETWORK_TABLE( CPainPills, DT_WeaponPainPills )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CPainPills )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_pain_pills, CPainPills );
PRECACHE_WEAPON_REGISTER( weapon_pain_pills );

#ifndef CLIENT_DLL
BEGIN_DATADESC( CPainPills )
END_DATADESC()
#endif

acttable_t CPainPills::m_acttable[] = 
{
	{ ACT_IDLE,								ACT_IDLE_GREN,			false },
	{ ACT_CROUCHIDLE,						ACT_CROUCHIDLE_GREN,	false },
	{ ACT_RUN_CROUCH,						ACT_RUN_CROUCH_GREN,	false },
	{ ACT_WALK,								ACT_WALK_GREN,			false },
	{ ACT_RUN,								ACT_RUN_GREN,			false },
	{ ACT_IDLE_INJURED,						ACT_IDLE_INJURED_GREN,	false },
	{ ACT_WALK_INJURED,						ACT_WALK_INJURED_GREN,	false },
	{ ACT_RUN_INJURED,						ACT_RUN_INJURED_GREN,	false },
	{ ACT_IDLE_CALM,						ACT_IDLE_GREN,			false },
	{ ACT_WALK_CALM,						ACT_WALK_GREN,			false },
	{ ACT_RUN_CALM,							ACT_RUN_GREN,			false },
	{ ACT_JUMP,								ACT_JUMP_ITEM,			false },
};

IMPLEMENT_ACTTABLE( CPainPills );

//--------------------------------------------------------------------------------------------------------
void CPainPills::Precache( void )
{
	BaseClass::Precache();

	PrecacheScriptSound( "PainPills.Deploy" );
}

//--------------------------------------------------------------------------------------------------------
bool CPainPills::Deploy( void )
{
	// emit sound should be in the deploy animation, please don't do this
	CCSPlayer *player = GetPlayerOwner();
	if (player)
	{
		player->EmitSound( "PainPills.Deploy" );
	}

	return BaseClass::Deploy();
}


//--------------------------------------------------------------------------------------------------------
void CPainPills::OnStartUse( CTerrorPlayer *pPlayer )
{
#ifdef GAME_DLL
	pPlayer->SpeakIfAllowed( "EatPills", SPEECH_PRIORITY_NORMAL );
#endif

	BaseClass::OnStartUse( pPlayer );
}

//--------------------------------------------------------------------------------------------------------
bool CPainPills::CanUseOnSelf( CTerrorPlayer *pPlayer )
{
	if ( pPlayer->GetHealth() + pPlayer->GetHealthBuffer() > PainPillsHealthThreshold.GetFloat() )
	{
		IGameEvent *event = gameeventmanager->CreateEvent( "pills_used_fail" );
		if( event )
		{
			event->SetInt( "userid", pPlayer->GetUserID() );
			gameeventmanager->FireEvent( event );
		}

		return false; // Pills can't get you past this much blue health
	}

	return BaseClass::CanUseOnSelf( pPlayer );
}

#ifndef CLIENT_DLL
//--------------------------------------------------------------------------------------------------------
void CPainPills::CompleteUse( CTerrorPlayer *pPlayer )
{
	int oldHealth = pPlayer->GetHealth();
	float oldHealthBuffer = pPlayer->GetHealthBuffer();
	pPlayer->AddHealthBuffer( PainPillsHealthValue.GetFloat(), pPlayer->GetMaxHealth() );

	if ( TheDirector->GetChallengeMode()->TempHealthOnly() )
	{
		pPlayer->SetCurrentReviveCount( 0 );
	}

	pPlayer->OnPillsUsed();

	const char *name = TheLog()->FormatPlayer( pPlayer );
	CFmtStr full( "%s used pills on %s starting with %d health and %.1f pill health, and ended with %d health and %.1f pill health\n",
		name, name, oldHealth, oldHealthBuffer, pPlayer->GetHealth(), pPlayer->GetHealthBuffer() );
	UTIL_LogPrintf( "%s", full.Access() );
	DevMsg( 2, "%s", full.Access() );

	// emit event	
	IGameEvent *event = gameeventmanager->CreateEvent( "pills_used" );
	if( event )
	{
		int userID = pPlayer->GetUserID();
		event->SetInt( "userid", userID );
		event->SetInt( "subject", userID );
		gameeventmanager->FireEvent( event );
	}

	BaseClass::CompleteUse( pPlayer );
}
#endif	//CLIENT_DLL

//--------------------------------------------------------------------------------------------------------
Activity CPainPills::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_IDLE:
		return ACT_VM_IDLE_PAINPILLS;

	case ACT_VM_DEPLOY:
		return ACT_VM_DEPLOY_PAINPILLS;
	case ACT_VM_DEPLOY_PAINPILLS:
		return ACT_VM_DEPLOY_PAINPILLS_LAYER;

	case ACT_VM_MELEE:
		return ACT_VM_MELEE_PAINPILLS;
	case ACT_VM_MELEE_PAINPILLS:
		return ACT_VM_MELEE_PAINPILLS_LAYER;

	case ACT_VM_PRIMARYATTACK:
		return ACT_VM_USE_PAINPILLS;
	case ACT_VM_USE_PAINPILLS:
		return ACT_VM_USE_PAINPILLS_LAYER;

	case ACT_VM_HELPINGHAND_EXTEND:
		return ACT_VM_HELPINGHAND_EXTEND_PAINPILLS;
	case ACT_VM_HELPINGHAND_EXTEND_PAINPILLS:
		return ACT_VM_HELPINGHAND_EXTEND_PAINPILLS_LAYER;
	case ACT_VM_HELPINGHAND_LOOP:
		return ACT_VM_HELPINGHAND_LOOP_PAINPILLS;
	case ACT_VM_HELPINGHAND_LOOP_PAINPILLS:
		return ACT_VM_HELPINGHAND_LOOP_PAINPILLS_LAYER;
	case ACT_VM_HELPINGHAND_RETRACT:
		return ACT_VM_HELPINGHAND_RETRACT_PAINPILLS;
	case ACT_VM_HELPINGHAND_RETRACT_PAINPILLS:
		return ACT_VM_HELPINGHAND_RETRACT_PAINPILLS_LAYER;

	case ACT_VM_ITEMPICKUP_EXTEND:
		return ACT_VM_ITEMPICKUP_EXTEND_PAINPILLS;
	case ACT_VM_ITEMPICKUP_EXTEND_PAINPILLS:
		return ACT_VM_ITEMPICKUP_EXTEND_PAINPILLS_LAYER;
	case ACT_VM_ITEMPICKUP_LOOP:
		return ACT_VM_ITEMPICKUP_LOOP_PAINPILLS;
	case ACT_VM_ITEMPICKUP_LOOP_PAINPILLS:
		return ACT_VM_ITEMPICKUP_LOOP_PAINPILLS_LAYER;
	case ACT_VM_ITEMPICKUP_RETRACT:
		return ACT_VM_ITEMPICKUP_RETRACT_PAINPILLS;
	case ACT_VM_ITEMPICKUP_RETRACT_PAINPILLS:
		return ACT_VM_ITEMPICKUP_RETRACT_PAINPILLS_LAYER;
	}

	return BaseClass::TranslateViewmodelActivity( vmActivity );
}

//--------------------------------------------------------------------------------------------------------
Activity CPainPills::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
		return BaseClass::GetWeaponFireActivity( animEvent, mainActivity );

	default:
		return ACT_TERROR_USE_PILLS;
	}
}

//--------------------------------------------------------------------------------------------------------
