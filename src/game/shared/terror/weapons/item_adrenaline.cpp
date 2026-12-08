//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Adrenaline Item, belt item
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "weapons/item_adrenaline.h"
#include "cs_gamerules.h"
#include "terrorshared.h"
#include "effect_dispatch_data.h"
#include "terroractivities.h"
#include "weaponactivities.h"
#include "viewmodelactivities.h"
#include "rumble_shared.h"

#if defined( CLIENT_DLL )
#include "clientterrorplayer.h"
#else
#include "terrorplayer.h"
#include "eventlog.h"
#include "fmtstr.h"
#endif // CLIENT_DLL

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


IMPLEMENT_NETWORKCLASS_ALIASED( Item_Adrenaline, DT_Item_Adrenaline )

BEGIN_NETWORK_TABLE( CItem_Adrenaline, DT_Item_Adrenaline )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CItem_Adrenaline )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_adrenaline, CItem_Adrenaline );
PRECACHE_WEAPON_REGISTER( weapon_adrenaline );

#ifndef CLIENT_DLL
BEGIN_DATADESC( CItem_Adrenaline )
END_DATADESC()
#endif

acttable_t CItem_Adrenaline::m_acttable[] = 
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

IMPLEMENT_ACTTABLE( CItem_Adrenaline );

ConVar adrenaline_duration( "adrenaline_duration", "15.0f", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar adrenaline_health_buffer( "adrenaline_health_buffer", "25", FCVAR_CHEAT | FCVAR_REPLICATED );

//--------------------------------------------------------------------------------------------------------
void CItem_Adrenaline::OnStartUse( CTerrorPlayer *pPlayer )
{
#ifdef GAME_DLL
	pPlayer->SpeakIfAllowed( "UseAdrenaline", SPEECH_PRIORITY_NORMAL );
#endif

	BaseClass::OnStartUse( pPlayer );
}

#ifndef CLIENT_DLL
//--------------------------------------------------------------------------------------------------------
void CItem_Adrenaline::CompleteUse( CTerrorPlayer *pPlayer )
{
	pPlayer->OnAdrenalineUsed( adrenaline_duration.GetFloat() );

	const char *name = TheLog()->FormatPlayer( pPlayer );
	CFmtStr full( "%s used adrenaline\n", name );
	UTIL_LogPrintf( "%s", full.Access() );
	DevMsg( 2, "%s", full.Access() );

	// Give half health buffer
	pPlayer->AddHealthBuffer( adrenaline_health_buffer.GetFloat(), pPlayer->GetMaxHealth() );

	// Pulse their controller
	pPlayer->RumbleEffect( RUMBLE_L4D_PLAYER_USE_ADRENALINE, 0, RUMBLE_FLAG_RESTART );

	// emit event	
	IGameEvent *event = gameeventmanager->CreateEvent( "adrenaline_used" );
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
Activity CItem_Adrenaline::TranslateViewmodelActivity( Activity vmActivity ) const
{
	return vmActivity;
}

//--------------------------------------------------------------------------------------------------------
Activity CItem_Adrenaline::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
		return BaseClass::GetWeaponFireActivity( animEvent, mainActivity );

	default:
		return ACT_TERROR_USE_ADRENALINE;
	}
}

//--------------------------------------------------------------------------------------------------------
Activity CItem_Adrenaline::CalcViewmodelLayerActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_DEPLOY:
		return ACT_VM_DEPLOY_LAYER;

	case ACT_VM_PRIMARYATTACK:
		return ACT_VM_PRIMARYATTACK_LAYER;

	case ACT_VM_MELEE:
		return ACT_VM_MELEE_LAYER;

	case ACT_VM_HELPINGHAND_EXTEND:
		return ACT_VM_HELPINGHAND_EXTEND_LAYER;

	case ACT_VM_HELPINGHAND_LOOP:
		return ACT_VM_HELPINGHAND_LOOP_LAYER;

	case ACT_VM_HELPINGHAND_RETRACT:
		return ACT_VM_HELPINGHAND_RETRACT_LAYER;

	case ACT_VM_ITEMPICKUP_EXTEND:
		return ACT_VM_ITEMPICKUP_EXTEND_LAYER;

	case ACT_VM_ITEMPICKUP_LOOP:
		return ACT_VM_ITEMPICKUP_LOOP_LAYER;

	case ACT_VM_ITEMPICKUP_RETRACT:
		return ACT_VM_ITEMPICKUP_RETRACT_LAYER;
	}

	return vmActivity;
}

float CItem_Adrenaline::GetUseTimerDuration( void )
{
	return 1.2f;
}