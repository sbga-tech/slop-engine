//========= Copyright © 1996-2010, Valve Corporation, All rights reserved. ============//
//
// Purpose: M60 machine gun
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "weapons/rifle_m60.h"
#include "igameevents.h"
#include "terrorgamerules.h"

#ifdef CLIENT_DLL
#include "prediction.h"
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------

IMPLEMENT_NETWORKCLASS_ALIASED( Rifle_M60, DT_Rifle_M60 )

BEGIN_NETWORK_TABLE( CRifle_M60, DT_Rifle_M60 )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CRifle_M60 )
END_PREDICTION_DATA()
#else
BEGIN_DATADESC( CRifle_M60 )
END_DATADESC()
#endif

acttable_t CRifle_M60::m_acttable[] = 
{
	{ ACT_IDLE,								ACT_IDLE_SNIPER_MILITARY,			false },
	{ ACT_CROUCHIDLE,						ACT_CROUCHIDLE_SNIPER_MILITARY,		false },
	{ ACT_RUN,								ACT_RUN_SNIPER_MILITARY,			false },
	{ ACT_IDLE_INJURED,						ACT_IDLE_INJURED_SNIPER_MILITARY,	false },
	{ ACT_RUN_CROUCH,						ACT_RUN_CROUCH_SNIPER_MILITARY,		false },
	{ ACT_WALK,								ACT_WALK_SNIPER_MILITARY,			false },
	{ ACT_WALK_INJURED,						ACT_WALK_INJURED_SNIPER_MILITARY,	false },
	{ ACT_RUN_INJURED,						ACT_RUN_INJURED_SNIPER_MILITARY,	false },
	{ ACT_IDLE_CALM,						ACT_IDLE_CALM_SNIPER_MILITARY,		false },
	{ ACT_WALK_CALM,						ACT_RUN_SNIPER_MILITARY,			false },
	{ ACT_RUN_CALM,							ACT_RUN_CALM_SNIPER_MILITARY,		false },
	{ ACT_JUMP,								ACT_JUMP_RIFLE,						false },
};

IMPLEMENT_ACTTABLE( CRifle_M60 );

LINK_ENTITY_TO_CLASS( weapon_rifle_m60, CRifle_M60 );
PRECACHE_WEAPON_REGISTER_CONDITIONAL( weapon_rifle_m60 )

//--------------------------------------------------------------------------------------------------------
CRifle_M60::CRifle_M60()
{
#if defined( GAME_DLL )
	m_SpeakMGLineTimer.Invalidate();
#else
	m_bHoldingTrigger = false;
#endif
}

//--------------------------------------------------------------------------------------------------------
void CRifle_M60::PrimaryAttack( void )
{
	BaseClass::PrimaryAttack();

#ifdef GAME_DLL
	if ( IsHoldingFireButton() && !m_SpeakMGLineTimer.HasStarted() )
	{
		// start a timer to say a line about attacking
		m_SpeakMGLineTimer.Start( 2.0 );
	}

	CTerrorPlayer *pPlayer = ToTerrorPlayer( GetOwner() );
	if ( pPlayer )
	{
		// Start screaming like Rambo
		if ( m_SpeakMGLineTimer.HasStarted() && m_SpeakMGLineTimer.IsElapsed() )
		{
			pPlayer->SpeakIfAllowed( "MGUsed", SPEECH_PRIORITY_NORMAL );
		}

		if ( m_iClip1 == 0 )
		{
			pPlayer->DropWeapon( this, true );
			pPlayer->SwitchToNextBestWeapon( NULL );

			SUB_StartFadeOut( 2.0f, false );
		}
	}
#else
	m_bHoldingTrigger = true;
#endif
}

//--------------------------------------------------------------------------------------------------------
void CRifle_M60::WeaponIdle( void )
{
#ifdef GAME_DLL
	// we're not firing, reset the line speaking timer
	m_SpeakMGLineTimer.Invalidate();

#else
	if ( m_bHoldingTrigger && prediction->InPrediction() && prediction->IsFirstTimePredicted() )
	{
		m_bHoldingTrigger = false;

		IGameEvent *event = gameeventmanager->CreateEvent( "m60_streak_ended" );
		if ( event )
		{
			gameeventmanager->FireEventClientSide( event );
		}
	}
#endif

	BaseClass::WeaponIdle();
}

//--------------------------------------------------------------------------------------------------------
// Not usable if the weapon is empty
int	CRifle_M60::ObjectCaps( void )
{
	if ( m_iClip1 == 0)
	{
		return BaseClass::ObjectCaps() & ~FCAP_IMPULSE_USE;
	}
	else
	{
		return BaseClass::ObjectCaps();
	}
}