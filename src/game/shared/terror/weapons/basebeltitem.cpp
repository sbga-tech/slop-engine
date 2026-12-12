//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: base class for belt items, eg pills and adrenaline
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#ifdef GAME_DLL
#include "serverhooks.h"
static ServerHooks::CNamedPoint s_CBaseBeltItem_SecondaryAttack( "CBaseBeltItem::SecondaryAttack",
	ServerHooks::Type::Entity, ServerHooks::Type::Void );
#endif
#ifdef GAME_DLL
#include "zoneswitches.h"
#endif
#include "weapons/basebeltitem.h"
#include "cs_gamerules.h"
#include "terrorshared.h"
#include "effect_dispatch_data.h"
#include "terroractivities.h"
#include "weaponactivities.h"
#include "viewmodelactivities.h"

#if defined( CLIENT_DLL )
#include "clientterrorplayer.h"
#else
#include "terrorplayer.h"
#include "eventlog.h"
#include "fmtstr.h"
#endif // CLIENT_DLL

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


IMPLEMENT_NETWORKCLASS_ALIASED( BaseBeltItem, DT_BaseBeltItem )

BEGIN_NETWORK_TABLE( CBaseBeltItem, DT_BaseBeltItem )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CBaseBeltItem )
END_PREDICTION_DATA()

#ifndef CLIENT_DLL
BEGIN_DATADESC( CBaseBeltItem )
END_DATADESC()
#endif

//--------------------------------------------------------------------------------------------------------
void CBaseBeltItem::Spawn( void )
{
	m_UseTimer.Invalidate();
	BaseClass::Spawn();
}


//--------------------------------------------------------------------------------------------------------
bool CBaseBeltItem::Deploy( void )
{
	m_UseTimer.Invalidate();
	return BaseClass::Deploy();
}


//--------------------------------------------------------------------------------------------------------
bool CBaseBeltItem::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	m_UseTimer.Invalidate();
	return BaseClass::Holster( pSwitchingTo );
}

//--------------------------------------------------------------------------------------------------
bool CBaseBeltItem::CanExtendHelpingHand( void ) const
{
	return !m_UseTimer.HasStarted() && BaseClass::CanExtendHelpingHand();
}


//--------------------------------------------------------------------------------------------------------
void CBaseBeltItem::PrimaryAttack( void )
{
	CTerrorPlayer *player = ToTerrorPlayer( GetPlayerOwner() );
	if (player == NULL)
		return;

	if ( m_UseTimer.HasStarted() )
	{
		return;
	}

	if ( HelpingHandPrimaryAttack() )
	{
		return;
	}

	if ( !CanUseOnSelf( player ) )
		return;

	SendWeaponAnim( ACT_VM_PRIMARYATTACK );
	player->DoAnimationEvent( PLAYERANIMEVENT_FIRE_GUN_PRIMARY );

	OnStartUse( player );

	m_UseTimer.Start( GetUseTimerDuration() );
}

float CBaseBeltItem::GetUseTimerDuration( void )
{
	return SequenceDuration();
}


extern ConVar z_use_belt_item_tolerance;

//--------------------------------------------------------------------------------------------------------
void CBaseBeltItem::SecondaryAttack( void )
{
#ifdef GAME_DLL
	return s_CBaseBeltItem_SecondaryAttack.Invoke( [&]() -> void
	{
#endif
	CTerrorPlayer *player = ToTerrorPlayer( GetPlayerOwner() );
	if (player == NULL)
		return;

	if ( m_UseTimer.HasStarted() )
		return;

#ifdef GAME_DLL
	if ( !g_Zone.CombatBeltPass && player->IsInCombat() )
	{
		BaseClass::SecondaryAttack();
		return;
	}
#endif

	// The Linux distance override already equals this branch's retail range.
	const float retailRange = 256.0f;
	float GiveRange = retailRange;
#ifdef GAME_DLL
	if ( g_Zone.FixedGiveRange )
		GiveRange = 256.0f;
#endif
	CTerrorPlayer *target = ToTerrorPlayer( player->FindUseEntity( GiveRange, 0.0f, z_use_belt_item_tolerance.GetFloat(), NULL, true ) ); // Prefer to hit players
	if ( target && target->IsOnASurvivorTeam() && !target->IsIncapacitated() )
	{
#ifdef GAME_DLL
		player->GiveActiveWeapon( target );
#endif
		return;
	}

	BaseClass::SecondaryAttack();
#ifdef GAME_DLL
	}, this );
#endif
}


//--------------------------------------------------------------------------------------------------------
/**
* Called when no buttons are pressed
*/
void CBaseBeltItem::WeaponIdle( void )
{
}


//--------------------------------------------------------------------------------------------------------
/**
* Called each frame by the player PostThink
*/
void CBaseBeltItem::ItemPostFrame( void )
{
	CTerrorPlayer *player = ToTerrorPlayer( GetPlayerOwner() );
	if ( !player )
		return;

#ifndef CLIENT_DLL
	int buttons = player->m_nButtons;
#endif

	BaseClass::ItemPostFrame();

#ifndef CLIENT_DLL
	if ( m_UseTimer.HasStarted() && m_UseTimer.IsElapsed() )
	{
		// pills can only help you so much
		CTerrorPlayer *player = ToTerrorPlayer( GetPlayerOwner() );
		if ( !player || !player->IsOnASurvivorTeam() || player->IsIncapacitated() || !player->IsAlive() )
		{
			m_UseTimer.Invalidate();
			return;
		}
		
		CompleteUse( player );

		// BaseClass::ItemPostFrame() clears IN_ATTACK2, so we restore it here to prevent the next weapon from bashing immediately
		player->m_nButtons = buttons;

		player->Weapon_Drop( this, NULL, NULL );
		UTIL_Remove(this);
	}
#endif
}


//--------------------------------------------------------------------------------------------------------
bool CBaseBeltItem::OnHit( trace_t &trace, const Vector &swingVector, bool firstTime ) 
{
	if ( trace.m_pEnt && trace.m_pEnt->IsPlayer() && IsASurvivorTeam( trace.m_pEnt->GetTeamNumber() ) )
		return false;	// don't hit survivors who are outside of heal range if we're trying to get close and heal them.

	return BaseClass::OnHit( trace, swingVector, firstTime );
}


//--------------------------------------------------------------------------------------------------------
bool CBaseBeltItem::SendWeaponAnim( int iActivity )
{
	iActivity = TranslateViewmodelActivity( (Activity)iActivity );
	return BaseClass::SendWeaponAnim( iActivity );
}


//--------------------------------------------------------------------------------------------------------
bool CBaseBeltItem::CanFidget( void )
{
	return false;
}


//--------------------------------------------------------------------------------------------------------
