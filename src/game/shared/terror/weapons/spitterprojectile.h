//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Projectile for the spitter special infected
//
// $NoKeywords: $
//=====================================================================================//
#ifndef SPITTER_PROJECTILE_H
#define SPITTER_PROJECTILE_H

#ifdef _WIN32
#pragma once
#endif

#include "basecsgrenade_projectile.h"


#ifdef CLIENT_DLL

//--------------------------------------------------------------------------------------------------------
class C_SpitterProjectile : public C_BaseCSGrenadeProjectile
{
public:
	DECLARE_CLASS( C_SpitterProjectile, C_BaseCSGrenadeProjectile );
	DECLARE_NETWORKCLASS();

	virtual bool Simulate( void );

	virtual void OnNewParticleEffect( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect );
	virtual void OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect );

private:
	CUtlReference<CNewParticleEffect> m_trailParticleEffect;
};

#else // GAME_DLL


//--------------------------------------------------------------------------------------------------------
class CSpitterProjectile : public CBaseCSGrenadeProjectile
{
public:
	DECLARE_CLASS( CSpitterProjectile, CBaseCSGrenadeProjectile );
	DECLARE_NETWORKCLASS();

	// Overrides.
public:
	virtual void Spawn( void );
	virtual void Precache( void );

	virtual void BounceTouch( CBaseEntity *other );
	virtual void BounceSound( void );

	unsigned int PhysicsSolidMaskForEntity( void ) const
	{
		return BaseClass::PhysicsSolidMaskForEntity() & ~CONTENTS_GRATE;
	}

	void DetonateThink( void );
	virtual void Detonate( void );

	virtual int GetDamageType( void ) const
	{
		return DMG_SPITTER_ACID|DMG_DO_NOT_INTERRUPT;
	}

	// Grenade stuff.
public:
	static CSpitterProjectile *Create( const Vector &position, const QAngle &angles, const Vector &velocity, 
									   const AngularImpulse &angVelocity, CBaseCombatCharacter *pOwner );
	void SetTimer( float timer );

private:
	IntervalTimer m_stillTimer;
	float m_flDetonateTime;
	float m_flTimeFired;
};

#endif // GAME_DLL


#endif // SPITTER_PROJECTILE_H
