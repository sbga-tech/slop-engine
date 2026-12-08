// TerrorGun.h
// Base firearm functionality for Terror
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef BASE_GUN_H
#define BASE_GUN_H

#ifdef _WIN32
#pragma once
#endif

#if defined( CLIENT_DLL )
#define CTerrorGun C_TerrorGun
#endif

#include "terrorweapon.h"


//--------------------------------------------------------------------------------------------------------
/**
 * The base Terror gun
 */
class CTerrorGun : public CTerrorWeapon
{
public:
	DECLARE_CLASS( CTerrorGun, CTerrorWeapon );
	DECLARE_NETWORKCLASS();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	CTerrorGun();
	virtual ~CTerrorGun();

	// Are we semi-automatic, or fully-automatic?
	virtual bool IsFullyAutomatic( void ) const;

	// SHOTGUN -----------------------------------------------------------------------------
	// Do we reload a whole magazine at a time, or cartridge by cartridge?
	virtual bool IsSingleReload( void ) const;
	virtual float GetReloadEndDuration( bool fromEmpty ) const;

	// Can we hold two identical guns at the same time?
	virtual bool CanBeDualWielded( void ) const;

	virtual bool ViewMovementAffectsAccuracy( void ) const;

	virtual bool CanZoom( void ) const;		// Reacts to Zoom button
	virtual bool HasScope( void ) const;
	virtual int GetZoomLevel( void ) const;
	virtual void CycleZoom( void );			// Zoom button pressed, cycle through levels.
	void UnZoom( void );

	virtual float GetRateOfFire( void ) const;
	float GetCurrentSpread( void ) const;
	void UpdateSpread( void );

	virtual bool AddUpgrade( SurvivorUpgradeType upgrade );
	virtual void RemoveUpgrade( SurvivorUpgradeType upgrade );
	virtual void RemoveAllUpgrades( void );
	virtual bool HasUpgrade( SurvivorUpgradeType upgrade ) const;

	virtual bool IsWeaponUpgraded( void );

	void GetUpgradeBitVec( CBitVec< NUM_SURVIVOR_UPGRADES > *vecUpgradesOut );
	void SetUpgradeBitVec( CBitVec< NUM_SURVIVOR_UPGRADES > *vecUpgradesIn );

	virtual float GetFireRate( void )
	{
		return GetRateOfFire();
	}
	virtual CTerrorGun *GetTerrorGun();

#ifdef CLIENT_DLL
	void PreDataUpdate( DataUpdateType_t updateType );
	void PostDataUpdate( DataUpdateType_t updateType );
#endif

#ifndef CLIENT_DLL
	virtual bool EquipSecondWeapon( void );
	virtual bool RemoveSecondWeapon( void );
	virtual void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
#endif

	bool HasBeenReloaded( void ) const;
	void SetHasBeenReloaded( bool reloaded );

	bool HasDualWeapons( void ) const;					//< Returns true if we have two weapons, even if one is currently holstered
	virtual bool IsDualWielding( void ) const;					//< Returns true if we currently have two weapons deployed
	virtual int GetMaxClip1( void ) const;
	virtual int GetTracerAttachmentIndex( void );
	virtual int GetViewmodelTracerAttachmentIndex( void )
	{
		return 1;
	}

	virtual void Spawn( void );
	virtual bool Deploy( void );
	virtual bool Holster( CBaseCombatWeapon *pSwitchingTo );
	virtual void ItemPostFrame( void );
	virtual void ItemBusyFrame( void );
	virtual void PrimaryAttack( void );
	virtual bool Reload( void );
	virtual void FinishReload( void );
	virtual void AbortReload( void );
	virtual bool SendWeaponAnim( int iActivity );
	virtual void OnSwingStart( void );
#ifdef GAME_DLL
	virtual void UpdateDualWield( void );
#endif

	virtual float GetMaxAutoAimDeflection();
	virtual float GetMaxAutoAimRange();
	virtual float WeaponAutoAimScale();

	virtual Activity GetPrimaryAttackActivity( void ) const;

	void SetNextAttackTimes( float delay );
	void AddFireBulletSpread( void );

#ifdef CLIENT_DLL
	virtual void DrawCrosshair( void );
	virtual bool OnFireEvent( C_BaseViewModel *pViewModel, const Vector& origin, const QAngle& angles, int event, const char *options );
	virtual int GetMuzzleAttachment( void );
	virtual int GetShellAttachment( void );
	virtual void EjectBrass( void );
	wchar_t * GetUseString( CBaseEntity *pActivator );
	void OnMuzzleFlash( void );
	void ClientThink( void );
	virtual CStudioHdr *OnNewModel( void );

	virtual bool Simulate( void );
	void SimulateLaserSight( void );
	bool ShouldShowLaserSight( void );
	void RemoveLaserSightEffect( void );
	virtual void UpdateOnRemove( void );
#endif

	virtual bool WantsCSItemPostFrame( void ) const;

#ifdef GAME_DLL
	virtual void Operator_HandleAnimEvent( animevent_t *pEvent, CBaseCombatCharacter *pOperator );
#endif

	virtual float GetMinInAirSpread( void ) const;
	virtual float GetMaxMovementSpread( void ) const;
	virtual float GetMinStandingSpread( void ) const;
	virtual float GetMinDuckingSpread( void ) const;

	bool IsFiringOnRightSide( void ) const
	{
		return ( Clip1() % 2 == 1 );
	}

	bool IsOwnerZoomed( void ) const;

protected:

	bool IsReloadingFromEmpty( void ) const
	{
		return m_reloadFromEmpty;
	}

	void DoViewPunch( CTerrorPlayer *player );

	void FireBullet( void );

private:
	bool ShouldUnzoom( void ) const;

	enum PartialReloadState
	{
		PARTIAL_RELOAD_NOT_STARTED,
		PARTIAL_RELOAD_CLIPOUT,
		PARTIAL_RELOAD_CLIPIN,
		PARTIAL_RELOAD_CLIPIN2,
		PARTIAL_RELOAD_CHARGING,
		PARTIAL_RELOAD_FASSIST
	};

private:
// FTYPEDESC_INSENDTABLE STUFF
	CNetworkVar( PartialReloadState, m_partialReloadStage );
	CNetworkVar( bool, m_isDualWielding );
	CNetworkVar( bool, m_hasDualWeapons );
protected:
	CNetworkVar( bool, m_inInitialPickup );
	CNetworkVar( bool, m_reloadFromEmpty );
// FTYPEDESC_INSENDTABLE STUFF (end)

private:
	CNetworkVar( CBitVec< NUM_SURVIVOR_UPGRADES >, m_upgradeBitVec );		// the upgrades this gun has

#ifdef CLIENT_DLL
	int m_iMuzzleFlashAttachment;
	int m_iMuzzleFlashAttachment_Right;
	int m_iMuzzleFlashAttachment_Left;
	int m_iEjectBrassAttachment_Normal;		// don't call this m_iEjectBrassAttachment, that is already in c_baseanimating and is used to store the current eject brass attachment
	int m_iEjectBrassAttachment_Right;
	int m_iEjectBrassAttachment_Left;
#endif // CLIENT_DLL

private:


#ifdef GAME_DLL
	int m_holsteredAmmo;							// the amount of ammo holstered in the second weapon
	float m_flLaserSightBatteryTime;				// how long our laser sight is going to last
#endif

	float m_currentSpread;

#ifdef CLIENT_DLL
	IntervalTimer m_timeSinceLastMuzzleFlash;		// We start a timer with each flash
	int m_consecutiveFlashes;						// This gets incremented if a new flash comes really soon after the last, reset if not
	bool m_postFlashStarted;						// The effect has already been started for this go, and will end on its own
	CountdownTimer m_fireSoundSupressionTimer;		// We can sometimes get 2 fire sounds in quick succession if we mis-predict, so throttle them

	bool m_bOldDualWielding;

	CUtlReference<CNewParticleEffect> m_pLaserSightEffect;
#endif
};


//--------------------------------------------------------------------------------------------------------
inline bool CTerrorGun::HasBeenReloaded( void ) const
{
	return !m_inInitialPickup;
}

inline void CTerrorGun::SetHasBeenReloaded( bool reloaded )
{
	m_inInitialPickup = !reloaded;
}

inline bool CTerrorGun::WantsCSItemPostFrame( void ) const
{
	return false;
}

inline bool CTerrorGun::ViewMovementAffectsAccuracy( void ) const
{
	return false;
}

inline bool CTerrorGun::IsFullyAutomatic( void ) const
{
	return true;
}

inline bool CTerrorGun::IsSingleReload( void ) const
{
	return false;
}

inline bool CTerrorGun::IsDualWielding( void ) const
{
	return m_isDualWielding;
}

inline bool CTerrorGun::HasDualWeapons( void ) const
{
	return m_hasDualWeapons;
}

inline float CTerrorGun::GetReloadEndDuration( bool fromEmpty ) const
{
	return 0.35f;
}

inline bool CTerrorGun::CanBeDualWielded( void ) const
{
	return false;
}

inline bool CTerrorGun::HasScope( void ) const
{
	return CanZoom();
}

inline float CTerrorGun::GetCurrentSpread( void ) const
{
	return m_currentSpread;
}

inline float CTerrorGun::GetMinInAirSpread ( void ) const
{
	const CTerrorWeaponInfo &info = GetTerrorWeaponData();
	return info.GetMinInAirSpread();
}

inline float CTerrorGun::GetMaxMovementSpread ( void ) const
{
	const CTerrorWeaponInfo &info = GetTerrorWeaponData();
	return info.GetMaxMovementSpread();
}

inline float CTerrorGun::GetMinStandingSpread ( void ) const
{
	const CTerrorWeaponInfo &info = GetTerrorWeaponData();
	return info.GetMinStandingSpread();
}

inline float CTerrorGun::GetMinDuckingSpread ( void ) const
{
	const CTerrorWeaponInfo &info = GetTerrorWeaponData();
	return info.GetMinDuckingSpread();
}


inline CTerrorGun *ToTerrorGun( CBaseCombatWeapon *pBaseWeapon )
{
	if ( pBaseWeapon )
	{
		return pBaseWeapon->GetTerrorGun();
	}
	return NULL;
}
//--------------------------------------------------------------------------------------------------------


#endif // BASE_GUN_H
