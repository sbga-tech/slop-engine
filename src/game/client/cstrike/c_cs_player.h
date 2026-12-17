//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef C_CS_PLAYER_H
#define C_CS_PLAYER_H
#ifdef _WIN32
#pragma once
#endif


#include "terrorplayeranimstate.h"
#include "c_baseplayer.h"
#include "cs_shareddefs.h"
#include "weapon_csbase.h"
#include "baseparticleentity.h"
#include "beamdraw.h"
#include "addonmodel.h"
#include "tier1/utlobjectreference.h"


class C_PhysicsProp;
class C_CSPlayer;

//-----------------------------------------------------------------------------
/**
 * The ShadowWeapon is a client-side entity that is attached to the local player's hands and
 * has the same models as the active weapon.  This entity doesn't draw (unless in third-person)
 * and is primarily used to cast shadows.  This is necessary because the actual active weapon
 * uses the viewmodel's model.
 */
class C_ShadowWeapon : public C_BaseAnimating
{
public:
	DECLARE_CLASS( C_ShadowWeapon, C_BaseAnimating );

	void SetWorldModel( const char *worldModel, CSWeaponID weaponID )
	{
		m_worldModel = worldModel;
		m_weaponID = weaponID;
	}

	const char *GetWorldModel( void ) const
	{
		return m_worldModel;
	}

	virtual bool ShouldDraw( void )		///< Always wants to draw, so shadow will be drawn
	{
		return true;
	}

	// The fast path bypasses DrawModel's first-person color-pass exclusion.
	IClientModelRenderable *GetClientModelRenderable() override { return NULL; }
	int DrawModel( int flags, const RenderableInstance_t &instance ) override;

	virtual ShadowType_t ShadowCastType( void )
	{
		return SHADOWS_RENDER_TO_TEXTURE;
	}

	virtual bool Simulate( void );

	virtual void OnNewParticleEffect( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect );

private:
	CSWeaponID m_weaponID;
	const char *m_worldModel;
	CUtlReference<CNewParticleEffect> m_particleEffect;
};


//-----------------------------------------------------------------------------
class CAddonModel
{
public:
	CHandle< C_AddonProp > m_hEnt;		// The model for the addon.
	int m_iSlot;					
	int m_iAttachmentPoint;				// Which attachment point on the player model this guy is on.
	int m_iSlotContents;
};


//-----------------------------------------------------------------------------
class C_CSPlayer : public C_BasePlayer
{
public:
	DECLARE_CLASS( C_CSPlayer, C_BasePlayer );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();
	DECLARE_INTERPOLATION();

	C_CSPlayer();
	~C_CSPlayer();

public:

	virtual void OnBecomeLocalPlayer( void );
	virtual void Spawn( void );
	virtual bool Simulate();

	bool HasDefuser() const;

	void GiveDefuser();
	void RemoveDefuser();

	bool HasNightVision() const;

	virtual bool IsProgressBarActive( void ) const;

	virtual bool IsInThirdPersonView( void ) const
	{
		return false;
	}

	static C_CSPlayer* GetLocalCSPlayer();
	CSPlayerState State_Get() const;

	virtual float GetMinFOV() const;
	
	// Get how much $$$ this guy has.
	int GetAccount() const;

	// Returns one of the CS_CLASS_ enums.
	int PlayerClass() const;

	bool IsInBuyZone();
	bool CanShowTeamMenu() const;	// Returns true if we're allowed to show the team menu right now.
	virtual bool CanShowClassMenu() const { return true; }	// Returns true if we're allowed to show the class menu right now.

	// TERROR:
	virtual float GetRunTopSpeed( void ) const { return 250.0f; }
	virtual float GetWalkTopSpeed( void ) const { return 100.0f; }
	virtual float GetCrouchTopSpeed( void ) const { return 83.0f; }

	// Get the amount of armor the player has.
	int ArmorValue() const;
	bool HasHelmet() const;

	virtual const QAngle& EyeAngles();
	virtual const QAngle& GetRenderAngles();
	virtual void CalcObserverView( Vector& eyeOrigin, QAngle& eyeAngles, float& fov );

	virtual void			GetRenderBounds( Vector& theMins, Vector& theMaxs );
	virtual void			GetShadowRenderBounds( Vector &mins, Vector &maxs, ShadowType_t shadowType );
	virtual bool			GetShadowCastDirection( Vector *pDirection, ShadowType_t shadowType ) const;

	virtual void VPhysicsUpdate( IPhysicsObject *pPhysics );

	// Get the ID target entity index. The ID target is the player that is behind our crosshairs, used to
	// display the player's name.
	int GetIDTarget() const;

	virtual void NotifyShouldTransmit( ShouldTransmitState_t state );
	virtual void ClientThink();
	virtual void UpdateCollisionBounds( void );

	virtual void OnDataChanged( DataUpdateType_t type );
	virtual void PostDataUpdate( DataUpdateType_t updateType );
	virtual bool Interpolate( float currentTime );

	virtual CStudioHdr *OnNewModel( void );

	virtual void UpdateStepSound( surfacedata_t *psurface, const Vector &vecOrigin, const Vector &vecVelocity  );
	virtual void PlayStepSound( Vector &vecOrigin, surfacedata_t *psurface, float fvol, bool force );
	virtual void ValidateModelIndex( void );

	virtual surfacedata_t *GetGroundSurface( void ) const;
	virtual bool IsFootstepAudible( float speed, bool jumping ) const;

	virtual int	GetMaxHealth() const;

	bool		Weapon_CanSwitchTo(C_BaseCombatWeapon *pWeapon);

	virtual void UpdateClientSideAnimation();
	virtual void ProcessMuzzleFlashEvent();
	
	virtual const Vector& GetRenderOrigin( void );

	// TERROR: made virtual
	virtual bool CreateMove( float flInputSampleTime, CUserCmd *pCmd );

	CUtlVector< C_BaseParticleEntity* > m_SmokeGrenades;

	virtual int DrawModel( int flags, const RenderableInstance_t &instance );
	virtual bool ShouldDraw( void );

	virtual C_BaseAnimating * BecomeRagdollOnClient( RagdollType ragdollType );
	virtual IRagdoll* GetRepresentativeRagdoll() const;
	virtual void GetRagdollInitBoneArrays( matrix3x4a_t *pDeltaBones0, matrix3x4a_t *pDeltaBones1, matrix3x4a_t *pCurrentBones, float boneDt );
	void SetDeathPose( int pose, int frame )
	{
		m_iDeathPose = pose;
		m_iDeathFrame = frame;
	}

	void ImpactTrace( trace_t *pTrace, int iDamageType, char *pCustomImpactName );

	// Have this player play the sounds from his view model's reload animation.
	void PlayReloadEffect( Activity vmActivity );

	virtual void FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options );

	void QueueJumpStartEffects( void ) { m_queuedJumpStartEffect = true; } // we are leaving the ground.  Play any effects at a safe time.
	void QueueJumpLandingEffects( void ) { m_queuedJumpLandingEffect = true; } // we are landing.  Play any effects at a safe time.
	virtual void PlayJumpStartSound( void ) {};

	virtual void CreateSplashes( bool isRunning, bool leftFoot, bool placeOnGround, Vector *footOrigin = NULL, bool *footInWater = NULL, bool *kneeInWater = NULL );

	virtual bool CreateLightEffects( void ) { return false; }	//no dimlight effects

	// Sometimes the server wants to update the client's cycle to get the two to run in sync (for proper hit detection)
	virtual void SetServerIntendedCycle( float intended ) { m_serverIntendedCycle = intended; }
	virtual float GetServerIntendedCycle( void ) { return m_serverIntendedCycle; }

	virtual void ResetObserverMode(); // resets all observer related settings

	virtual void PreThink();

	virtual void ResetMaxSpeed() {} 

// Called by shared code.
public:

	virtual void DoAnimationEvent( PlayerAnimEvent_t event, int nData = 0 );

		
// Implemented in shared code.
public:	

	void GetBulletTypeParameters( 
		int iBulletType, 
		float &fPenetrationPower, 
		float &flPenetrationDistance );

#ifndef TERROR
	void FireBullet( 
		Vector vecSrc, 
		const QAngle &shootAngles, 
		float vecSpread, 
		float flDistance, 
		int iPenetration, 
		int iBulletType, 
		int iDamage, 
		float flRangeModifier, 
		CBaseEntity *pevAttacker,
		bool bDoEffects,
		float x,
		float y );
#endif // TERROR

	virtual void KickBack(
		float up_base,
		float lateral_base,
		float up_modifier,
		float lateral_modifier,
		float up_max,
		float lateral_max,
		int direction_change );

	virtual bool IsImmobilized( void ) const;							// return true if this player is held in place or otherwise immobile this frame

	virtual bool CanAttack( void ) const { return true; }
	virtual bool CanDeployWeapons( void ) const { return true; }
	virtual int GetUseTarget( void ) { return 0; }

	bool IsVIP() const;	// Is this player the VIP?

	virtual void SetAnimation( PLAYER_ANIM playerAnim );

	void PlayJumpSound( const Vector &vecOrigin, surfacedata_t *psurface );

public:

	void UpdateIDTarget( void );
	void RemoveAddonModels( void );
	void UpdateMinModels( void );
	void SetAddonAlpha( int alpha ); // TERROR

	void SetActivity( Activity eActivity );
	Activity GetActivity( void ) const;

	CTerrorPlayerAnimState *GetPlayerAnimState( void ) const { return m_PlayerAnimState; }

public:
	virtual bool ShouldReceiveProjectedTextures( int flags );

	CTerrorPlayerAnimState *m_PlayerAnimState;

	// Used to control animation state.
	Activity m_Activity;

	// Predicted variables.
	bool m_bResumeZoom;
	int m_iLastZoom;			// after firing a shot, set the FOV to 90, and after showing the animation, bring the FOV back to last zoom level.
	CNetworkVar( CSPlayerState, m_iPlayerState );	// SupraFiend: this gives the current state in the joining process, the states are listed above
	CNetworkVar( bool, m_bIsDefusing );			// tracks whether this player is currently defusing a bomb
	CNetworkVar( bool, m_bInBombZone );
	CNetworkVar( bool, m_bInBuyZone );	
	CNetworkVar( int, m_iThrowGrenadeCounter );	// used to trigger grenade throw animations.

	bool IsInHostageRescueZone( void );

	// This is a combination of the ADDON_ flags in cs_shareddefs.h.
	CNetworkVar( int, m_iAddonBits );

	// Clients don't know about holstered weapons, so we need to be told about them here
	int	m_AddonModelWeaponIDs[NUM_TERROR_WEAPON_ADDON_SLOTS];

	// How long the progress bar takes to get to the end. If this is 0, then the progress bar
	// should not be drawn.
	CNetworkVar( float, m_flProgressBarDuration );
	
	// When the progress bar should start.
	CNetworkVar( float, m_flProgressBarStartTime );

public:
// BEGIN PREDICTION DATA COMPACTION (these fields are together to allow for faster copying in prediction system)
	float m_flStamina;

	int m_iDirection;	// The current lateral kicking direction; 1 = right,  0 = left
	int m_iShotsFired;	// number of shots fired recently

	// Bots and hostages auto-duck during jumps
	bool m_duckUntilOnGround;

// END PREDICTION DATA COMPACTION
public:

	CNetworkVar( bool, m_bNightVisionOn );
	CNetworkVar( bool, m_bHasNightVision );
	CNetworkVar( int, m_iNightVisionScale );
	CNetworkVar( float, m_flVelocityModifier );

	bool		m_bDetected;

	EHANDLE	m_hRagdoll;
	int m_iDeathPose;
	int m_iDeathFrame;

	CWeaponCSBase* GetActiveCSWeapon() const;
	CWeaponCSBase* GetCSWeapon( CSWeaponID id ) const;

	virtual ShadowType_t		ShadowCastType();

	C_BaseAnimating *GetShadowWeapon( void ) { return m_shadowWeaponModel.Get(); }

#ifdef CS_SHIELD_ENABLED
	bool HasShield( void ) { return m_bHasShield; }
	bool IsShieldDrawn( void ) { return m_bShieldDrawn;	}
	void SetShieldDrawnState( bool bState ) { m_bShieldDrawn = bState; }
#else
	bool HasShield( void ) { return false; }
	bool IsShieldDrawn( void ) { return false; }
	void SetShieldDrawnState( bool bState ) {}
#endif
	
	float m_flNightVisionAlpha;

	float m_flFlashAlpha;
	float m_flFlashBangTime;
	CNetworkVar( float, m_flFlashMaxAlpha );
	CNetworkVar( float, m_flFlashDuration );	

	// Having the RecvProxy in the player allows us to keep the var private
	static void RecvProxy_CycleLatch( const CRecvProxyData *pData, void *pStruct, void *pOut );

	Vector m_lastStandingPos; // used by the gamemovement code for finding ladders
	Vector m_lastStandingVelocity;
	QAngle m_lastStandingAngles;

	bool WasOnLadderSinceOnGround( void ) const;
	void UpdateLastGroundPosition( const Vector &position, const Vector &velocity, const QAngle &angles );
	void UpdateLastLadderPosition( const Vector &position, const Vector &normal, const Vector &velocity, const QAngle &angles );
	bool CanGrabLadder( const Vector& pos, const Vector& normal );
	Vector GetLastGroundOrLadderPosition( void ) const;
	Vector GetLastGroundOrLadderVelocity( void ) const;
	virtual bool CanUseLadders( void ) const { return true; }
	Vector GetLastLadderNormal( void ) const { return m_lastLadderNormal; }

	// TERROR:
	const QAngle &GetNetworkedEyeAngles( void ) const
	{
		return m_angEyeAngles;
	}

	Vector m_highPrecisionNetworkOrigin;
	static void RecvProxy_LocalOriginXY( const CRecvProxyData *pData, void *pStruct, void *pOut );
	static void RecvProxy_LocalOriginZ( const CRecvProxyData *pData, void *pStruct, void *pOut );
	static void RecvProxy_NonLocalOriginXY( const CRecvProxyData *pData, void *pStruct, void *pOut );
	static void RecvProxy_NonLocalOriginZ( const CRecvProxyData *pData, void *pStruct, void *pOut );
	static void RecvProxy_NonLocalCellOriginXY( const CRecvProxyData *pData, void *pStruct, void *pOut );
	static void RecvProxy_NonLocalCellOriginZ( const CRecvProxyData *pData, void *pStruct, void *pOut );

private:
	IntervalTimer m_leftLadderTimer;
	IntervalTimer m_leftGroundTimer;
	Vector m_lastLadderNormal;
	Vector m_lastLadderPos;
	Vector m_lastLadderVelocity;
	QAngle m_lastLadderAngles;

	void UpdateRadar();
	void UpdateSoundEvents();

	void CreateAddonModel( int iSlot );
	void UpdateAddonModels();

	void PushawayThink();

	bool	m_simpleShadow[ MAX_SPLITSCREEN_PLAYERS ];			// Are we LOD'd to simple shadows?
	CountdownTimer m_shadowTimer;	// Timer to throttle checks for shadow LOD
	void UpdateShadowLOD( void );

	bool ComputeRenderableSpaceHitboxSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	int		m_iAccount;	
	bool	m_bHasHelmet;
	int		m_iClass;
	int		m_ArmorValue;
	QAngle	m_angEyeAngles;
	bool	m_bHasDefuser;
	bool	m_bInHostageRescueZone;
	float	m_fNextThinkPushAway;
	
#ifdef CS_SHIELD_ENABLED
	bool	m_bHasShield;
	bool	m_bShieldDrawn;
#endif

	Vector m_vecRagdollVelocity;

	CInterpolatedVar< QAngle >	m_iv_angEyeAngles;

	// ID Target
	int					m_iIDEntIndex;
	CountdownTimer		m_delayTargetIDTimer;

	// Show the ID target after the cursor leaves the entity
	int					m_iOldIDEntIndex;
	CountdownTimer		m_holdTargetIDTimer;

protected:
	void ReleaseFlashlight( void );
	Beam_t	*m_pFlashlightBeam;
	CUtlReference<CNewParticleEffect> m_pFlashlightEffect[ MAX_SPLITSCREEN_PLAYERS ];
	CUtlReference<CNewParticleEffect> m_pFlashlightEffectFP[ MAX_SPLITSCREEN_PLAYERS ];  //first person flashlight particle effect

	Vector m_savedRenderOrigin;

private:
	class CCSSoundEvent
	{
	public:
		string_t m_SoundName;
		float m_flEventTime;	// Play the event when gpGlobals->curtime goes past this.
	};
	CUtlLinkedList<CCSSoundEvent,int> m_SoundEvents;

	
	// This is the list of addons hanging off the guy (grenades, C4, nightvision, etc).
	CUtlLinkedList<CAddonModel, int> m_AddonModels;
	int m_iLastAddonBits;

	int m_cycleLatch;				// server periodically updates this to fix up our anims, here it is a 4 bit fixed point
	float m_serverIntendedCycle;	// server periodically updates this to fix up our anims, here it is the float we want, or -1 for no override

	void UpdateShadowWeapon( void );
	CHandle< C_ShadowWeapon > m_shadowWeaponModel;	// The local player has an entity that only draws it's shadow in place of the active weapon

	C_CSPlayer( const C_CSPlayer & );

	bool m_queuedJumpStartEffect;
	bool m_queuedJumpLandingEffect;
};


C_CSPlayer* GetLocalOrInEyeCSPlayer( void );

inline C_CSPlayer *ToCSPlayer( CBaseEntity *pEntity )
{
	if ( !pEntity || !pEntity->IsPlayer() )
		return NULL;

	return assert_cast<C_CSPlayer*>( pEntity );
}

#endif // C_CS_PLAYER_H
