// Flare.h
// Definition of the Flare for Terror
// Author: Matthew Campbell, October 2005
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _WEAPON_FLARE_H_
#define _WEAPON_FLARE_H_

#include "weapon_basecsgrenade.h"

#ifdef CLIENT_DLL

#define CFlareWeapon C_FlareWeapon

#endif

//---------------------------------------------------------------------------------
/**
 * A flare.  The HL2 flare projectile is CFlare, so we're calling this CFlareWeapon instead.
 */
class CFlareWeapon : public CBaseCSGrenade
{
public:
	DECLARE_CLASS( CFlareWeapon, CBaseCSGrenade );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

	CFlareWeapon() {}

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_FLARE; }
	virtual void SecondaryAttack( void );				// do "+ATTACK2"

#ifdef CLIENT_DLL

#else
	DECLARE_DATADESC();

	virtual void EmitGrenade( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer );

#endif

	CFlareWeapon( const CFlareWeapon & ) {}
};


#endif // _WEAPON_FLARE_H_
