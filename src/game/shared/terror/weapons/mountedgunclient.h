//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Mounted gun (adapted from L4D's Minigun)
//
// $NoKeywords: $
//=====================================================================================//

#ifndef MOUNTEDGUN_CLIENT_H
#define MOUNTEDGUN_CLIENT_H

#include "mountedweaponclient.h"

//--------------------------------------------------------------------------------------------------------
class C_PropMountedGun : public C_BaseMountedWeapon
{
public:
	DECLARE_CLASS( C_PropMountedGun, C_BaseMountedWeapon );
	DECLARE_CLIENTCLASS();

	C_PropMountedGun();
	~C_PropMountedGun();

	virtual CStudioHdr *OnNewModel( void );

	virtual void Precache( void );
	virtual int	ObjectCaps( void );
	virtual wchar_t *GetUseString( CBaseEntity *pActivator );
	virtual bool InSameTeam( C_BaseEntity *other );
	virtual int DrawModel( int flags, const RenderableInstance_t &instance );
	virtual	bool ShouldCollide( int collisionGroup, int contentsMask ) const;

	virtual void StandardBlendingRules( CStudioHdr *hdr, const matrix3x4_t &rootTransform, Vector pos[], QuaternionAligned q[], float currentTime, int boneMask );
	virtual void ProcessMuzzleFlashEvent( void );

	virtual void ClientThink( void );
	virtual void OnDataChanged( DataUpdateType_t updateType );
	virtual void UpdateClientSideAnimation( void );
	virtual unsigned int ComputeClientSideAnimationFlags( void );

	virtual void GetStandPosition( Vector *position ) const;

	virtual void OnNewParticleEffect( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect );
	virtual void OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect );

	float GetHeatRenderAmount( void ) const;

private:
	friend class C_TerrorPlayer;

	void OnFireStart( void );
	void OnFireStop( void );
	void UpdateParticles( void );
	void UpdateEffects( void );
	void UpdateBarrelMovement( float deltaT );
	void UpdatePoseParameters( void );
	float UpdatePoseParameter( int index, float currentValue, float target, float rate, float deltaT );

	IntervalTimer m_lastFireEffectTimer;
	float m_flTracerTime;
	float m_flRicochetTime;
	float m_flImpactTime;

	int m_shellCounter;
	int m_linkAttachment;
	int m_shellAttachment;
	int m_muzzleFlashAttachment;

	CUtlReference<CNewParticleEffect> m_muzzleFlashParticleEffect;
	CUtlReference<CNewParticleEffect> m_overheatSmokeParticleEffect;
	CUtlReference<CNewParticleEffect> m_pMinigunBrassEffect;

	int m_yawPoseParameterIndex;
	int m_pitchPoseParameterIndex;

	float m_yawPoseParameter;
	float m_pitchPoseParameter;

	int m_barrelBone;
	float m_flBarrelCurrentVelocity;
	float m_flBarrelTargetVelocity;
	float m_flBarrelAngle;
};

typedef C_PropMountedGun CPropMountedGun;

#endif // MOUNTEDGUN_CLIENT_H
