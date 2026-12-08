// Molotov.h
// Definition of the Molotov for Terror
// Author: Michael Booth, October 2005
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _WEAPON_MOLOTOV_H_
#define _WEAPON_MOLOTOV_H_

#include "weapon_basecsgrenade.h"

#ifdef CLIENT_DLL

#define CMolotov C_Molotov

#endif

//---------------------------------------------------------------------------------
/**
 * A "molotov cocktail"
 */
class CMolotov : public CBaseCSGrenade
{
public:
	DECLARE_CLASS( CMolotov, CBaseCSGrenade );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

	CMolotov();

	virtual bool Deploy( void );
	virtual bool Holster( CBaseCombatWeapon *pSwitchingTo );
	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_MOLOTOV; }
	virtual void SecondaryAttack( void );				// do "+ATTACK2"
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponDeployActivity( PlayerAnimEvent_t animEvent, Activity mainActivity ){ return ACT_DEPLOY_GREN; }

	virtual bool SendWeaponAnim( int iActivity );
	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual bool CanFidget( void );

	virtual bool IsGrenade( void ) const
	{
		return true;
	}

#ifdef CLIENT_DLL
	~CMolotov();
	CSoundPatch *m_pIdleSound;
	virtual bool Simulate( void );
	virtual void ThrowGrenade();
	virtual void UpdateParticles();
	void OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect );
	CUtlReference<CNewParticleEffect> m_molotovParticleEffect;
#else
	DECLARE_DATADESC();

	virtual void EmitGrenade( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer );
	void Precache( void );
#endif

	CMolotov( const CMolotov & ) {}
};


#endif // _WEAPON_MOLOTOV_H_
