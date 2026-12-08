//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef _GRENADE_LAUNCHER_PROJECTILE_H_
#define _GRENADE_LAUNCHER_PROJECTILE_H_

#ifdef _WIN32
#pragma once
#endif

#include "basecsgrenade_projectile.h"

#ifdef CLIENT_DLL
#define CGrenadeLauncher_Projectile C_GrenadeLauncher_Projectile
#endif

class CGrenadeLauncher_Projectile : public CBaseCSGrenadeProjectile
{
public:
	DECLARE_CLASS( CGrenadeLauncher_Projectile, CBaseCSGrenadeProjectile );
	DECLARE_NETWORKCLASS();

#if defined( GAME_DLL )

public:
	virtual void Spawn( void );
	virtual void Precache( void );

	virtual void ExplodeTouch( CBaseEntity *other );
	virtual void Explode( trace_t *pTrace, int bitsDamageType );

	// This will give us a custom trace, so we can go through players.  See CTerrorGameRules::WeaponTraceEntity().
	virtual int GetDamageType( void ) const
	{
		return ( m_bCollideWithTeammates ? 0 : DMG_DIRECT ); // FIXME - evil code, no reason to use DMG_ flags here..
	}

	// Grenade stuff.
public:
	static CGrenadeLauncher_Projectile *Create( const Vector &position, const QAngle &angles, const Vector &velocity, 
		const AngularImpulse &angVelocity, CBaseCombatCharacter *pOwner, int iAdditionalDamageType = 0 );

	void SetTimer( float timer );

	void CollideWithTeammatesThink( void );

private:
	IntervalTimer m_stillTimer;
	float m_flDetonateTime;
	int m_iAdditionalDamageType;

	bool m_bCollideWithTeammates;

#else

public:

	virtual bool Simulate( void );

	virtual void OnNewParticleEffect( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect );
	virtual void OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect );

	virtual void OnDataChanged( DataUpdateType_t updateType );
	virtual void ClientThink( void );

private:
	CUtlReference<CNewParticleEffect> m_TrailEffect;
	float m_flCreationTime;

#endif // !GAME_DLL
};

#endif // _GRENADE_LAUNCHER_PROJECTILE_H_
