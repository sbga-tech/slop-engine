// Flash.h
// Copyright (c) 2008 Turtle Rock Studios, Inc.

#ifndef WEAPON_FLASH_H
#define WEAPON_FLASH_H

#ifdef _WIN32
#pragma once
#endif

#include "weapons/terrorweapon.h"
#include "util_shared.h"

#if defined( CLIENT_DLL )
#define CFlash C_Flash
#endif

extern ConVar PainPillsHealthValue;
extern ConVar PainPillsDecayRate;


//-----------------------------------------------------------------------------------------------------------
/**
* Pain pills.  When taken, adds an amount of "virtual health" to the player that decays over time.
*/
class CFlash : public CTerrorWeapon
{
public:
	DECLARE_CLASS( CFlash, CTerrorWeapon );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CFlash();

	virtual bool HasPrimaryAmmo( void );				// Returns true if weapon has ammo
	virtual bool CanBeSelected( void );

	virtual void Spawn( void );
	virtual void Precache( void );

	virtual void PrimaryAttack( void );					// do "+ATTACK"
	virtual void SecondaryAttack( void );				// do "+ATTACK2"
	virtual bool HasSecondaryMelee( void ) { return true; }

	virtual void ItemPostFrame( void );					// called each frame by the player PostThink
	virtual bool CanExtendHelpingHand( void ) const;
	virtual bool CanFidget( void );

	virtual bool Deploy( void );
	virtual bool Holster( CBaseCombatWeapon *pSwitchingTo = NULL );

	virtual void WeaponIdle( void );					// called when no buttons pressed

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_FLASH; }

	virtual bool SendWeaponAnim( int iActivity );
	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual Activity WeaponTranslateMainActivity( Activity actDesired );
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponDeployActivity( PlayerAnimEvent_t animEvent, Activity mainActivity ){ return ACT_DEPLOY_GREN; }

	virtual Activity GetViewmodelMeleeActivity( void );
	virtual Activity GetDeployActivity( void );

private:
	CFlash( const CFlash & ) {}

	CNetworkVarEmbedded( CountdownTimer, m_pillUseTimer );
};

inline bool CFlash::HasPrimaryAmmo( void )
{
	return true;
}

inline bool CFlash::CanBeSelected( void )
{
	return true;
}


#endif // WEAPON_FLASH_H
