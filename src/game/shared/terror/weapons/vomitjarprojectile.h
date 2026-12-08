//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef _VOMITJAR_PROJECTILE_H_
#define _VOMITJAR_PROJECTILE_H_

#ifdef _WIN32
#pragma once
#endif

#include "basecsgrenade_projectile.h"


#ifdef CLIENT_DLL


//--------------------------------------------------------------------------------------------------------
class C_VomitJarProjectile : public C_BaseCSGrenadeProjectile
{
public:
	DECLARE_CLASS( C_VomitJarProjectile, C_BaseCSGrenadeProjectile );
	DECLARE_NETWORKCLASS();

	virtual void OnDataChanged( DataUpdateType_t updateType );
	virtual void ClientThink( void );

private:
	float m_flCreationTime;
};


#else // GAME_DLL


//--------------------------------------------------------------------------------------------------------
class CVomitJarProjectile : public CBaseCSGrenadeProjectile
{
public:
	DECLARE_CLASS( CVomitJarProjectile, CBaseCSGrenadeProjectile );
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
		return DMG_DIRECT;
	}

	void ExplodeVomit( Vector vecSrcIn, Vector vecNormal );

	// Grenade stuff.
public:
	static CVomitJarProjectile *Create( const Vector &position, const QAngle &angles, const Vector &velocity, 
		const AngularImpulse &angVelocity, CBaseCombatCharacter *pOwner );
	void SetTimer( float timer );

private:
	IntervalTimer m_stillTimer;
	float m_flDetonateTime;
};

#endif // GAME_DLL

#endif // _VOMITJAR_PROJECTILE_H_
