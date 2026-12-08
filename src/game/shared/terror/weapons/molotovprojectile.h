// MolotovProjectile.h
// Definition of the actual flying Molotov for Terror
// Author: Michael Booth, October 2005
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _MOLOTOV_PROJECTILE_H_
#define _MOLOTOV_PROJECTILE_H_

#ifdef _WIN32
#pragma once
#endif

#include "basecsgrenade_projectile.h"


#ifdef CLIENT_DLL


//--------------------------------------------------------------------------------------------------------
class C_MolotovProjectile : public C_BaseCSGrenadeProjectile
{
public:
	DECLARE_CLASS( C_MolotovProjectile, C_BaseCSGrenadeProjectile );
	DECLARE_NETWORKCLASS();

	virtual bool Simulate( void );

	virtual void OnNewParticleEffect( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect );
	virtual void OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect );

private:
	CUtlReference<CNewParticleEffect> m_molotovParticleEffect;
};


#else // GAME_DLL


//--------------------------------------------------------------------------------------------------------
class CMolotovProjectile : public CBaseCSGrenadeProjectile
{
public:
	DECLARE_CLASS( CMolotovProjectile, CBaseCSGrenadeProjectile );
	DECLARE_NETWORKCLASS();

	// Overrides.
public:
	virtual void Spawn( void );
	virtual void Precache( void );

	virtual void BounceTouch( CBaseEntity *other );
	virtual void BounceSound( void );

	void DetonateThink( void );
	virtual void Detonate( void );

	// This will give us a custom trace, so we can go through players.  See CTerrorGameRules::WeaponTraceEntity().
	virtual int GetDamageType( void ) const
	{
		return DMG_BURN;
	}

	// Grenade stuff.
public:
	static CMolotovProjectile *Create( const Vector &position, const QAngle &angles, const Vector &velocity, 
									   const AngularImpulse &angVelocity, CBaseCombatCharacter *pOwner );
	void SetTimer( float timer );

private:
	IntervalTimer m_stillTimer;
	float m_flDetonateTime;
};

#endif // GAME_DLL


#endif // _MOLOTOV_PROJECTILE_H_
