//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: l4d2 chainsaw
//
// $NoKeywords: $
//=====================================================================================//

#ifndef _WEAPON_CHAINSAW_H_
#define _WEAPON_CHAINSAW_H_

#ifdef _WIN32
#pragma once
#endif

#include "terror/weapons/terrormeleeweapon.h"
#include "util_shared.h"

#if defined( CLIENT_DLL )
#define CChainsaw C_Chainsaw
#endif

class CChainsaw : public CTerrorWeapon
{
public:
	DECLARE_CLASS( CChainsaw, CTerrorWeapon );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();
	DECLARE_ACTTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CChainsaw();
	~CChainsaw();

	virtual bool HasPrimaryAmmo( void );				// Returns true if weapon has ammo
	virtual bool CanBeSelected( void );

	virtual void Spawn( void );
	virtual void Precache( void );

	virtual void PrimaryAttack( void );					// do "+ATTACK"
	virtual void SecondaryAttack( void );				// do "+ATTACK2"

	virtual void ItemPostFrame( void );					// called each frame by the player PostThink
	virtual bool CanExtendHelpingHand( void ) const;
	virtual bool CanFidget( void );

	virtual bool Deploy( void );
	virtual bool Holster( CBaseCombatWeapon *pSwitchingTo = NULL );
	virtual void Drop( const Vector &vecVelocity );

	virtual void WeaponIdle( void );					// called when no buttons pressed

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_CHAINSAW; }

	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponDeployActivity( PlayerAnimEvent_t animEvent, Activity mainActivity ){ return ACT_INVALID; }
	virtual Activity GetDeployActivity() { return ( m_iClip1 > 0) ? ACT_VM_DRAW : ACT_VM_CANCEL; }

	virtual int GetLayerForViewmodelActivity( Activity vmActivity ) const;

	void UpdateOwnerAndViewmodel();

	virtual bool CanWeaponBeAbsorbedBySpawn( void ) const { return false; }

#ifdef GAME_DLL
	void StopAttack();
#endif

	bool IsAttackActive() { return m_iState == ACTIVE; }
	bool IsHitting() { return m_bHitting; }

	void DebugChainsaw( bool bServer );

	virtual int ObjectCaps();

#ifdef CLIENT_DLL
	virtual bool Simulate( void );
	virtual void UpdateParticles();
	virtual void UpdateSplatter();

	void OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect );

	CUtlReference<CNewParticleEffect> m_BloodParticleEffect_FP;
	CUtlReference<CNewParticleEffect> m_BloodParticleEffect_TP;

	CUtlReference<CNewParticleEffect> m_SmokeParticleEffect_FP;
	CUtlReference<CNewParticleEffect> m_SmokeParticleEffect_TP;

	CountdownTimer m_SplatterTimer;
#endif

	void SetPoseParameterTarget( int nPoseParameter, float fTarget ) { m_PoseParameterTargets.Set( nPoseParameter, fTarget ); }

private:
	CChainsaw( const CChainsaw & ) {}

	enum eChainsawState
	{
		INACTIVE,
		STARTUP,
		IDLE,
		ACTIVE,
	};

	enum eChainsawPoseParameters
	{
		PP_IDLE,
		PP_ATTACK,
		PP_MAX,
	};

	void UpdatePoseParameters();

	void StartSound( CSoundPatch **pSound, const char *pName );
	void StopSound( CSoundPatch **ppSound, float fFadeOut = 0.0f );

	bool m_bDeployed;
	CNetworkVar( int, m_iState );
	CNetworkVar( bool, m_bHitting );

	float m_fAmmoUseAccumulator;
	float m_fHitIntervalAccumulator;

	bool m_bInitializedAudio;
	CSoundPatch *m_pStartSound;
	CSoundPatch *m_pIdleSound;
	CSoundPatch *m_pAttackSound;
	CSoundPatch *m_pDieSound;

	CTerrorPlayer *m_pPlayer;
	CBaseViewModel *m_pViewModel;

	int m_CurrentPitch;
	CountdownTimer m_PitchDownTimer;

	float m_fNextGoreSound;

	float m_PoseParameters[PP_MAX];
	CNetworkArray( float, m_PoseParameterTargets, PP_MAX );
	int   m_PoseParameterIndices[PP_MAX];

	CountdownTimer m_AttractInfectedTimer;

#if defined( GAME_DLL )
	CountdownTimer m_SpeakChainsawLineTimer;
#endif
};

inline bool CChainsaw::HasPrimaryAmmo( void )
{
	return true;
}

inline bool CChainsaw::CanBeSelected( void )
{
	return true;
}

#endif // _WEAPON_CHAINSAW_H_
