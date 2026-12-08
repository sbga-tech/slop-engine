//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#ifndef MINIGUN_CLIENT_H
#define MINIGUN_CLIENT_H

#include "mountedweaponclient.h"

//--------------------------------------------------------------------------------------------------------
class C_PropMinigun : public C_BaseMountedWeapon
{
public:
	DECLARE_CLASS( C_PropMinigun, C_BaseMountedWeapon );
	DECLARE_CLIENTCLASS();

	C_PropMinigun();
	~C_PropMinigun();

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

	float GetHeat( void ) const
	{
		return m_heat;
	}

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

	enum MinigunEffectType
	{
		MINIGUN_EFFECT_NONE,
		MINIGUN_EFFECT_OVERHEATED,
		MINIGUN_EFFECT_SPIN_UP,
		MINIGUN_EFFECT_FIRING,
		MINIGUN_EFFECT_SPIN_DOWN,
		MINIGUN_EFFECT_SPIN_DOWN_OVERHEATED,
	};
	CSoundPatch *m_soundPatch;			// the weapon sound currently being played
	MinigunEffectType m_activeEffectType;	// the enum value of the weapon sound currently being played
};

typedef C_PropMinigun CPropMinigun;

#endif // MINIGUN_CLIENT_H
