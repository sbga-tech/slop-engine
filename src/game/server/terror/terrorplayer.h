// TerrorPlayer.h
// Player class for Terror
// Copyright (c) 2006 Turtle Rock Studios, Inc.

#ifndef TERRORPLAYER_H
#define TERRORPLAYER_H
#ifdef _WIN32
#pragma once
#endif

#include "cs_player.h"
#include "cs_weapon_parse.h"
#include "director.h"
#include "terrorshared.h"
#include "terrorplayerscenes.h"
#include "award.h"
#include "credits.h"
#include "music.h"
#include "in_buttons.h"

#include "npcevent.h"
#include "eventlist.h"

#include "vprof.h"

struct animevent_t;
class Vocalizer;
class CTerrorHints;
class Checkpoint;
class PlayerSaveData;
class CTerrorPlayer;
class CBaseAbility;
class CTerrorWeapon;
class CPropMinigun;
class CPropMountedGun;
class CBaseMountedWeapon;
class CColorCorrection;

#define	NO_CHOKE (0)
#define	AIR_CHOKE (1<<0)
#define	GROUND_CHOKE (1<<1)
#define	ALL_CHOKE (AIR_CHOKE | GROUND_CHOKE)

//-------------------------------------
// Flags for choosing victims
//-------------------------------------
#define CHOOSE_VICTIM_DEFAULT				0x00000000
#define CHOOSE_VICTIM_PREFER_HELPLESS		0x00000001	// Try to choose a victim that is lying on the ground or getting up. NOTE: This does not include incap.
#define CHOOSE_VICTIM_MUST_SEE_VICTIM		0x00000002	// Return NULL if you can't see anyone, rather than picking the closest survivor you cannot see.
#define CHOOSE_VICTIM_IGNORE_INCAP			0x00000004

//--------------------------------------------------------------------------------------------------------
struct PZStatsType
{
	int directDamage;	// total direct damage inflicted
	int assistDamage;	// total assist damage inflicted
	int incaps;			// total survivors incapacitated
	int kills;			// total survivors killed
	int pounces;		// total survivors pounced
	int lunges;			// total survivors lunged
	int pulls;			// total survivors pulled along the ground
	int chokes;			// total survivors choked in the air
	int vomits;			// total survivors hit with vomit
	int splats;			// total survivors hit with boomer bombs
	int claws;			// total survivors hit with claw attacks
	int throws;			// total survivors hit with tank rocks
	int physicsHits;	// total survivors hit with tank physics (cars etc)
};

class CSurvivorPosition;
class SurvivorReplacement;
class CSurvivorDeathModel;

//--------------------------------------------------------------------------------------------------------
/**
 * A Terror Player
 */
// NOTE about usage of MULTIPLE_INHERITANCE here:
// This class includes a steam callback, which creates a member variable which contains a CTerrorPlayer::*pfunc member function pointer.
// The compiler was getting confused, in the case where this == SurvivorBot, about the size of the member ptr required and that would shift all
//  data after the STEAM_GAMESERVER_CALLBACK( CTerrorPlayer, OnGSClientAchievementStatusResponse, GSClientAchievementStatus_t, m_CallbackGSClientAchievementStatusResponse ); by 8 bytes
// causing SurvivorBot::GetIntentionInterface(), etc, to point at a vtable that's offset and bogus, causing a crash...
// All of the data access after the bogus shift was probably benign (but strange to look at in the debugger), but calling through the vtable was not benign.   ywb 1/16/2009
class MULTIPLE_INHERITANCE CTerrorPlayer : public CCSPlayer
{
public:
	DECLARE_CLASS( CTerrorPlayer, CCSPlayer );
	DECLARE_SERVERCLASS();
	DECLARE_PREDICTABLE();
	DECLARE_DATADESC();
	DECLARE_ENT_SCRIPTDESC();

	CTerrorPlayer();
	virtual ~CTerrorPlayer();

	typedef CHandle< CBaseCombatCharacter > CBaseCombatCharacterHandle;
	typedef CHandle< CTerrorPlayer > CTerrorPlayerHandle;

	static CTerrorPlayer *CreatePlayer( const char *className, edict_t *ed );
	static CTerrorPlayer* Instance( int iEnt );
	virtual int			ShouldTransmit( const CCheckTransmitInfo *pInfo );
	virtual void		InitVCollision( const Vector &vecAbsOrigin, const Vector &vecAbsVelocity );
	virtual int			GetAvailableSteadyStateSlots( void ); // returns 0 if no slots avail

	virtual void		PreThink( void );
	virtual void		PostThink( void );
	bool				ShouldPostThink( void );

	virtual void OnPlayerDisconnected( CTerrorPlayer *gone ) { }	// invoked when a player disconnects from the server

	// covariant return type 
	virtual TerrorNavArea *GetLastKnownArea( void ) const		{ return (TerrorNavArea *)CBaseCombatCharacter::GetLastKnownArea(); }		// return the last nav area the player occupied - NULL if unknown
	virtual bool IsAreaTraversable( const CNavArea *area ) const;	// return true if we can use the given area 

	void				FireChallengeModeExplanationEvents( void );

	// Survival -------------------------------------------------------------------------------------------
	void OnSurvivalStart( void );
	void UpdateSurvivalRecordTime( float flTime );
	float GetSurvivalRecordTime( void ) const;
	int GetSurvivalTopMedal( void ) const;
	bool WasPresentAtSurvivalStart( void ) const;

	// Scenario ------------------------------------------------------------------------------------------
	static void OnRoundStart( void );			// a static function poked when the director's round restarts.
	void OnFinaleStart( void );
	void OnFinaleEscapeStart( void );			// The rescue vehicle is inbound
	void OnFinaleEscapeVehicleReady( void );	// The rescue vehicle is ready to receive survivors
	void OnMissionWon( void );
	void OnMissionLost( void );
	void OnMissionAborted( void );

	// Spawn/checkpoint logic ----------------------------------------------------------------------------
	virtual void		Precache( void );
	virtual void		Spawn( void );
	virtual void		RoundRespawn( void );
	virtual void		ObserverRoundRespawn( void );
	virtual void		OnSpawn( void );	// Shared between client and server
	virtual void		InitialSpawn( void );
	virtual void		Teleport( const Vector *newPosition, const QAngle *newAngles, const Vector *newVelocity );
	virtual void		RestoreSpawn( void );
	void				PrecacheSurvivorModels( void );
	void				SetTransitioned( bool isTransitioned );
	bool				IsTransitioned( void ) const;
	PlayerSaveData *	TransitionRestore( void );
	void				CheckpointRespawn( const Checkpoint *checkpoint );
	void				UpdateMissionStats( void );
	void				ResetCheckpointStats( void );
	bool				TakeOverBot( bool force = false );		// Returns true if the player can take over a survivor bot's spot
	void				TakeOverZombieBot( CTerrorPlayer *zombieBot );	// Switch control of a special zombie from a PlayerBot to a player.void
	CTerrorPlayer		*ReplaceWithBot( bool allowReplacingBots = false );
	virtual void		OnBeginChangeLevel( const char *nextMapName );		// Save data before a changelevel
	virtual bool		OnEndChangeLevel( void );		// Restore data after a changelevel, returns true if player was carried across
	virtual void		SetModelFromClass( void );
	virtual void		SetModelFromClassAtSpawn( void );
	virtual void		GiveDefaultItems( void );
	virtual bool		HandleCommand_JoinTeam( int iTeam, SurvivorCharacterType character = INVALID_SURVIVOR_CHARACTER, bool ignoreTeamLimit = false );
	virtual void		ForceChangeTeam( int iTeamNum );
	virtual bool		GetIntoGame( void );
	virtual void		SetDoingRestore( bool setting );	// Tell us when we are in the midst of a PlayerChageLevel Restore call.
	virtual CBaseEntity* EntSelectSpawnPoint( void ) { return NULL; }	// Unused in Terror
	virtual bool		WantsMOTD( void ) const;
	void				ShowHostDetails( void );
	virtual bool		AutoSelectTeam( void );
	virtual void		OnLeaveActiveState( void );
	virtual void		OnTeamChanged( int oldTeam );
	virtual int			GetTeamSwitchRule( void ) const;
	virtual void		SelectDeathPose( const CTakeDamageInfo &info );
	friend class PlayerSaveData;
	friend class SurvivorReplacement;
	friend class ZombieReplacement;
	
	void				CleanupPlayerState( void );
	void				OnClientSettingsChanged( void );
	virtual bool		CanChangeName( void ) const;	// Checks if the player can change his name
	virtual void		ChangeName( const char *pszNewName );
	virtual const char *GetCharacterDisplayName();
	void				SetWantsToPlay( bool wantsToPlay );		// does this spectator want to play?
	bool				WantsToPlay( void ) const;				// does this spectator want to play?
	virtual bool		IsGhost( void ) const;
	virtual bool		IsReadyToShove( void );
	virtual void		SetNextShoveTime( float flNextShoveTime );
	float				GetNextShoveTime( void );
	int					GetShovePenalty( void );
	void				SetShovePenalty( int iShovePenalty );
	virtual bool	    ShouldAttractAutoAim( CBaseEntity *pAimingEnt );
	virtual void		CommitSuicide( bool bExplode = false );
	virtual bool		CanBreatheUnderwater( void ) const { return IsGhost(); }
	virtual void		PlayWadeSound( void );
	int					GetGhostPausedSpawnState( void ) const;
	int					GetGhostLocationSpawnState( void ) const;
	bool				CanBecomeGhost( bool ignoreDeadTime = false );
	void				BecomeGhost( bool ignoreDeadTime = false );
	int					GetTimeUntilGhostCanMaterialize( void ) const;
	void				AllowImmediateGhostSpawn( void );
	void				WarpGhostToInitialPosition( bool initial = false );
	void				UpdateLineOfScrimmage( float targetHighFlow = -1.0f, float targetLowFlow = -1.0f );
	float				GetLineOfScrimmageDistance();
	bool				FindPotentialLineOfScrimmage( bool inFrontOfSurvivors, float targetFlow, float *actualFlow, Vector *pos, QAngle *angles );
	float				GetLineOfScrimmageFlow( void ) const;
	float				GetRearLineOfScrimmageFlow( void ) const;
	void				OnZombieSpawned( CTerrorPlayer *spawningPlayer );
	void				OnZombieDied( CTerrorPlayer *dyingPlayer );
	virtual void		ChangeTeam( int newTeam );
	void				SetDesiredCharacter( SurvivorCharacterType character );
	void 				UpdateTeamDesired();
	int					GetTeamSwitchCount( void ) const;
	void				ApplyHealthModifications();

	float				GetRunTopSpeed( void ) const;
	float				GetWalkTopSpeed( void ) const;
	float				GetCrouchTopSpeed( void ) const;
	float				GetCrawlTopSpeed( void ) const;

	void				ForceExternalView( float flDuration )	{ m_TimeForceExternalView = gpGlobals->curtime + flDuration; }

	int					GetVariantType( void ) const { return m_nVariantType; }
protected:
	void				SetVariantType( int iType )	{ m_nVariantType = iType; }	

public:
	virtual bool IsProgressBarActive( void ) const;
	float GetProgressBarPercent( void ) const;

	// High-level state management -----------------------------------------------------------------------
	virtual bool SetObserverMode( int mode ); // sets new observer mode, returns true if successful
	virtual bool WantsRoamingObserverMode( void ) const;

	virtual void OnPreThinkObserverMode( void );

	virtual void OnEnterRescueState( void );
	virtual void OnPreThinkRescueState( void );
	virtual void OnLeaveRescueState( void );

	virtual void OnEnterGhostState( void );
	virtual void OnPreThinkGhostState( void );
	virtual void OnLeaveGhostState( void );

	virtual void OnEnterIntroCameraState( void );
	virtual void OnPreThinkIntroCameraState( void );
	virtual void OnLeaveIntroCameraState( void );

	virtual void OnLeaveDeathAnimState( void );
	virtual void OnLeaveDeathWaitForKeyState( void );

	void OnPZFinaleWaveStart( void );

	// Fire ----------------------------------------------------------------------------------------------
	virtual void		Ignite( float flFlameLifetime, bool bNPCOnly = true, float flSize = 0.0f, bool bCalledByLevelDesigner = false );
	virtual void		Extinguish( void );

	// Response system -----------------------------------------------------------------------------------
	virtual void		ModifyOrAppendCriteria( AI_CriteriaSet& set );
	virtual void		ModifyOrAppendDerivedCriteria( AI_CriteriaSet& set );
	void				BuildSubjectCriteria( AI_CriteriaSet& set, CBaseEntity *subject );
	void				BuildWeaponCriteria( AI_CriteriaSet& set, const char *weaponName = NULL );
	virtual void		OnSpeak( CBasePlayer *actor, const char *sound, float duration );
	const char *		GetSmartLookConcept( CBaseEntity *pointingAtEntity = NULL, char *pszModifiersOut = NULL, int iModifiersSize = 0 ); // can specify a default if you have already done the FindUse
	const char *		GetHurrahConcept( void );
	void				FindResponseSubject( AI_CriteriaSet *set );
	virtual void		OnSpokeConcept( AIConcept_t concept, AI_Response *response );
	void				PrecacheResponseSystem( void );
	IResponseSystem		*GetResponseSystem( void );
	virtual float		PlayScene( const char *pszScene, float flDelay = 0.0f, AI_Response *response = NULL, IRecipientFilter *filter = NULL );
	virtual bool		SpeakIfAllowed( AIConcept_t concept, SpeechPriorityType priority, const char *modifiers = NULL, char *pszOutResponseChosen = NULL, size_t bufsize = 0, IRecipientFilter *filter = NULL );
	void				Vocalize( const char *soundName, float vocalizeDuration = 0.0f, float scarySoundDuration = 0.0f );	// Emit a sound, restart the vocalize timer, and optionally place a scary sound in the environment
	// designer driven input
	void InputSpeakResponseConcept( inputdata_t &inputdata );
	void InputTeleportToSurvivorPosition( inputdata_t &inputdata );
	void InputReleaseFromSurvivorPosition( inputdata_t &inputdata );
	void InputSetGlowEnabled( inputdata_t &inputdata );
	void InputRemoveWeaponUpgrades( inputdata_t &inputdata );
	void InputCancelCurrentScene( inputdata_t &inputdata );


	// +use ----------------------------------------------------------------------------------------------
	virtual bool		IsUseableEntity( CBaseEntity *pEntity, unsigned int requiredCaps );
	virtual CBaseEntity *FindUseEntity( float useRange = PLAYER_USE_RADIUS, float flPreferredUseRange = 0.0f, float flTolerance = 0.f, bool *pInPreferredRange = NULL, bool bPreferPlayerInteractions = false );
	virtual void		OnUseEntity( CBaseEntity *pEntity, USE_TYPE useType );
	void				OnPlayerUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value);
	void				OnOfferVocalized( CTerrorWeapon *weapon, CTerrorPlayer *intendedRecipient, bool ammoOnly );
	void				SetLastUsedEntity( CBaseEntity *pUsedEntity );
	CBaseEntity			*GetLastUsedEntity( void ) const;

	// physics interactions ------------------------------------------------------------------------------
	virtual void		PickupObject( CBaseEntity *pObject, bool bLimitMassAndSize );
	virtual	bool		IsHoldingEntity( CBaseEntity *pEnt );
	virtual void		ForceDropOfCarriedPhysObjects( CBaseEntity *pOnlyIfHoldindThis );
	virtual float		GetHeldObjectMass( IPhysicsObject *pHeldObject );
	virtual	bool		ShouldCollide( int collisionGroup, int contentsMask ) const;
	virtual void		VPhysicsShadowUpdate( IPhysicsObject *pPhysics );

	// i dont understand why this wasnt here, or how i should be placing it w.r.t. the virtual "physics" above
	CBaseEntity *       GetHeldEntity( void );

	// Weapons and Damage --------------------------------------------------------------------------------
	virtual Vector		Weapon_ShootPosition( );
	virtual bool		CanAttack( void ) const;
	virtual bool		TestHitboxes( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );	// overrides hitbox test to favor high-damage hitboxes such as the head
	virtual float		GetAdjustedDamage( const CTakeDamageInfo& info, float originalDamage, float adjustedDamage, bool headshot );
	virtual float		GetAutoAimRadius();
	virtual int			OnTakeDamage( const CTakeDamageInfo &info );
	virtual int			OnTakeDamage_Alive( const CTakeDamageInfo &info );
	int					CheckAttackFrequency( const CTakeDamageInfo &baseInfo, bool bSetTimer );
	virtual void		Event_Killed( const CTakeDamageInfo &info );
	virtual void		OnTakeDamageInternal( CTakeDamageInfo& info );
	virtual void		DoBloodEffect( float flDamage, const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr ); // We are getting hit and need to bleed
	virtual bool		AllowDamage( const CTakeDamageInfo& info );
	virtual void		CreateRagdollEntity( const CTakeDamageInfo &info );
	virtual RagdollType	GetRagdollType( void ) const;
	virtual void		DeathSound( const CTakeDamageInfo &info );
	virtual void		Pain( bool HasArmour ) {}
	void				ProcessDamageForTankPhysicsProjectile( const CTakeDamageInfo &info );
	void				EmitSurvivorPainSound( const CTakeDamageInfo &info );
	void				EmitInfectedPainSound( void );
	void				EmitInfectedPainSound( const CTakeDamageInfo &info );
	void				OnMeleeAttack( void );
	void				OnFiredAt( void );			// Somebody's OnWeaponFired just let us know that we've been fired at.
	virtual void		OnWeaponFired( void );		// Called whenever this player fires a shot.
	virtual bool		WantsLagCompensationOnEntity( const CBaseEntity *entity, const CUserCmd *pCmd, const CBitVec<MAX_EDICTS> *pEntityTransmitBits ) const;
	void				OnIncapacitatedAttack( void );							// called when incapacitated players press +attack
	virtual void		Weapon_Equip( CBaseCombatWeapon *pWeapon );
	virtual	void		Weapon_Drop( CBaseCombatWeapon *pWeapon, const Vector *pvecTarget /* = NULL */, const Vector *pVelocity /* = NULL */ );
	virtual bool		BumpWeapon( CBaseCombatWeapon *pWeapon );
	virtual void		RestoreWeapons( void );
	void				OnWeaponPickedUp( CBaseCombatWeapon *pWeapon );
	void				OnAmmoPickedUp( void );
	void				ScriptGivePrimaryAmmo( int nCount );
	void				ScriptGiveNamedItem( const char *pszName );
	int					ScriptGetButtons( void ) const;
	virtual bool		Weapon_CanUse( CBaseCombatWeapon *pWeapon );
	bool				CanUseWeapon( CSWeaponID weaponID ) const;
	virtual void		ItemPostFrame( void );
	virtual CBaseEntity	*GiveNamedItem( const char *pszName, int iSubType = 0, bool removeIfNotCarried = true, CBaseEntity *pSourceItem = NULL );
	virtual void		DropWeapons( bool dropBasicPistol = true );
	virtual bool		DropWeaponInSlot( int iSlot );
	enum SplatterType_t
	{
		NORMAL_SPLATTER,
		MELEE_SLASH_SPLATTER,
		MELEE_CLUB_SPLATTER,
		MUD_SPLATTER,
	};
	virtual void		QueueScreenBloodSplatter( int numHits, float curDistance, SplatterType_t type = NORMAL_SPLATTER );
	virtual void		OnReloadStart( bool singleShell, int startingAmmo, bool partialReload );	// called when the player starts reloading
	virtual void		OnReloadEnd( void );									// called when the player finishes reloading
	virtual void		OnReloadAbort( void );									// called when the player aborts reloading
	void				OnFriendlyFire( CTerrorPlayer *attacker, IGameEvent *event );	// called when we receive enough FF to trigger a blame Award
	virtual void		OnAttackSuccess( CBaseCombatCharacter *victim, bool didIncapacitate );	// called when our latest attack succeeds, didIncapacitate is true if THIS attack incapacitated the victim
	bool				CanDualWield( void ) const;										// return true if we can use two weapons currently
	void				GiveActiveWeapon( CTerrorPlayer *pRecipient );
	void				OnGivenWeapon( CTerrorWeapon *weapon );

	void				SetLastPrimaryWeaponID( const CSWeaponID id ) { m_iLastPrimaryWeaponID = id; }
	CSWeaponID			GetLastPrimaryWeaponID( void ) const { return m_iLastPrimaryWeaponID; }
	void				SetLastPrimaryWeaponAmmo( const int ammo ) { m_nLastPrimaryWeaponAmmo = ammo; }
	int					GetLastPrimaryWeaponAmmo( void ) const { return m_nLastPrimaryWeaponAmmo; }

	void				SetLastSecondaryWeaponID( const CSWeaponID id ) { m_iLastSecondaryWeaponID = id; }
	CSWeaponID			GetLastSecondaryWeaponID( void ) const { return m_iLastSecondaryWeaponID; }
	void				SetLastHadElites( const bool hadElites ) { m_bLastHadElites = hadElites; }
	bool				GetLastHadElites( void ) const { return m_bLastHadElites; }
	float				GetFriendlyFireScale( const CTakeDamageInfo &info ) const;

	void				RemoveSecondaryWeaponRestore( void );	// delete the secondary weapon that is hanging around the world in the event that we die and are revived by defib

	virtual void		RecordDamageTaken( const char *szDamageDealer, int iDamageTaken );

	virtual bool		CanBeShoved( CBaseEntity *pAttacker ) const;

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
	virtual bool		IsWielding( CSWeaponID weaponID ) const;				// return true if we are currently wielding the given weapon type
	virtual bool		IsWieldingWeaponOfType( CSWeaponType weaponType ) const;
	bool OwnsWeaponOfType( CSWeaponType weaponType ) const;
	CTerrorWeapon* GetActiveTerrorWeapon( void ) const;
	CTerrorWeapon* GetTerrorWeapon( CSWeaponID id ) const;
	virtual void OnUseEntityChanged( void );
	bool ThrowWeapon( CTerrorWeapon *weapon, CTerrorPlayer *recipient = NULL, float forwardScale = 64.0f, const char *playerBoneName = NULL, const char *weaponBoneName = NULL );		// throws the weapon forward from the given bone
	virtual bool IsZoomed( void );
	virtual bool Weapon_CanSwitchTo( CBaseCombatWeapon *pWeapon );

	enum BotSense_t {
		CANT_SEE = (1<<0),
		CANT_HEAR = (1<<1),
		CANT_FEEL = (1<<2)
	};
	int  GetSenseFlags( void )      { return m_iMutationSenseFlags; }
	void SetSenseFlags( int iFlags ) { m_iMutationSenseFlags = iFlags; }

	Vector TryGetPathableLocationWithin( float flDist );

	HSCRIPT ScriptGetActiveWeapon( void ) { return ToHScript( GetActiveWeapon() ); }
	int ScriptGetPlayerUserId( void ) { return engine->GetPlayerUserId( edict() ); }
	void ScriptGiveNamedItemWithSkin( const char *pszName, int nSkin );
	void ScriptSwitchToItem( const char *pszName );
	void ScriptDropItem( const char *pszName );
	HSCRIPT ScriptGetSpecialInfectedDominatingMe( void ) { return ToHScript( GetSpecialInfectedDominatingMe() ); }
	bool ScriptIsInCombat( void ) const { return IsInCombat(); }
	bool ScriptHasEverBeenInjured( int team ) const { return HasEverBeenInjured( team ); }

	KeyValues *GetPopulatedDeathEvent( void ) const
	{
		return m_populatedDeathEvent;
	}
	PlayerAnimEvent_t GetFlinchEvent( const CTakeDamageInfo &info );

	static bool DualWieldingFilter( CBaseEntity *pWeaponSpawner, CBasePlayer *pViewingPlayer );
	static bool UpgradedFilter( CBaseEntity *pUpgrade, CBasePlayer *pViewingPlayer );

	virtual void RemoveAmmo( int iCount, int iAmmoIndex );

	void SetMyWitchAttacker( Infected *pWitch )			{ m_hMyWitchAttacker.Set( pWitch ); }
	Infected *GetMyWitchAttacker()						{ return m_hMyWitchAttacker.Get(); }
	bool HasWitchAttacker();

	// Current life stats --------------------------------------------------------------------------------
	void OnIncapacitatedSurvivor( SurvivorCharacterType survivor );
	void OnKilledSurvivor( SurvivorCharacterType survivor );
	void OnPouncedSurvivor( SurvivorCharacterType survivor );
	void OnLungedSurvivor( SurvivorCharacterType survivor );
	void OnPulledSurvivor( SurvivorCharacterType survivor );
	void OnChokedSurvivor( SurvivorCharacterType survivor );
	void OnHitSurvivorWithVomit( SurvivorCharacterType survivor );
	void OnHitSurvivorWithBoomerBomb( SurvivorCharacterType survivor );
	void OnHitSurvivorWithClaw( SurvivorCharacterType survivor );
	void OnHitSurvivorWithTankRock( SurvivorCharacterType survivor );
	void OnHitSurvivorWithTankPhysics( SurvivorCharacterType survivor );

	// Movement ------------------------------------------------------------------------------------------
	virtual void		HandleAnimEvent( animevent_t *pEvent );
	void				OnFalling( void );										// called when the player is falling
	void				OnFallDamage( float damage );							// called when the player hits the ground
	float				EstimateFallingDamage( void );
	virtual void		PlayerRunCommand( CUserCmd *ucmd, IMoveHelper *moveHelper );
	
	virtual bool		IsImmobilized( void ) const;							// return true if this player is held in place or otherwise immobile this frame
	bool				IsAbleToMove( void ) const;								// can VOLUNTARILY move - does not include involuntary motion like being pulled by a Smoker

	void				WarpToValidPositionIfStuck( void );

	virtual void		OnNavAreaChanged( CNavArea *enteredArea, CNavArea *leftArea );	// invoked (by UpdateLastKnownArea) when we enter a new nav area (or it is reset to NULL)

	void UpdateActiveSet( CNavArea * enteredArea, CNavArea * leftArea );
	virtual void		OnNavAreaRemoved( CNavArea *removedArea );
	virtual const char *GetFootstepSound( const char *baseSound, bool rightFoot, float speed, bool jumping ) const;
	virtual bool		AreFootstepsAudible( void ) const;
	virtual bool		IsFootstepAudible( float speed, bool jumping ) const;
	virtual void		OnFootstep( const Vector& origin, bool leftFoot, bool jumping );
	void				ProhibitJumpingUntil( float flTime );
	virtual bool		CanPlayerJump( void ) const; // Can this player jump right now?
	virtual float		GetFriction( void ) const;
	virtual void		OnGroundChanged( CBaseEntity *oldGround, CBaseEntity *newGround );

	CBaseEntity			*GetMovingPlatform();
	bool				IsOnMovingPlatformInMotion();

	void				SetAutoCrouchEnabled( bool enabled );
	bool				IsAutoCrouchEnabled( void ) const;
	virtual bool		IsAutoCrouched( void ) const;
	void				OnAutoCrouch( void );
	void				OnCrouched( void );
	void				OnCrouchStart( void );

	void				Fling( const Vector &force, PlayerAnimEvent_t event, CBaseCombatCharacter *pResponsibleEntity, float flTimeInExternalView = -1.0f );

	void OnLadderMount( void );
	void OnLadderDismount( void );

	bool IsStill( StillnessType type = MOVEMENT_ONLY ) const;					// return true if the player is momentarily holding still
	float GetStillTime( StillnessType type = MOVEMENT_ONLY ) const;				// return time player has been still

	bool IsRunning( void ) const;												// return true if player is running
	float GetRunningTime( void ) const;											// return time player has been continuously running

	bool IsSneaking( void ) const;												// true if player has walked and not yet run again

	bool IsTryingToRun( void ) const;											// return true if player is trying to run

	const QAngle &GetEyeAngleVel( void ) const;									// return eye angle velocities
	const QAngle &GetEyeAngleAccel( void ) const;								// return eye angle accelerations
	const QAngle &ActualEyeAngles( void ) const;								// return the actual eye angles, including the "punch angle"
	const Vector &ActualEyePosition( void ) const;								// const method to access eye position

	bool IsBeingLunged( void ) const;

	void SetGrabTarget( const Vector &hangPos, const Vector &standPos, const Vector &fallPos, const Vector& hangSurfaceNormal, const Vector &landingPos, CBaseEntity *grabbedEntity, TerrorNavArea *area );
	void SetHangNormal( const Vector &hangNormal );
	bool HasGrabTarget( void ) const;
	void ClearGrabTarget( void );
	void OnLedgeMoved( void );									
	const Vector &GetGrabTarget( void ) const;
	CBaseEntity *GetGrabbedEntity( void ) const { return m_grabbedEntity.Get(); }
	const Vector &GetGrabbedEntityOrigin( void ) const { return m_grabbedEntityOrigin; }
	const QAngle &GetGrabbedEntityAngles( void ) const { return m_grabbedEntityAngles; }
	void OnLedgeGrabbed( const Vector &airPos );
	bool IsHangingFromLedge( void ) const;
	bool IsFallingFromLedge( void ) const;
	float GetHangingTime( void ) const;
	const Vector &GetHangNormal( void ) const;
	const Vector &GetHangPosition( void ) const;			// where we are hanging onto the ledge
	const Vector &GetHangStandPosition( void ) const;		// where we'll be if we get pulled up from the ledge
	TerrorNavArea *GetLedgeGrabStandArea( void ) const;		// area where we'll be if we get pulled up from the ledge
	void SetPlayerPositionEntity( CSurvivorPosition *entity );	// We are bound to this thing's position from now on.
	CBaseEntity *GetPlayerPositionEntity( void ) const;
	void StartLedgeHangGroundCheckTimer( void );
	bool IsLedgeHangGroundCheckTimerElapsed( void ) const;
	void UpdateLedgeHang( void );

	// Chat ----------------------------------------------------------------------------------------------
	virtual void		CheckChatText( char *p, int bufsize );
	virtual void		ResetMaxSpeed( void );
	virtual void		UpdateCollisionBounds( void );
	virtual bool		ClientCommand( const CCommand &args );
	virtual void		OnVoiceTransmit( void );	// a voice packet from this client was recieved by the server

	// Spectator mode ------------------------------------------------------------------------------------
	virtual bool		IsValidObserverTarget( CBaseEntity * target );
	virtual CBaseEntity	*FindNextObserverTarget( bool bReverse );
	void				CollectValidObserverTargets( CUtlVector< CBaseEntity * > *targets );

	void				NoteIdleState( void );

	// Miscellaneous -------------------------------------------------------------------------------------

	CTerrorPlayer		*ElectHeroicSurvivorBot();
	bool				IsBeingHeroic() const;
	void				BecomeHeroic( float flDuration );

	static bool			BoomerVisibilityMonitorCallback( CBaseEntity *pBoomer, CBasePlayer *pViewingPlayer );

	bool				IsAwayFromKeyboard( void ) const;
	void 				GoAwayFromKeyboard( void );
	void 				Input_GoAwayFromKeyboard( void );

	KeyValues			*GetClientSettings( void ) const { return m_clientSettings; }
	virtual bool		SetObserverTarget( CBaseEntity * target );
	virtual void		CheatImpulseCommands( int impulse );
	virtual void		ImpulseCommands( void );

	float GetIdealViewDistance( void ) const;
	Vector UpdateViewOffset( const Vector &playerOrigin, const QAngle &eyeAngles );

	virtual bool		CanUseFlashlight( void ) const { return IsOnASurvivorTeam(); }

	virtual bool		FlashlightTurnOn( bool playSound = false );	// skip sounds when not necessary
	virtual void		FlashlightTurnOff( bool playSound = false );	// skip sounds when not necessary
	bool				HasUsedFlashlight( void ) const;


	virtual void		Deafen( float flDistance, float delay = 0.0f, float intensityScale = 1.0 );		//make the player deaf / apply dsp preset to muffle sound

	virtual void		UpdateAddonBits( void );
	virtual void		UpdateRadar( void );

	virtual bool		PassesObserverFilter( const CBaseEntity *entity );	// returns true if the entity passes the specified filter

	virtual void		PlayerUse( CBaseEntity *pUseEntity = NULL );	// override some +use presses for vocalizations
	virtual void		Touch( CBaseEntity *other );					// (EXTEND) when touched by another entity
	virtual int			TakeHealth( float flHealth, int bitsDamageType );
	void				SetPushEntity( CBaseEntity *pushEntity );
	CBaseEntity			*GetPushEntity( void ) const;
	float				GetIdealPushDistance( void ) const;
	float				GetCurrentPushDistance( void ) const;
	void				AddJockeyContribution( float *pForwardSpeed, float *pStrafeSpeed );
	void				AvoidPlayers( CUserCmd *pCmd );

	void				MakeTracer( const Vector &vecTracerSrc, const trace_t &tr, int iTracerType );

	virtual void		PlayerZombieAbortControl();

	int					GetNearbyFriendCount( float range, bool checkLOS = false );		// How many people on my team are nearby?  
	int					GetNearbyEnemyPlayerCount(float range, bool checkLOS, bool *anyFlashlights = NULL);// How many people on my enemy's team are nearby?  

	void				CheckEnemySightings( void );							// update last visible timestamps of all enemies
	void				CheckFriendSightings( void );							// update last visible timestamps of all friends (Survivor-only)
	float				GetOrphanDuration( void ) const;						// return duration we have been out of sight of all of our teammates

	Intensity *			GetIntensity( void );
	const Intensity *	GetIntensity( void ) const;

	void				UpdateZombieClassState( void );		// Handle states of being a complex zombie.
	void				UpdateZombieSounds( void );			// Zombies make a lot of ambient sounds.  Breathing, spotting enemies, stuff like that.

	void				UpdateFXVolume( void );
	virtual void		UpdateTonemapController( void );

	virtual void		Cough( CBasePlayer *coughCauser );

	float GetDeadDuration( void ) const							// return time we have been dead
	{
		return gpGlobals->curtime - m_lastTimeAlive;
	}

	float GetFlowAtDeath( void ) const
	{
		return m_farthestSurvivorFlowAtDeath;
	}

	float GetFlowDistance( TerrorNavArea::FlowType type = TerrorNavArea::INCREASING_TOWARD_GOAL ) const;						// get current flow distance
	bool IsAheadOf( CTerrorPlayer *player ) const;				// return true if we are farther along the escape route than the given player

	int GetSurvivorKills( void ) const							// return the number of survivor kills we have
	{
		return m_survivorKills;
	}

	void AddSurvivorDamage( int amount, bool isAssist, SurvivorCharacterType survivor );		// Called when we get a hit
	void ResetSurvivorDamage();
	int GetCheckpointSurvivorDamage( void ) const;				// return the number of survivor hits we have
	int GetMissionSurvivorDamage( void ) const;
	int GetCheckpointIncaps( void ) const;
	int GetCheckpointDeaths( void ) const;
	int GetCheckpointDamageTaken( void ) const;
	int GetCheckpointMedkitsUsed() const;
	int GetCheckpointPillsUsed() const;
	int GetCheckpointReviveOtherCount() const;
	int GetCheckpointAwardCountByType( AwardType type ) const;

	int GetTankTickets( void ) const
	{
		return m_tankTickets;
	}

	int GetScore( void ) const									// return the player's current score
	{
		return m_score;
	}

	void SetScore( int value )									// change the player's score
	{
		m_score = value;
	}

	float GetLastSpawnTime( int teamID ) const					// return the timestamp of the last time we spawned in the given team
	{
		return m_lastSpawnTime[ teamID % MAX_NAV_TEAMS ];
	}

	bool HasSpawned( int teamID ) const							// return true if we have spawned on this team this map
	{
		return m_hasSpawned[ teamID % MAX_NAV_TEAMS ];
	}

	void NoteIdleStateWhenTakingOverDeadBot( void );			// Check if the human had been idle when his bot dies, before he's swapped in
	void ForceIdleStateWhenTakingOverDeadBot( void );			// Set the human's idle state after his bot dies and he's been swapped in

	bool WasIdleWhenTakingOverBot( void ) const
	{
		return m_bIdleWhenTakingOverBot;
	}

	void GoAFKAfterDuration( float duration )
	{
		m_GoAFKTimer.Start( duration );
	}

	TerrorNavArea *GetSpawnArea( void ) const					// return the area we spawned into
	{
		return m_spawnArea;
	}

	float GetTimeOutsideOfActiveSet( void ) const;				// return duration this player has not been standing in the active area set
	void AddToActiveSet( TerrorNavArea *area );					// add given area to this Survivor's active area set
	const NavAreaVector &GetActiveAreaSet( void ) const;		// return active area set for this Survivor

	float GetTimeSinceEnteredCurrentNavArea( void ) const;		// how long have we been in our current nav area
	float GetThreatExposure( void ) const;						// how many square-units of area were un-cleared when we entered our current nav area

	float GetTimeSinceThreatSeen( void ) const
	{
		return m_threatSeenTimer.GetElapsedTime();
	}

	bool HasEverSeenThreat( void ) const
	{
		return m_threatSeenTimer.HasStarted();
	}

	bool CanSeeThreats( void ) const
	{
		return m_hasVisibleThreats;
	}

	float GetTimeSinceThreatInLOS( void ) const
	{
		return m_threatInLOSTimer.GetElapsedTime();
	}

	float GetLastThreatDot( void ) const
	{
		return m_threatDot;
	}

	float GetLastThreatRange( void ) const
	{
		return m_threatRange;
	}

	float GetTimeSinceVisibleToThreat( void ) const
	{
		return m_visibleToThreatTimer.GetElapsedTime();
	}

	bool HasEverBeenVisibleToThreat( void ) const
	{
		return m_visibleToThreatTimer.HasStarted();
	}

	float GetTimeFriendInFOV( CTerrorPlayer *player ) const;

#ifdef UNUSED_FOR_NOW
	// returns time since we fired our weapon actually toward an enemy
	float GetTimeSinceLastFiredWeaponAtEnemy( void ) const
	{
		return m_lastFiredWeaponAtEnemyTimer.GetElapsedTime();
	}
#endif

	float GetTimeSinceLastFiredWeapon( void ) const;

	float GetTimeSinceInjured( void ) const;					// return duration since last injured by any source
	float GetTimeSinceBurned( void ) const;						// return duration since last burned by any source
	float GetTimeSinceAttackedByEnemy( void ) const;			// return duration since last attacked by the enemy

	bool IsInCombat( bool bIsInHurry = false ) const;					// return true if this Survivor is actively fighting something
	float GetTimeSinceLastCombat( void ) const;					// return time since this Survivor was last in battle 
	static float GetTimeSinceLastCombatForAllSurvivors( bool max ); ///< return time since ANY surivor was last in battle. max=true returns longest time, max=false returns shortest time.

	float GetVocalizeDuration( void ) const
	{
		return m_vocalizeTimer.GetRemainingTime();
	}

	void OnShovedBySurvivor( CTerrorPlayer *survivor, const Vector &damageForce );
	bool IsAbleToBeStunned( void ) const
	{
		return m_stunImmunityTimer.IsElapsed();
	}

	bool IsInvulnerable( void ) const;
	bool IsAbleToAvoidTeammates( void ) const;
	bool IsLunging( void ) const;								// return true if in the midst of a "lunge"
	void OnShovedByLunge( CTerrorPlayer *zombie, bool stagger );// Survivors shoved by a lunge get this callback
	void OnShovedByPounceLanding( CTerrorPlayer *zombie, bool stagger );// Survivors shoved by a landing pounce get this callback
	void OnStaggered( CBaseEntity *other, const Vector *staggerFrom = NULL );	// Smokers and survivors call into this when a full pull happens.  All players call into this when a boomer is shot nearby.
	void ScriptStaggerPlayer( Vector vStaggerFrom );
	void OnTugged( CBaseEntity *other );						// Incapped player pulled a short distance by another survivor.
	void OnLungedInto( CTerrorPlayer *victim );					// We lunged into the given victim
	void OnLungeStart( void );									// Invoked when we Lunge (or re-lunge)
	void OnLungeEnd( void );									// Invoked when we land from a Lunge
	void OnChargeStart( void );									// Charging
	void OnChargeEnd( void );									
	virtual bool CanBeShoved( void );
	const Vector *GetStaggerDir( void ) const;					// Returns the vector we should move if staggering, or NULL
	bool IsStaggering( void ) const;							// Returns true if we're staggering
	const Vector *GetTugDir( void ) const;						// Returns the vector we should move if getting pulled, or NULL
	void CancelStagger( void );
	void CancelTug( void );
	bool IsStaggerTimerActive( void ) const;					// returns true if the timer thinks we are still staggering

	bool IsPummelVictim() const							{ return m_pummelAttacker.Get() != NULL; }
	bool IsPummeling() const							{ return m_pummelVictim.Get() != NULL; }
	CTerrorPlayer *GetPummelVictim( void ) const		{ return m_pummelVictim.Get(); }
	CTerrorPlayer *GetPummelAttacker( void ) const		{ return m_pummelAttacker.Get(); }
	void QueuePummelVictim( CTerrorPlayer *pVictim, float flDelay = -1.0f );
	CTerrorPlayer *GetQueuedPummelVictim() const		{ return m_queuedPummelVictim.Get(); }

	void OnSlammedSurvivor( CTerrorPlayer *pVictim, bool bHitWall, bool bForceIncap = false );

	bool IsCarryVictim() const							{ return m_carryAttacker.Get() != NULL; }
	bool IsCarryAttacker() const						{ return m_carryVictim.Get() != NULL; }
	CTerrorPlayer *GetCarryVictim( void ) const			{ return m_carryVictim.Get(); }
	CTerrorPlayer *GetCarryAttacker( void ) const		{ return m_carryAttacker.Get(); }

	void OnStartCarryingVictim( CTerrorPlayer *pVitim );
	void OnStartBeingCarried( CTerrorPlayer *pAttacker );
	void OnCarryEnded( bool bAllowRecursion = true, bool bDueToImpact = false, bool bDontAbortVictims = false );

	void SendGasCanDestroyMessage( void );

	void SetReportedStuck( void )						{ m_bHasReportedStuck = true; }
	bool HasReportedStuck( void ) const					{ return m_bHasReportedStuck; }


protected:
	CNetworkVar( CTerrorPlayerHandle, m_carryVictim );				// Survivor we are carrying
	CNetworkVar( CTerrorPlayerHandle, m_carryAttacker );			// Charger who is carrying me.

public:

	bool IsPounceVictim( void ) const { return m_pounceAttacker.Get() != NULL; }
	bool IsPouncing( void ) const { return m_pounceVictim.Get() != NULL; }

	CTerrorPlayer *GetPounceVictim( void ) const		{ return m_pounceVictim.Get(); }
	void SetPounceVictim( CTerrorPlayer *pVictim )			{ m_pounceVictim.Set( pVictim ); }

	CTerrorPlayer *GetPounceAttacker( void ) const			{ return m_pounceAttacker.Get(); }
	void SetPounceAttacker( CTerrorPlayer *pAttacker )		{ m_pounceAttacker.Set( pAttacker ); }

	bool IsAttemptingToPounce( void ) const { return m_isAttemptingToPounce; }

	void OnPounceEnded( void );									// we died, were melee'd off, or the victim died/quit/etc.
	float GetPounceDuration( void ) const;
	float GetLungeDuration( void ) const;						// how long since we started our Lunge (ie: kicked off from the ground)

	void OnLeptOnSurvivor( CTerrorPlayer *victim );  // start riding, the end of which happens in OnRideEnded()
	void OnRideEnded( CTerrorPlayer *rescuer = NULL );
	void SetRideStartTime( float flTime )				{ m_flRideStartTime = flTime; }

	bool IsJockeyVictim( void ) const					{ return GetJockeyAttacker() != NULL; }
	CTerrorPlayer *GetJockeyVictim( void ) const		{ return m_jockeyVictim.Get(); }
	void SetJockeyVictim( CTerrorPlayer *pVictim )		{ m_jockeyVictim.Set( pVictim ); }

	bool IsJockeyAttacker( void ) const					{ return GetJockeyVictim() != NULL; }
	CTerrorPlayer *GetJockeyAttacker( void ) const		{ return m_jockeyAttacker.Get(); }
	void SetJockeyAttacker( CTerrorPlayer *pAttacker )	{ m_jockeyAttacker.Set( pAttacker ); }

	void OnHurtBySpit();
	float GetTimeLastHurtBySpit() const					{ return m_flTimeLastHurtBySpit; }

protected:
	float m_flTimeLastHurtBySpit;

public:

	enum KnockdownReasonType
	{
		KNOCKDOWN_NONE = 0,
		KNOCKDOWN_POUNCE,
		KNOCKDOWN_TANK_ROCK,
		KNOCKDOWN_CHARGER_IMPACT,	// Unseated by a charger slamming into me
		KNOCKDOWN_CHARGER_PUMMEL,	// Smashed to the ground by a charger melee attack
	};
	void OnKnockedDown( KnockdownReasonType reason );
	bool IsGettingUp( void ) const;
	KnockdownReasonType GetKnockdownReason( void ) const
	{
		return m_knockdownReason;
	}
	bool IsTongueVictim( void ) const { return m_tongueOwner.Get() != NULL; }// Someone has us with their tongue
	bool HasTongueVictim( void ) const { return m_tongueVictim.Get() != NULL; }// We're holding someone with our tongue
	void GrabVictimWithTongue( CTerrorPlayer *victim );			// Grab this guy with your tongue
	void ReleaseTongueVictim( bool forceEvent = false );			// Release anybody your tongue is holding
	void AbilityDebug( CTerrorPlayer *victim, const char *fmt, ... );

	void NotifyTongueIsPulling( bool bProne );					// Just letting you know that I am getting pulled by your tongue
	void NotifyTongueIsStraining( void );						// Just letting you know that I am resisting being pulled by your tongue.  Ha.
	CTerrorPlayer *GetTongueOwner( void ) const { return m_tongueOwner.Get(); }
	CTerrorPlayer *GetTongueVictim( void ) const { return m_tongueVictim.Get(); }
	const IntervalTimer &GetTongueTimer( void ) const { return m_tongueVictimTimer; }
	Vector GetTongueDestination( bool bActual ) const;			// Where is the tongue pulling us?
	void SetReachedTongueOwner( bool bReached ) { m_reachedTongueOwner = bReached; }// We were pulled all the way to the attacker
	bool ReachedTongueOwner( void ) const { return m_reachedTongueOwner; }// We were pulled all the way to the attacker
	bool IsHangingFromTongue( void ) const { return m_isHangingFromTongue; }// We are being hung by a tongue
	bool IsProneTongueDrag( void ) const { return IsTongueVictim() && m_isProneTongueDrag; } // We are being dragged by tongue at a flat enough angle to pull us prone
	bool IsDraggingFromTongue( void ) const { return IsTongueVictim() && !IsHangingFromTongue(); }	// we are being dragged by a tongue
	bool IsDraggingFromTongueParalyzed( void ) const { return IsDraggingFromTongue() && GetTongueTimer().IsGreaterThen( TongueDragParalyzeTime ); }	// we are being pulled by a tongue and paralyzed
	float GetChokeDuration( void ) const;
	void OnGrabbedByTongue( CTerrorPlayer *grabber );			// You have just been grabbed by this guy
	void OnGrabbingWithTongue( CTerrorPlayer *victim );			// You are grabbing this guy
	void OnReleasedByTongue( void );							// The guy tonguing you has just let go
	void OnReleasingWithTongue( void );							// You are letting go of someone with your tongue
	void OnStartHangingFromTongue( int type );					// We are now being hung
	void OnStopHangingFromTongue( int type );					// We are no longer being hung

	CBaseCombatCharacter *GetRecentPusher( void ) const;		// Someone responsible for our recent push
	CTerrorPlayer *GetRecentPullPlayer( void ) const;			// Someone responsible for our recent pull

	void SetResponsibleForAirMovement( CBaseCombatCharacter *other );	// Someone is taking responsibility for us flying through the air
	CBaseCombatCharacter *GetOtherResponsibleForMovement( void ) const; // NULL if we are on own power, otherwise, the person pushing, pulling, or throwing us

	CTerrorPlayer *GetMVPChoice( void ) const;

	void StartRangeCull( void );								// this player zombie will be culled after a few seconds warning
	void CancelRangeCull( void );								// player no longer needs to be culled

	void OnStunned( float duration );							// player becomes stunned for a duration
	bool IsStunned( void ) const;								// return true if player is stunned
	void CancelStun();
	bool IsNextShoveLethal( void ) const;						// will the next time I get shoved kill me?

	bool IsFiringWeapon( void ) const;							// return true if we are firing our current weapon
	bool IsShoving( void ) const;								// return true if we are shoving with our current weapon

	void OnVomitedUpon( CTerrorPlayer *attacker, bool attackerExploded );	// a zombie has vomited on us
	void OnHitByVomitJar( CBaseCombatCharacter *pAttacker );			// player threw a vomit jar and the explosion hit us
	void ScriptHitWithVomit( void ) { OnVomitedUpon( NULL, false ); }
	virtual bool IsIT( void ) const;									// return true if player is "it" and very attractive to infected
	float GetTimeLeftAsIT( void ) const;						// return number of seconds that remain as "IT"
	float GetTimeSinceVomitedOn( void ) const;					// return number of seconds since we were hit by Boomer vomit/gore
	void OnITExpired( void );
	void SetVIPTarget( bool bVIPTarget );
	void SetGnomeHealTarget( bool bGnomeHealTarget );

	void OnMobSpawned( bool isITMob );

	void SetMobSpawnPlayer(CTerrorPlayer *spawner);				// Someone was directly responsible for our spawning
	CTerrorPlayer *GetMobSpawnPlayer(void);						// Who was directly responsible for our spawning

	void StartTug( CTerrorPlayer *victim );

	void StartDragging( CTerrorPlayer *toBeDragged );
	void StartGettingDraggedBy( CTerrorPlayer *dragger );

	void StopDragging( void );
	void StopBeingDragged( void );

	bool IsDraggingSomeone( void ) const;
	bool IsBeingDragged( void ) const;

	virtual float GetHealthBuffer( void ) const;				// return our pain-pill induced health buffer	
	void SetHealthBuffer( float value );						// set our pain-pill induced health buffer
	void AddHealthBuffer( float value, float maxHealth );

	float GetNoiseLevel( void ) const;							// return our noise level

	bool IsGoingToDie( void ) const;							// return true if we will die when pain pills wear off	
	bool IsOnFumes( void ) const;								// return true if we are limping
	void SetIsGoingToDie( bool setting );
	void SetLastIgnitionCause( int cause );
	int GetLastIgnitionCause( void );

	virtual void CreateNoise( float noiseLevel );				// Noise producing events call this to set how noisy we are right now
	void UpdateNoiseLevel( void );								// Think about if we need to fade our noise level yet.

	bool AddUpgrade( SurvivorUpgradeType upgrade );						// give Survivor the upgrade
	void RemoveUpgrade( SurvivorUpgradeType upgrade );
	void ScriptAddUpgrade( int upgrade ) { AddUpgrade( (SurvivorUpgradeType)upgrade ); }
	void ScriptRemoveUpgrade( int upgrade ) { RemoveUpgrade( (SurvivorUpgradeType)upgrade ); }

	void SetPreSpawnClass( ZombieClassType newClass );			// Used by the spawn manager before spawning
	virtual void SetClass( ZombieClassType newClass );			// Used when spawning, and by map transitions
	ZombieClassType GetClass( void ) const;						// what kind of zombie is this
	ZombieClassType GetZombieClass( void ) const;				// New function used by script, only returns the zombie type for zombie characters.
	virtual bool CanBeA( ZombieClassType type ) const;
	const char *GetClassString( void ) const;					// string name for the zombie class
	static ZombieClassType ClassifyZombie( CBaseEntity *them );	// return the type of zombie 'them' is, or NUM_ZOMBIE_CLASSES if not

	ZombieClassType GetDesiredClassForSpawn( void ) const;		// get what kind of zombie we want to be this next spawn
	float GetDesiredClassWaitDuration( void ) const;			// get duration we've waited for our desired class
	void OnDesiredClassChanged( void );
	bool IsClassOverLimit( int iClass );

	float GetTimeSinceWasClass( ZombieClassType zombieClass ) const;	// get duration since we've played as this type of zombie, (-1) for never
	int GetClassSpawnCount( ZombieClassType zombieClass ) const;
	int FindLeastPlayedZombieClass( bool bRespectClassLimits );

	float GetMinDeadDuration( void ) const;						// min dead wait time as a zombie
	float GetMaxDeadDuration( void ) const;						// max dead wait time as a zombie
	float GetAverageDeadDuration( void ) const;					// average dead wait time as a zombie
	float GetTotalDeadDuration( void ) const;					// total dead wait time as a zombie
	

	int GetkillsWhileIncapacitated( void ) const;				// total number of zombies killed while incapped
	PZStatsType GetCurrentStats( int type) const;
	
	ZombieClassStateType GetClassState( void ) const;			// Get the substate of our zombie mode
	void SetClassState( ZombieClassStateType state );			// and set the state of our zombieness
	void AbortZombie( void );									// replace this PZ with a bot
	bool DidAbort( void ) const;								// am I dead because I aborted?
	bool ShouldShowDeathMessage( void ) const;
	bool IsDominatedBySpecialInfected( void ) const;
	CTerrorPlayer *GetSpecialInfectedDominatingMe( void );
	void CullZombie( void );									// cull this zombie

	virtual void SetCharacter( SurvivorCharacterType character );	// Used when spawning, and by map transitions
	SurvivorCharacterType GetCharacter( void ) const;			// which survivor is this?
	static CTerrorPlayer *GetPlayerByCharacter( SurvivorCharacterType character );

	void InhibitCalm( float seconds );
	bool IsCalm( void ) const;
	bool CanCrawl( void ) const;
	bool IsCrawling( void ) const;
	bool IsIncapacitated( void ) const;							// Is the survivor incapacitated, on the brink of death?
	bool IsIncapacitatedOnGround( void ) const;					// Is the survivor incapacitated on the ground, rather than hanging?
	bool IsIncapacitatedRevivable( void ) const;				// Is the survivor incapacitated and able to be revived?
	bool IsIncapacitatedCause( CBaseEntity *them ) const;		// Is given entity the cause of our incapacitation
	CBaseEntity *GetIncapacitatedCause( void ) const;			// return entity that caused our incapacitation	
	float GetIncapacitatedDuration( void ) const;				// return how long we've been incapacitated
	virtual void OnRevived( void );								// Bring the survivor back from the brink of death
	bool IsBeingRevived( void ) const;							// Is someone reviving this Survivor right now?
	bool IsRevivingSomeone( void ) const;						// Are we reviving someone else?
	bool IsRevivingSpecificFriend( CTerrorPlayer *victim ) const;	// Are we reviving this Survivor?
	bool IsRevivingSelf( void ) const;							// Are we reviving this ourselves? (challenge mode only)
	CTerrorPlayer *GetReviveTarget( void ) const;				// The survivor we are reviving
	CTerrorPlayer *GetRevivingPlayer( void ) const;				// The survivor reviving us
	void StartReviving( CTerrorPlayer *reviveTarget );
	void OnRevivedByDefibrillator( CTerrorPlayer *pSavior, CSurvivorDeathModel *pDeathModel );	// The survivor was dead, and now is being shocked back to life
	void ScriptReviveByDefibrillator( void );

	virtual int	ObjectCaps( void );
	virtual UsePriorityType GetUsePriority( CBaseEntity *pActivator );

	virtual int DrawDebugTextOverlays( void );

	int GetFrustrationLevel( void ) const;						// How frustrated are we?
	void ResetFrustrationLevel( void );							// Reset down to not-frustrated-at-all

	virtual bool CanRecoverCurrentDrowningDamage( void ) const;

	void SetShoveForce( const Vector& force );					// Queue a force to be shoved by during our next gamemovement
	const Vector& GetShoveForce( void ) const { return m_shoveForce; }
	void RestrictAirMovement( bool val ) { m_airMovementRestricted = val; }
	bool IsAirMovementRestricted( void ) const { return m_airMovementRestricted; }

	CBaseAbility *GetCustomAbility( void ) { return m_customAbility.Get(); }
	const CBaseAbility *GetCustomAbility( void ) const { return m_customAbility.Get(); }
	bool IsCustomAbilityReadyToFire( void ) const;
	bool IsCustomAbilityActive( void ) const;

	void UpdateTimeWasClass( ZombieClassType type, float timestamp );

	int GetMissionReviveCount( void ) const;
	virtual void OnAwardEarned( AwardType type, CBaseEntity *subject = NULL );
	virtual void OnAwardLost( AwardType type );

	virtual void ScoreKilledZombie( ZombieClassType type );

	void OnHealthKitUsed( void );
	void OnPillsUsed( void );

	void OnAdrenalineUsed( float flDuration );
	void UpdateAdrenaline( void );
	bool IsAdrenalineActive( void ) const;
	void OnAdrenalineEnd( void );

	virtual bool WeaponHasInfiniteAmmo( CBaseCombatWeapon *pWeapon );

	float m_fLastGnomeHealTime;
	void UpdateHealingGnome( void );
	void UpdateDefibrillatorGetUp( void );

	void OnGameOver( void );	// Called when this mission is over for this player.  Changed teams, won or lost, disconnecting, etc...
	virtual void OnPursuedBy( INextBot * RESTRICT pPursuer ); // called every frame while pursued by a bot in DirectChase.

	bool IsInAnyCheckpoint( void ) const;		// return true if we are standing in a checkpoint
	bool HasDoneOnLeavingCheckpoint( void ) const { return m_hasDoneOnLeavingCheckpoint; }
	void OnLeavingCheckpoint( void );
	bool WasSpawnedAtCheckpoint( void ) const;	// Did we spawn at a checkpoint?  (As opposed to a rescue zone)
	bool WasSpawnedThisMission( void ) const; // Have we spawned yet this mission?  (As opposed to joined team, but haven' spawned yet.)

	bool IsOnASurvivorTeam( void ) const;	// TEAM_SURVIVOR or TEAM_L4D1_SURVIVOR

	CTerrorPlayer * GetBurningPlayer( void )
	{
		return m_burningPlayer;
	}

	int GetSpottedSpawnID( ZombieClassType zombieClass ) const;

	float GetMusicIntensity( void ) const;
	Music *GetMusic( void )									// soundtrack controller access method
	{
		return &m_music;
	}

	void	CheckForFirstSpawn( void );						// After we load, we'll check if we are new this mission

	const Vector &GetLastVelocity( void ) const;	// The velocity we had last PostThink

	int GetCreditsIndex( void ) const
	{
		return m_creditsIndex;
	}
	void SetCreditsIndex( int index )
	{
		m_creditsIndex = index;
	}

	int GetCurrentReviveCount( void );
	void SetCurrentReviveCount(int setting);

	bool IsOnThirdStrike( void ) const;
	void SetFirstManOut( bool bSet );

	// This passes the event to the client's and server's CPlayerAnimState.
	virtual void DoAnimationEvent( PlayerAnimEvent_t event, int nData = 0 );
	virtual int	SelectWeightedSequence ( Activity activity );

	Activity GetMainActivity( void ) const;
	bool IsExternalViewDesired( Activity activity ) const;		// will this activity push our view out behind us?
	bool IsMotionControlledXY( Activity activity ) const;		// will this activity drive our XY position
	bool IsMotionControlledZ( Activity activity ) const;		// will this activity drive our Z position

	// Anim replication - separate vars for specific layers to avoid sending the entire array of anim layers
	CNetworkVar( float, m_mainSequenceStartTime );

	CNetworkVar( int, m_grenadeLayerSequence );
	CNetworkVar( int, m_fireLayerSequence );
	CNetworkVar( int, m_flinchLayerSequence );
	CNetworkVar( int, m_fidgetLayerSequence );
	CNetworkVar( int, m_reloadLayerSequence );
	CNetworkVar( int, m_reloadAltLayerSequence );
	CNetworkVar( int, m_reloadLayerNumShells );

	CNetworkVar( float, m_grenadeLayerStartTime );
	CNetworkVar( float, m_fireLayerStartTime );
	CNetworkVar( float, m_flinchLayerStartTime );
	CNetworkVar( float, m_fidgetLayerStartTime );
	CNetworkVar( float, m_reloadLayerStartTime );
	CNetworkVar( float, m_reloadAltLayerStartTime );

	// @HOLDOUT_HACK: least invasive way to display build times.
	CNetworkVar( EHANDLE, m_hBuildableButtonUseEnt );
	void TraceForBuildableButtonUseEnt( void );

	int m_prevNetGestureActivity[GESTURE_SLOT_COUNT];
	int m_prevNetGestureStartTime[GESTURE_SLOT_COUNT];
	CNetworkArray( int, m_NetGestureSequence, GESTURE_SLOT_COUNT ); 
	CNetworkArray( Activity, m_NetGestureActivity, GESTURE_SLOT_COUNT ); 
	CNetworkArray( float,    m_NetGestureStartTime, GESTURE_SLOT_COUNT );

	CNetworkVar( float, m_fServerAnimStartTime );

	void UpdateRangeCull( void );

	void OnEditDestroyNotify( CNavArea *deadArea );				// invoked when given area has just been deleted from the mesh in edit mode

	virtual unsigned int PlayerSolidMask( bool brushOnly = false ) const;	// returns the solid mask for the given player, so bots can have a more-restrictive set

	CPropMountedGun *GetMountedGun( void ) const;		// L4D2 50cal
	CBaseMountedWeapon *GetMountedWeapon( void ) const; // general purpose mounted weapon (50 cal and mini gun are derived from this)

	const Vector &GetDeathPosition( void ) const { return m_deathPos; }

	bool IsActionBeingPerformedOnMe( TerrorPlayerUseAction action = USE_ACTION_NONE ) const;		// default param means "is performing any type of action"
	bool IsPerformingAction( TerrorPlayerUseAction action = USE_ACTION_NONE ) const;
	bool IsPerformingActionOnSelf( TerrorPlayerUseAction action = USE_ACTION_NONE ) const;
	bool IsPerformingActionOnSomeoneElse( TerrorPlayerUseAction action = USE_ACTION_NONE ) const;

	TerrorPlayerUseAction GetCurrentUseAction( void ) const;

	void StartUseAction( TerrorPlayerUseAction action, CBaseEntity *target, float flDuration, bool bShowProgressBar = true );
	void ModifyUseActionProgress( const float flProgress, const float flDuration );
	void StopUseActions( void );
	void ResetActionProgress( void );
	void DoUseActionAnimationEvents( TerrorPlayerUseAction action, CBaseEntity *target );

	CBaseEntity *GetEntityIAmPerformingActionOn( void ) const;
	CTerrorPlayer *GetPlayerPerformingActionOnMe( void ) const;

	inline void IncrementDamageToTank( int amt ) { m_checkpointDamageToTank += amt; }
	inline void IncrementDamageToWitch( int amt ) { m_checkpointDamageToWitch += amt; }
	inline void IncrementRoundsFired( int amt ) { m_checkpointRoundsFired += amt; }
	inline void IncrementRoundsHit( int amt ) { m_checkpointRoundsHit += amt; }
	inline void IncrementHeadshots( int amt ) { m_checkpointHeadshots += amt; }
	inline void IncrementMolotovsUsed( void ) { ++m_checkpointMolotovsUsed; }
	inline void IncrementPipebombsUsed( void ) { ++m_checkpointPipebombsUsed; }
	inline void IncrementBoomerBilesUsed( void ) { ++m_checkpointBoomerBilesUsed; }
	inline void IncrementAdrenalinesUsed( void ) { ++m_checkpointAdrenalinesUsed; }
	inline void IncrementDefibrillatorsUsed( void ) { ++m_checkpointDefibrillatorsUsed; }
	inline void IncrementMeleeKills( void ) { ++m_checkpointMeleeKills; }
	inline void IncrementPZIncaps()					{ m_checkpointPZIncaps++; }
	inline void IncrementPZTankDamage( int amt )	{ m_checkpointPZTankDamage += amt; }
	inline void IncrementPZHunterDamage( int amt )	{ m_checkpointPZHunterDamage += amt; }
	inline void IncrementPZSmokerDamage( int amt )	{ m_checkpointPZSmokerDamage += amt; }
	inline void IncrementPZBoomerDamage( int amt )	{ m_checkpointPZBoomerDamage += amt; }
	inline void IncrementPZJockeyDamage( int amt )	{ m_checkpointPZJockeyDamage += amt; }
	inline void IncrementPZSpitterDamage( int amt )	{ m_checkpointPZSpitterDamage += amt; }
	inline void IncrementPZChargerDamage( int amt )	{ m_checkpointPZChargerDamage += amt; }
	inline void IncrementPZKills()					{ m_checkpointPZKills++; }
	inline void IncrementPZPounces()				{ m_checkpointPZPounces++; }
	inline void IncrementPZPushes()					{ m_checkpointPZPushes++; }
	inline void IncrementPZTankPunches()			{ m_checkpointPZTankPunches++; }
	inline void IncrementPZTankThrows()				{ m_checkpointPZTankThrows++; }
	inline void IncrementPZHung()					{ m_checkpointPZHung++; }
	inline void IncrementPZPulled()					{ m_checkpointPZPulled++; }
	inline void IncrementPZBombed()					{ m_checkpointPZBombed++; }
	inline void IncrementPZVomited()				{ m_checkpointPZVomited++; }

	inline void CheckForHighestDamagePounce( int iPounceDamage )	{ m_checkpointPZHighestDmgPounce = MAX( iPounceDamage, m_checkpointPZHighestDmgPounce ); }
	inline void CheckForLongestSmokerGrab( int iGrabTime )			{ m_checkpointPZLongestSmokerGrab = MAX( iGrabTime, m_checkpointPZLongestSmokerGrab ); }
	inline void CheckForLongestJockeyRide( int iRideTime )			{ m_checkpointPZLongestJockeyRide = MAX( iRideTime, m_checkpointPZLongestJockeyRide ); }
	inline void IncrementPZCharges()								{ m_checkpointPZNumChargeVictims++; }

	void	SetVersusTeam( int iTeam ) { m_iVersusTeam = iTeam; }

	void ShowTransitionStats( void );
	void ShowBlurFade( void );

	void MatchMakingSafeGuard( void );

	bool IsSkippingOuttro( void ) { return m_bSkippingOuttro; }

	EPZEndGamePanelVote GetPZEndGameVote() const { return m_PZEndGameVote; }

	// ID Used to match player reports with players
	void SetPlayerReportID( unsigned int id );
	unsigned int  GetPlayerReportID( void );

	void SetLookatPlayer( CTerrorPlayer *pPlayer ) { m_lookatPlayer = pPlayer; };		// for making eye contact by aiming eyes, client-side

	//designed to put boss zombies in a displayable state during commentary
	void InputSetCommentaryStatueMode( inputdata_t &inputdata );
	void MarkForRelocation( void )	{ m_bBeingRelocated = true; }
	void SetRelocationHealth( int iHealth ) { m_iRelocatedHealth = iHealth; }
	void SetRelocationAbilityTime( float flTime ) { m_flRelocatedAbilityTime = flTime; }

	// Falling damage suppression
	void InputIgnoreFallDamage( inputdata_t &inputdata );
	void InputIgnoreFallDamageWithoutReset( inputdata_t &inputdata );

	// Ledge hang suppression
	void InputEnableLedgeHang( inputdata_t &inputdata );
	void InputDisableLedgeHang( inputdata_t &inputdata );

	virtual bool IsAbleToAutoCenterOnLadders( void ) const;

	void MarkAsNotSpectating();
	float GetSpectatingKickTime() const;

#if !defined(NO_STEAM)
	STEAM_GAMESERVER_CALLBACK( CTerrorPlayer, OnGSClientAchievementStatusResponse, GSClientAchievementStatus_t, m_CallbackGSClientAchievementStatusResponse );
#endif

	bool IsUsingMountedGun( void ) const
	{
		return m_usingMountedGun;
	}
	bool IsUsingMountedWeapon( void ) const
	{
		return m_usingMountedWeapon;
	}

	void SetWasPresentAtSurvivalStart( bool bWasPresent )
	{
		m_bWasPresentAtSurvivalStart = bWasPresent;
	}

	int GetSpecialSlot() const { return m_iSpecialSlot; }
	void SetSpecialSlot( int specialSlot ) { m_iSpecialSlot = specialSlot; }

	int GetSurvivorSlot();

	bool IsBeingCulled() const { return gm_bBeingCulled; }

	void BloodyHands_Increment( void );
	void BloodyHands_SetToMax( void );

protected:
	void OnZombieStateNormal( void );							// Stuff to do when we stop being alert
	void OnZombieStateAlert( void );							// Stuff to do when we become alert
	void OnZombieStateEngaged( void );							// And stuff to do when we become engaged

	void OnFirstSpawnForMission( void );					// Called the first time we spawn in a new mission.

private:
	CNetworkVar( CHandle< CBaseEntity >, m_useActionTarget );		// Player who I am performing an action on
	CNetworkVar( CTerrorPlayerHandle, m_useActionOwner );		// Player who is performing an action on me
	CNetworkVar( int, m_iCurrentUseAction );

	void EmitTrackedSound( const char *sound, float duration = 0 );	// emit a sound, and track it for later StopSound
	void TrackSound( const char *sound );							// track an already-emitted sound for StopSound limiting
	void StopTrackedSound( const char *sound );						// emit a StopSound for the sound, only if it's already playing
	struct TrackedSoundType
	{
		string_t soundName;
		float endTime;	// 0 for looping sounds, N for the max duration we care about for non-looping sounds
		bool operator==( const TrackedSoundType &other ) const;
	};
	CUtlVector< TrackedSoundType > m_trackedSounds;

	CNetworkVar( float, m_burnPercent );
	CNetworkVar( float, m_bbqPercent );

	CNetworkVar( CTerrorPlayerHandle, m_vocalizationSubject );
	CNetworkVarEmbedded( CountdownTimer, m_vocalizationSubjectTimer );

	CountdownTimer m_nameChangeTimer;						// Throttle name change rate

	CountdownTimer m_emotionTimer;							// tracks when the emotion will be set to Neutral

	bool m_isMainActivityLooping;

	int m_queuedBloodSplatters;
	int m_queuedMeleeSlashBloodSplatters;
	int m_queuedMeleeClubBloodSplatters;
	int m_queuedMudSplatters;

	CNetworkVar( SurvivorCharacterType, m_survivorCharacter );
	CNetworkVar( ZombieClassType, m_zombieClass );
	int m_spawnID;												// Unique ID for a given spawn as a special zombie
	ZombieClassType m_randomizedClass;							// If we desire random, each time we die we pick a new class to try to spawn as

	EHANDLE	m_hLastUsedEntity;

	//--------------------------------------------------------------------------------------------------------
	// Functions called from PostThink
	// Definitions in TerrorPlayerThinks.cpp .
	// Please don't make these functions virtual.
	void UpdatePendingDeafenEffects( void );
	void UpdateSpitterVictimStatus( void );
	void UpdateStagger( void );
	void UpdatePounce( void );
	void UpdateLeap( void );
	void UpdatePound( void );
	void UpdateDraggingSomeone( void );
	void UpdateBeingDragged( void );
	void UpdateCarryingSomeone( void );
	void UpdateCrawling( void );
	void UpdateSoundPropagation( void );					// emit OnSound() events into NextBot framework 
	void UpdateBloodSpatters( void );					
	void UpdateBeingOnFire( void );	
	void UpdateWeaponEquipage( void );
	void UpdateSpeechFriendlyFire( void ); // say a friendly fire line if appropriate
	void UpdateSpeechIdle( void ); // idle speech if appropriate
	bool UpdateSpeechRemarkUponWorld( void ); // say something about the world if appropriate; in place of idle. Returns true if a remark was made.
	void UpdateTrackingWhoPushedMeOffALedge( void );
	void UpdateFallingFromLedge( void ); // Also credits hanging smokers if appropriate.
	void UpdateHangingSomeone( void );
	void UpdateHangingFromTongue( void );
	void UpdateIncapacitatedAndRevival( void );
	bool UpdateCalmAnimState( void ); // has side effects
	void UpdateImpendingCull( void ); 
	void UpdateRunningSneakingExertionTimers( void );
	void UpdateSurvivorRespiration( void ); // coughing and choking
	void UpdateSurvivorDebugDraws( void );
	bool UpdateZombieBoomerFallNoise( void ); // Boomers make a distinctive noise when falling. Returns isAFallingBoomer. (side-effects)
	void UpdateZombieFrustration( void ); // tank frust
	void UpdateZombieIncapacitation( void ); 
	void UpdateZombieDebugDraws( void ); 
	void UpdateSpectatorWantsToPlay( void ); 
	void UpdateGameEventsForBeingIT( void );
	void UpdateAirMovementResponsibility( void ); // sets m_wasInAir and calls SetResponsibleForAirMovement
	void UpdateTankEffects( void );
	void UpdateCommonDPSMeter( void );

	Color GetDebugColorForSurvivor( SurvivorCharacterType character, int &r, int &g, int &b );

	void SetBecomeGhostAt( float flBecomeGhostAt );

	bool TestWallIntersection( int attachmentIndex );
	CountdownTimer m_tankEffectTimer;

	//--------------------------------------------------------------------------------------------------------
	// PZ Spawn Mode

	// Scrimmage Line for entering Spawn Mode
	float m_lineOfScrimmageFlow;
	float m_initialLineOfScrimmageFlow;
	CNetworkVector( m_lineOfScrimmagePos );
	CNetworkQAngle( m_lineOfScrimmageAngle );
	float m_rearLineOfScrimmageFlow;
	float m_initialRearLineOfScrimmageFlow;
	CNetworkVector( m_rearLineOfScrimmagePos );
	CNetworkQAngle( m_rearLineOfScrimmageAngle );
	void UpdateYardLines( float survivorFlow );

	float m_flBecomeGhostAt;	// Time at which this player will become a ghost

	// Scrimmage Sphere for entering Spawn Mode
	CNetworkVector( m_scrimmageSphereCenter );
	CNetworkVar( float, m_scrimmageSphereInitialRadius );
	Vector GetSurvivorFlowCenter();
	void ResizeScrimmageSphere( void );
	float GetScrimmageSphereRadius( void ) const;
	const Vector &GetScrimmageSphereCenter( void ) const;

	ScrimmageType GetScrimmageType( void ) const;
	CNetworkVar( ScrimmageType, m_scrimmageType );
	CNetworkVar( float, m_scrimmageStartTime );
	CNetworkVar( float, m_survivorsLineOfScrimmageDistance );

	CountdownTimer m_lineOfScrimmageTimer;						// timer for creeping scrimmage lines in toward the survivors
	void DecayLineOfScrimmage( void );

	#define NUM_YARD_LINES 5
	CNetworkArray( Vector, m_yardLinePos, NUM_YARD_LINES );
	CNetworkArray( QAngle, m_yardLineAngles, NUM_YARD_LINES );

	bool m_survivorsCrossedLineOfScrimmage;
	CNetworkVar( bool, m_isGhost );
	CNetworkVar( int, m_ghostSpawnState );
	CNetworkVar( int, m_ghostSpawnClockMaxDelay );
	CNetworkVar( int, m_ghostSpawnClockCurrentDelay );
	CountdownTimer m_ghostStateThrottleTimer;
	CountdownTimer m_ghostAISpawnDelayTimer;					// so AI PZ's don't all spawn in at the same moment
	bool m_ghostOkForFinaleWave;
	bool m_ghostCanSpawnBeforeSurvivorsLeaveSafety;
	bool m_ghostSawSurvivorsOutsideFinaleArea;
	float m_currentGhostMaterializationTime;
	float m_nextGhostMaterializationTime;
	void MaterializeFromGhost( void );

	CNetworkVar( float, m_flNextShoveTime );
	CNetworkVar( int, m_iShovePenalty );

	CNetworkVar( bool, m_isInMissionStartArea );

	// Having your spawn position chosen for you as a PZ
	CountdownTimer m_pzRespawnTimer;							// throttles how often we check for a spawn position

	float m_classTimestamp[ NUM_ZOMBIE_CLASSES ];				// timestamp when last we played as class
	CNetworkArray( int, m_classSpawnCount, NUM_ZOMBIE_CLASSES );// running count of how many times this player spawned as each zombie class
	
	void ResetClassSpawnSystem( void );

	const char *GetSurvivorModelName( SurvivorCharacterType character );
	SurvivorCharacterType ChooseSurvivorCharacter( SurvivorCharacterType character ) const;		// Picks a survivor model and returns its' index in SurvivorModels[]

	KeyValues *m_clientSettings;								// Track current values of FCVAR_USERINFO vars so we can tell which one(s) changed in a ClientSettingsChanged update

	Vector m_deathPos;
	float m_timeOfDeath;

	float m_minDeadDuration;
	CNetworkVar( float, m_maxDeadDuration );
	CNetworkVar( float, m_totalDeadDuration );
	int m_deadCount;
	float m_farthestSurvivorFlowAtDeath;

	CHandle< CTerrorPlayer > m_tugTarget;							// Player that I'm tugging

	CNetworkVar( CTerrorPlayerHandle, m_dragTarget );				// Player I am dragging
	CHandle< CTerrorPlayer > m_dragOwner;	// Player dragging me

	CUtlLinkedList< Vector > m_dragPath;	// Mimics the dragger's path
	Vector m_dragOwnerLastPosition;

	void OnIncapacitatedAsSurvivor( const CTakeDamageInfo& info );
	void OnIncapacitatedAsTank( const CTakeDamageInfo& info );
	bool StartSurvivorDeathAnim( const CTakeDamageInfo &info );
	void MakeIncapacitatedEventFromInfo( const CTakeDamageInfo& info, bool startOfProcess = false );
	bool IsPlayingDeathAnim( void ) const;

#define STOP_REVIVING_SOUND true
	void StopBeingRevived( bool stopSound = false );
	void StopRevivingSomeone( bool stopSound = false );
	CNetworkVar( bool, m_isIncapacitated );						// Is the survivor incapacitated, on the brink of death?
	int m_killsWhileIncapacitated;								// Zombie kills we've gotten while being incapacitated the current time
	CountdownTimer m_incapacitatedDecayTimer;					// Health is an int, so we can't drain too frequently, or the damage will round to zero
	CHandle< CBaseEntity > m_incapacitatedCause;				// The thing that incapacitated us
	IntervalTimer m_incapacitatedTimer;							// How long have we been incapacitated
	CountdownTimer m_selfReviveTimer;

	CTakeDamageInfo m_deathDamageInfo;							// death damage info saved during death anims
	KeyValues *m_populatedDeathEvent;

	CNetworkVar( CTerrorPlayerHandle, m_reviveOwner );			// Survivor who is reviving me
	CNetworkVar( CTerrorPlayerHandle, m_reviveTarget );			// Survivor who I am reviving
	CountdownTimer m_reviveTimer;								// How long I have been reviving someone
	Vector m_reviveInitialForward;								// Initial forward vector of our reviver
	Vector m_reviveOrigin;										// Initial origin of our reviver
	int m_reviveKey;											// Holds key used to start revive (IN_ATTACK and IN_USE can both be used)

	CNetworkVar( int, m_currentReviveCount );					// How many times we've been revived since the last spawn or real heal
	CNetworkVar( bool, m_bIsOnThirdStrike );					// Are we on third strike?
	CNetworkVar( bool, m_bIsFirstManOut );						// Winner of the first man out challenge
	int m_missionReviveCount;									// How many times I've been revived this whole game
	CountdownTimer m_invulnerabilityTimer;						// Timer for temp invulnerability after revive, etc
	CNetworkVarEmbedded( CountdownTimer, m_noAvoidanceTimer );	// Timer for shutting off player avoidance

	CNetworkVar( bool, m_isCalm );								// Used for lowered weapon anims
	CountdownTimer m_calmInhibit;

	CNetworkVar( ZombieClassStateType, m_zombieState );			// What state we are in for the more complex zombies.
	CountdownTimer m_zombieStateUpdateTimer;					// Controls how often we update state.
	IntervalTimer m_zombieStateTime;							// How long we've been in the current state.

	CountdownTimer	m_heroismTimer;								// If this timer is running, a survivorbot will be more daring (sjb:bots)

	SurvivorCharacterType m_desiredCharacter;					// the character we wish to occupy, used on initial join and across level transition

	mutable CountdownTimer m_zombieSightingTimer;
	mutable CountdownTimer m_enemySightingTimer;
	IntervalTimer m_runTimer;									// how long have we been continuously running
	CountdownTimer m_runExertionTimer;							// deal damage if this elapses
	bool m_isSneaking;											// are we being sneaky and walking
	Intensity m_intensity;										// emotional intensity tracker
	CNetworkVar( int, m_clientIntensity );						// quantized intensity, for transmitting to client

	CNetworkVar( bool, m_isAutoCrouchEnabled );
	CNetworkVarEmbedded( IntervalTimer, m_autoCrouchTimer );	// How long since we wanted to auto-crouch

	mutable CountdownTimer m_survivorSightingTimer;				// throttle updates to which friends we can see
	IntervalTimer m_visibleSurvivorTimer[ NUM_SURVIVOR_CHARACTERS_INCL_L4D1 ];	// tracks how long we've been able to see each friend
	bool m_deadSurvivorSeen[ NUM_SURVIVOR_CHARACTERS ];			// tracks whether we've commented on seeing a dead friend
	mutable IntervalTimer m_orphanTimer;						// how long we have been out of sight of all of our teammates

	bool m_isCoughing;
	CountdownTimer m_coughTimer;

	// Current life stats ----------------------------------------
	PZStatsType m_currentStats[NUM_SURVIVOR_CHARACTERS+1];		// Per survivor, and NUM_SURVIVOR_CHARACTERS_INCL_L4D1 is total (for convenience)
	void ShowCurrentLifeStats( void );

	int m_survivorKills;										// number of survivor kills we got as a zombie
	CNetworkVar( int, m_checkpointSurvivorDamage );				// damage we've done to survivors this map
	CNetworkVar( int, m_missionSurvivorDamage );				// damage we've done to survivors across the entire mission
	CNetworkVar( int, m_tankTickets );							// number of chances we have to get in on the next tank spawn

	CountdownTimer m_breatheTimer;
	CountdownTimer m_vocalizeTimer;
	CountdownTimer m_vocalizePainTimer;
	
	float m_fNextIdleVocalizeTime; // Not a CoundownTimer because it doesn't need to be networked
	static float sm_fNextRemarkPollTime; // each character only polls for TLK_REMARK once per second or so; 
	static SurvivorCharacterType sm_nNextRemarkPollCharacter; // also, we round-robin between characters so that their remarks are distributed across the second
	SpeechPriorityType m_speechPriority;
	SpeechPriorityType m_attemptedSpeechPriority;

	typedef CHandle< CBaseAbility > CBaseAbilityHandle;
	CNetworkVar( CBaseAbilityHandle, m_customAbility );			// An ability granted on a per class basis ties to the right mouse button

	int m_score;												// our current score

	IntervalTimer m_outsideActiveSetTimer;

	float m_lastSpawnTime[ MAX_NAV_TEAMS ];						// timestamp of last time we spawned in given team
	bool m_hasSpawned[ MAX_NAV_TEAMS ];
	TerrorNavArea *m_spawnArea;									// the area we last spawned into
	Vector m_spawnPos;

	NavAreaVector m_activeSet;									// the set of nav areas actively populated with enemies near us
	CNavArea *m_pEnteredArea, *m_pLeftArea;
	IntervalTimer m_enteredNavAreaTimer;						// time since we've been in the current nav area
	float m_exposedArea;										// the square-unit-area that was un-cleared when we entered our nav area

	Vocalizer *m_vocalizer;										// for emitting vocalizations


	IntervalTimer m_visibleToThreatTimer;
	IntervalTimer m_threatSeenTimer;
	IntervalTimer m_threatInLOSTimer;
	float m_threatDot;
	float m_threatRange;
	CUtlVector< CBaseCombatCharacterHandle > m_threats;
	CNetworkVar( bool, m_hasVisibleThreats );
	IntervalTimer m_lastFiredWeaponTimer;
	float m_previousFiredWeaponTime;
	IntervalTimer m_lastFiredWeaponAtEnemyTimer;
	IntervalTimer m_lastMeleeTimer;
	IntervalTimer m_lastInjuredTimer;
	IntervalTimer m_lastBurnTimer;
	float m_previousInjuredTime;								// The time before m_lastInjuredTimer that we were injured.  So we can know Previous, even past the point in the code that records damage right now as being the Last.
	IntervalTimer m_lastInjuredByEnemyTimer;

	void UpdateStillTimer( void );
	IntervalTimer m_stillMovementTimer;							// if started, holds the duration this player has been holding still
	IntervalTimer m_stillVisionTimer;							// And if started, the time their vision has been still
	QAngle m_eyeVel;											// eye angular velocities
	QAngle m_eyeAccel;											// eye angular accelerations
	QAngle m_eyePriorAngles;									// last frame's eye angles
	float m_eyeTimestamp;										// timestamp of last update, using accumulated frametimes
	mutable QAngle m_actualEyeAngles;							// intermediate for ActualEyeAngles() - DO NOT USE DIRECTLY
	mutable Vector m_actualEyePosition;							// intermediate for ActualEyePosition() - DO NOT USE DIRECTLY

	CountdownTimer m_pushedTimer;
	CHandle< CBaseCombatCharacter > m_pusher;					// actor that pushed us
	CountdownTimer m_suppressAssistsTimer;						// Time that we should ignore pushingPlayer, because we don't want to credit coninuous damage as many hits

	CNetworkVarEmbedded( CountdownTimer, m_staggerTimer );
	CNetworkVector( m_staggerStart );
	CNetworkVector( m_staggerDir );
	CNetworkVar( float, m_staggerDist );

	int m_iQueuedStaggerType;

	CNetworkVarEmbedded( CountdownTimer, m_tugTimer );
	CNetworkVector( m_tugStart );
	CNetworkVector( m_tugDir );
	CNetworkVar( float, m_tugDist );

	CountdownTimer m_vomitTimer;
	CHandle< CTerrorPlayer > m_vomitingPlayer;					// player that vomited upon us
	bool m_bAttackerExploded;

	CNetworkVarEmbedded( CountdownTimer, m_itTimer);			// if not elapsed, player is "it" and very attractive to infected
	CHandle< CTerrorPlayer > m_itSource;						// player that made us IT
	bool m_wasIt;												// Player was it last update.  Used to edge trigger IT events.
	bool m_bVIPTarget;
	bool m_bGnomeHealTarget;

	//--------------------------------------------------------------------------------------------------------
	// Adrenaline
	CountdownTimer m_adrenalineTimer;
	CNetworkVar( bool, m_bAdrenalineActive );

	CountdownTimer m_coughCloudTimer;
	CHandle< CTerrorPlayer > m_coughCloudPlayer;				// player that made us cough

	CountdownTimer m_pulledTimer;
	CHandle< CTerrorPlayer > m_recentPullingPlayer;				// player that pulled us recently

	CountdownTimer m_airTravelTimer;
	CHandle< CBaseCombatCharacter > m_airTravelPlayer;			// actor responsible for us flying through air

	CHandle< CTerrorPlayer > m_mobSpawningPlayer;				// The person responsible for spawning us.

	CHandle< CTerrorPlayer > m_burningPlayer;					// The person responsible for igniting us

	CountdownTimer m_thrownTimer;								// HACK: time we were last dealt throwing damage
	EHANDLE m_thrownEntity;										// HACK: entity that last dealt throwing damage to us

	CNetworkVar( bool, m_isCulling );							// if true, this player is being culled
	CNetworkVar( bool, m_isRelocating );						// if true, this player has decided to be moved closer
	CountdownTimer m_cullTimer;									// when time is up, player is culled

	CNetworkVarEmbedded( CountdownTimer, m_stunTimer );
	CountdownTimer m_stunImmunityTimer;							// while counting down, can't be stunned

	CNetworkVar( bool, m_holdingObject );						// client needs to know if we're holding an object

	CNetworkVar( float, m_healthBuffer );						// our pain-pill induced health buffer
	CNetworkVar( float, m_healthBufferTime );					// time the buffer was last set
	int m_healthBufferEventTick;
	CNetworkVar( bool, m_isGoingToDie );						// if true, player dies when health buffer reaches zero
	int m_lastIgnitionCause;									// how were we last set on fire (DMG_BURN or DMG_BULLET)

	CNetworkVar( float, m_noiseLevel );							// A measure of how noisy we are, that fades over time.
	CNetworkVar( int, m_noiseLevelLatch );						// latch of the last time we made noise

	CNetworkVar( int, m_iBloodyHandsLevel );					// level from 0 to 10 of how bloody we are

	float m_noiseLevelTime;										// time the noise level was last set

	CountdownTimer m_deafenTimer;
	int m_deafenAmount;

	CountdownTimer m_reloadSoundTimer;
	bool m_reloadVocalized;

	SurvivorCharacterType m_friendlyFireAttacker;
	CountdownTimer m_friendlyFireDelayTimer;
	CountdownTimer m_painSurpressionTimer;
	int m_friendlyFireDamageType;
	char m_friendlyFireWeaponName[32];

	bool m_isTransitioned;
	bool m_didAbort;
	bool m_surpressDeathMessage;

	bool m_hasUsedFlashlight;

	int m_cTeamSwitches;

	int m_shoveMaxCount;
	CUtlVector< float > m_shoveTimes;							// tracks the most recent times we've been shoved by a survivor
	CNetworkVector( m_shoveForce );
	CNetworkVar( bool, m_airMovementRestricted );
	CNetworkVar(EHANDLE, m_positionEntity);						// The entity we have bound our position to.
	CNetworkVar( bool, m_bSurvivorPositionHidingWeapons );

	CNetworkVar( EHANDLE, m_pushEntity );						// The entity we are pushing/pulling
	CNetworkVar( float, m_pushDistance );						// Our ideal distance from the entity we're pushing

	IntervalTimer m_useEntityTimer;
	CNetworkVar( bool, m_usingMountedGun );
	CNetworkVar( bool, m_usingMountedWeapon );

	CNetworkVar(CTerrorPlayerHandle, m_tongueVictim);			// Player we have grabed with tongue.
	CNetworkVar(CTerrorPlayerHandle, m_tongueOwner);			// Player with the tongue that has grabbed us.
	CNetworkVarEmbedded(IntervalTimer, m_tongueVictimTimer);	// Counts up the time we have been tongued
	CNetworkVector( m_initialTonguePullDir );					///Direction to tongue owner when initially grabbed by tongue
	CNetworkVar( bool, m_isHangingFromTongue);					// We are being hung by a tongue
	CNetworkVar( bool, m_reachedTongueOwner );					// We were dragged all the way to the attacker
	int m_chokingType;											// If we are HangingFromTongue, how was/is it done?  Bitmask, so can be both ways at once.
	CNetworkVar( bool, m_isProneTongueDrag );					// We are being dragged by a tongue at a flat enough angle to pull us prone
	CountdownTimer m_chokeTimer;								// The interval that we take choking damage
	IntervalTimer m_chokeDurationTimer;
	bool m_hasDonePullSounds;									// Edge triggered pull sounds controlled by this
	bool m_hasDoneStrainSounds;									// Edge triggered strain sounds controlled by this
	CountdownTimer m_tongueDragDamageTimer;						// Damage given while being dragged but not yet hanged or reached the smoker			

	float m_lastTimeAlive;

	CNetworkArray( int, m_checkpointAwardCounts, AWARD_TYPE_COUNT);		// How many of each award I've earned
	CNetworkArray( int, m_missionAwardCounts, AWARD_TYPE_COUNT);		// How many of each award I've earned

	CNetworkArray( int, m_checkpointZombieKills, NUM_ZOMBIE_CLASSES );	// The networked per-zombie score so all clients can have it.
	CNetworkArray( int, m_missionZombieKills, NUM_ZOMBIE_CLASSES );	// The networked per-zombie score so all clients can have it.

	// Track health item usage for ReportScreen to display
	CNetworkVar( int, m_checkpointMedkitsUsed );
	CNetworkVar( int, m_checkpointPillsUsed );
	CNetworkVar( int, m_missionMedkitsUsed );
	CNetworkVar( int, m_missionPillsUsed );
	CNetworkVar( int, m_checkpointMolotovsUsed );
	CNetworkVar( int, m_missionMolotovsUsed );
	CNetworkVar( int, m_checkpointPipebombsUsed );
	CNetworkVar( int, m_missionPipebombsUsed );
	CNetworkVar( int, m_checkpointBoomerBilesUsed );
	CNetworkVar( int, m_missionBoomerBilesUsed );
	CNetworkVar( int, m_checkpointAdrenalinesUsed );
	CNetworkVar( int, m_missionAdrenalinesUsed );
	CNetworkVar( int, m_checkpointDefibrillatorsUsed );
	CNetworkVar( int, m_missionDefibrillatorsUsed );
	CNetworkVar( int, m_checkpointDamageTaken );
	CNetworkVar( int, m_missionDamageTaken );
	CNetworkVar( int, m_checkpointReviveOtherCount );
	CNetworkVar( int, m_missionReviveOtherCount );
	CNetworkVar( int, m_checkpointFirstAidShared );
	CNetworkVar( int, m_missionFirstAidShared );
	CNetworkVar( int, m_checkpointIncaps );	
	CNetworkVar( int, m_missionIncaps );	
	CNetworkVar( int, m_checkpointDamageToTank );
	CNetworkVar( int, m_checkpointDamageToWitch );
	CNetworkVar( int, m_checkpointAccuracy );
	CNetworkVar( int, m_checkpointHeadshots );
	CNetworkVar( int, m_checkpointHeadshotAccuracy );
	CNetworkVar( int, m_missionHeadshotAccuracy );
	CNetworkVar( int, m_missionAccuracy );
	CNetworkVar( int, m_checkpointDeaths );
	CNetworkVar( int, m_missionDeaths );
	CNetworkVar( int, m_checkpointMeleeKills );
	CNetworkVar( int, m_missionMeleeKills );	
	int m_checkpointRoundsFired;
	int m_checkpointRoundsHit;

	CNetworkVar( int, m_checkpointPZIncaps );
	CNetworkVar( int, m_checkpointPZTankDamage );
	CNetworkVar( int, m_checkpointPZHunterDamage );
	CNetworkVar( int, m_checkpointPZSmokerDamage );
	CNetworkVar( int, m_checkpointPZBoomerDamage );
	CNetworkVar( int, m_checkpointPZJockeyDamage );
	CNetworkVar( int, m_checkpointPZSpitterDamage );
	CNetworkVar( int, m_checkpointPZChargerDamage );
	CNetworkVar( int, m_checkpointPZKills );
	CNetworkVar( int, m_checkpointPZPounces );
	CNetworkVar( int, m_checkpointPZPushes );
	CNetworkVar( int, m_checkpointPZTankPunches );
	CNetworkVar( int, m_checkpointPZTankThrows );
	CNetworkVar( int, m_checkpointPZHung );
	CNetworkVar( int, m_checkpointPZPulled );
	CNetworkVar( int, m_checkpointPZBombed );
	CNetworkVar( int, m_checkpointPZVomited );

	CNetworkVar( int, m_checkpointPZHighestDmgPounce );
	CNetworkVar( int, m_checkpointPZLongestSmokerGrab );
	CNetworkVar( int, m_checkpointPZLongestJockeyRide );
	CNetworkVar( int, m_checkpointPZNumChargeVictims );

	CNetworkVar( float, m_jumpSupressedUntil );				// Time that we cannot jump until

	bool m_hasDoneOnLeavingCheckpoint;	// So the Director can edge-call the leaving of the checkpoint event

	int m_preIncapacitatedHealth;
	int m_preIncapacitatedHealthBuffer;
	bool m_hasHangPos;
	CNetworkVar( bool, m_isHangingFromLedge );				// are we hanging from a ledge?
	CNetworkVar( bool, m_isFallingFromLedge );				// are we falling to our death after letting go?
	CNetworkVarEmbedded( IntervalTimer, m_hangTimer );		// how long we have been hanging
	CNetworkVector( m_hangAirPos );							// position we were at when we decided to grab a ledge
	CNetworkVector( m_hangPos );							// where we are hanging onto the ledge
	CNetworkVector( m_hangStandPos );						// where we'll be if we get pulled up from the ledge
	CNetworkVector( m_hangNormal );							// surface normal that we're hanging against
	bool m_canLetGoOfLedge;									// are we allowed to let go from the ledge?
	Vector m_fallPos;										// m_hangPos can be embedded in a solid if the ledge is diagonal.  This is where we can fall from.
	Vector m_landingPos;									// where we thought we'd hit if we hadn't grabbed
	EHANDLE m_grabbedEntity;
	Vector m_grabbedEntityOrigin;
	QAngle m_grabbedEntityAngles;
	TerrorNavArea *m_grabArea;								// Nav area where I will be pulled up from ledge to (in case we revive into solid)
	CountdownTimer m_ledgeHangGroundCheckTimer;

	void ResetLightingOrigin( void );
	bool m_hasIncapBloodPool;

	CNetworkVar( int, m_frustration );
	CountdownTimer m_frustrationTimer;

	int m_missionIDSpawnedOn;								// The Director's mission ID that we have spawned on.  The first time we spawn in a new mission, we have some upkeep to do.
	int m_teamSpawnedOn;

	IntervalTimer m_punchedByInfectedTimer;					// how long since we were slugged by an Infected?

	struct InfectedDamageEvent
	{
		float flDamage;
		float flTime;
	};
	CUtlVector< InfectedDamageEvent > m_infectedDamageEvent;
	float m_flPreviousFrameCommonDPS;

	bool m_wantsToPlay;										// Does this spectator want to join a playable team when possible?

	bool m_bHasInfectedAchievement;

	bool m_bHasReportedStuck;

	//--------------------------------------------------------------------------------------------
	// Music
	Music m_music;											// our private musical soundtrack
	CountdownTimer m_downAndBeatenTimer;					// Tracks our "Down and Beaten" music state
	bool m_bleedingOutActive;								// Tracks our "Bleeding Out" music state
	bool m_missionStartMusicPlayed;

	CNetworkVar( CTerrorPlayerHandle, m_pummelVictim );			// Survivor we are pummeling 
	CNetworkVar( CTerrorPlayerHandle, m_pummelAttacker );		// Charger who is pummeling me
	CNetworkVar( CTerrorPlayerHandle, m_queuedPummelVictim );	// Who we should start pummeling in the near future.
	float m_flQueuedPummelTime;
	CTerrorPlayerHandle m_queuedPummelAttacker;
	
	void OnStartPummelingSurvivor( CTerrorPlayer *pVictim );
	void OnStartBeingPummeled( CTerrorPlayer *pAttacker );

	CountdownTimer m_getUpFromDefibTimer;		// Player is coming back to life, playing a get up animation

public:
	void OnPummelEnded( bool bAllowRecursion = true, CTerrorPlayer *pRescuer = NULL );

	bool	SuppressFallingDamage( void ) { return m_flTimeIgnoreFallDamage > gpGlobals->curtime; }

private:
	void OnPouncedOnSurvivor( CTerrorPlayer *victim );

	CNetworkVar( CTerrorPlayerHandle, m_pounceVictim );			// Survivor we have pounced upon
	CNetworkVar( CTerrorPlayerHandle, m_pounceAttacker );		// Hunter who pounced on us
	CountdownTimer m_pounceDamageTimer;
	CNetworkVar( bool, m_isAttemptingToPounce );
	bool m_isPouncedOnVictim;
	int m_pounceHealth;
	CNetworkVector( m_pounceStartPosition );					// Records where we lept from this pounce
	bool m_pounceScream;										// Alternate pain screams and "Get it off!" yells
	CountdownTimer m_pounceTargetTimer;
	IntervalTimer m_pounceDurationTimer;
	int m_pounceAttackCancelFrame;								// the frame our last pounce attack was canceled
	IntervalTimer m_lungeDurationTimer;							// how long since we started Lunging
	IntervalTimer m_pounceScreamTimer;							// when should the hunter scream again

	Vector m_jockeyStaggerValues;		// x and y are lateral staggers, z is the control waver factor
	CountdownTimer m_rideDamageTimer;
	float m_flRideStartTime;			// Time of the start of our ride. Used for achievements.


	// When a Hunter lunges into a survivor, it queues up the pounce to happen when the survivor has
	// simulated up to that time, to allow him to bash the Hunter out of the air.
	CTerrorPlayerHandle m_queuedPounceHunter;
	float m_queuedPounceTime;

	void OnPouncedUpon( CTerrorPlayer *pPouncer );				// we, a survivor, were pounced upon.

	CNetworkVar( CTerrorPlayerHandle, m_jockeyVictim );
	CNetworkVar( CTerrorPlayerHandle, m_jockeyAttacker );

	EHANDLE m_hInstancedScene;

public:
	float m_jockeyForwardMove;
	float m_jockeySideMove;
	float m_jockeyYaw;

	CountdownTimer m_specialAttachTimer;
	float m_fSpecialAttachTime;
	bool m_bSpecialFirmAttach;

	CNetworkVar( Vector, m_jockeyDesiredMove );  // worldspace vector that's networked to the client
	CNetworkVar( bool, m_jockeyRotatedDesire );	 // true for players because it's rotated to suit their camera view, false for bots who have no camera view

private:
	CNetworkVar( float, m_vomitStart );
	CNetworkVar( float, m_vomitFadeStart );

	CNetworkVar( float, m_bashedStart );

	CNetworkVar( float, m_salivaStart );

	CNetworkVar( KnockdownReasonType, m_knockdownReason );
	CNetworkVarEmbedded( IntervalTimer,  m_knockdownTimer );

	CNetworkVar( CTerrorPlayerHandle, m_mvpChoice );			// The person we want to be MVP for the mission

	int m_creditsIndex;

	Vector m_lastVelocity;		// As in, last Post Think
	bool m_wasInAir;			// ... during last post think
	CountdownTimer m_physicsDamageSupressionTimer;

	float m_flLastActionResetTime;

	bool m_isDoingRestoreNow;			// Right now, we are in the middle of PlayerChangeLevel's Restore.  We can't trust our current game state.  It hasn't been fixed to the pre-transition state.

	IMPLEMENT_NETWORK_VAR_FOR_DERIVED( m_iMaxHealth );

	bool m_isFallingBoomer;									// for emitting Boomer falling croak

	CountdownTimer m_propagateSoundTimer;

	CountdownTimer m_shakeTimer;							// for throttling Tank footstep screen shakes
	CountdownTimer m_callForHelpTimer;						// for calling for help when incapacitated, etc.
	CountdownTimer m_tankHintTimer;							// timer to show the tank instructor messages shortly after becoming the tank

	CSWeaponID	m_iLastPrimaryWeaponID;
	int			m_nLastPrimaryWeaponAmmo;

	CSWeaponID	m_iLastSecondaryWeaponID;
	bool		m_bLastHadElites;

	CHandle< CTerrorWeapon > m_hRestoreSecondaryWeapon;

	float		m_fLastSmartLookSpeechTime; ///< last time I said a smartlook

	float		m_fNextChasePollTime; ///< next time to test for complaint about being chased

	// PostThink() throttle
	float m_flLastPostThink;
	bool m_bDoPostThink;

	CNetworkVar( int,	m_iVersusTeam );		// Used to decide what team (A or B) a player is on in Versus mode, for score tracking. 0 = unassigned, 1/2 = team.

	float m_flSpectatingKickTime;
	
	float	m_flFlashLightResetTimer;

	bool m_bSkippingOuttro;					// pressed a button to skip the outtro

	EPZEndGamePanelVote m_PZEndGameVote;	// vote on the end game panel for PZ games

	unsigned int m_iPlayerReportID;
	static unsigned int m_sCurrentPlayerReportID;	// Unique ID to match player reports with players

	bool m_bIdleAfterLevelTransition;
	bool m_bIdleWhenTakingOverBot;
	CountdownTimer m_GoAFKTimer;

	CNetworkVar( CTerrorPlayerHandle, m_lookatPlayer );		// used when looking at another player (could be replaced with a 2 bit entindex value...

	CNetworkVar( bool, m_bSurvivorGlowEnabled );			// let entity IO enable/disable the glow of this player to other survivors

	//designed to put boss zombies in a displayable state during commentary
	bool	m_bBeingRelocated;
	int		m_iRelocatedHealth;
	float	m_flRelocatedAbilityTime;
	float	m_flRelocatedAbilityDuration;

	CNetworkVar( bool, m_bWasPresentAtSurvivalStart );
	float m_flSurvivalRecordTime;
	int m_nSurvivalTopMedal;

	// Special slot, if applicable
	int m_iSpecialSlot;

	static bool gm_bChangingTeamFromZombie;
	static bool gm_bBeingCulled;

	bool m_bBeingRevivedByDefibrillator;

	int     m_iMutationSenseFlags;

	// Falling damage suppression
	float	m_flTimeIgnoreFallDamage;
	bool	m_bIgnoreFallDamageResetAfterImpact;

	// Ledge hang suppression
	bool m_bEnableLedgeHang;

	int m_nPlayerIndex;

protected:
	bool m_bCommentaryStatueMode; //temporarily invincible, doesn't move, and doesn't pick targets if a boss zombie.

	CNetworkVar( int, m_nVariantType );
	CNetworkVar( float, m_TimeForceExternalView );// Force this client to an external view if this time is in the future.

private:
	CHandle<Infected>m_hMyWitchAttacker;	// The witch that incapped me.

	int m_nGhostWarpTarget;
};


//--------------------------------------------------------------------------------------------------------
inline void CTerrorPlayer::SetLastUsedEntity( CBaseEntity *pUsedEntity ) 
{ 
	m_hLastUsedEntity = pUsedEntity; 
}


//--------------------------------------------------------------------------------------------------------
inline CBaseEntity *CTerrorPlayer::GetLastUsedEntity( void ) const 
{ 
	return m_hLastUsedEntity;
}


//--------------------------------------------------------------------------------------------------------
inline int CTerrorPlayer::GetTeamSwitchCount( void ) const
{
	return m_cTeamSwitches;
}


//--------------------------------------------------------------------------------------------------------
inline float CTerrorPlayer::GetTimeSinceBurned( void ) const
{
	return m_lastBurnTimer.GetElapsedTime();
}


//--------------------------------------------------------------------------------------------------------
inline void CTerrorPlayer::SetDoingRestore( bool setting )
{
	m_isDoingRestoreNow = setting;
}

//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsBeingLunged( void ) const
{
	return m_pushedTimer.HasStarted() && !m_pushedTimer.IsElapsed();
}


//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsHangingFromLedge( void ) const
{
	return m_isHangingFromLedge;
}


//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsFallingFromLedge( void ) const
{
	return m_isFallingFromLedge;
}


//--------------------------------------------------------------------------------------------------------
inline float CTerrorPlayer::GetHangingTime( void ) const
{
	return m_isHangingFromLedge ? m_hangTimer.GetElapsedTime() : 0.0f;
}


//--------------------------------------------------------------------------------------------------------
inline const Vector &CTerrorPlayer::GetHangNormal( void ) const
{
	return m_hangNormal;
}


//--------------------------------------------------------------------------------------------------------
inline const Vector &CTerrorPlayer::GetHangPosition( void ) const
{
	return m_hangPos;
}


//--------------------------------------------------------------------------------------------------------
inline const Vector &CTerrorPlayer::GetHangStandPosition( void ) const
{
	return m_hangStandPos;
}


//--------------------------------------------------------------------------------------------------------
// area where we'll be if we get pulled up from the ledge
inline TerrorNavArea *CTerrorPlayer::GetLedgeGrabStandArea( void ) const
{
	return m_grabArea;
}

//--------------------------------------------------------------------------------------------------------
extern ConVar SurvivorLedgeGrabGroundCheckTime;
inline void CTerrorPlayer::StartLedgeHangGroundCheckTimer( void )
{
	m_ledgeHangGroundCheckTimer.Start( SurvivorLedgeGrabGroundCheckTime.GetFloat() );
}

//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsLedgeHangGroundCheckTimerElapsed() const
{
	return m_ledgeHangGroundCheckTimer.HasStarted() && m_ledgeHangGroundCheckTimer.IsElapsed();
}

//--------------------------------------------------------------------------------------------------------
inline SurvivorCharacterType CTerrorPlayer::GetCharacter( void ) const
{
	return m_survivorCharacter;
}


//--------------------------------------------------------------------------------------------------------
inline ZombieClassType CTerrorPlayer::GetClass( void ) const
{
	return m_zombieClass;
}

//--------------------------------------------------------------------------------------------------------
// New function used by script, only returns the zombie type for zombie characters. Sometimes m_zombieClass will be 
// stale after a team change to survivor, but I don't want to change existing behavior of GetClass() 
inline ZombieClassType CTerrorPlayer::GetZombieClass( void ) const
{
	if ( !IsOnASurvivorTeam() )
		return m_zombieClass;

	return NUM_ZOMBIE_CLASSES;
}

//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::CanBeA( ZombieClassType type ) const
{
	switch ( type )
	{
	case ZOMBIE_TANK:
	case ZOMBIE_BOOMER:
	case ZOMBIE_HUNTER:
	case ZOMBIE_SMOKER:
	case ZOMBIE_JOCKEY:
	case ZOMBIE_SPITTER:
	case ZOMBIE_CHARGER:
		return true;

	default:
		return false;
	}
}


//--------------------------------------------------------------------------------------------------------
inline const QAngle &CTerrorPlayer::ActualEyeAngles( void ) const
{
	m_actualEyeAngles = const_cast< CTerrorPlayer * >(this)->EyeAngles() + const_cast< CTerrorPlayer * >(this)->GetPunchAngle();
	return m_actualEyeAngles;
}


//--------------------------------------------------------------------------------------------------------
inline const Vector &CTerrorPlayer::ActualEyePosition( void ) const
{
	m_actualEyePosition = const_cast< CTerrorPlayer * >(this)->EyePosition();
	return m_actualEyePosition;
}


//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsRunning( void ) const
{
	return m_runTimer.HasStarted();
}


//--------------------------------------------------------------------------------------------------------
inline float CTerrorPlayer::GetRunningTime( void ) const
{
	return m_runTimer.GetElapsedTime();
}

//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsSneaking( void ) const
{
	return m_isSneaking;
}


//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsTryingToRun( void ) const
{
	return ( !( m_nButtons & ( IN_SPEED | IN_DUCK ) ) && ( m_nButtons & ( IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT ) ) );
}

//--------------------------------------------------------------------------------------------------------
inline void CTerrorPlayer::ScriptGiveNamedItem( const char *pszName )
{
	GiveNamedItem( pszName );
}

//--------------------------------------------------------------------------------------------------------
inline int CTerrorPlayer::ScriptGetButtons( void ) const 
{
	return m_nButtons;
}

//--------------------------------------------------------------------------------------------------------
inline const QAngle &CTerrorPlayer::GetEyeAngleVel( void ) const
{
	return m_eyeVel;
}


//--------------------------------------------------------------------------------------------------------
inline const QAngle &CTerrorPlayer::GetEyeAngleAccel( void ) const
{
	return m_eyeAccel;
}


//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::DidAbort( void ) const
{
	return m_didAbort;
}


//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::ShouldShowDeathMessage( void ) const
{
	return !m_surpressDeathMessage;
}

//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsIncapacitated( void ) const
{
	return m_lifeState == LIFE_ALIVE && m_isIncapacitated;
}


//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsIncapacitatedOnGround( void ) const
{
	return IsIncapacitated() && !IsHangingFromLedge() && !IsHangingFromTongue();
}


//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsIncapacitatedRevivable( void ) const
{
	if ( IsPounceVictim() || IsPummelVictim() )
	{
		// victims of Pounces are never revivable until the Hunter is removed
		return false;
	}

	if ( IsTongueVictim() )
	{
		// Smokers can pull victims into ledge hanging, where they ARE revivable
		if ( !IsHangingFromLedge() )
		{
			// on tongue, but not ledge hanging - NOT revivable until Smoker is removed
			return false;
		}
	}

	return IsIncapacitated();
}


//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsIncapacitatedCause( CBaseEntity *them ) const
{
	return ( IsIncapacitated() && m_incapacitatedCause == them );
}

//--------------------------------------------------------------------------------------------------------
inline CBaseEntity *CTerrorPlayer::GetIncapacitatedCause( void ) const
{
	return m_incapacitatedCause;
}

//--------------------------------------------------------------------------------------------------------
inline float CTerrorPlayer::GetIncapacitatedDuration( void ) const
{
	return m_incapacitatedTimer.GetElapsedTime();
}


//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsBeingRevived( void ) const
{
	return ( m_reviveOwner.Get() == NULL ) ? false : true;
}

//--------------------------------------------------------------------------------------------------------
inline CTerrorPlayer *CTerrorPlayer::GetRevivingPlayer( void ) const
{
	return m_reviveOwner.Get();
}

//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsRevivingSomeone( void ) const
{
	return ( m_reviveTarget.Get() == NULL ) ? false : true;
}

//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsRevivingSpecificFriend( CTerrorPlayer *victim ) const
{
	return ( victim == NULL || m_reviveTarget.Get() == NULL ) ? false : ( victim->entindex() == m_reviveTarget.Get()->entindex() );
}

//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsRevivingSelf( void ) const
{
	return ( m_selfReviveTimer.HasStarted() && !m_selfReviveTimer.IsElapsed() );
}

//--------------------------------------------------------------------------------------------------------
inline CTerrorPlayer *CTerrorPlayer::GetReviveTarget( void ) const
{
	return m_reviveTarget.Get();
}

//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsCalm( void ) const
{
	return m_isCalm;
}


//--------------------------------------------------------------------------------------------------------
inline float CTerrorPlayer::GetMinDeadDuration( void ) const
{
	return m_minDeadDuration;
}


//--------------------------------------------------------------------------------------------------------
inline float CTerrorPlayer::GetMaxDeadDuration( void ) const
{
	return m_maxDeadDuration;
}


//--------------------------------------------------------------------------------------------------------
inline float CTerrorPlayer::GetAverageDeadDuration( void ) const
{
	if (m_deadCount)
	{
		return m_totalDeadDuration / (float)m_deadCount;
	}

	return -1.0f;
}


//--------------------------------------------------------------------------------------------------------
inline float CTerrorPlayer::GetTotalDeadDuration( void ) const
{
	return m_totalDeadDuration;
}


//--------------------------------------------------------------------------------------------------------
inline int CTerrorPlayer::GetkillsWhileIncapacitated( void ) const
{
	return m_killsWhileIncapacitated;
}


//--------------------------------------------------------------------------------------------------------
inline int CTerrorPlayer::GetClassSpawnCount( ZombieClassType zombieClass ) const
{
	return m_classSpawnCount[ zombieClass ];
}

//--------------------------------------------------------------------------------------------------------
inline float CTerrorPlayer::GetTimeSinceWasClass( ZombieClassType zombieClass ) const
{
	return gpGlobals->curtime - m_classTimestamp[ zombieClass ];
}


//--------------------------------------------------------------------------------------------------------
inline ZombieClassType CTerrorPlayer::GetDesiredClassForSpawn( void ) const
{
	return m_randomizedClass;
}


//--------------------------------------------------------------------------------------------------------
inline ZombieClassStateType CTerrorPlayer::GetClassState( void ) const
{
	return m_zombieState;
}


//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsGoingToDie( void ) const
{
	return m_isGoingToDie;
}


//--------------------------------------------------------------------------------------------------------
inline void CTerrorPlayer::SetIsGoingToDie( bool setting )
{
	m_isGoingToDie = setting;
}

//--------------------------------------------------------------------------------------------------------
inline void CTerrorPlayer::SetLastIgnitionCause( int cause )
{
	m_lastIgnitionCause = cause;
}

//--------------------------------------------------------------------------------------------------------
inline int CTerrorPlayer::GetLastIgnitionCause( void )
{
	return m_lastIgnitionCause;
}

//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsOnFumes( void ) const
{
	return IsGoingToDie() && GetHealthBuffer() <= 0.0f && GetHealth() <= 1;
}


//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsStunned( void ) const
{
	return !m_stunTimer.IsElapsed();
}

//--------------------------------------------------------------------------------------------------------
inline void CTerrorPlayer::CancelStun()
{
	m_stunTimer.Invalidate();
}

//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsNextShoveLethal( void ) const
{
	return ( m_shoveTimes.Count() >= m_shoveMaxCount-1 && ( IsA( ZOMBIE_BOOMER ) || IsA( ZOMBIE_SMOKER ) || IsA( ZOMBIE_HUNTER ) ) );
}


//--------------------------------------------------------------------------------------------------------
inline void CTerrorPlayer::SetVIPTarget( bool bVIPTarget )
{
	m_bVIPTarget = bVIPTarget;

	// Track when we first get the gnome. This function is called on map transitions so 
	// we're good when a player is holding the gnome and gets on the next map.
	m_fLastGnomeHealTime = bVIPTarget ? gpGlobals->curtime : -1.f;
}

//--------------------------------------------------------------------------------------------------------
inline void CTerrorPlayer::SetGnomeHealTarget( bool bGnomeHealTarget )
{
	m_bGnomeHealTarget = bGnomeHealTarget;

	// Track when we first get the gnome. This function is called on map transitions so 
	// we're good when a player is holding the gnome and gets on the next map.
	m_fLastGnomeHealTime = m_bGnomeHealTarget ? gpGlobals->curtime : -1.f;
}

//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsIT( void ) const
{
	return !m_itTimer.IsElapsed() || m_bVIPTarget;
}


//--------------------------------------------------------------------------------------------------------
inline float CTerrorPlayer::GetTimeLeftAsIT( void ) const
{
	return m_itTimer.GetRemainingTime();
}


//--------------------------------------------------------------------------------------------------------
inline float CTerrorPlayer::GetTimeSinceVomitedOn( void ) const
{
	return m_itTimer.GetElapsedTime();
}


//--------------------------------------------------------------------------------------------------------
inline float CTerrorPlayer::GetTimeOutsideOfActiveSet( void ) const
{
	return m_outsideActiveSetTimer.GetElapsedTime();
}


//--------------------------------------------------------------------------------------------------------
inline Intensity * CTerrorPlayer::GetIntensity( void )
{
	return &m_intensity;
}


//--------------------------------------------------------------------------------------------------------
inline const Intensity * CTerrorPlayer::GetIntensity( void ) const
{
	return &m_intensity;
}


//--------------------------------------------------------------------------------------------------------
inline void CTerrorPlayer::UpdateTimeWasClass( ZombieClassType type, float timestamp )
{
	m_classTimestamp[ type ] = timestamp;
}


//--------------------------------------------------------------------------------------------------------
inline int CTerrorPlayer::GetCurrentReviveCount( void )
{
	return m_currentReviveCount;
}

//--------------------------------------------------------------------------------------------------------
inline void CTerrorPlayer::SetCurrentReviveCount( int setting )
{
	bool bWasOnThirdStrike = IsOnASurvivorTeam() && IsOnThirdStrike();
	m_currentReviveCount = setting;
	m_bIsOnThirdStrike = IsOnThirdStrike();
	if ( IsOnThirdStrike() )
	{
		// Avoid duplicate sounds
		StopTrackedSound( "Player.Heartbeat" );
		EmitPrivateSound( "Player.Heartbeat" );
		TrackSound( "Player.Heartbeat" );
	}
	else if ( bWasOnThirdStrike )
	{
		StopTrackedSound( "Player.Heartbeat" );
	}
}

//--------------------------------------------------------------------------------------------------------
inline void CTerrorPlayer::SetFirstManOut( bool bSet )
{
	m_bIsFirstManOut = bSet;
}


//--------------------------------------------------------------------------------------------------------
inline int CTerrorPlayer::GetMissionReviveCount( void ) const
{
	return m_missionReviveCount;
}


//--------------------------------------------------------------------------------------------------------
inline int CTerrorPlayer::GetFrustrationLevel( void ) const
{
	return m_frustration;
}


//--------------------------------------------------------------------------------------------------------
inline void CTerrorPlayer::ResetFrustrationLevel( void )
{
	m_frustration = 0;
	m_frustrationTimer.Start( 2.0f );
}

//--------------------------------------------------------------------------------------------------------
inline void CTerrorPlayer::OnHealthKitUsed( void )
{
	m_checkpointMedkitsUsed++;
}

//--------------------------------------------------------------------------------------------------------
inline void CTerrorPlayer::OnPillsUsed( void )
{
	m_checkpointPillsUsed++;
}

//--------------------------------------------------------------------------------------------------------
inline int CTerrorPlayer::GetCheckpointSurvivorDamage( void ) const
{
	return m_checkpointSurvivorDamage;
}

//--------------------------------------------------------------------------------------------------------
inline int CTerrorPlayer::GetMissionSurvivorDamage( void ) const
{
	return m_missionSurvivorDamage;
}

//--------------------------------------------------------------------------------------------------------
inline int CTerrorPlayer::GetCheckpointIncaps( void ) const
{
	return m_checkpointIncaps;
}

//--------------------------------------------------------------------------------------------------------
inline int CTerrorPlayer::GetCheckpointDeaths( void ) const
{
	return m_checkpointDeaths;
}

//--------------------------------------------------------------------------------------------------------
inline int CTerrorPlayer::GetCheckpointAwardCountByType( AwardType type ) const
{
	return m_checkpointAwardCounts[type];
}

//--------------------------------------------------------------------------------------------------------
inline int CTerrorPlayer::GetCheckpointDamageTaken( void ) const
{
	return m_checkpointDamageTaken;
}

//--------------------------------------------------------------------------------------------------------
inline int CTerrorPlayer::GetCheckpointMedkitsUsed( void ) const
{
	return m_checkpointMedkitsUsed;
}

//--------------------------------------------------------------------------------------------------------
inline int CTerrorPlayer::GetCheckpointPillsUsed( void ) const
{
	return m_checkpointPillsUsed;
}

//--------------------------------------------------------------------------------------------------------
inline int CTerrorPlayer::GetCheckpointReviveOtherCount( void ) const
{
	return m_checkpointReviveOtherCount;
}

//--------------------------------------------------------------------------------------------------------
inline CBaseEntity *CTerrorPlayer::GetPlayerPositionEntity( void ) const
{
	return m_positionEntity.Get();
}

//--------------------------------------------------------------------------------------------------------
inline const NavAreaVector &CTerrorPlayer::GetActiveAreaSet( void ) const
{
	return m_activeSet;
}

//--------------------------------------------------------------------------------------------------------
inline float CTerrorPlayer::GetTimeSinceEnteredCurrentNavArea( void ) const
{
	return m_enteredNavAreaTimer.GetElapsedTime();
}

//--------------------------------------------------------------------------------------------------------
inline float CTerrorPlayer::GetThreatExposure( void ) const
{
	return m_exposedArea;
}

//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::HasUsedFlashlight( void ) const
{
	return m_hasUsedFlashlight;
}

//--------------------------------------------------------------------------------------------------------
inline CTerrorPlayer *CTerrorPlayer::GetMVPChoice( void ) const
{
	return m_mvpChoice.Get();
}

inline float CTerrorPlayer::GetSpectatingKickTime() const
{
	return m_flSpectatingKickTime;
}

//--------------------------------------------------------------------------------------------------------
inline Activity CTerrorPlayer::GetMainActivity( void ) const
{
	return m_PlayerAnimState->GetMainActivity();
}

//--------------------------------------------------------------------------------------------------------
inline const Vector &CTerrorPlayer::GetLastVelocity( void ) const
{
	return m_lastVelocity;
}

//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsDraggingSomeone( void ) const
{
	return (m_dragTarget.Get() != NULL);
}

//--------------------------------------------------------------------------------------------------------
inline bool CTerrorPlayer::IsBeingDragged( void ) const
{
	return (m_dragOwner.Get() != NULL);
}

//--------------------------------------------------------------------------------------------------------
inline CBaseEntity *CTerrorPlayer::GetPushEntity( void ) const 
{ 
	return m_pushEntity.Get();
}

//--------------------------------------------------------------------------------------------------------
inline float CTerrorPlayer::GetIdealPushDistance( void ) const 
{ 
	return m_pushDistance;
}

//--------------------------------------------------------------------------------------------------------
inline void CTerrorPlayer::SetAutoCrouchEnabled( bool enabled )
{
	m_isAutoCrouchEnabled = enabled;
}

//--------------------------------------------------------------------------------------------------------
inline float CTerrorPlayer::GetPounceDuration( void ) const
{
	return m_pounceDurationTimer.GetElapsedTime();
}

//--------------------------------------------------------------------------------------------------------
inline float CTerrorPlayer::GetLungeDuration( void ) const
{
	return m_lungeDurationTimer.GetElapsedTime();
}

//--------------------------------------------------------------------------------------------------------
inline float CTerrorPlayer::GetChokeDuration( void ) const
{
	return m_chokeDurationTimer.GetElapsedTime();
}

//--------------------------------------------------------------------------------------------------------
inline CTerrorPlayer *ToTerrorPlayer( CBaseEntity *pEntity )
{
	if ( !pEntity || !pEntity->IsPlayer() )
		return NULL;

	return assert_cast<CTerrorPlayer *>( pEntity );
}


//--------------------------------------------------------------------------------------------------------
inline const CTerrorPlayer *ToTerrorPlayer( const CBaseEntity *pEntity )
{
	if ( !pEntity || !pEntity->IsPlayer() )
		return NULL;

	return assert_cast<const CTerrorPlayer *>( pEntity );
}


//-----------------------------------------------------------------------------
inline float CTerrorPlayer::GetOrphanDuration( void ) const
{
	return m_orphanTimer.GetElapsedTime();
}


//-----------------------------------------------------------------------------
inline float CTerrorPlayer::GetSurvivalRecordTime( void ) const
{
	return m_flSurvivalRecordTime;
}


//-----------------------------------------------------------------------------
inline int CTerrorPlayer::GetSurvivalTopMedal( void ) const
{
	return m_nSurvivalTopMedal;
}


//-----------------------------------------------------------------------------
inline bool CTerrorPlayer::WasPresentAtSurvivalStart( void ) const
{
	return m_bWasPresentAtSurvivalStart;
}


//-----------------------------------------------------------------------------
inline bool CTerrorPlayer::IsInAnyCheckpoint( void ) const
{
	TerrorNavArea *myArea = GetLastKnownArea();
	return myArea && myArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT );
}


//-----------------------------------------------------------------------------
inline bool CTerrorPlayer::IsOnASurvivorTeam( void ) const
{
	return IsASurvivorTeam( GetTeamNumber() );
}


//-----------------------------------------------------------------------------
/**
 * Iterate over all active players in the game, invoking functor on each.
 * If functor returns false, stop iteration and return false.
 */
template < typename Functor >
bool ForEachTerrorPlayer( Functor &func )
{
	for( int i=1; i<=gpGlobals->maxClients; ++i )
	{
		CTerrorPlayer *player = static_cast<CTerrorPlayer *>( UTIL_PlayerByIndex( i ) );

		if ( player == NULL )
			continue;

		if ( FNullEnt( player->edict() ) )
			continue;

		if ( !player->IsPlayer() )
			continue;

		if( !player->IsConnected() )
			continue;

		if ( func( player ) == false )
			return false;
	}

	return true;
}

//-----------------------------------------------------------------------------
/**
* Iterate over all active players in the game, invoking functor on each.
* If functor returns false, stop iteration and return false.  Additional parameter to exclude bots
*/
template < typename Functor >
bool ForEachTerrorPlayer( Functor &func, bool bExcludeBots )
{
	for( int i=1; i<=gpGlobals->maxClients; ++i )
	{
		CTerrorPlayer *player = static_cast<CTerrorPlayer *>( UTIL_PlayerByIndex( i ) );

		if ( player == NULL )
			continue;

		if ( FNullEnt( player->edict() ) )
			continue;

		if ( !player->IsPlayer() )
			continue;

		if( !player->IsConnected() )
			continue;

		if ( bExcludeBots && player->IsBot() )
			continue;

		if ( func( player ) == false )
			return false;
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
/**
* Specialization of ForEachTerrorPlayer that only executes on survivors.
*/
template < typename Functor >
bool ForEachSurvivor( Functor &func )
{
	VPROF("ForEachSurvivor");
	for( int i=1; i<=gpGlobals->maxClients; ++i )
	{
		CTerrorPlayer *player = static_cast<CTerrorPlayer *>( UTIL_PlayerByIndex( i ) );

		if ( player == NULL )
			continue;

		if ( FNullEnt( player->edict() ) )
			continue;

		if ( !player->IsPlayer() )
			continue;

		if( !player->IsConnected() )
			continue;

		if( player->GetTeamNumber() != TEAM_SURVIVOR )
			continue;

		if ( func( player ) == false )
			return false;
	}

	return true;
}

//--------------------------------------------------------------------------------------------------------
/**
* Specialization of ForEachSurvivor that only executes on survivor BOTS.
*/
template < typename Functor >
bool ForEachSurvivorBot( Functor &func )
{
	VPROF("ForEachSurvivorBot");
	for( int i=1; i<=gpGlobals->maxClients; ++i )
	{
		CTerrorPlayer *player = static_cast<CTerrorPlayer *>( UTIL_PlayerByIndex( i ) );

		if ( player == NULL )
			continue;

		if ( FNullEnt( player->edict() ) )
			continue;

		if ( !player->IsPlayer() )
			continue;

		if( !player->IsConnected() )
			continue;

		if( player->GetTeamNumber() != TEAM_SURVIVOR )
			continue;

		if( !player->IsBot() )
			continue;

		if ( func( player ) == false )
			return false;
	}

	return true;
}

//--------------------------------------------------------------------------------------------------------
/**
* Specialization of ForEachTerrorPlayer that only executes on player zombies.
*/
template < typename Functor >
bool ForEachPlayerZombie( Functor &func )
{
	VPROF("ForEachPlayerZombie");
	for( int i=1; i<=gpGlobals->maxClients; ++i )
	{
		CTerrorPlayer *player = static_cast<CTerrorPlayer *>( UTIL_PlayerByIndex( i ) );

		if ( player == NULL )
			continue;

		if ( FNullEnt( player->edict() ) )
			continue;

		if ( !player->IsPlayer() )
			continue;

		if( !player->IsConnected() )
			continue;

		if( player->GetTeamNumber() != TEAM_ZOMBIE )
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
	
	virtual bool operator() ( CTerrorPlayer *player ) = 0;
	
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
	
	for( int i=1; i<=gpGlobals->maxClients; ++i )
	{
		CTerrorPlayer *player = static_cast<CTerrorPlayer *>( UTIL_PlayerByIndex( i ) );

		if (player == NULL)
			continue;

		if (FNullEnt( player->edict() ))
			continue;

		if (!player->IsPlayer())
			continue;

		if( !player->IsConnected() )
			continue;

		if (func( player ) == false)
		{
			isComplete = false;
			break;
		}
	}
	
	func.OnEndIteration( isComplete );

	return isComplete;
}

//--------------------------------------------------------------------------------------------------------------

#define FOR_EACH_TERROR_PLAYER( ident ) \
	for( int i=0; i<=gpGlobals->maxClients; ) \
		for ( CTerrorPlayer *ident; i<=gpGlobals->maxClients; ++i ) \
			if ( ( ident = static_cast<CTerrorPlayer *>( UTIL_PlayerByIndex( i ) ) ) == NULL || FNullEnt( ident->edict() ) || !ident->IsPlayer() || !ident->IsConnected() ) \
				continue; \
			else

//--------------------------------------------------------------------------------------------------------
typedef CHandle< CTerrorPlayer > CTerrorPlayerHandle;

//--------------------------------------------------------------------------------------------------------

extern CBasePlayer *TerrorGetPlayerPointerFromCharacterName(const char *name);

//--------------------------------------------------------------------------------------------------------

class CSurvivorDeathModel : public CBaseFlex
{
public:
	DECLARE_CLASS( CSurvivorDeathModel, CBaseFlex );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CSurvivorDeathModel();
	~CSurvivorDeathModel();

	// TERROR TODO: ragdolls don't restore well without the original player...
	virtual int	ObjectCaps( void ) { return BaseClass::ObjectCaps() | FCAP_DONT_SAVE; }

	// Transmit to everyone so we can glow from far away
	virtual int UpdateTransmitState()
	{
		return SetTransmitState( FL_EDICT_ALWAYS );
	}

	void Init( void )
	{
		SetSolid( SOLID_BBOX );
		SetMoveType( MOVETYPE_STEP );
		SetFriction( 1.0f );
		SetCollisionBounds( VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX );
		m_takedamage = DAMAGE_NO;
		SetCollisionGroup( COLLISION_GROUP_DEBRIS );

		CTerrorPlayer *pPlayer = GetPlayer();
		Assert( pPlayer );
		if ( pPlayer )
		{
			SetAbsOrigin( pPlayer->GetAbsOrigin() );
		}

		SetAbsVelocity( vec3_origin );
		
		AddSolidFlags( FSOLID_NOT_SOLID );
		ChangeTeam( TEAM_SURVIVOR );
		UseClientSideAnimation();
	}

	static bool VisibilityMonitorCallback( CBaseEntity *pBoomer, CBasePlayer *pViewingPlayer );

	static CSurvivorDeathModel *Create( CTerrorPlayer *pPlayer );

	void SetPlayer( CTerrorPlayer *pPlayer );
	CTerrorPlayer *GetPlayer( void ) { return CTerrorPlayer::GetPlayerByCharacter( m_nCharacterType ); }

	void InputShock( inputdata_t &inputdata );

private:
	CNetworkVar( SurvivorCharacterType, m_nCharacterType );
};

extern CUtlVector< CSurvivorDeathModel * > g_DeadSurvivors;

#endif // TERRORPLAYER_H
