// LawRocketLauncher.h
// Definition of the LAW rocket launcher for Terror
// Author: Michael Booth, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _WEAPON_LAW_ROCKET_LAUNCHER_H_
#define _WEAPON_LAW_ROCKET_LAUNCHER_H_

#ifdef _WIN32
#pragma once
#endif

#include "weapons/terrorweapon.h"
#include "util_shared.h"

#if defined( CLIENT_DLL )
#define CLawRocketLauncher C_LawRocketLauncher
#endif


//-----------------------------------------------------------------------------------------------------------
/**
 * The Light Anti-Tank one use rocket launcher
 */
class CLawRocketLauncher : public CTerrorWeapon
{
public:
	DECLARE_CLASS( CLawRocketLauncher, CTerrorWeapon );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CLawRocketLauncher();

	virtual bool HasPrimaryAmmo( void );				// Returns true is weapon has ammo
	virtual bool CanBeSelected( void );

	virtual void Spawn( void );
	virtual void Precache( void );

	virtual void PrimaryAttack( void );					// do "+ATTACK"
	virtual void SecondaryAttack( void );				// do "+ATTACK2"

	virtual bool Deploy( void );

	virtual void WeaponIdle( void );					// called when no buttons pressed

	virtual CSWeaponID GetWeaponID( void ) const;
	virtual bool CanBeDropped( void ) const;

private:
	CLawRocketLauncher( const CLawRocketLauncher & ) {}

};


inline CSWeaponID CLawRocketLauncher::GetWeaponID( void ) const
{
	return WEAPON_LAW_ROCKET;
}

inline bool CLawRocketLauncher::CanBeDropped( void ) const
{
	return true;
}

inline bool CLawRocketLauncher::HasPrimaryAmmo( void )
{
	return true;
}

inline bool CLawRocketLauncher::CanBeSelected( void )
{
	return true;
}


#endif // _WEAPON_LAW_ROCKET_LAUNCHER_H_
