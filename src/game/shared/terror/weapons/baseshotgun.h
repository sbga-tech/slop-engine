// BaseShotgun.h
// Base Shotgun for Left4Dead
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef BASE_SHOTGUN_H
#define BASE_SHOTGUN_H

#ifdef _WIN32
#pragma once
#endif

#include "terrorgun.h"

#if defined( CLIENT_DLL )
	#define CBaseShotgun C_BaseShotgun
#endif


enum ShotgunReloadState
{
	SHOTGUN_RELOAD_NONE = 0,
	SHOTGUN_RELOAD_FROM_LOADED,

	NUM_SHOTGUN_RELOAD_STATE_BITS = 1,
};

enum ShotgunReloadAnimState
{
	SHOTGUN_RELOAD_ANIM_NONE = 0,
	SHOTGUN_RELOAD_ANIM_START,
	SHOTGUN_RELOAD_ANIM_INSERT_SHELL,
	SHOTGUN_RELOAD_ANIM_END,

	NUM_SHOTGUN_RELOAD_ANIM_STATE_BITS = 3,
};

//--------------------------------------------------------------------------------------------------------
/**
 * The Base Shotgun class for Terror
 */
class CBaseShotgun : public CTerrorGun
{
public:
	DECLARE_CLASS( CBaseShotgun, CTerrorGun );
	DECLARE_NETWORKCLASS();
	DECLARE_ACTTABLE();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	CBaseShotgun();

	virtual bool SendWeaponAnim( int iActivity );

	virtual bool IsSingleReload( void ) const;
	virtual bool IsFullyAutomatic( void ) const;
	virtual void WeaponIdle( void );

	// L4D Shotguns have a custom reload state machine so we can predict properly for all the ways we can
	// interrupt reloads etc.
	// 
	// The CBaseCombatWeapon's m_bInReload is slaved to m_reloadState != SHOTGUN_RELOAD_NONE so the base classes
	// know that a reload is in progress.

	virtual void ItemBusyFrame( void );
	virtual void Drop( const Vector &vecVelocity );
	virtual bool Holster( CBaseCombatWeapon *pSwitchingTo = NULL );
	virtual bool Reload( void );			// Entry point for starting a reload
	virtual void CheckReload( void );		// Update function called every frame during reloads
	virtual void FinishReload( void );		// Unused
	virtual void AbortReload( void );		// Interrupting a reload for a bash, revive, ladder climb, etc
	void PlayReloadAnim( Activity vmActivity, PlayerAnimEvent_t animEvent, int extraData = 0 );	// Wrapper for SendWeaponAnim() + player->DispatchAnimEvent() that prevents duplicates on the client
	virtual float GetReloadDurationModifier( void );
	void DebugReload( void );
	virtual void CheckQueuedReload( void );
	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponDeployActivity( PlayerAnimEvent_t animEvent, Activity mainActivity ){ return ACT_DEPLOY_SHOTGUN; }

#ifdef CLIENT_DLL
	void ClearFiringAndReloadLayers( void );
#endif

private:
	CNetworkVar( ShotgunReloadState, m_reloadState );
	CNetworkVar( int, m_reloadNumShells );
	CNetworkVar( float, m_reloadStartTime );
	CNetworkVar( float, m_reloadStartDuration );
	CNetworkVar( float, m_reloadInsertDuration );
	CNetworkVar( float, m_reloadEndDuration );
	CNetworkVar( ShotgunReloadAnimState, m_reloadAnimState );
	CNetworkVar( int, m_shellsInserted );
};


//--------------------------------------------------------------------------------------------------------
inline bool CBaseShotgun::IsSingleReload( void ) const
{
	return true;
}


//--------------------------------------------------------------------------------------------------------
inline bool CBaseShotgun::IsFullyAutomatic( void ) const
{
	return false;
}


#endif // BASE_SHOTGUN_H
