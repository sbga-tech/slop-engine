// PipeBomb.h
// Definition of the PipeBomb for Terror
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef WEAPON_PIPE_BOMB_H
#define WEAPON_PIPE_BOMB_H

#include "weapon_basecsgrenade.h"

#ifdef CLIENT_DLL

#define CPipeBomb C_PipeBomb

#endif

//---------------------------------------------------------------------------------
/**
 * A pipe bomb
 */
class CPipeBomb : public CBaseCSGrenade
{
public:
	DECLARE_CLASS( CPipeBomb, CBaseCSGrenade );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

	CPipeBomb() {}

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_PIPE_BOMB; }
	virtual void SecondaryAttack( void );				// do "+ATTACK2"
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );

	virtual bool SendWeaponAnim( int iActivity );
	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual bool CanFidget( void );

	virtual bool IsGrenade( void ) const
	{
		return true;
	}

#ifdef CLIENT_DLL
	virtual bool Simulate( void );
	void UpdateParticles();
	void OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect );
	CUtlReference<CNewParticleEffect> m_pipebombParticleEffect;
#else
	DECLARE_DATADESC();

	virtual void EmitGrenade( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer );
#endif

	CPipeBomb( const CPipeBomb & ) {}
};


#endif // WEAPON_PIPE_BOMB_H
