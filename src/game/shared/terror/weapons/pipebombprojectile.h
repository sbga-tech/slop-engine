// PipeBombProjectile.h
// Definition of the PipeBomb projectile for Terror
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef PIPE_BOMB_PROJECTILE_H
#define PIPE_BOMB_PROJECTILE_H
#ifdef _WIN32
#pragma once
#endif

#include "basecsgrenade_projectile.h"


#ifdef CLIENT_DLL


//--------------------------------------------------------------------------------------------------------
class C_PipeBombProjectile : public C_BaseCSGrenadeProjectile
{
public:
	DECLARE_CLASS( C_PipeBombProjectile, C_BaseCSGrenadeProjectile );
	DECLARE_NETWORKCLASS();

	virtual bool Simulate( void );

	virtual void OnNewParticleEffect( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect );
	virtual void OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect );

private:
	CUtlReference<CNewParticleEffect> m_fuseParticleEffect;
	CUtlReference<CNewParticleEffect> m_blinkinglightParticleEffect;
};

#else


//--------------------------------------------------------------------------------------------------------
class CPipeBombProjectile : public CBaseCSGrenadeProjectile
{
public:
	DECLARE_CLASS( CPipeBombProjectile, CBaseCSGrenadeProjectile );
	DECLARE_NETWORKCLASS();

// Overrides.
public:
	virtual void Spawn( void );
	virtual void Precache( void );
	virtual void BounceSound( void );
	virtual void Detonate( void );
	virtual void ResolveFlyCollisionCustom( trace_t &trace, Vector &vecVelocity );
	virtual float GetShakeAmplitude( void );
	virtual float GetShakeRadius( void );

	virtual void BounceTouch( CBaseEntity *pOther );
	void BeepThink( void );

	// This will give us a custom trace, so we can go through players.  See CTerrorGameRules::WeaponTraceEntity().
	virtual int GetDamageType( void ) const
	{
		return DMG_BLAST;
	}

// Grenade stuff.
public:

	static CPipeBombProjectile* Create( 
		const Vector &position, 
		const QAngle &angles, 
		const Vector &velocity, 
		const AngularImpulse &angVelocity, 
		CBaseCombatCharacter *pOwner, 
		float timer );

	void SetTimer( float timer );

private:
	float m_flDetonateTime;

	float m_nextBeepTime;
	float m_beepInterval;
};


#endif // GAME_DLL


#endif // PIPE_BOMB_PROJECTILE_H
