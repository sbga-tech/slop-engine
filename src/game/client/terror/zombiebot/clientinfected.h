// ClientInfected.h
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef CLIENT_INFECTED_H
#define CLIENT_INFECTED_H

#include "nextbot/c_nextbot.h"
#include "terrorshared.h"
#include "zombiebot/zombiebotactivityflags.h"
#include "c_guts.h"

struct InfectedWoundRenderData_t;

#define INFECTED_CLIENT_SIDE_ANIMATION

class C_Infected;
extern ConVar ZombieSpeed;

//--------------------------------------------------------------------------------------------------------
class C_InfectedAnimationLayer
{
public:	
	DECLARE_CLASS_NOBASE( C_InfectedAnimationLayer );
	DECLARE_EMBEDDED_NETWORKVAR();

	C_InfectedAnimationLayer();
	void Reset( void );
	void Update( C_Infected *infected, CStudioHdr *hdr, C_AnimationLayer *targetLayer, int layerIndex );
	int Debug( C_Infected *infected, CStudioHdr *hdr, C_AnimationLayer *targetLayer, int layerIndex, int startLine );

public:	
	C_Infected *m_owner;
	Activity m_activity;
	float m_flStartTime;
	float m_flReceivedStartTime;
	int m_nOrder;
	int m_nLayerIndex;
	int m_nSequence;
	bool m_bLooping;
	bool m_bChanged;
};


//--------------------------------------------------------------------------------------------------------
/**
 * The client-side implementation of the NextBot
 */
class C_Infected : public C_NextBotCombatCharacter
{
public:
	DECLARE_CLASS( C_Infected, C_NextBotCombatCharacter );
	DECLARE_CLIENTCLASS();

	C_Infected();
	virtual ~C_Infected();

	virtual void Release();

	virtual C_Infected *MyInfectedPointer( void ) { return this; }

	virtual CStudioHdr *OnNewModel( void );
	virtual void OnNewSequence( void );
	virtual void OnSetDormant( bool bDormant );
	virtual void PostDataUpdate( DataUpdateType_t updateType );

	virtual C_ClientRagdoll *CreateClientRagdoll( bool bRestoring = false );

	// Overridden to encode skin tint, color tint, and sheet index.
	virtual void GetColorModulation( float *pColor );

	// Inherited from IClientUnknown
public:
	virtual IClientModelRenderable*	GetClientModelRenderable();

	// Inherited from IClientModelRenderable
public:
	virtual bool GetRenderData( void *pData, ModelDataCategory_t nCategory );

	// Inherited from IClientRenderable
public:
	virtual int DrawModel( int flags, const RenderableInstance_t &instance );
	virtual char const * DamageDecal( int bitsDamageType, int gameMaterial );
	virtual ShadowType_t ShadowCastType( void );
	virtual bool GetShadowCastDistance( float* pDist, ShadowType_t shadowType );
	virtual IMaterial *GetShadowDrawMaterial();

	virtual void AddDecal( const Vector& rayStart, const Vector& rayEnd,
		const Vector& decalCenter, int hitbox, int decalIndex, bool doTrace, trace_t& tr, int maxLODToDecal = ADDDECAL_TO_ALL_LODS );

	void SetDamageCutout( int iCutoutIndex, const Vector &vCenter, const Vector &vLookat, const Vector &vUp, const Vector &vScale, const Vector4D &vUvScaleBias,
		const Vector2D &vUvBiasPreClamp );

	bool IsDamageCutoutActive( int iCutoutIndex = 0 ) const;

	const Vector &GetDamageCutoutCenter( int iCutoutIndex ) const;
	const Vector &GetDamageCutoutLookat( int iCutoutIndex ) const;
	const Vector &GetDamageCutoutUp( int iCutoutIndex ) const;
	const Vector &GetDamageCutoutScale( int iCutoutIndex ) const;
	const Vector4D &GetDamageCutoutUvScaleBias( int iCutoutIndex ) const;
	const Vector2D &GetDamageCutoutUvBiasPreClamp( int iCutoutIndex ) const;

	virtual bool ShouldCollide( int collisionGroup, int contentsMask ) const;
	virtual unsigned int PhysicsSolidMaskForEntity( void ) const;
	virtual C_BaseAnimating *BecomeRagdollOnClient( RagdollType ragdollType );
	virtual bool Simulate( void );
	virtual const char *GetFootstepSound( const char *baseSound, bool rightFoot, float speed, bool jumping ) const;

	virtual void FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options );

	virtual void GetToolRecordingState( KeyValues *msg );

	enum
	{
		MAX_CLIENT_ANIMATED_LAYERS = 6,
	};
	CUtlVector< C_InfectedAnimationLayer > m_clientAnimatedOverlay;

	virtual void UpdateClientSideAnimation( void );
	void OnSequenceStartTimeChanged( void )
	{
		m_sequenceStartTimeChanged = true;
	}

	float GetSequenceStartTime() const
	{
		return m_sequenceStartTime;
	}

	Activity GetMainActivity( void ) const
	{
		return m_mainActivity;
	}

	float GetClientLeanYaw( void ) const
	{
		return m_clientLeanYaw;
	}

	C_BaseEntity *GetClientLookatTarget( void ) const
	{
		return m_clientLookatTarget.Get();
	}

	float GetLastDormantTime( void ) const
	{
		return m_lastDormantTime;
	}

	void SetGuts( int iWoundSlot, C_Guts *pGuts )	{ m_pGuts[iWoundSlot] = pGuts; }
	C_Guts *GetGuts( int iWoundSlot)				{ return m_pGuts[iWoundSlot]; }

	int GetSkinTint() const		{ return m_nSkinTint; }
	int GetColorTint() const	{ return m_nColorTint; }
	int GetSheetIndex() const	{ return m_nSheetIndex; }

	void CheckForRequestedWound();

	void SetActiveWound( int iWoundSlot, int iWoundIndex );
	void ClearWound( int iWoundSlot );

	int GetRequestedWound(int iWoundSlot) const { return iWoundSlot == 0 ? m_iRequestedWound1 : m_iRequestedWound2; }
	int GetActiveWound(int iWoundSlot) const    { return iWoundSlot == 0 ? m_iActiveWound1 : m_iActiveWound2; }

	static void EmitWoundParticles( C_BaseAnimating *pEntity, int iWound, const Vector &force = Vector(1,0,0) );

	bool HasRagdolled() const	{ return m_bHasRagdolled; }

protected:
	SurvivorCharacterType m_itCharacter;

	virtual void UpdateBody( void );
	void EnableWounds( bool bEnable ) { m_bWoundsEnabled = bEnable; }

private:
	C_Infected( const C_Infected & );				// not defined, not accessible

	static int s_gibFrame;
	static int s_gibsToCreate;

	// Body ------------------------
	virtual bool IsActivity( Activity act ) const;						// return true if currently animating activity matches the given one
	virtual bool HasActivityType( unsigned int flags ) const;			// return true if currently animating activity has any of the given flags

	CountdownTimer m_eyePollTimer;
	int m_eyeAttachmentIndex;
	int m_moveXPoseParameter;
	int m_moveYPoseParameter;
	int m_bodyYawPoseParameter;
	int m_bodyPitchPoseParameter;
	int m_leanYawPoseParameter;
	int m_leanPitchPoseParameter;
	// End Body --------------------

	// Locomotor -------------------
	virtual float GetRunSpeed( void ) const;		// get maximum running speed
	float GetWalkSpeed( void ) const;				// get maximum walking speed

	float GetForwardSpeed( void ) const { return m_flForwardSpeed; };
	float m_flForwardSpeed;
	// End Locomotor ---------------

	bool ComputeStencilState( ShaderStencilState_t *pStencilState );
	bool ComputeWoundRenderData( InfectedWoundRenderData_t *pData );
	void HandleClientSideInfectedAnimations( bool bLatchInterpolatedVariables, bool bInFrustum );
	void UpdateEyes();

	Vector m_gibbedLimbForce;
	int m_originalBody;	// for low-violence mode
	bool m_mobRush;

	bool m_bIsBurning;
	IntervalTimer m_burningTimer;

	int m_nFallenFlags;

	struct sDamageCutoutData
	{
		bool		bActive;
		Vector		vCenter;
		Vector		vLookat;
		Vector		vUp;
		Vector		vScale;
		Vector4D	vUvScaleBias;
		Vector2D	vUvBiasPreClamp;
	};

	sDamageCutoutData m_DamageCutoutData[MAX_DAMAGE_CUTOUTS];
	C_Guts *m_pGuts[2];
	
	int m_iRequestedWound1;
	int m_iRequestedWound2;
	int m_iActiveWound1;
	int m_iActiveWound2;

	bool m_bRemoveDecals;

	Activity m_mainActivity;
	float m_sequenceStartTime;
	bool m_sequenceStartTimeChanged;
	float m_lastDormantTime;

	void RequestGib( int iWound );
	void EmitGibs( C_BaseAnimating *pEntity, bool bDoParticles = true );

	CUtlVector< int > m_PendingGibList;
	int m_nNextPendingGibIndex;

	int m_nSkinTint;
	int m_nColorTint;
	int m_nSheetIndex;

	bool m_bHasRagdolled;
	C_BaseAnimating *m_pVisor;

	C_BaseAnimating *m_pFallenAttachments[MAX_FALLEN_ITEMS];
	C_BaseAnimating *m_pFallenAttachmentPockets[MAX_FALLEN_ITEMS];

	EHANDLE m_clientLookatTarget;

	float m_clientLeanYaw;
	CInterpolatedVar< float >	m_iv_clientLeanYaw;

	bool m_bWoundsEnabled;
};


// Body ------------------------
inline bool C_Infected::HasActivityType( unsigned int flags ) const
{
	Activity mainActivity = GetMainActivity();
	if ( mainActivity == ACT_INVALID || mainActivity == ACT_RESET )
		return false;

	return (GetActivityFlags( mainActivity ) & flags) ? true : false;
}

inline bool C_Infected::IsActivity( Activity act ) const
{
	return (act == GetMainActivity());
}
// End Body --------------------


// Locomotor -------------------
inline float C_Infected::GetRunSpeed( void ) const
{
	return ZombieSpeed.GetFloat();
}

inline float C_Infected::GetWalkSpeed( void ) const
{
	return 75.0f;
}

// End Locomotor ---------------


#endif // CLIENT_INFECTED_H
