// SurvivorFist.h
// Copyright (c) 2008 Turtle Rock Studios, Inc.

#ifndef SURVIVORFIST_H
#define SURVIVORFIST_H

#ifdef _WIN32
#pragma once
#endif

#include "weapons/terrorweapon.h"
#include "util_shared.h"

#if defined( CLIENT_DLL )
#define CSurvivorFist C_SurvivorFist
#endif

class CSurvivorFist : public CTerrorWeapon
{
public:
	DECLARE_CLASS( CSurvivorFist, CTerrorWeapon );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CSurvivorFist();

	virtual bool HasPrimaryAmmo( void );				// Returns true if weapon has ammo
	virtual bool CanBeSelected( void );

	virtual void Spawn( void );
#ifdef CLIENT_DLL
	virtual bool ShouldDraw( void );
#endif

	virtual void PrimaryAttack( void );					// do "+ATTACK"
	virtual void SecondaryAttack( void );				// do "+ATTACK2"
	virtual bool HasSecondaryMelee( void ) { return true; }

	virtual bool Deploy( void );
	virtual bool Holster( CBaseCombatWeapon *pSwitchingTo = NULL );

	virtual void WeaponIdle( void );					// called when no buttons pressed

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_SURVIVORFIST; }

	virtual bool SendWeaponAnim( int iActivity );
	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual Activity WeaponTranslateMainActivity( Activity actDesired );
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponDeployActivity( PlayerAnimEvent_t animEvent, Activity mainActivity ){ return ACT_DEPLOY_GREN; }

	virtual Activity GetViewmodelMeleeActivity( void );
	virtual Activity GetDeployActivity( void );
	virtual bool CanFidget( void );

private:
	CSurvivorFist( const CSurvivorFist & ) {}
};

inline bool CSurvivorFist::HasPrimaryAmmo( void )
{
	return true;
}

inline bool CSurvivorFist::CanBeSelected( void )
{
	return true;
}

#endif // SURVIVORFIST_H
