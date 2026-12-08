// ClientTerrorPlayer.h
// Client-side player class for Terror
// Copyright (c) 2006 Turtle Rock Studios, Inc.

#ifndef CLIENTTERRORPLAYER_H
#define CLIENTTERRORPLAYER_H
#ifdef _WIN32
#pragma once
#endif

#include "c_cs_player.h"
#include "terrorshared.h"
#include "terrorclient.h"
#include "award.h"
#include "c_playerresource.h"
#include "clientmusic.h"
#include "c_vguiscreen.h"
#include "in_buttons.h"

class C_TerrorPlayer;
class C_BaseAbility;
class C_BasePropDoor;
class C_SceneEntity;
class C_TerrorWeapon;
class C_PropMountedGun;
class C_BaseMountedWeapon;

enum Avatar_t
{
	AVATAR_NOPREFERRENCE = -1, // Valid for both teams
	AVATAR_NAMVET = 0,   // only valid if team == UI_SURVIVOR
	AVATAR_TEENGIRL,
	AVATAR_BIKER,
	AVATAR_MANAGER,

	// Only applicable in VS games
	AVATAR_INFECTED, // Never actually set internally, only passed in for change request

	AVATAR_FIRST_SURVIVOR = AVATAR_NAMVET,
	AVATAR_LAST_SURVIVOR = AVATAR_MANAGER,

	AVATAR_COUNT = AVATAR_MANAGER + 1,
};

#define MAX_NAV_TEAMS 2

//--------------------------------------------------------------------------------------------------------
/**
 * A Client-side Terror player
 */
class C_TerrorPlayer : public C_CSPlayer
{
public:
	DECLARE_CLASS( C_TerrorPlayer, C_CSPlayer );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();
	DECLARE_INTERPOLATION();

	C_TerrorPlayer();
	~C_TerrorPlayer();

	static void ResetPerformanceStats();
	enum PlayerStatsReason_t
	{
		PLAYER_STATS_REASON_DESTROY,
		PLAYER_STATS_REASON_ROUNDEND
	};
	static void SavePerformanceStats( PlayerStatsReason_t iReason, ScenarioRestartReason eScenarioRestartReason );
	float m_flLastStatsSaveTime;

	static C_TerrorPlayer* GetLocalTerrorPlayer( int nSlot = -1 );
	static C_TerrorPlayer* GetLocalOrInEyeTerrorPlayer( int nSlot = -1 ); // returns the local player, or a player we are in-eye observing
	static C_TerrorPlayer* GetLocalOrSpectatedTerrorPlayer( int nSlot = -1 );
	static C_TerrorPlayer *GetLocalPlayerSpectatingTargetOrTargetIfNone( C_TerrorPlayer *pTarget );

	static bool IsLocalTerrorPlayer( const C_TerrorPlayer *pPlayer );
	static bool IsLocalOrInEyeTerrorPlayer( const C_TerrorPlayer *pPlayer ); // returns the local player, or a player we are in-eye observing
	static bool IsLocalOrSpectatedTerrorPlayer( const C_TerrorPlayer *pPlayer );

	virtual bool GetRenderData( void *pData, ModelDataCategory_t nCategory );
	virtual bool ComputeStencilState( ShaderStencilState_t *pStencilState );

	virtual void AddDecal( const Vector& rayStart, const Vector& rayEnd, const Vector& decalCenter, int hitbox, int decalIndex, bool doTrace, trace_t& tr, int maxLODToDecal );
	virtual bool ShouldDraw( void );
	virtual void Precache( void );
	virtual void OnSpawn( void );	// Shared between client and server
	virtual void ClientThink( void );
	virtual void		ResetMaxSpeed( void );
	virtual void UpdateCollisionBounds( void );
	virtual bool Simulate( void );
	virtual void OnSetDormant( bool bDormant );
	virtual void ProcessMuzzleFlashEvent( void );
	float GetPlayerNameZOffset( void ) const { return m_playerNameZOffset; }
	virtual void DoAnimationEvent( PlayerAnimEvent_t event, int nData = 0 );
	virtual void FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options );
	virtual bool CreateMove( float flInputSampleTime, CUserCmd *pCmd );
	virtual int DrawModel( int flags, const RenderableInstance_t &instance );
	virtual bool OnInternalDrawModel( ClientModelRenderInfo_t *pInfo );
	virtual void BuildTransformations( CStudioHdr *pStudioHdr, Vector *pos, Quaternion q[], const matrix3x4_t &cameraTransform, int boneMask, CBoneBitList &boneComputed );
	virtual void OnNewParticleEffect( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect );
	virtual void OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect );
	virtual void PlayerUse( CBaseEntity *pUseEntity = NULL );
	virtual wchar_t *GetUseString( CBaseEntity *pActivator );
	void OnDoorUsed( C_BasePropDoor *door );
	C_BaseEntity *FindNearbyTankBreakable( void );
	C_TerrorPlayer *GetPotentialUsePlayer( void ) const
	{
		return m_potentialUseTarget.Get();
	}
	virtual bool IsPotentiallyUsable( void ) { return true; }
	void UseDoor( C_BasePropDoor *door );
	float GetGlowAlpha( void ) const
	{
		ASSERT_LOCAL_PLAYER_RESOLVABLE();
		int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();
		return m_Glow[ nSlot ].m_glowAlpha;
	}
	virtual bool IsZoomed( void );
	virtual void OverrideMouseInput( float *x, float *y );
	virtual void OverrideJoystickInput( float *pitch, float *yaw );
	virtual bool IsAbleToHaveFireEffect( void ) const;

	int GetValidSequence( int networkSequence ) const;	// does low-violence translations of sequences from the server
	virtual void MaintainSequenceTransitions( CStudioHdr *hdr, float flCycle, float flPoseParameter[], Vector pos[], Quaternion q[], int boneMask );
	virtual void AccumulateLayers( CStudioHdr *hdr, Vector pos[], Quaternion q[], float poseparam[], float currentTime, int boneMask );

	virtual CBaseCombatWeapon *Weapon_GetSlot( int slot ) const;	// only valid for the local player on the client

	void SimulateFlashlight( void );
	virtual const char *GetFlashlightTextureName( void ) const;
	virtual float GetFlashlightFOV( void ) const;
	virtual float GetFlashlightFarZ( void ) const;
	virtual float GetFlashlightLinearAtten( void ) const;
	virtual bool CastsFlashlightShadows( void ) const;
	virtual void GetFlashlightOffset( const Vector &vecForward, const Vector &vecRight, const Vector &vecUp, Vector *pVecOffset ) const;

	bool AreScreenSpaceVomitParticlesActive( void ) const;
	void DrawScreenSpaceVomitParticles( void );

	bool CanSeeThreats( void ) const
	{
		return m_hasVisibleThreats;
	}
	bool IsPlayingDeathAnim( void ) const;
	Vector UpdateViewOffset( const Vector &playerOrigin, const QAngle &eyeAngles );
	virtual Vector GetChaseCamViewOffset( CBaseEntity *target );
	virtual float GetFriction( void ) const;
	virtual unsigned int PlayerSolidMask( bool brushOnly = false ) const;	// returns the solid mask for the given player, so bots can have a more-restrictive set
	virtual const char *GetCharacterDisplayName();
	virtual bool IsGhost( void ) const;
	int GetGhostSpawnState( void ) const									// Returns a bitmask of GhostSpawnStateType flags
	{
		return m_ghostSpawnState;
	}
	int GetGhostSpawnClockMaxDelay( void ) const
	{
		return m_ghostSpawnClockMaxDelay;
	}
	int GetGhostSpawnClockCurrentDelay( void ) const
	{
		return m_ghostSpawnClockCurrentDelay;
	}
	int GetGhostPausedSpawnState( void ) const;
	int GetGhostLocationSpawnState( void ) const;
	int GetTimeUntilBecomingGhost( void )
	{
		return (m_scrimmageType.Get() == SCRIMMAGE_TIMER) ? MAX( 0, GetBecomeGhostAt() - gpGlobals->curtime ) : -1;
	}
	int GetDistanceUntilBecomingGhost( void )	// in feet
	{
		return (m_scrimmageType.Get() == SCRIMMAGE_LINE) ? -1 : MAX( 0, GetBecomeGhostAt() - gpGlobals->curtime );
	}
	int GetSurvivorLiveOfScrimageDistance( void ) const	// in feet
	{
		return (int) m_survivorsLineOfScrimmageDistance;
	}
	ScrimmageType GetScrimmageType( void ) const
	{
		return m_scrimmageType.Get();
	}

	float GetBecomeGhostAt( void );

	void DrawLineOfScrimmage( void );

	virtual bool		IsReadyToShove( void );
	virtual void		SetNextShoveTime( float flNextShoveTime );
	float				GetNextShoveTime( void );

	void				SetLastShoveTime( float flLastShoveTime ) { m_flLastShoveTime = flLastShoveTime; }
	float				GetLastShoveTime( void ) { return m_flLastShoveTime; }
	int					GetShovePenalty( void );
	void				SetShovePenalty( int iShovePenalty );

	void				SetPushEntity( CBaseEntity *pushEntity );
	CBaseEntity			*GetPushEntity( void ) const;
	float				GetIdealPushDistance( void ) const;
	float				GetCurrentPushDistance( void ) const;
	void				AvoidPlayers( CUserCmd *pCmd );

	void				MakeTracer( const Vector &vecTracerSrc, const trace_t &tr, int iTracerType );

	Activity GetMainActivity( void ) const;
	bool IsExternalViewDesired( Activity activity ) const;		// will this activity push our view out behind us?
	bool IsMotionControlledXY( Activity activity ) const;		// will this activity drive our XY position
	bool IsMotionControlledZ( Activity activity ) const;		// will this activity drive our Z position
	bool IsThrowingGrenade( void ) const;
	bool IsAbleToAvoidTeammates( void ) const;

	virtual char const * DamageDecal( int bitsDamageType, int gameMaterial );
	void OnRagdollCreated( C_ClientRagdoll *pRagdoll );

	virtual const char *GetFootstepSound( const char *baseSound, bool rightFoot, float speed, bool jumping ) const;
	virtual bool AreFootstepsAudible( void ) const;
	virtual bool IsFootstepAudible( float speed, bool jumping ) const;
	virtual void PlayJumpStartSound( void );
	virtual void CreateSplashes( bool isRunning, bool leftFoot, bool placeOnGround, Vector *footOrigin = NULL, bool *footInWater = NULL, bool *kneeInWater = NULL );
	virtual void PlayWadeSound( void );

	virtual bool CanPlayerJump( void ) const; // Can this player jump right now?

	// Survivor rescue overrides
	virtual const Vector& GetRenderOrigin( void );
	virtual const QAngle& GetRenderAngles( void );
	C_BaseEntity *GetSurvivorRescue( void );
	bool IsRendered( void ) const;	// returns true if the player has been rendered this frame

	virtual bool OwnsChoreoScene( CChoreoScene *pScene ) const;
	virtual bool StartSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event, CChoreoActor *actor, C_BaseEntity *pTarget );
	bool StartGestureSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event, CChoreoActor *actor, CBaseEntity *pTarget );
	bool CanPlayGestureEvent( void );

	virtual void UpdateClientSideAnimation( void );
	virtual CStudioHdr *OnNewModel( void );
	virtual void CachePoseParameters( void ) ;

	virtual bool IsProgressBarActive( void ) const;
	float GetProgressBarPercent( void ) const;

	int GetTeamNumber( void ) const;	///< HACK - the virtual GetTeamNumber isn't const on the client, so we provide our own!
	virtual bool IsImmobilized( void ) const;							// return true if this player is held in place or otherwise immobile this frame
	bool IsAbleToMove( void ) const;									// can VOLUNTARILY move - does not include involuntary motion like being pulled by a Smoker
	virtual bool CanAttack( void ) const;

	void FireBullet(
		const Vector origin,
		const QAngle &angles,
		CSWeaponID weaponID,
		int additionalSeed );
	virtual void KickBack(
		float up_base,
		float lateral_base,
		float up_modifier,
		float lateral_modifier,
		float up_max,
		float lateral_max,
		int direction_change );
	C_TerrorWeapon* GetActiveTerrorWeapon( void ) const;
	C_TerrorWeapon* GetTerrorWeapon( CSWeaponID id ) const;
	bool IsSurpressingFiringSounds( void ) const;
	void SurpressFiringSounds( float duration );
	bool CanUseWeapon( CSWeaponID weaponID ) const;

	bool IsStill( StillnessType type = MOVEMENT_ONLY ) const;					///< return true if the player is holding still
	float GetStillTime( StillnessType type = MOVEMENT_ONLY ) const;				///< return time player has been still
	const QAngle &GetEyeAngleVel( void ) const;									///< return eye angle velocities
	const QAngle &GetEyeAngleAccel( void ) const;								///< return eye angle accelerations
	const QAngle &ActualEyeAngles( void ) const;								///< return the actual eye angles, including the "punch angle"
	const Vector &ActualEyePosition( void ) const;								///< const method to access eye position
	void ResetViewAngleRoll( QAngle &eyeAngles );

	float GetLastSpawnTime( int teamID ) const					///< return the timestamp of the last time we spawned in the given team
	{
		return m_lastSpawnTime[ teamID % MAX_NAV_TEAMS ];
	}

	bool IsLunging( void ) const;			///< return true if in the midst of a "lunge"
	virtual bool CanBeShoved( void );
	bool IsHoldingObject( void ) { return m_holdingObject; }
	void OnFalling( void ) {}
	bool HasUpgrade( SurvivorUpgradeType upgrade ) const;		///< return true if we have this upgrade

	enum KnockdownReasonType
	{
		KNOCKDOWN_NONE = 0,
		KNOCKDOWN_POUNCE,
		KNOCKDOWN_TANK_ROCK,
		KNOCKDOWN_CHARGER_IMPACT,	// Unseated by a charger slamming into me
		KNOCKDOWN_CHARGER_PUMMEL,	// Smashed to the ground by a charger melee attack
	};
	
	bool IsPummelVictim( void ) const	{ return m_pummelAttacker.Get() != NULL; }
	bool IsPummeling( void ) const		{ return m_pummelVictim.Get() != NULL; }

	C_TerrorPlayer *GetPummelVictim( void ) { return m_pummelVictim.Get(); }
	C_TerrorPlayer *GetPummelAttacker( void ) { return m_pummelAttacker.Get(); }
	C_TerrorPlayer *GetQueuedPummelVictim( void ) { return m_queuedPummelVictim.Get(); }
	
	bool IsPounceVictim( void ) const { return m_pounceAttacker.Get() != NULL; }
	bool IsPouncing( void ) const { return m_pounceVictim.Get() != NULL; }
	bool IsAttemptingToPounce( void ) const { return m_isAttemptingToPounce; }

	C_TerrorPlayer *GetPounceVictim( void ) const { return m_pounceVictim.Get(); }
	void SetPounceVictim( C_TerrorPlayer *pVictim )		{ m_pounceVictim.Set( pVictim ); }

	C_TerrorPlayer *GetPounceAttacker( void ) const		{ return m_pounceAttacker.Get(); }
	void SetPounceAttacker( C_TerrorPlayer *pAttacker )	{ m_pounceAttacker.Set( pAttacker ); }

	bool IsJockeyVictim( void ) const					{ return GetJockeyAttacker() != NULL; }
	bool IsJockeyAttacker( void ) const					{ return GetJockeyVictim() != NULL; }

	C_TerrorPlayer *GetJockeyVictim( void ) const		{ return m_jockeyVictim.Get(); }
	C_TerrorPlayer *GetJockeyAttacker( void ) const		{ return m_jockeyAttacker.Get(); }

	bool IsCarryVictim( void ) const					{ return GetCarryAttacker() != NULL; }
	bool IsCarryAttacker( void ) const					{ return GetCarryVictim() != NULL; }
	C_TerrorPlayer *GetCarryVictim( void ) const		{ return m_carryVictim.Get(); }
	C_TerrorPlayer *GetCarryAttacker( void ) const		{ return m_carryAttacker.Get(); }

	bool IsUsingMountedGun( void ) const
	{
		return m_usingMountedGun;
	}
	bool IsUsingMountedWeapon( void ) const
	{
		return m_usingMountedWeapon;
	}

	bool IsDominatedBySpecialInfected( void ) const;
	C_TerrorPlayer *GetSpecialInfectedDominatingMe( void );

	virtual bool ShouldPredict( void );

	bool IsGettingUp( void ) const;
	KnockdownReasonType GetKnockdownReason( void ) const
	{
		return m_knockdownReason;
	}

	bool IsAutoCrouchEnabled( void ) const;
	bool IsAutoCrouched( void ) const;
	void OnAutoCrouch( void );
	void OnCrouched( void );
	void OnCrouchStart( void );

	void OnLadderMount( void );
	void OnLadderDismount( void );

	virtual float GetRunTopSpeed( void ) const;
	virtual float GetWalkTopSpeed( void ) const;
	virtual float GetCrouchTopSpeed( void ) const;
	virtual float GetCrawlTopSpeed( void ) const;

	// Called by physics to see if we should avoid a collision test....
	virtual	bool ShouldCollide( int collisionGroup, int contentsMask ) const;

	float GetHealthBuffer( void ) const;
	virtual int GetActualHealth( void ) const;

	bool IsGoingToDie( void ) const;
	bool IsOnFumes( void ) const;
	bool IsStunned( void ) const;
	int GetCurrentReviveCount( void ) const
	{
		return m_currentReviveCount;
	}
	bool IsOnThirdStrike( void ) const
	{
		return m_bIsOnThirdStrike;
	}
	bool IsFirstManOut( void ) const;
	bool IsHangingFromLedge( void ) const;
	bool IsFallingFromLedge( void ) const;
	float GetHangingTime( void ) const;
	const Vector &GetHangNormal( void ) const;
	const Vector &GetHangPosition( void ) const;
	bool IsDraggingSomeone( void ) const;						// Are we dragging someone else?
	bool IsBeingRevived( void ) const;							// Is someone reviving this Survivor right now?
	bool IsRevivingSomeone( void ) const;						// Are we reviving someone else?
	bool IsRevivingSpecificFriend( C_TerrorPlayer *victim ) const;	// Are we reviving this Survivor?
	C_TerrorPlayer *GetReviveTarget( void ) const;				// The survivor we are reviving
	C_TerrorPlayer *GetRevivingPlayer( void ) const;			// The survivor reviving us

	const Vector *GetStaggerDir( void ) const;					///< Returns the vector we should move if staggering, or NULL
	bool IsStaggering( void ) const;							// Returns true if we're staggering
	const Vector *GetTugDir( void ) const;						///< Returns the vector we should move if getting pulled, or NULL

	virtual bool CanShowClassMenu() const;	// Returns true if we're allowed to show the class menu right now.

	SurvivorCharacterType GetCharacter( void ) const;			///< which survivor is this?
	static C_TerrorPlayer *GetPlayerByCharacter( SurvivorCharacterType character );

	virtual int GetUseTarget( void );						///< Returns the entindex of the usable entity in front of the player
	virtual int GetPotentialUseTarget( void );				///< Returns the entindex of a usable entity somewhere out in front of the player
	virtual bool IsUseableEntity( CBaseEntity *pEntity, unsigned int requiredCaps );
	virtual CBaseEntity *FindUseEntity( float useRange = PLAYER_USE_RADIUS, float flPreferredUseRange = 0.0f, float flTolerance = 0.f, bool *pInPreferredRange = NULL, bool bPreferPlayerInteractions = false );
	virtual int	ObjectCaps( void );
	virtual UsePriorityType GetUsePriority( CBaseEntity *pActivator );
	C_PropMountedGun *GetMountedGun( void ) const;			// L4D2 50cal
	C_BaseMountedWeapon *GetMountedWeapon( void ) const;	// General base mounted weapon (50 cal and mini gun are derived from this)

	void UpdateUseTarget( void );
	void UpdateGlow( void );
	void GetGlowColor( float *r, float *g, float *b, float *a ) const;
	bool IsAbilityTarget( void ) const;

	bool IsIT( void ) const;				// return true if player is "it" and very attractive to infected
	float GetITRemainingRatio( void ) const;

	ZombieClassType GetClass( void ) const;			///< what kind of zombie is this
	bool IsA( ZombieClassType type ) const;			///< return true if this zombie is of the given type
	ZombieClassStateType GetClassState( void ) const; ///< Get the substate of our zombie mode
	void SetClassState( ZombieClassStateType newState ); ///< Set the substate of our zombie mode

	bool IsAbleToBeRelocated( void ) const
	{
		return m_isCulling;
	}
	bool IsBeingRelocated( void ) const
	{
		return m_isRelocating;
	}

	bool IsIncapacitated( void ) const;							// Is the survivor incapacitated, on the brink of death?
	bool IsIncapacitatedOnGround( void ) const;					// Is the survivor incapacitated on the ground, rather than hanging?
	bool IsIncapacitatedRevivable( void ) const;				// Is the survivor incapacitated and able to be revived?
	bool IsCalm( void ) const;
	bool CanCrawl( void ) const;
	bool IsCrawling( void ) const;

	float GetBurnPercent( void ) const
	{
		return m_burnPercent;
	}

	float GetBBQPercent( void ) const
	{
		return m_bbqPercent;
	}

	void SetShoveForce( const Vector& force ) { m_shoveForce = force; }		///< Queue a force to be shoved by during our next gamemovement
	const Vector& GetShoveForce( void ) const { return m_shoveForce; }
	void RestrictAirMovement( bool val ) { m_airMovementRestricted = val; }
	bool IsAirMovementRestricted( void ) const { return m_airMovementRestricted; }
	virtual void ItemPostFrame( void );

	virtual void OnWeaponFired( void );		///< Called whenever this player fires a shot.
	float GetTimeSinceLastFiredWeapon( void ) const;

	float GetNoiseLevel( void ) const;							///< return our noise level

	bool IsTongueVictim( void ) const { return m_tongueOwner.Get() != NULL; }
	bool HasTongueVictim( void ) const { return m_tongueVictim.Get() != NULL; }

	int GetVariantType() const { return m_nVariantType; }

	C_BaseAbility *GetCustomAbility( void );
	const C_BaseAbility *GetCustomAbility( void ) const;

	C_TerrorPlayer *GetTongueOwner( void ) { return m_tongueOwner.Get(); }
	C_TerrorPlayer *GetTongueVictim( void ) { return m_tongueVictim.Get(); }
	const IntervalTimer &GetTongueTimer( void ) const { return m_tongueVictimTimer; }
	Vector GetInitialTonguePullDirection( void ) const { return IsTongueVictim() ? m_initialTonguePullDir : vec3_origin; }
	Vector GetTongueDestination( bool bActual ) const;			// Where is the tongue pulling us?
	bool ReachedTongueOwner( void ) const { return m_reachedTongueOwner; }// We were pulled all the way to the attacker
	bool IsHangingFromTongue( void ) const { return m_isHangingFromTongue; }// We are being hung by a tongue
	bool IsProneTongueDrag( void ) const { return IsTongueVictim() && m_isProneTongueDrag; } // We are being dragged by tongue at a flat enough angle to pull us prone
	bool IsDraggingFromTongue( void ) const { return IsTongueVictim() && !IsHangingFromTongue(); }	// we are being pulled by a tongue
	bool IsDraggingFromTongueParalyzed( void ) const { return IsDraggingFromTongue() && GetTongueTimer().IsGreaterThen( TongueDragParalyzeTime ); }	// we are being pulled by a tongue and paralyzed
	void OnGrabbedByTongue( C_TerrorPlayer *grabber );	// You have just been grabbed by this guy
	void OnGrabbingWithTongue( C_TerrorPlayer *victim );	// You are grabbing this guy
	void OnFlinch( void );									// We just started a flinch, presumably from being hit
	bool IsSurvivorInPeril( SurvivorCharacterType survivor );
	SurvivorCharacterType GetNextTeammateToFocus( bool inPerilOnly );				// Find one of your teammates to focus on

	int GetCheckpointAwardCountByType( AwardType type ) const;
	int GetMissionAwardCountByType( AwardType type ) const;
	int GetCheckpointZombieKillsByType( ZombieClassType type );
	int GetMissionZombieKillsByType( ZombieClassType type );
	int GetCheckpointMedkitsUsed( void ) const;
	int GetMissionMedkitsUsed( void ) const;
	int GetCheckpointPillsUsed( void ) const;
	int GetMissionPillsUsed( void ) const;
	int GetCheckpointMolotovsUsed( void ) const;
	int GetMissionMolotovsUsed( void ) const;
	int GetCheckpointPipebombsUsed( void ) const;
	int GetMissionPipebombsUsed( void ) const;
	int GetCheckpointBoomerBilesUsed( void ) const;
	int GetMissionBoomerBilesUsed( void ) const;
	int GetCheckpointAdrenalinesUsed( void ) const;
	int GetMissionAdrenalinesUsed( void ) const;
	int GetCheckpointDefibrillatorsUsed( void ) const;
	int GetMissionDefibrillatorsUsed( void ) const;
	int GetCheckpointSurvivorDamage( void ) const;						///< return the number of survivor hits we have
	int GetMissionSurvivorDamage( void ) const;
	int GetClassSpawnCount( ZombieClassType zombieClass ) const;
	int GetCheckpointDamageTaken( void ) const;
	int GetMissionDamageTaken( void ) const;
	int GetCheckpointReviveOtherCount( void ) const;
	int GetMissionReviveOtherCount( void ) const;
	int GetCheckpointFirstAidShared( void ) const;
	int GetMissionFirstAidShared( void ) const;
	int GetCheckpointIncaps( void ) const;
	int GetMissionIncaps( void ) const;
	int GetCheckpointDeaths( void ) const;
	int GetMissionDeaths( void ) const;
	int GetCheckpointDamageToTank( void ) const;
	int GetCheckpointDamageToWitch( void ) const;
	int GetCheckpointHeadshots( void ) const;
	int GetCheckpointAccuracy( void ) const;
	int GetMissionAccuracy( void ) const;
	int GetCheckpointHeadshotAccuracy( void ) const;
	int GetMissionHeadshotAccuracy( void ) const;
	int GetCheckpointMeleeKills( void ) const;
	int GetMissionMeleeKills( void ) const;

	int GetCheckpointPZIncaps( void ) const;
	int GetCheckpointPZTotalDamage( void ) const;
	int GetCheckpointPZTankDamage( void ) const;
	int GetCheckpointPZHunterDamage( void ) const;
	int GetCheckpointPZSmokerDamage( void ) const;
	int GetCheckpointPZBoomerDamage( void ) const;
	int GetCheckpointPZJockeyDamage( void ) const;
	int GetCheckpointPZSpitterDamage( void ) const;
	int GetCheckpointPZChargerDamage( void ) const;
	int GetCheckpointPZKills( void ) const;
	int GetCheckpointPZPounces( void ) const;
	int GetCheckpointPZPushes( void ) const;
	int GetCheckpointPZTankPunches( void ) const;
	int GetCheckpointPZTankThrows( void ) const;
	int GetCheckpointPZHung( void ) const;
	int GetCheckpointPZPulled( void ) const;
	int GetCheckpointPZBombed( void ) const;
	int GetCheckpointPZVomited( void ) const;

	//-----------------------------------------------
	// new stat categories for transition stats
	int GetCheckpointHighestDamagePounce(void) const;
	int GetCheckpointLongestSmokerGrab(void) const;
	int GetCheckpointNumVomitVictims(void) const;
	int GetCheckpointLongestJockeyRide(void) const;
	int GetCheckpointNumberOfChargeVictims(void) const;

	int GetFrustration( void ) const;

	float GetMaxDeadDuration( void ) const;						// max dead wait time as a zombie
	float GetTotalDeadDuration( void ) const;					// total dead wait time as a zombie

	bool IsOnASurvivorTeam( void ) const;		// TEAM_SURVIVOR or TEAM_L4D1_SURVIVOR

	virtual bool IsAbleToAutoCenterOnLadders( void ) const;

	float GetVomitStartTime( void ) const
	{
		return m_vomitStart;
	}

	float GetVomitFadeTime( void ) const
	{
		return m_vomitFadeStart;
	}

	virtual int GetMaxHealth() const;

	float GetIntensity( void ) const;
	float GetMusicIntensity( void ) const;

	Music *GetMusic( void )									// soundtrack controller access method
	{
		return &m_music;
	}

	C_BaseEntity *GetPlayerPositionEntity( void ) const;
	bool ShouldHideWeapon( void ) const;

	float GetITPercent( void ) const;
	float GetBloodyHandsPercent( void ) const;

	virtual C_BaseAnimating *GetAdditionalBoneSetupEnt( void );

	// Anim replication - separate vars for specific layers to avoid sending the entire array of anim layers
	CNetworkVar( float, m_mainSequenceStartTime );
	float m_lastMainSequenceStartTime;

	CNetworkVar( int, m_fireLayerSequence );
	CNetworkVar( int, m_reloadLayerSequence );
	CNetworkVar( int, m_reloadAltLayerSequence );
	CNetworkVar( int, m_grenadeLayerSequence );
	CNetworkVar( int, m_flinchLayerSequence );
	CNetworkVar( int, m_fidgetLayerSequence );
	int m_reloadLayerNumShells;

	CNetworkVar( float, m_fireLayerStartTime );
	CNetworkVar( float, m_reloadLayerStartTime );
	CNetworkVar( float, m_reloadAltLayerStartTime );
	CNetworkVar( float, m_grenadeLayerStartTime );
	CNetworkVar( float, m_flinchLayerStartTime );
	CNetworkVar( float, m_fidgetLayerStartTime );

	CNetworkVar( EHANDLE, m_hBuildableButtonUseEnt );

	int		m_prevNetGestureActivity[GESTURE_SLOT_COUNT];
	float	m_prevNetGestureStartTime[GESTURE_SLOT_COUNT];
	CNetworkArray( int, m_NetGestureSequence, GESTURE_SLOT_COUNT );
	CNetworkArray( Activity, m_NetGestureActivity, GESTURE_SLOT_COUNT );
	CNetworkArray( float,	 m_NetGestureStartTime, GESTURE_SLOT_COUNT );  // so we can detect when a gesture has been restarted

	float m_fPrevServerAnimStartTime;
	CNetworkVar( float, m_fServerAnimStartTime );

	Avatar_t CalculateCurrentAvatar( void );
	void UpdateMatchmakingAvatar( Avatar_t avatar );

	// Latch old sequences and start times to see if either changed at once
	virtual void OnPreDataChanged( DataUpdateType_t updateType );
	virtual void OnDataChanged( DataUpdateType_t updateType );
	void UpdateLayerOnDataChanged( int layerNum, int sequence, float startTime, int oldSequence, float oldStartTime );
	void RestartLayerSequence( int layerNum, int sequence, float startTime );
	int m_oldFireLayerSequence;
	int m_oldReloadLayerSequence;
	int m_oldReloadAltLayerSequence;
	int m_oldGrenadeLayerSequence;
	int m_oldFlinchLayerSequence;
	int m_oldFidgetLayerSequence;
	float m_oldFireLayerStartTime;
	float m_oldReloadLayerStartTime;
	float m_oldReloadAltLayerStartTime;
	float m_oldGrenadeLayerStartTime;
	float m_oldFlinchLayerStartTime;
	float m_oldFidgetLayerStartTime;

	CountdownTimer m_fireFadeoutTimer;

	C_TerrorPlayer *GetVocalizationTarget( void ) const
	{
		if ( m_vocalizationSubjectTimer.IsElapsed() )
			return NULL;

		return m_vocalizationSubject.Get();
	}

	float GetIdealViewDistance( void ) const;

	virtual bool IsInThirdPersonView( void ) const
	{
		return m_currentViewDistance != 0.0f || GetViewEntity() != NULL;
	}

	int GetYardLineNumber( vgui::Panel *pPanel );
	int GetYardLineAlpha( vgui::Panel *pPanel );

	bool IsInMissionStartArea( void ) const
	{
		return m_isInMissionStartArea;
	}

	C_TerrorPlayer *GetDragTarget( void ) const
	{
		return m_dragTarget.Get();
	}

	typedef CHandle< C_TerrorPlayer > C_TerrorPlayerHandle;

	bool IsActionBeingPerformedOnMe( TerrorPlayerUseAction action = USE_ACTION_NONE ) const;
	bool IsPerformingAction( TerrorPlayerUseAction action = USE_ACTION_NONE ) const;
	bool IsPerformingActionOnSelf( TerrorPlayerUseAction action = USE_ACTION_NONE ) const;
	bool IsPerformingActionOnSomeoneElse( TerrorPlayerUseAction action = USE_ACTION_NONE ) const;

	TerrorPlayerUseAction GetCurrentUseAction( void ) const;		// action by me, or on me

	C_BaseEntity *GetEntityIAmPerformingActionOn( void ) const;
	C_TerrorPlayer *GetPlayerPerformingActionOnMe( void ) const;

	// VOIP
	void UpdateSpeechVOIP( bool bVoice );
	virtual bool ShouldShowVOIPIcon() const;

	int	GetVersusTeam( void ) { return m_iVersusTeam; }
	int GetDefaultFOV( void ) const;

	float GetViewBobTotalTime( void )				{ return m_viewBobTotalTime; }
	void SetViewBobTotalTime( float flTime )		{ m_viewBobTotalTime = flTime; }
	int GetBobUpdateFrame( void )					{ return m_nBobUpdateFrame; }
	void SetBobUpdateFrame( int nFrame )			{ m_nBobUpdateFrame = nFrame; }

	bool WasPresentAtSurvivalStart( void ) const { return m_bWasPresentAtSurvivalStart; }

	void UpdateFlashlightImpulse( void );
	virtual bool		CanUseFlashlight( void ) const { return IsOnASurvivorTeam(); }
	bool FlashlightTurnOn( bool playSound );
	void FlashlightTurnOff( bool playSound );

	// Adrenaline
	bool IsAdrenalineActive( void ) const;

	virtual bool WeaponHasInfiniteAmmo( CBaseCombatWeapon *pWeapon );

	CBaseEntity* GetTargetGasNozzle() { return m_hTargetGasNozzle.Get(); }
		
protected:
	virtual void CalcView( Vector &eyeOrigin, QAngle &eyeAngles, float &zNear, float &zFar, float &fov );
	virtual void CalcViewModifications( Vector &eyeOrigin, QAngle &eyeAngles );
	virtual void CalcChaseCamView( Vector& eyeOrigin, QAngle& eyeAngles, float& fov );
	virtual void CalcInEyeCamView( Vector& eyeOrigin, QAngle& eyeAngles, float& fov );
	virtual void CalcDeathCamView( Vector& eyeOrigin, QAngle& eyeAngles, float& fov );
	virtual void CalcRoamingView(Vector& eyeOrigin, QAngle& eyeAngles, float& fov);
	void CalcViewBob( Vector &eyeOrigin, float &fov );

private:

	void GetSurvivorHealthGlowColor(const HealthRangeType healthRange, float *r, float *g, float *b) const;

	C_TerrorPlayer( const C_TerrorPlayer & );

	virtual void UpdateParticles( void );
	void UpdateCigaretteSmoke( void );
	void UpdateLineOfScrimmage( void );
	void UpdateSporeTrail( void );
	void UpdateSpitTrail( void );
	void UpdateITVomit( void );
	void UpdateSmokerSmokeAttack( void );
	void UpdateSmokerSaliva( void );
	void UpdateBashedEffect( void );
	void UpdateScreenFire( void );
	void UpdateScreenAdrenaline( void );
	void UpdateBandages( void );
	void UpdateSpeechVOIP( void );
	void UpdateStaringAtUseableEntityConcept( );

	void UpdateTankEffects( void );
	bool TestWallIntersection( int attachmentIndex );
	CountdownTimer m_tankEffectTimer;

	void OnZombieStateNormal( void );							///< Stuff to do when we stop being alert
	void OnZombieStateAlert( void );							///< Stuff to do when we become alert
	void OnZombieStateEngaged( void );							///< And stuff to do when we become engaged

	void UpdateSequences( void );

	void SimulateFlashlightBounceLights( void );
	void RemoveFlashlightBounceLight( void );

	CHandle< CBaseEntity > m_useActionTarget;			// Player who I am performing an action on
	C_TerrorPlayerHandle m_useActionOwner;			// Player who is performing an action on me
	CNetworkVar( int, m_iCurrentUseAction );		// the TerrorPlayerUseAction that I am performing, or that is being performed on me

	int m_renderFrame[ MAX_SPLITSCREEN_PLAYERS ];

	float m_burnPercent;
	float m_bbqPercent;

	bool m_throwingGrenade; // true while a grenade throw anim is playing
	bool m_focusOnTeammate;
	bool m_hasVisibleThreats;

	CUtlMap< int, int > m_lowViolenceSequenceMap;

	SurvivorCharacterType m_teammateInFocus;

	Vector m_flashlightOffset;

	float m_playerNameZOffset;

	int m_nBoneScaleListInitializedToModel; ///< our bone scale list was initialized to this model index. if the model has changed (eg due to vs swap), must rebuild.
	float m_fScaleFactor;
	CUtlVector< int > m_boneScaleList;
	CUtlVector< int > m_bonePosScaleList;

	CNetworkVar( C_TerrorPlayerHandle, m_vocalizationSubject );
	CNetworkVarEmbedded( CountdownTimer, m_vocalizationSubjectTimer );

	CountdownTimer m_noAvoidanceTimer;	// Timer for shutting off player avoidance

	CNetworkVarEmbedded( CountdownTimer, m_staggerTimer );
	CNetworkVector( m_staggerStart );
	CNetworkVector( m_staggerDir );
	CNetworkVar( float, m_staggerDist );

	CNetworkVarEmbedded( CountdownTimer, m_tugTimer );
	CNetworkVector( m_tugStart );
	CNetworkVector( m_tugDir );
	CNetworkVar( float, m_tugDist );

	CNetworkVar( SurvivorCharacterType, m_survivorCharacter );

	CNetworkVar( ZombieClassType, m_zombieClass );
	CNetworkVar( ZombieClassStateType, m_zombieState );
	CNetworkVar( bool, m_isCulling );							///< if true, this player is being culled
	CNetworkVar( bool, m_isRelocating );						///< if true, this player has decided to be moved closer

	// Choosing your spawn position as a PZ
	CNetworkVar( bool, m_isGhost );
	CNetworkVar( int, m_ghostSpawnState );
	CNetworkVar( int, m_ghostSpawnClockMaxDelay );
	CNetworkVar( int, m_ghostSpawnClockCurrentDelay );
	CNetworkVar( float, m_flNextShoveTime );
	CNetworkVar( int, m_iShovePenalty );
	float m_flLastShoveTime;
	CNetworkVector( m_scrimmageSphereCenter );
	CNetworkVar( float, m_scrimmageSphereInitialRadius );
	CNetworkVar( float, m_scrimmageStartTime );
	CNetworkVar( float, m_survivorsLineOfScrimmageDistance );
	CNetworkVar( ScrimmageType, m_scrimmageType );
	CNetworkVector( m_lineOfScrimmagePos );
	CNetworkQAngle( m_lineOfScrimmageAngle );
	CUtlVector< Vector > m_lineOfScrimmagePoints;
	CNetworkVector( m_rearLineOfScrimmagePos );
	CNetworkQAngle( m_rearLineOfScrimmageAngle );
	CUtlVector< Vector > m_rearLineOfScrimmagePoints;
	float GetScrimmageSphereRadius( void ) const;
	const Vector &GetScrimmageSphereCenter( void ) const;

	#define NUM_YARD_LINES 5
	Vector		m_yardLinePos[NUM_YARD_LINES];
	QAngle		m_yardLineAngles[NUM_YARD_LINES];
	CUtlVector< Vector > m_yardLinePoints[NUM_YARD_LINES];
	CPanelWrapper m_yardLinePanelWrapper[NUM_YARD_LINES];
	int m_yardLinePixelWidth[NUM_YARD_LINES];
	int m_yardLinePixelHeight[NUM_YARD_LINES];
	int m_yardLineAlpha[NUM_YARD_LINES];

	Vector m_savedScrimmagePos;
	Vector m_savedRearScrimmagePos;
	Vector m_savedYardLinePos[NUM_YARD_LINES];

	CNetworkVar( bool, m_isInMissionStartArea );

	CNetworkVar( bool, m_isIncapacitated );						///< Is the survivor incapacitated, on the brink of death?
	CNetworkVector( m_shoveForce );
	CNetworkVar( bool, m_airMovementRestricted );
	CNetworkVar( bool, m_isCalm );

	CNetworkVar( bool, m_usingMountedGun );
	CNetworkVar( bool, m_usingMountedWeapon );

	CNetworkVar( int, m_currentReviveCount );					///< How many times we've been revived since the last spawn or real heal
	CNetworkVar( bool, m_bIsOnThirdStrike );
	CNetworkVar( bool, m_bIsFirstManOut );

	int m_clientIntensity;

	CNetworkVar( bool, m_isAutoCrouchEnabled );

	CNetworkVarEmbedded( IntervalTimer, m_autoCrouchTimer );	// How long since we wanted to auto-crouch
	typedef CHandle< C_BaseAbility > C_BaseAbilityHandle;
	C_BaseAbilityHandle m_customAbility;

	CountdownTimer m_stunTimer;
	IntervalTimer m_lastFiredWeaponTimer;
	
	void UpdateStillTimer( void );
	IntervalTimer m_stillMovementTimer;							///< if started, holds the duration this player has been holding still
	IntervalTimer m_stillVisionTimer;							///< And if started, the time their vision has been still
	QAngle m_eyeVel;											///< eye angular velocities
	QAngle m_eyeAccel;											///< eye angular accelerations
	QAngle m_eyePriorAngles;									///< last frame's eye angles
	float m_eyeTimestamp;										///< timestamp of last update, using accumulated frametimes
	mutable QAngle m_actualEyeAngles;							///< intermediate for ActualEyeAngles() - DO NOT USE DIRECTLY
	mutable Vector m_actualEyePosition;							///< intermediate for ActualEyePosition() - DO NOT USE DIRECTLY
	float m_flElevatorTolerance;

	float m_lastSpawnTime[ MAX_NAV_TEAMS ];						///< timestamp of last time we spawned in given team

	float m_fLastScentUpdateTime;

	int m_useEntIndex;
	int m_potentialUseEntIndex;

	CUtlVector< EHANDLE > m_potentiallyUsableEntities;

	C_TerrorPlayerHandle m_tongueVictim;						///< Player we have grabed with tongue.
	C_TerrorPlayerHandle m_tongueOwner;							///< Player with the tongue that has grabbed us.
	IntervalTimer m_tongueVictimTimer;							///< Counts up the time we have been tongued
	Vector m_initialTonguePullDir;								///< Direction to tongue owner when initially grabbed by tongue
	bool m_isHangingFromTongue;									///< We are being hung by a tongue
	bool m_reachedTongueOwner;									///< We were dragged all the way to our attacker
	bool m_isProneTongueDrag;
	C_TerrorPlayerHandle m_reviveOwner;							// Survivor who is reviving me
	C_TerrorPlayerHandle m_reviveTarget;						// Survivor who I am reviving
	C_TerrorPlayerHandle m_potentialUseTarget;					// Survivor who I might revive or give weapons to
	C_TerrorPlayerHandle m_dragTarget;							// Survivor who I am dragging

	EHANDLE m_positionEntity;
	bool m_bSurvivorPositionHidingWeapons;

	EHANDLE m_pushEntity;							// The entity we are pushing/pulling
	float m_pushDistance;							// Our ideal distance from the entity we're pushing

	bool m_holdingObject;

	float m_healthBuffer;							///< pain-pill induced health buffer
	float m_healthBufferTime;						///< time the buffer was last set
	bool m_isGoingToDie;							///< true if player will die after health buffer reaches zero

	float m_noiseLevel;								///< A measure of how noisy we are, that fades over time.
	int m_noiseLevelLatch;							///< latch of the last time we made noise
	float m_noiseLevelTime;							// time the noise level was last set
	int m_noiseLevelLatchOld;						// latch of the last time we made noise

	CNetworkVar( int, m_iBloodyHandsLevel );

	CountdownTimer m_itTimer;

	bool m_bAdrenalineActive;

	int m_iMaxHealth;

	int m_checkpointAwardCounts[AWARD_TYPE_COUNT];				// Client side of all awards earned by this player
	int m_missionAwardCounts[AWARD_TYPE_COUNT];				
	int m_checkpointZombieKills[NUM_ZOMBIE_CLASSES];			// Client side of all we have killed for score reporting to all clients
	int m_missionZombieKills[NUM_ZOMBIE_CLASSES];

	int m_checkpointSurvivorDamage;									///< number of survivor hits we got as a zombie
	int m_missionSurvivorDamage;
	int m_classSpawnCount[NUM_ZOMBIE_CLASSES];					///< times spawned as each type

	float m_maxDeadDuration;
	float m_totalDeadDuration;


	float m_jumpSupressedUntil;

	int m_checkpointMedkitsUsed;
	int m_missionMedkitsUsed;
	int m_checkpointPillsUsed;
	int m_missionPillsUsed;
	int m_checkpointMolotovsUsed;
	int m_missionMolotovsUsed;
	int m_checkpointPipebombsUsed;
	int m_missionPipebombsUsed;
	int m_checkpointBoomerBilesUsed;
	int m_missionBoomerBilesUsed;
	int m_checkpointAdrenalinesUsed;
	int m_missionAdrenalinesUsed;
	int m_checkpointDefibrillatorsUsed;
	int m_missionDefibrillatorsUsed;
	int m_checkpointDamageTaken;
	int m_missionDamageTaken;
	int m_checkpointReviveOtherCount;
	int m_missionReviveOtherCount;
	int m_checkpointFirstAidShared;
	int m_missionFirstAidShared;
	int m_checkpointIncaps;
	int m_missionIncaps;
	int m_checkpointDamageToTank;
	int m_checkpointDamageToWitch;
	int m_checkpointHeadshots;
	int m_checkpointHeadshotAccuracy;
	int m_missionHeadshotAccuracy;
	int m_checkpointAccuracy;
	int m_missionAccuracy;
	int m_checkpointDeaths;
	int m_missionDeaths;
	int m_checkpointMeleeKills;
	int m_missionMeleeKills;

	int m_checkpointPZIncaps;
	int m_checkpointPZTankDamage;
	int m_checkpointPZHunterDamage;
	int m_checkpointPZSmokerDamage;
	int m_checkpointPZBoomerDamage;
	int m_checkpointPZJockeyDamage;
	int m_checkpointPZSpitterDamage;
	int m_checkpointPZChargerDamage;

	int m_checkpointPZKills;
	int m_checkpointPZPounces;
	int m_checkpointPZPushes;
	int m_checkpointPZTankPunches;
	int m_checkpointPZTankThrows;
	int m_checkpointPZHung;
	int m_checkpointPZPulled;
	int m_checkpointPZBombed;
	int m_checkpointPZVomited;

	int m_checkpointPZHighestDmgPounce;
	int m_checkpointPZLongestSmokerGrab;	// in seconds
	int m_checkpointPZLongestJockeyRide;	// in seconds
	int m_checkpointPZNumChargeVictims;

	CSWeaponID m_lastActiveWeaponID;
	IntervalTimer m_activeWeaponDuration;

	CNetworkVar( bool, m_isHangingFromLedge );				// are we hanging from a ledge?
	CNetworkVar( bool, m_isFallingFromLedge );				// are we falling to our death after letting go?
	CNetworkVarEmbedded( IntervalTimer, m_hangTimer );		// how long we have been hanging
	CNetworkVar( int, m_nVariantType );
	CNetworkVar( float, m_TimeForceExternalView );			// Force this client to an external view if this time is in the future.
	CNetworkVector( m_hangAirPos );							// position we were at when we decided to grab a ledge
	CNetworkVector( m_hangPos );							// where we are hanging onto the ledge
	CNetworkVector( m_hangStandPos );						// where we'll be if we get pulled up from the ledge
	CNetworkVector( m_hangNormal );							// surface normal that we're hanging against

	float m_currentViewDistance;							// 3rd-person-like distance from normal eyepos when hanging from a ledge etc
	float m_observerViewOffset;
	EHANDLE m_observerViewOffsetPlayer;
	Vector m_observerTargetPosition;						// for roaming spec with target
	Vector m_currentHealViewOffset;
	float m_currentHealViewYaw;
	QAngle m_savedHealAngles;
	bool m_hasSavedHealAngles;
	bool m_canResetHealAngles;

	float m_viewBob;
	float m_viewBobTotalTime;
	float m_viewBobLastTime;
	int m_nBobUpdateFrame;

	int m_frustration;

	Music m_music;											// our private musical soundtrack

	C_TerrorPlayerHandle m_carryAttacker;
	C_TerrorPlayerHandle m_carryVictim;

	C_TerrorPlayerHandle m_pummelVictim;
	C_TerrorPlayerHandle m_pummelAttacker;
	C_TerrorPlayerHandle m_queuedPummelVictim;

	C_TerrorPlayerHandle m_pounceVictim;						///< Survivor we have pounced upon
	C_TerrorPlayerHandle m_pounceAttacker;						///< Hunter who pounced on us
	CNetworkVar( bool, m_isAttemptingToPounce );
	CNetworkVar( Vector, m_pounceStartPosition );
	CSoundPatch *m_pounceFlyLoop;
	EHANDLE m_pounceFlyLoopEntity;
	void UpdatePounceFlyLoop( void );
	void StopPounceFlyLoop( void );

	C_TerrorPlayerHandle m_jockeyVictim;
	C_TerrorPlayerHandle m_jockeyAttacker;

	float m_fJockeyAttachTime;

	EHANDLE m_hTargetGasNozzle;
	
public:
	CNetworkVar( Vector, m_jockeyDesiredMove );
	CNetworkVar( bool, m_jockeyFirmAttach );
	CNetworkVar( bool, m_jockeyRotatedDesire );

private:

	KnockdownReasonType m_knockdownReason;
	CNetworkVarEmbedded( IntervalTimer,  m_knockdownTimer );

	void UpdateSurvivorFacialExpression( void );
	void UpdateInfectedFacialExpression( void );

	void UpdateFacialExpressionScene( const char *sceneName );
	void RemoveFacialExpressionScene( void );
	void FacialExpressionDead( void );
	void CalculateFearAndAngerLevels( float &flFear, float &flAnger );
	const char *m_facialExpressionSceneName;
	CHandle< C_SceneEntity > m_facialExpressionScene;
	float	m_flFacialExpressionTime;

	enum { NUM_EXPRESSION_LEVELS = 3 };
	LocalFlexController_t m_angryFlexController[ NUM_EXPRESSION_LEVELS ];	// for facial expressions
	LocalFlexController_t m_fearFlexController[ NUM_EXPRESSION_LEVELS ];	// for facial expressions
	LocalFlexController_t m_deadFlexController;								// for facial expressions
	LocalFlexController_t m_eyeUpDownFlexController;						// for facial expressions
	LocalFlexController_t m_eyeRightLeftFlexController;						// for facial expressions
	LocalFlexController_t m_mouthFlexController;							// for facial expressions (boomer vomit)
	CountdownTimer m_mouthFlexTimer;
	float m_mouthFlexTarget;
	CountdownTimer m_blinkTimer;							// for eye blinks

	CountdownTimer m_eyeSaccadeTimer;						// for eye looking around
	float m_eyeSaccadeYaw;
	float m_eyeSaccadePitch;

	float m_lastActualHealth;								// for tracking injuries
	CountdownTimer m_flinchTimer;							// for reacting to pain
	IntervalTimer m_continuousFiringTimer;

	float m_vomitStart;
	float m_previousVomitStart;
	float m_vomitFadeStart;

	float m_bashedStart;

	float m_salivaStart;
	Vector m_renderOrigin;

	struct Glow_t
	{
		float			m_glowAlpha;
		bool			m_isAbilityTarget;
		IntervalTimer	m_outOfSightTimer;
		IntervalTimer	m_fadeAwayTimer;
	};

	Glow_t			m_Glow[ MAX_SPLITSCREEN_PLAYERS ];

	CountdownTimer m_firingSoundSupressionTimer;

	CUtlReference<CNewParticleEffect> m_cigaretteParticleEffect;
	CUtlReference<CNewParticleEffect> m_lineOfScrimmageParticleEffect;
	CUtlReference<CNewParticleEffect> m_sporeTrailParticleEffect;
	CUtlReference<CNewParticleEffect> m_SpitTrailParticleEffect;
	CUtlReference<CNewParticleEffect> m_ITVomitEffect;
	CUtlReference<CNewParticleEffect> m_ITVomitScreenEffect;
	CUtlReference<CNewParticleEffect> m_smokeAttackEffect;
	CUtlReference<CNewParticleEffect> m_speechVOIPParticleEffect;

	CUtlReference<CNewParticleEffect> m_screenFireParticleEffect;
	CUtlReference<CNewParticleEffect> m_screenAdrenalineParticleEffect;

	bool m_bBandageParticlesPossiblyExist;


	void SimulateLaserSight( void );
	void RemoveLaserSightEffect( int nSlot );

	CUtlReference<CNewParticleEffect> m_pLaserSightEffect[ MAX_SPLITSCREEN_PLAYERS ]; //third person
	CUtlReference<CNewParticleEffect> m_pLaserSightEffectFP[ MAX_SPLITSCREEN_PLAYERS ];  //first person

	dlight_t* m_pFlashlightBounceLight;		// Survivor-attached elight for better survivor visibility

	float m_timeUseUpdate;

	float m_lastMouseX;
	float m_lastMouseY;
	float m_lastMouseMovementTime;

	// used for tracking the stared-at object for certain vocalizations (which are transmitted over to server)
	EHANDLE m_hLastMentionedStaredAtObject ;
	EHANDLE m_hStaredAtObject;
	float m_fStaredAtStartTime;

	bool m_bWasAliveLastFrame;

	int	 m_iVersusTeam;

	bool m_bForceNoPrediction;

	EHANDLE m_lookatPlayer;

	CountdownTimer	m_lookAtTimer;
	EHANDLE m_lookAtEntity;

	bool m_bWasPresentAtSurvivalStart;	// Was this player in the game when the most recent survival round started?

	bool m_bSurvivorGlowEnabled;
public:
	// Cached pose parameters.
	int m_iPoseParamDismount; // "dismount"
};


typedef C_TerrorPlayer CTerrorPlayer;


//--------------------------------------------------------------------------------------------------------
inline Activity C_TerrorPlayer::GetMainActivity( void ) const
{
	return m_PlayerAnimState->GetMainActivity();
}


//--------------------------------------------------------------------------------------------------------
inline bool C_TerrorPlayer::IsHangingFromLedge( void ) const
{
	return m_isHangingFromLedge;
}


//--------------------------------------------------------------------------------------------------------
inline bool C_TerrorPlayer::IsFallingFromLedge( void ) const
{
	return m_isFallingFromLedge;
}


//--------------------------------------------------------------------------------------------------------
inline float C_TerrorPlayer::GetHangingTime( void ) const
{
	return m_isHangingFromLedge ? m_hangTimer.GetElapsedTime() : 0.0f;
}


//--------------------------------------------------------------------------------------------------------
inline const Vector &C_TerrorPlayer::GetHangNormal( void ) const
{
	return m_hangNormal;
}


//--------------------------------------------------------------------------------------------------------
inline const Vector &C_TerrorPlayer::GetHangPosition( void ) const
{
	return m_hangPos;
}


//--------------------------------------------------------------------------------------------------------
/**
 * HACK - the virtual GetTeamNumber isn't const on the client, so we provide our own!
 */
inline int C_TerrorPlayer::GetTeamNumber( void ) const
{
	return m_iTeamNum;
}


//--------------------------------------------------------------------------------------------------------
inline const QAngle &C_TerrorPlayer::ActualEyeAngles( void ) const
{
	m_actualEyeAngles = const_cast< C_TerrorPlayer * >(this)->EyeAngles() + const_cast< C_TerrorPlayer * >(this)->GetPunchAngle();
	return m_actualEyeAngles;
}


//--------------------------------------------------------------------------------------------------------
inline const Vector &C_TerrorPlayer::ActualEyePosition( void ) const
{
	m_actualEyePosition = const_cast< C_TerrorPlayer * >(this)->EyePosition();
	return m_actualEyePosition;
}


//--------------------------------------------------------------------------------------------------------
inline bool C_TerrorPlayer::IsGoingToDie( void ) const
{
	return m_isGoingToDie;
}


//--------------------------------------------------------------------------------------------------------
inline bool C_TerrorPlayer::IsOnFumes( void ) const
{
	return IsGoingToDie() && GetHealthBuffer() <= 0.0f && GetHealth() <= 1;
}


//--------------------------------------------------------------------------------------------------------
inline bool C_TerrorPlayer::IsStill( StillnessType type ) const
{
	if( type == MOVEMENT_ONLY )
		return m_stillMovementTimer.HasStarted();

	return m_stillMovementTimer.HasStarted() && m_stillVisionTimer.HasStarted();
}


//--------------------------------------------------------------------------------------------------------
inline float C_TerrorPlayer::GetStillTime( StillnessType type ) const
{
	if( type == MOVEMENT_ONLY )
		return m_stillMovementTimer.GetElapsedTime();

	return MIN( m_stillMovementTimer.GetElapsedTime(), m_stillVisionTimer.GetElapsedTime() );
}


//--------------------------------------------------------------------------------------------------------
inline const QAngle &C_TerrorPlayer::GetEyeAngleVel( void ) const
{
	return m_eyeVel;
}


//--------------------------------------------------------------------------------------------------------
inline const QAngle &C_TerrorPlayer::GetEyeAngleAccel( void ) const
{
	return m_eyeAccel;
}

//--------------------------------------------------------------------------------------------------------
inline bool C_TerrorPlayer::IsIncapacitated( void ) const
{
	return m_lifeState == LIFE_ALIVE && m_isIncapacitated;
}

//--------------------------------------------------------------------------------------------------------
inline bool C_TerrorPlayer::IsFirstManOut( void ) const
{
	return m_bIsFirstManOut;
}

//--------------------------------------------------------------------------------------------------------
inline bool C_TerrorPlayer::IsIncapacitatedOnGround( void ) const
{
	return IsIncapacitated() && !IsHangingFromLedge() && !IsHangingFromTongue();
}


//--------------------------------------------------------------------------------------------------------
inline bool C_TerrorPlayer::IsIncapacitatedRevivable( void ) const
{
	return IsIncapacitated() && !IsHangingFromTongue() && !IsPounceVictim() && !IsJockeyVictim() && !IsPummelVictim();
}


//--------------------------------------------------------------------------------------------------------
inline bool C_TerrorPlayer::IsCalm( void ) const
{
	return m_isCalm;
}


//--------------------------------------------------------------------------------------------------------
inline SurvivorCharacterType C_TerrorPlayer::GetCharacter( void ) const
{
	return m_survivorCharacter;
}


//--------------------------------------------------------------------------------------------------------
inline C_TerrorPlayer *ToTerrorPlayer( C_BaseEntity *pEntity )
{
	if ( !pEntity || !pEntity->IsPlayer() )
		return NULL;

	return assert_cast<C_TerrorPlayer *>( pEntity );
}


//--------------------------------------------------------------------------------------------------------
inline const C_TerrorPlayer *ToTerrorPlayer( const C_BaseEntity *pEntity )
{
	if ( !pEntity || !pEntity->IsPlayer() )
		return NULL;

	return assert_cast<const C_TerrorPlayer *>( pEntity );
}


//--------------------------------------------------------------------------------------------------------
inline bool C_TerrorPlayer::IsStunned( void ) const
{
	return !m_stunTimer.IsElapsed();
}


//--------------------------------------------------------------------------------------------------------
inline bool C_TerrorPlayer::IsIT( void ) const
{
	return !m_itTimer.IsElapsed();
}


//--------------------------------------------------------------------------------------------------------
inline float C_TerrorPlayer::GetITRemainingRatio( void ) const
{
	return m_itTimer.GetRemainingRatio();
}


//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointAwardCountByType( AwardType type ) const
{
	return m_checkpointAwardCounts[type];
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetMissionAwardCountByType( AwardType type ) const
{
	return m_missionAwardCounts[type];
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointZombieKillsByType( ZombieClassType type )
{
	if ( type == NUM_ZOMBIE_CLASSES )
	{
		int count = 0;
		for ( int i=0; i<NUM_ZOMBIE_CLASSES; ++i )
		{
			count += m_checkpointZombieKills[i];
		}

		return count;
	}

	return m_checkpointZombieKills[type];
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetMissionZombieKillsByType( ZombieClassType type )
{
	if ( type == NUM_ZOMBIE_CLASSES )
	{
		int count = 0;
		for ( int i=0; i<NUM_ZOMBIE_CLASSES; ++i )
		{
			count += m_missionZombieKills[i];
		}

		return count;
	}

	return m_missionZombieKills[type];
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointMedkitsUsed( void ) const
{
	return m_checkpointMedkitsUsed;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetMissionMedkitsUsed( void ) const
{
	return m_missionMedkitsUsed;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointPillsUsed( void ) const
{
	return m_checkpointPillsUsed;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetMissionPillsUsed( void ) const
{
	return m_missionPillsUsed;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointMolotovsUsed( void ) const
{
	return m_checkpointMolotovsUsed;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetMissionMolotovsUsed( void ) const
{
	return m_missionMolotovsUsed;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointPipebombsUsed( void ) const
{
	return m_checkpointPipebombsUsed;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetMissionPipebombsUsed( void ) const
{
	return m_missionPipebombsUsed;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointBoomerBilesUsed( void ) const
{
	return m_checkpointBoomerBilesUsed;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetMissionBoomerBilesUsed( void ) const
{
	return m_missionBoomerBilesUsed;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointAdrenalinesUsed( void ) const
{
	return m_checkpointAdrenalinesUsed;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetMissionAdrenalinesUsed( void ) const
{
	return m_missionAdrenalinesUsed;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointDefibrillatorsUsed( void ) const
{
	return m_checkpointDefibrillatorsUsed;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetMissionDefibrillatorsUsed( void ) const
{
	return m_missionDefibrillatorsUsed;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointSurvivorDamage( void ) const
{
	return m_checkpointSurvivorDamage;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetMissionSurvivorDamage( void ) const
{
	return m_missionSurvivorDamage;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetClassSpawnCount( ZombieClassType zombieClass ) const
{
	return m_classSpawnCount[ zombieClass ];
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointDamageTaken( void ) const
{
	return m_checkpointDamageTaken;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetMissionDamageTaken( void ) const
{
	return m_missionDamageTaken;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointReviveOtherCount( void ) const
{
	return m_checkpointReviveOtherCount;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetMissionReviveOtherCount( void ) const
{
	return m_missionReviveOtherCount;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointFirstAidShared( void ) const
{
	return m_checkpointFirstAidShared;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetMissionFirstAidShared( void ) const
{
	return m_missionFirstAidShared;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointIncaps( void ) const
{
	return m_checkpointIncaps;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetMissionIncaps( void ) const
{
	return m_missionIncaps;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointDeaths( void ) const
{
	return m_checkpointDeaths;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetMissionDeaths( void ) const
{
	return m_missionDeaths;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointDamageToTank( void ) const
{
	return m_checkpointDamageToTank;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointDamageToWitch( void ) const
{
	return m_checkpointDamageToWitch;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointHeadshots( void ) const
{
	return m_checkpointHeadshots;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointHeadshotAccuracy( void ) const
{
	return m_checkpointHeadshotAccuracy;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetMissionHeadshotAccuracy( void ) const
{
	return m_missionHeadshotAccuracy;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointAccuracy( void ) const
{
	return m_checkpointAccuracy;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetMissionAccuracy( void ) const
{
	return m_missionAccuracy;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointPZIncaps( void ) const
{
	return m_checkpointPZIncaps;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointPZTotalDamage( void ) const
{
	return m_checkpointPZTankDamage +
			m_checkpointPZHunterDamage + 
			m_checkpointPZSmokerDamage +
			m_checkpointPZBoomerDamage +
			m_checkpointPZJockeyDamage +
			m_checkpointPZSpitterDamage +
			m_checkpointPZChargerDamage;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointPZTankDamage( void ) const
{
	return m_checkpointPZTankDamage;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointPZHunterDamage( void ) const
{
	return m_checkpointPZHunterDamage;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointPZSmokerDamage( void ) const
{
	return m_checkpointPZSmokerDamage;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointPZBoomerDamage( void ) const
{
	return m_checkpointPZBoomerDamage;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointPZJockeyDamage( void ) const
{
	return m_checkpointPZJockeyDamage;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointPZSpitterDamage( void ) const
{
	return m_checkpointPZSpitterDamage;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointPZChargerDamage( void ) const
{
	return m_checkpointPZChargerDamage;
}


// New Infected Stat comparison accessors

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointHighestDamagePounce(void) const
{
	return m_checkpointPZHighestDmgPounce;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointLongestSmokerGrab(void) const
{
	return m_checkpointPZLongestSmokerGrab;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointNumVomitVictims(void) const
{
	return GetCheckpointPZVomited() + GetCheckpointPZBombed();
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointLongestJockeyRide(void) const
{
	return m_checkpointPZLongestJockeyRide;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointNumberOfChargeVictims(void) const
{
	return m_checkpointPZNumChargeVictims;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointPZKills( void ) const
{
	return m_checkpointPZKills;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointPZPounces( void ) const
{
	return m_checkpointPZPounces;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointPZPushes( void ) const
{
	return m_checkpointPZPushes;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointPZTankPunches( void ) const
{
	return m_checkpointPZTankPunches;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointPZTankThrows( void ) const
{
	return m_checkpointPZTankThrows;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointPZHung( void ) const
{
	return m_checkpointPZHung;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointPZPulled( void ) const
{
	return m_checkpointPZPulled;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointPZBombed( void ) const
{
	return m_checkpointPZBombed;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointPZVomited( void ) const
{
	return m_checkpointPZVomited;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetCheckpointMeleeKills( void ) const
{
	return m_checkpointMeleeKills;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetMissionMeleeKills( void ) const
{
	return m_missionMeleeKills;
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetFrustration( void ) const
{
	return m_frustration;
}

//--------------------------------------------------------------------------------------------------------
inline float C_TerrorPlayer::GetIntensity( void ) const
{
	return m_clientIntensity * 0.01f; // transmitted as 0..100 int, used as 0..1 float
}

//--------------------------------------------------------------------------------------------------------
inline int C_TerrorPlayer::GetMaxHealth() const 
{
	return m_iMaxHealth; 
}

//--------------------------------------------------------------------------------------------------------
inline C_BaseEntity *C_TerrorPlayer::GetPlayerPositionEntity( void ) const
{
	return m_positionEntity.Get();
}

//--------------------------------------------------------------------------------------------------------
inline bool C_TerrorPlayer::ShouldHideWeapon( void ) const
{
	return m_bSurvivorPositionHidingWeapons;
}

//--------------------------------------------------------------------------------------------------------
inline float C_TerrorPlayer::GetTimeSinceLastFiredWeapon( void ) const
{
	return m_lastFiredWeaponTimer.GetElapsedTime();
}

//--------------------------------------------------------------------------------------------------------
inline bool C_TerrorPlayer::IsBeingRevived( void ) const
{
	return ( m_reviveOwner.Get() == NULL ) ? false : true;
}

//--------------------------------------------------------------------------------------------------------
inline C_TerrorPlayer *C_TerrorPlayer::GetRevivingPlayer( void ) const
{
	return m_reviveOwner.Get();
}

//--------------------------------------------------------------------------------------------------------
inline bool C_TerrorPlayer::IsRevivingSomeone( void ) const
{
	return ( m_reviveTarget.Get() == NULL ) ? false : true;
}

//--------------------------------------------------------------------------------------------------------
inline bool C_TerrorPlayer::IsRevivingSpecificFriend( C_TerrorPlayer *victim ) const
{
	return ( victim == NULL || m_reviveTarget.Get() == NULL ) ? false : ( victim->entindex() == m_reviveTarget->entindex() );
}

//--------------------------------------------------------------------------------------------------------
inline C_TerrorPlayer *C_TerrorPlayer::GetReviveTarget( void ) const
{
	return m_reviveTarget.Get();
}

//--------------------------------------------------------------------------------------------------------
inline bool C_TerrorPlayer::IsDraggingSomeone( void ) const
{
	return (m_dragTarget.Get() != NULL);
}

//--------------------------------------------------------------------------------------------------------
inline bool C_TerrorPlayer::IsThrowingGrenade( void ) const
{
	return m_throwingGrenade;
}

//--------------------------------------------------------------------------------------------------------
inline C_BaseEntity *C_TerrorPlayer::GetPushEntity( void ) const 
{ 
	return m_pushEntity;
}

//--------------------------------------------------------------------------------------------------------
inline float C_TerrorPlayer::GetIdealPushDistance( void ) const 
{ 
	return m_pushDistance;
}

//--------------------------------------------------------------------------------------------------------
inline float C_TerrorPlayer::GetMaxDeadDuration( void ) const
{
	return m_maxDeadDuration;
}
//--------------------------------------------------------------------------------------------------------
inline float C_TerrorPlayer::GetTotalDeadDuration( void ) const
{
	return m_totalDeadDuration;
}

//-----------------------------------------------------------------------------
inline bool C_TerrorPlayer::IsOnASurvivorTeam( void ) const
{
	return IsASurvivorTeam( GetTeamNumber() );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Iterate over all active players in the game, invoking functor on each.
 * If functor returns false, stop iteration and return false.
 */
template < typename Functor >
bool ForEachTerrorPlayer( Functor &func )
{
	for ( int i=1; i<=gpGlobals->maxClients; ++i )
	{
		C_TerrorPlayer *player = static_cast<C_TerrorPlayer *>( UTIL_PlayerByIndex( i ) );

		if ( player == NULL )
			continue;

		if ( !player->IsPlayer() || player->IsDormant() )
			continue;

		if( !g_PR->IsConnected( i ) )
			continue;

		if ( func( player ) == false )
			return false;
	}

	return true;
}


//-----------------------------------------------------------------------------------------------
/**
 * The interface for an iterative Terror player functor
 */
class ITerrorPlayerFunctor
{
public:
	virtual void OnBeginIteration( void )						{ }		// invoked once before iteration begins
	
	virtual bool operator() ( C_TerrorPlayer *player ) = 0;
	
	virtual void OnEndIteration( bool allElementsIterated )		{ }		// invoked once after iteration is complete whether successful or not
};


//--------------------------------------------------------------------------------------------------------------
/**
 * Specialization of ForEachPlayer template for ITerrorPlayerFunctors
 */
template <>
inline bool ForEachTerrorPlayer( ITerrorPlayerFunctor &func )
{
	func.OnBeginIteration();
	
	bool isComplete = true;
	
	for ( int i=1; i<=gpGlobals->maxClients; ++i )
	{
		C_TerrorPlayer *player = static_cast<C_TerrorPlayer *>( UTIL_PlayerByIndex( i ) );

		if ( player == NULL )
			continue;

		if ( !player->IsPlayer() )
			continue;

		if ( !g_PR->IsConnected( i ) )
			continue;

		if ( func( player ) == false )
		{
			isComplete = false;
			break;
		}
	}
	
	func.OnEndIteration( isComplete );

	return isComplete;
}


//--------------------------------------------------------------------------------------------------------
typedef CHandle< C_TerrorPlayer > CTerrorPlayerHandle;


//--------------------------------------------------------------------------------------------------------

#endif // CLIENTTERRORPLAYER_H
