//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: backpack item, ammo pack
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "in_buttons.h"
#include "weapons/item_ammopack.h"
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
#include "ammodef.h"
#endif // CLIENT_DLL

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar ammo_pack_use_duration( "ammo_pack_use_duration", "3", FCVAR_CHEAT | FCVAR_REPLICATED );

IMPLEMENT_NETWORKCLASS_ALIASED( ItemAmmoPack, DT_AmmoPack )

BEGIN_NETWORK_TABLE( CItemAmmoPack, DT_AmmoPack )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CItemAmmoPack )
END_PREDICTION_DATA()
#endif

//LINK_ENTITY_TO_CLASS( weapon_ammo_pack, CItemAmmoPack );
//PRECACHE_WEAPON_REGISTER( weapon_ammo_pack );

#ifndef CLIENT_DLL
BEGIN_DATADESC( CItemAmmoPack )
END_DATADESC()
#endif

acttable_t CItemAmmoPack::m_acttable[] = 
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

IMPLEMENT_ACTTABLE( CItemAmmoPack );


void CItemAmmoPack::Precache( void )
{
	BaseClass::Precache();

	PrecacheScriptSound( "Player.AmmoPackUse" );
}

bool CItemAmmoPack::ShouldStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target )
{
	if ( !target->IsPlayer() )
		return false;

#ifndef CLIENT_DLL
	CTerrorPlayer *pTargetPlayer = ToTerrorPlayer( target );

	// don't use if they don't have a primary weapon
	CBaseCombatWeapon *pWeapon = pTargetPlayer->Weapon_GetSlot( WEAPON_SLOT_PRIMARY );
	if ( !pWeapon )
	{
		/*
		IGameEvent *event = gameeventmanager->CreateEvent( "ammo_pack_used_fail_no_weapon" );
				if( event )
				{
					event->SetInt( "userid", player->GetUserID() );
					event->SetInt( "subject", pTargetPlayer->GetUserID() );
					gameeventmanager->FireEvent( event );
				}*/
		
		return false;
	}

	if ( !pWeapon->UsesPrimaryAmmo() )
	{
		/*
		IGameEvent *event = gameeventmanager->CreateEvent( "ammo_pack_used_fail_doesnt_use_ammo" );
				if( event )
				{
					event->SetInt( "userid", player->GetUserID() );
					event->SetInt( "subject", pTargetPlayer->GetUserID() );
					gameeventmanager->FireEvent( event );
				}*/
		
		return false;
	}

	// Don't give ammo if target is already full
	if ( !g_pGameRules->CanHaveAmmo( pTargetPlayer, pWeapon->m_iPrimaryAmmoType ) && pWeapon->m_iClip1 >= pWeapon->GetMaxClip1() )
	{
		/*
		IGameEvent *event = gameeventmanager->CreateEvent( "ammo_pack_used_fail_full" );
				if( event )
				{
					event->SetInt( "userid", player->GetUserID() );
					event->SetInt( "subject", pTargetPlayer->GetUserID() );
					gameeventmanager->FireEvent( event );
				}*/
		

		return false;
	}
#endif

	return BaseClass::ShouldStartAction( actionType, player, target );
}

void CItemAmmoPack::OnStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target, float flActionDuration )
{
#ifndef CLIENT_DLL
	CTerrorPlayer *pTargetPlayer = ToTerrorPlayer( target );
	Assert( pTargetPlayer );

	player->EmitSound( "Player.AmmoPackUse" );

	// tell others we're healing (unless we haven't left the checkpoint yet)
	if ( actionType == PERFORM_ACTION_ON_SELF )
	{
		if ( player->HasDoneOnLeavingCheckpoint() )
		{
			player->SpeakIfAllowed( "PlayerGivingSelfAmmo", SPEECH_PRIORITY_NORMAL );
		}
	}
	else	//PERFORM_ACTION_ON_OTHER
	{
		player->SpeakIfAllowed( "PlayerGivingAmmo", SPEECH_PRIORITY_NORMAL );
		pTargetPlayer->SpeakIfAllowed( "PlayerGettingAmmo", SPEECH_PRIORITY_NORMAL );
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
TerrorPlayerUseAction CItemAmmoPack::GetUseAction( void ) const
{
	return USE_ACTION_GIVE_AMMO;
}

//--------------------------------------------------------------------------------------------------
bool CItemAmmoPack::ShouldContinueAction( CTerrorPlayer *player, CBaseEntity *target, int iButtonState )
{
	bool bShouldContinue = BaseClass::ShouldContinueAction( player, target, iButtonState );

	if ( bShouldContinue )
	{
		CTerrorPlayer *pTargetPlayer = ToTerrorPlayer( target );
		Assert( pTargetPlayer );

		CBaseCombatWeapon *pWeapon = pTargetPlayer->Weapon_GetSlot( WEAPON_SLOT_PRIMARY );
		if ( pWeapon )
		{
			if ( !pWeapon->UsesPrimaryAmmo() )
				bShouldContinue = false;
			else if ( !g_pGameRules->CanHaveAmmo( pTargetPlayer, pWeapon->GetPrimaryAmmoType() ) && pWeapon->m_iClip1 >= pWeapon->GetMaxClip1() )
				bShouldContinue = false;
		}
		else
			bShouldContinue = false;
	}
	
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
	}

	return bShouldContinue;
}

//--------------------------------------------------------------------------------------------------
void CItemAmmoPack::OnActionComplete( CTerrorPlayer *player, CBaseEntity *target )
{
	CTerrorPlayer *pTargetPlayer = ToTerrorPlayer( target );
	Assert( pTargetPlayer );

	IGameEvent *event = gameeventmanager->CreateEvent( "ammo_pack_used" );
	if( event )
	{
		event->SetInt( "userid", player->GetUserID() );
		event->SetInt( "subject", pTargetPlayer->GetUserID() );
		gameeventmanager->FireEvent( event );
	}
	
	CBaseCombatWeapon *pWeapon = pTargetPlayer->Weapon_GetSlot( WEAPON_SLOT_PRIMARY );
	if ( pWeapon && pWeapon->UsesPrimaryAmmo() )
	{
		int iAmmoIndex = pWeapon->GetPrimaryAmmoType();
		Ammo_t *ammo = GetAmmoDef()->GetAmmoOfIndex( iAmmoIndex );
		if ( ammo )
		{
			int maxAmmo = ammo->pMaxCarry;
			const ConVar *maxAmmoVar = ammo->pMaxCarryCVar;
			if ( maxAmmoVar )
			{
				maxAmmo = maxAmmoVar->GetInt();
			}

			pWeapon->m_iClip1 = pWeapon->GetMaxClip1();

			// remove the ammo like we normally would, to get our reserve pool below max
			pTargetPlayer->RemoveAmmo( pWeapon->m_iClip1, iAmmoIndex );

			// now top up the reserve ammo
			pTargetPlayer->SetAmmoCount( maxAmmo, iAmmoIndex );
		}		
	}	

	pTargetPlayer->SpeakIfAllowed( "GivenAmmo", SPEECH_PRIORITY_NORMAL );

	// queue up a "thank you" to play in one second
	if ( pTargetPlayer != player )
	{
		AI_CriteriaSet crit;
		crit.AppendCriteria( "Subject", SurvivorCharacterName( player->GetCharacter() ) );
		QueueSpeak( "GivenAmmoDelayed", pTargetPlayer, 1.0f, crit, player );
	}
}

//--------------------------------------------------------------------------------------------------
void CItemAmmoPack::OnStopAction( CTerrorPlayer *player )
{
	BaseClass::OnStopAction( player );

	player->DoAnimationEvent( PLAYERANIMEVENT_HEAL_END );
	player->StopSound( "Player.AmmoPackUse" );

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
float CItemAmmoPack::GetActionDuration( void )
{
	return ammo_pack_use_duration.GetFloat();
}

//--------------------------------------------------------------------------------------------------------
Activity CItemAmmoPack::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch( vmActivity )
	{
	case ACT_VM_IDLE:
		return ACT_VM_IDLE_MEDKIT;

	case ACT_VM_DEPLOY:
		return ACT_VM_DEPLOY_MEDKIT;
	case ACT_VM_DEPLOY_MEDKIT:
		return ACT_VM_DEPLOY_MEDKIT_LAYER;

	case ACT_VM_MELEE:
		return ACT_VM_MELEE_MEDKIT;
	case ACT_VM_MELEE_MEDKIT:
		return ACT_VM_MELEE_MEDKIT_LAYER;

	case ACT_VM_HELPINGHAND_EXTEND:
		return ACT_VM_HELPINGHAND_EXTEND_MEDKIT;
	case ACT_VM_HELPINGHAND_EXTEND_MEDKIT:
		return ACT_VM_HELPINGHAND_EXTEND_MEDKIT_LAYER;
	case ACT_VM_HELPINGHAND_LOOP:
		return ACT_VM_HELPINGHAND_LOOP_MEDKIT;
	case ACT_VM_HELPINGHAND_LOOP_MEDKIT:
		return ACT_VM_HELPINGHAND_LOOP_MEDKIT_LAYER;
	case ACT_VM_HELPINGHAND_RETRACT:
		return ACT_VM_HELPINGHAND_RETRACT_MEDKIT;
	case ACT_VM_HELPINGHAND_RETRACT_MEDKIT:
		return ACT_VM_HELPINGHAND_RETRACT_MEDKIT_LAYER;

	case ACT_VM_ITEMPICKUP_EXTEND:
		return ACT_VM_ITEMPICKUP_EXTEND_MEDKIT;
	case ACT_VM_ITEMPICKUP_EXTEND_MEDKIT:
		return ACT_VM_ITEMPICKUP_EXTEND_MEDKIT_LAYER;
	case ACT_VM_ITEMPICKUP_LOOP:
		return ACT_VM_ITEMPICKUP_LOOP_MEDKIT;
	case ACT_VM_ITEMPICKUP_LOOP_MEDKIT:
		return ACT_VM_ITEMPICKUP_LOOP_MEDKIT_LAYER;
	case ACT_VM_ITEMPICKUP_RETRACT:
		return ACT_VM_ITEMPICKUP_RETRACT_MEDKIT;
	case ACT_VM_ITEMPICKUP_RETRACT_MEDKIT:
		return ACT_VM_ITEMPICKUP_RETRACT_MEDKIT_LAYER;
	}

	return BaseClass::TranslateViewmodelActivity( vmActivity );
}