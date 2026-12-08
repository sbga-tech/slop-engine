//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "weapons/grenadelauncher.h"
#include "terrorshared.h"
#include "terrorgamerules.h"

#if defined( CLIENT_DLL )
#include "clientterrorplayer.h"
#include "rumble_shared.h"
#include "c_rumble.h"
#else
#include "terrorplayer.h"
#include "weapons/grenadelauncher_projectile.h"
#endif // CLIENT_DLL

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

IMPLEMENT_NETWORKCLASS_ALIASED( GrenadeLauncher, DT_WeaponGrenadeLauncher )

BEGIN_NETWORK_TABLE( CGrenadeLauncher, DT_WeaponGrenadeLauncher )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CGrenadeLauncher )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_grenade_launcher, CGrenadeLauncher );
PRECACHE_WEAPON_REGISTER_CONDITIONAL( weapon_grenade_launcher );

acttable_t CGrenadeLauncher::m_acttable[] = 
{
	{ ACT_IDLE,								ACT_IDLE_PUMPSHOTGUN,			false },
	{ ACT_CROUCHIDLE,						ACT_CROUCHIDLE_PUMPSHOTGUN,		false },
	{ ACT_RUN_CROUCH,						ACT_RUN_CROUCH_PUMPSHOTGUN,		false },
	{ ACT_WALK,								ACT_WALK_PUMPSHOTGUN,			false },
	{ ACT_RUN,								ACT_RUN_PUMPSHOTGUN,			false },
	{ ACT_IDLE_INJURED,						ACT_IDLE_INJURED_PUMPSHOTGUN,	false },
	{ ACT_WALK_INJURED,						ACT_WALK_INJURED_PUMPSHOTGUN,	false },
	{ ACT_RUN_INJURED,						ACT_RUN_INJURED_PUMPSHOTGUN,	false },
	{ ACT_IDLE_CALM,						ACT_IDLE_CALM_PUMPSHOTGUN,		false },
	{ ACT_WALK_CALM,						ACT_WALK_CALM_PUMPSHOTGUN,		false },
	{ ACT_RUN_CALM,							ACT_RUN_CALM_PUMPSHOTGUN,		false },
	{ ACT_JUMP,								ACT_JUMP_SHOTGUN,				false },
};

IMPLEMENT_ACTTABLE( CGrenadeLauncher );

#ifndef CLIENT_DLL
BEGIN_DATADESC( CGrenadeLauncher )
END_DATADESC()
#endif


//--------------------------------------------------------------------------------------------------------
CGrenadeLauncher::CGrenadeLauncher()
{
	m_bReloadsSingly = true;
}

//--------------------------------------------------------------------------------------------------------
void CGrenadeLauncher::PrimaryAttack( void )
{
	CTerrorPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	if ( !pPlayer->CanAttack() )
	{
		return;
	}

	if ( !IsWeaponVisible() ||
			HelpingHandPrimaryAttack() ||
			IsHoldingFireButton() ||
			IsFirePreventedUntilButtonRelease() )
	{
		return;
	}

	// Check for ammunition.
	if ( m_iClip1 <= 0 )
	{
		if ( m_bFireOnEmpty )
		{
			PlayEmptySound();
			m_flNextPrimaryAttack = gpGlobals->curtime + 0.2;
		}
		return;
	}

	// Are we capable of firing again?
	if ( m_flNextPrimaryAttack > gpGlobals->curtime )
		return;

#if defined( GAME_DLL )
	LaunchGrenade( pPlayer );
#endif	//GAME_DLL

	SendWeaponAnim( ACT_VM_PRIMARYATTACK );

	pPlayer->OnWeaponFired();

	SuppressHelpingHands();

	MDLCACHE_CRITICAL_SECTION();

	MarkAsHoldingFireButton();

	pPlayer->m_iShotsFired++;

#ifdef CLIENT_DLL
	int rumbleEffect = GetRumbleEffect();
	if( rumbleEffect != RUMBLE_INVALID )
	{
		RumbleEffect( XBX_GetActiveUserId(), rumbleEffect, 0, RUMBLE_FLAG_RESTART );
	}
#endif


#ifdef GAME_DLL

	const CTerrorWeaponInfo &info = GetTerrorWeaponData();

	IGameEvent * event = gameeventmanager->CreateEvent( (m_iClip1 > 0) ? "weapon_fire" : "weapon_fire_on_empty" );
	if( event )
	{
		const char *weaponName = STRING( m_iClassname );
		if ( strncmp( weaponName, "weapon_", 7 ) == 0 )
		{
			weaponName += 7;
		}

		event->SetInt( "userid", pPlayer->GetUserID() );
		event->SetString( "weapon", weaponName );
		event->SetInt( "weaponid", GetWeaponID() );
		event->SetInt( "count", info.m_iBullets );
		gameeventmanager->FireEvent( event );
	}

	float beforefClip1Percentage = 100.0f * ( static_cast<float>( m_iClip1+1 ) / static_cast<float>( GetMaxClip1() ) );
	float postfClip1Percentage = 100.0f * ( static_cast<float>( m_iClip1 ) / static_cast<float>( GetMaxClip1() ) );

	if ( beforefClip1Percentage > 40.0f && postfClip1Percentage <= 40.0f ) // passed the 40% mark in ammo, special message for game instructior
	{
		IGameEvent * event = gameeventmanager->CreateEvent( "weapon_fire_at_40" );
		if( event )
		{
			const char *weaponName = STRING( m_iClassname );
			if ( strncmp( weaponName, "weapon_", 7 ) == 0 )
			{
				weaponName += 7;
			}

			event->SetInt( "userid", pPlayer->GetUserID() );
			event->SetString( "weapon", weaponName );
			event->SetInt( "weaponid", GetWeaponID() );
			gameeventmanager->FireEvent( event );
		}
	}

	pPlayer->CreateNoise(info.m_flNoiseFactor);

	if( HasUpgrade( UPGRADE_WEAPON_INCENDIARY_AMMO ) || HasUpgrade( UPGRADE_WEAPON_EXPLOSIVE_AMMO ) )
	{
		if( GetUpgradedPrimaryAmmoCount() > 0 )
		{
			SetUpgradedPrimaryAmmoCount( GetUpgradedPrimaryAmmoCount() - 1 );
		}
		if( GetUpgradedPrimaryAmmoCount() < 1 )
		{
			RemoveUpgrade( UPGRADE_WEAPON_INCENDIARY_AMMO );
			RemoveUpgrade( UPGRADE_WEAPON_EXPLOSIVE_AMMO );
		}
	}

#endif // GAME_DLL

	pPlayer->DoMuzzleFlash();

	//pPlayer->SetAnimation( PLAYER_ATTACK1 );
	pPlayer->DoAnimationEvent( PLAYERANIMEVENT_FIRE_GUN_PRIMARY );

	m_iClip1--;

	//DoFireEffects();

	DoViewPunch( pPlayer );

	WeaponSound( SINGLE );

	/*
	// Check the reload mode and behave appropriately.
	if ( m_bReloadsSingly )
	{
		m_iReloadMode.Set( TF_RELOAD_START );
	}
	*/

	// Set next attack times.
	m_flNextPrimaryAttack = gpGlobals->curtime + GetRateOfFire();

	SetWeaponIdleTime( gpGlobals->curtime + 1.8 );	// same as bullet guns, shrug

	if ( m_iClip1 == 0 )
	{
		m_reloadFromEmpty = true;
	}
}


#if defined( GAME_DLL )

// Convert these to static ints eventually
ConVar grenadelauncher_startpos_forward( "grenadelauncher_startpos_forward", "16.0" );
ConVar grenadelauncher_startpos_right( "grenadelauncher_startpos_right", "4.0" );
ConVar grenadelauncher_startpos_up( "grenadelauncher_startpos_up", "0.0" );		// move this below 0 and we start hitting world geometry that is under the crosshair
ConVar grenadelauncher_vel_up( "grenadelauncher_vel_up", "100.0f" );
ConVar grenadelauncher_vel_variance( "grenadelauncher_vel_variance", "10.0" );
ConVar grenadelauncher_velocity( "grenadelauncher_velocity", "1200", FCVAR_CHEAT );

void CGrenadeLauncher::LaunchGrenade( CTerrorPlayer *pPlayer )
{
	Vector vecForward, vecRight, vecUp;
	AngleVectors( pPlayer->EyeAngles(), &vecForward, &vecRight, &vecUp );

	// Create grenades here!!
	Vector vecSrc = pPlayer->Weapon_ShootPosition();
	vecSrc +=  vecForward * grenadelauncher_startpos_forward.GetFloat() + vecRight * grenadelauncher_startpos_right.GetFloat() + vecUp * grenadelauncher_startpos_up.GetFloat();

	trace_t trace;	
	Vector vecEye = pPlayer->EyePosition();
	CTraceFilterSimple traceFilter( this, COLLISION_GROUP_NONE );
	UTIL_TraceHull( vecEye, vecSrc, -Vector(8,8,8), Vector(8,8,8), MASK_SOLID_BRUSHONLY, &traceFilter, &trace );

	// If we started in solid, don't let them fire at all
	if ( trace.startsolid )
		return;

	float flVariance = grenadelauncher_vel_variance.GetFloat();

	Vector vecVelocity = ( vecForward * grenadelauncher_velocity.GetFloat() ) + ( vecUp * grenadelauncher_vel_up.GetFloat() ) + ( random->RandomFloat( -flVariance, flVariance ) * vecRight ) +		
		( random->RandomFloat( -flVariance, flVariance ) * vecUp );

	int iAdditionalDamageType = 0;

	if ( HasUpgrade( UPGRADE_WEAPON_INCENDIARY_AMMO ) )
	{
		iAdditionalDamageType |= DMG_BURN;
	}

	if ( HasUpgrade( UPGRADE_WEAPON_EXPLOSIVE_AMMO ) )
	{
		iAdditionalDamageType |= DMG_BLAST;
	}

	CGrenadeLauncher_Projectile::Create( trace.endpos, pPlayer->EyeAngles(), vecVelocity, AngularImpulse( 0, 0, 0 ), pPlayer, iAdditionalDamageType );
}

#endif	//GAME_DLL

//--------------------------------------------------------------------------------------------------------
Activity CGrenadeLauncher::CalcViewmodelLayerActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_DEPLOY:
		return ACT_VM_DEPLOY_LAYER;

	case ACT_VM_PRIMARYATTACK:
		return ACT_VM_PRIMARYATTACK_LAYER;

	case ACT_VM_PICKUP:
		return ACT_VM_PICKUP_LAYER;

	case ACT_VM_RELOAD:
		return ACT_VM_RELOAD_LAYER;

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

//--------------------------------------------------------------------------------------------------------
Activity CGrenadeLauncher::TranslateViewmodelActivity( Activity vmActivity ) const
{
	return vmActivity;
}

//--------------------------------------------------------------------------------------------------------
Activity CGrenadeLauncher::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
		return BaseClass::GetWeaponFireActivity( animEvent, mainActivity );

	default:
		return ACT_PRIMARYATTACK_XM1014;
	}
}