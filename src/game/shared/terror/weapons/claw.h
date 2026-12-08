// Claw.h
// Definition of player zombie Claws for Terror
// Author: Michael Booth, October 2005
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _WEAPON_CLAW_H_
#define _WEAPON_CLAW_H_

#ifdef _WIN32
#pragma once
#endif

#include "weapons/terrorweapon.h"

#include "util_shared.h"

#if defined( CLIENT_DLL )
	#define CClaw C_Claw
#endif


//-----------------------------------------------------------------------------------------------------------
/**
 * The claw...
 */
class CClaw : public CTerrorWeapon
{
public:
	DECLARE_CLASS( CClaw, CTerrorWeapon );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CClaw();

	virtual bool HasPrimaryAmmo( void );				// Returns true is weapon has ammo
	virtual bool CanBeSelected( void );

	virtual void Spawn( void );
	virtual void Precache( void );
	virtual void PrimaryAttack( void );					// do "+ATTACK"
	virtual void SecondaryAttack( void );				// do "+ATTACK2"
	virtual bool HasSecondaryAttack( void ) { return true; }
	virtual Vector GetPushDirection( CBaseEntity *struck, Vector swingVector );

	virtual bool HasSecondaryMelee( void ) { return false; }

	virtual void WeaponIdle( void );					// called when no buttons pressed

	virtual bool CanBeDropped( void ) const				{ return false; }

#ifdef CLIENT_DLL 
	virtual void DrawCrosshair( void );
#endif

protected:

	void OnPrimaryAttack( void );

#ifdef GAME_DLL
	virtual float GetPlayerDamage( CTerrorPlayer *struck ) const;
	virtual void OnPlayerHit( CTerrorPlayer *struck );
#endif
	virtual bool OnHit( trace_t &trace, const Vector &swingVector, bool firstTime );	// deals damage and plays hit effects
private:
	CClaw( const CClaw & ) {}

protected:
	virtual void OnSwingStart( void );

private:
	virtual void OnSwingEnd( bool hitAnything );
};

inline bool CClaw::HasPrimaryAmmo( void )
{
	return true;
}

inline bool CClaw::CanBeSelected( void )
{
	return true;
}

#endif // _WEAPON_CLAW_H_
