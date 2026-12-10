// Director.h
// Drama manager for Terror
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#ifndef _DIRECTOR_H_
#define _DIRECTOR_H_

#include "cs_weapon_parse.h"		// for csweaponid

#include "terrornav.h"
#include "terrorshared.h"
#include "survivorrescue.h"
#include "gameeventlistener.h"
#include "vscript/ivscript.h"
#include "fmtstr.h"

class CDirector;
class CDirectorTacticalServices;
class CDirectorItemManager;
class CDirectorMusicBanks;
class CDirectorSessionManager;
class CDirectorScriptedEventManager;
class CDirectorVersusMode;
class CDirectorSurvivalMode;
class CDirectorScavengeMode;
class CDirectorChallengeMode;

#define SURVIVOR_FLOW_TRACKING_GRANULARITY 10

#define VERSUS_TANK_TRANSFER_ATTEMPTS 2

//-------------------------------------------------------------------------------------------------

// global singleton
extern CDirector *TheDirector;


//-------------------------------------------------------------------------------------------------
#define DIRECTOR_SCRIPT_HOOK( type, scriptIdent, value ) \
	type Get##scriptIdent() \
	{ \
		return GetScriptValue( #scriptIdent, (type)(value) ); \
	}

#define DIRECTOR_SCRIPT_HOOK_CONVAR_RAW( type, scriptIdent, convarIdent ) \
	type Get##scriptIdent() \
	{ \
		extern ConVar convarIdent; \
		return GetScriptValue( #scriptIdent, convarIdent.Get<type>() ); \
	}

#define DIRECTOR_SCRIPT_HOOK_CONVAR_( type, scriptIdent, convarIdent ) \
	DIRECTOR_SCRIPT_HOOK_CONVAR_RAW( type, scriptIdent, DirectorPrivate_##convarIdent )

#define DIRECTOR_SCRIPT_HOOK_CONVAR( type, scriptIdent ) \
	DIRECTOR_SCRIPT_HOOK_CONVAR_RAW( type, scriptIdent, DirectorPrivate_Director##scriptIdent )

//-------------------------------------------------------------------------------------------------
/**
 * This class encapsulates a players "intensity" level - how much tension/excitement they
 * are experiencing
 */
class Intensity
{
public:
	Intensity( void );
	~Intensity();
	
	void Reset( void );
	void SetUserID( int userID );
	void Update( void );						// per tick processing
	
	enum IntensityType
	{
		NONE,
		MILD,
		MODERATE,
		HIGH,
		EXTREME,
		MAXIMUM			// peg the intensity meter
	};
	
	void Increase( IntensityType i ); 
	float GetCurrent( void ) const;				// return value from 0 (none) to 1 (extreme)
	float GetAveraged( void ) const;				// return value from 0 (none) to 1 (extreme)

	void InhibitDecay( float duration );		// inhibit intensity decay for given duration

protected:
	float m_intensity;							// current "intensity" from 0 to 1
	float m_timeAveragedIntensity;				// a damped value that follows the intensity over time.
	IntervalTimer m_timer;
	CountdownTimer m_decayInhibitTimer;
	int m_userID;
};




#include "nav_pathfind.h"

class Zombie;
class CTerrorPlayer;
class Infected;
class CWeaponSpawn;
class SurvivorBot;
class CDirector;

//----------------------------------------------------------------------------------------------------------
enum FinaleType_t
{
	FT_STANDARD,
	FT_GAUNTLET,
	FT_CUSTOM,
	FT_CUSTOMPANIC,
	FT_SCAVENGE,

	FT_NONE,
};

//----------------------------------------------------------------------------------------------------------
enum panic_event_reason_t
{
	PANIC_EVENT_REASON_DEFAULT = 0,			// All L4D1 panic events, any nondescript L4D2 panic event
	PANIC_EVENT_REASON_CAR_ALARM,			// Set off by a car alarm
	PANIC_EVENT_GENERIC_ALWAYS_ALLOW,		// No special reason for this event, but if we ask for it, always make it happen.
	PANIC_EVENT_SCRIPTED,					// This event is custom-scripted
};

//----------------------------------------------------------------------------------------------------------
enum DirectorHealthkitConversionMode_t
{
	DHCM_DEFAULT,
	DHCM_DYNAMIC_CONVERSION,
	DHCM_FIXED_CONVERSION,
};

//----------------------------------------------------------------------------------------------------------
struct EndScenarioGameEventInfo_t
{
	EndScenarioGameEventInfo_t( ScenarioRestartReason reason ) :
		reason( reason )
	{
		winningTeam = TEAM_UNASSIGNED;
		message = "";
		flTime = 0;
	}

	ScenarioRestartReason reason;
	int winningTeam;
	const char *message;
	float flTime;
};


//----------------------------------------------------------------------------------------------------------
enum CommonInfectedCountType
{
	CICT_ALL_COMMON_INFECTED,
	CICT_ONLY_ATTACKERS,
	CICT_ONLY_WANDERERS
};

class CommonInfectedCollector
{
public:
	CommonInfectedCollector( CommonInfectedCountType type )
	{
		m_type = type;
	}

	bool operator() ( INextBot *bot );

	CommonInfectedCountType m_type;
	CUtlVector< Infected * > m_commonInfectedVector;
};

//-------------------------------------------------------------------------------------------------

typedef CHandle< CTerrorPlayer > CTerrorPlayerHandle;
struct DirectorNewPlayerType_t
{
	CTerrorPlayerHandle player;
	float connectTime;
};


//-------------------------------------------------------------------------------------------------
// for use with Director::GetSurvivorAbleToReachEntityFirst()
class AlwaysTruePlayerRelationshipFilter
{
public:
	bool operator() ( CTerrorPlayer *them ) const
	{
		return true;
	}
};


inline void Intensity::InhibitDecay( float duration )
{
	if ( m_decayInhibitTimer.GetRemainingTime() < duration )
	{
		m_decayInhibitTimer.Start( duration );
	}
}


inline float Intensity::GetCurrent( void ) const
{
	return m_intensity;
}

inline float Intensity::GetAveraged( void ) const
{
	return m_timeAveragedIntensity;
}

/// Caches some info about survivors so response rules system
/// doesn't have to compute it over and over again
class SurvivorResponseCachedInfo
{
public:
	SurvivorResponseCachedInfo();
	void Update( void );
	inline float GetDistanceBetweenSurvivors( SurvivorCharacterType a, SurvivorCharacterType b ) RESTRICT const;
	SurvivorCharacterType GetClosestSurvivorTo( const SurvivorCharacterType surv );

	inline int NumSurvivorsInSafeRoom( void ) const RESTRICT ;
	inline int NumSurvivorsOutSafeRoom( void ) const RESTRICT ;
	inline int NumLivingSurvivors( void ) const RESTRICT ;

protected:
	// map of distances between survivors. actually is tri-simmetric, can't be bothered with all that math
	// also, these are only the rough estimates (for speed)
	float m_SurvToSurvDistances[NUM_SURVIVOR_CHARACTERS][NUM_SURVIVOR_CHARACTERS]; 
	int m_survivorsInsideSafeRoom;  // these two numbers 
	int m_survivorsOutsideSafeRoom; // add up to all living survivors.

	friend class CDirector;
};

//---------------------------------------------------------
// A journal task contains a map name, the name of an 
// entity that is the target, and the input to fire.
//---------------------------------------------------------
class CDirectorJournalTask
{
public:
	CFmtStr		m_strCategoryName;
	CFmtStr		m_strEntityName;
	CFmtStr		m_strInputToFire;
};


//---------------------------------------------------------
// The journal contains a list of journal categories, each
// containing their own list of tasks
//---------------------------------------------------------
class CDirectorJournal
{
public:
	//------------------------------------
	//------------------------------------
	void OpenCategoryForWrite( const char *pszCategoryName )
	{
		// Grovel through all my tasks looking for tasks in this
		// category. Any suchs tasks must be removed because someone
		// is asking to re-open this category, and that invalidates 
		// anything previously written to it.
		for( int i = 0 ; i < m_JournalTasks.Count() ; i++ )
		{
			if( !V_stricmp( pszCategoryName, m_JournalTasks[i].m_strCategoryName ) )
			{
				// Found a task with this category. Get rid of it.
				m_JournalTasks.Remove( i );

				// Restart the search.
				i = 0;
			}
		}

		// If we get here we didn't find this category, so create it anew.
		V_strcpy( m_strCurrentJournalCategory.Access(), pszCategoryName );
	}

	//------------------------------------
	//------------------------------------
	void WriteToJournal( const char *pszCommandString )
	{
		// Let the input pass us a "command string" that's colon delimited so that we can
		// do the breaking up and manipulating of the string instead of doing that in the
		// input function.

		CUtlStringList strings;
		V_SplitString( pszCommandString, ":", strings );

		// We should have received an entity name and an input name.
		Assert( strings.Count() == 2 );

		CDirectorJournalTask newTask;

		V_strcpy( newTask.m_strCategoryName.Access(), m_strCurrentJournalCategory );
		V_strcpy( newTask.m_strEntityName.Access(), strings[ 0 ] );
		V_strcpy( newTask.m_strInputToFire.Access(), strings[ 1 ] );

		m_JournalTasks.AddToTail( newTask );

		// For sanity, make sure we're aware if the journal starts getting very large.
		Assert( m_JournalTasks.Count() < 128 );
	}

	//------------------------------------
	//------------------------------------
	void ExecuteJournalCategory( const char *pszCategoryName );

public:
	CUtlVector<CDirectorJournalTask>		m_JournalTasks;
	CFmtStr									m_strCurrentJournalCategory;
};

//-------------------------------------------------------------------------------------------------
/**
 * The Director controls the pacing/tempo of the game experience
 */

class CDirector : public CGameEventListener, public CMemZeroOnNew
{
	DECLARE_CLASS_NOBASE( CDirector );

	// @TODO: Will fix these [8/11/2009 tom]
	friend class CDirectorTacticalServices;
	friend class CDirectorItemManager;
	friend class CDirectorMusicBanks;
	friend class CDirectorSessionManager;
	friend class CDirectorScriptedEventManager;
	friend class CDirectorVersusMode;
	friend class CDirectorSurvivalMode;
	friend class CDirectorScavengeMode;
	friend class CDirectorChallengeMode;
public:
	CDirector( void );
	virtual ~CDirector();

	void Init();

	const char *GetGameMode();
	const char *GetGameModeBase();
	const char *GetMapName();
	int GetSurvivorSet();
	bool IsL4D1Campaign();
	bool IsSinglePlayerGame();
	bool IsPlayingOnConsole();

	CDirectorTacticalServices *GetTacticalServices() const			{ return const_cast<CDirectorTacticalServices *>( m_pTacticalServices ); }
	CDirectorItemManager *GetItemManager() const					{ return const_cast<CDirectorItemManager *>( m_pItemManager ); }
	CDirectorMusicBanks *GetMusicBanks() const						{ return const_cast<CDirectorMusicBanks *>( m_pMusicBanks ); }
	CDirectorSessionManager *GetSessionManager() const				{ return const_cast<CDirectorSessionManager *>( m_pSessionManager ); }
	CDirectorScriptedEventManager *GetScriptedEventManager()  const	{ return const_cast<CDirectorScriptedEventManager *>( m_pScriptedEventManager ); }
	CDirectorVersusMode *GetVersusMode()  const						{ return const_cast<CDirectorVersusMode *>( m_pVersusMode ); }
	CDirectorSurvivalMode *GetSurvivalMode()  const					{ return const_cast<CDirectorSurvivalMode *>( m_pSurvivalMode ); }
	CDirectorScavengeMode *GetScavengeMode()  const					{ return const_cast<CDirectorScavengeMode *>( m_pScavengeMode ); }
	CDirectorChallengeMode *GetChallengeMode()  const				{ return const_cast<CDirectorChallengeMode *>( m_pChallengeMode ); }

	virtual void OnBeginChangeLevel( void );

	virtual void Reset( void );

	void Update( void );

	bool UpdateTransition();
	DirectorHealthkitConversionMode_t GetHealthkitConversionMode( float *pPercentageIfFixed );

	virtual void UpdateTempo();
	void DrawDebug( void );

	void FireGameEvent( IGameEvent *gameEvent );

	virtual void OnMapLoaded( void );
	virtual void OnRoundStart( void );											// A new round is starting.  This can either be a mission start, or transitioning into a checkpoint
	virtual void OnServerShutdown( void );
	void OnFlowDistancesInitialized( TerrorNavArea *zeroFlowArea );		// invoked when the TerrorNavMesh initializes flow distances
	void OnFlowDistancesRecomputed( TerrorNavArea *zeroFlowArea );		// invoked when the TerrorNavMesh recomputes flow distances during gameplay

	bool OnMapInvokedPanicEvent( CBasePlayer *pPlayerActivator = NULL, panic_event_reason_t reason = PANIC_EVENT_REASON_DEFAULT );	// an entity in the map emitted a "panic" event

	void OnCustomPanicStageFinished( void );

	const CUtlVector< CBaseEntity * > &GetForbiddenTargets( void ) const;		// return a list of entities to not shoot
	void RegisterForbiddenTarget( CBaseEntity *prop );
	void UnregisterForbiddenTarget( CBaseEntity *prop );

	int GetTotalElapsedMissionTime( void ) const;
	void SetNextMission( const char *mission );
	const char *GetNextMission( void ) const;
	int GetMissionRunID( void ) const;									// Returns an ID unique to this instance of playing a mission. Increments each new play start for any map.
	const char *GetOriginalMapName( void ) const;						// The file map name of part 1 for this mission, not the display name (so not the translated one)
	bool IsFirstMapInScenario( void ) const;							// Are we on the first map of this mission
	int GetMissionWipes( void ) const;

	void OnStartIntro( void );
	void OnFinishIntro( void );
	bool IsPlayingIntro( void ) const;

	bool IsInTransition( void ) const;									// return true if a map transition is occurring (including waiting for survivors to transition)
	bool IsTransitioned( void ) const;									// return true if a map transition brought us to this map
	bool IsTransitionScenarioRestart( void ) const;								// return true if the map transition was a scenario restart
	bool IsTransitioningToNextMap( void ) const;
	bool IsCheckpointStart() const;
	virtual void OnBeginTransition( bool continuing );
	void OnPlayerTransitioned( void );
	bool IsMissionStartMap( void ) const;								// Return true if the map is a mission start map
	bool IsSessionStartMap( void ) const;								// First map that we loaded into (could be any map in the campaign)
	bool IsMapRestart( void ) const { return m_isMapRestart; }			// Are we restarting the current map
	bool IsBackgroundMap( void ) const;									// Return true if we are using the background map population logic

	bool IsPlayingOuttroStatsCrawl( void ) const { return m_bPlayingOuttroStats; }
	void SetPlayingOuttroStatsCrawl( bool bPlayingOuttroStats ) { m_bPlayingOuttroStats = bPlayingOuttroStats; }

	void StartScenarioRestartTimer( float duration ) { m_scenarioRestartTimer.Start( duration ); }
	void ClearScenarioRestartTimer() { m_scenarioRestartTimer.Invalidate(); }
	ScenarioRestartReason GetScenarioRestartReason() const { return m_scenarioRestartReason; }	// only valid while m_scenarioRestartTimer is valid

	bool IsMissionPlaying( void ) const;								// The mission has started once all survivors have left the start
	bool IsMissionOver( void ) const;									// Returns true if the mission is over and restarting

	void OnChangeMissionVote( const char *missionName );

	void OnChangeChapterVote( char const *szNewBspName );

	bool IsAllBotGame( void ) const;									// Is the game made up entirely of bots
	bool IsAllBotSurvivorTeam( void ) const;							// Is the survivor team made up entirely of bots
	int GetMapNumber( void ) const;										// return the index of the map in the linear solo mode map sequence (0-N)
	int GetMapArcValue( void ) const;

	int GetAdditionalInfectedFlags( void ) const;
	void UpdateTempHealthDecayRate( void );

	bool IsAnySurvivorInCombat( void ) const;							// return true if CTerrorPlayer::IsInCombat() is true for any Survivor

	virtual void OnGameplayStart( void );
	void OnIncrementTeamScore( void );

	bool IsFinale( void ) const;										// return true if the finale has started

	void OnFinaleStarted( FinaleType_t finaleType = FT_STANDARD );		// The boss monsters are dead, so bring in the escape vehicle
	void OnFinaleEscapeStarted( void );									// The escape vehicle is on its way
	void OnFinaleEscapeVehicleReady( void );							// The escape vehicle has arrived and is ready for survivors
	void OnFinaleEscapeForceSurvivorPositions( const CUtlVector< CTerrorPlayer * > &survivors );	// Everyone made it on to the escape vehicle, so lock them in place
	void OnForceSurvivorPositions( const CUtlVector< CTerrorPlayer * > &survivors );	// lock survivors in place
	void OnReleaseSurvivorPositions( const CUtlVector< CTerrorPlayer * > &survivors );	// unlock survivor positions
	void OnFinaleEscapeFinished( void );								// The escap vehicle made it away.
	void OnFinalePause( void );									// The escap vehicle made it away.
	bool IsFinaleEscapeInProgress( void ) const;						// return true if the rescue vehicle is escaping
	bool IsFinaleWon( void ) const;										// return true if all finale generators are DONE and all zombies are dead	
	bool IsScenarioActive( void ) const;
	bool AreTeamsFlipped( void ) const;

	bool AreBossesProhibited() const;
	bool NoSurvivorBots( void ) const;

	int GetCommonInfectedLimit();
	float GetWanderingZombieDensityModifier( void ) const;

	void SetHordeEscapeCommonLimit( int iLimit );

	bool IsFinaleVehicleReady( void ) const;

	void AddSurvivorBot( SurvivorCharacterType character ) const;
	void AddSurvivorBot( const char *characterName ) const;

	bool AreAllSurvivorsInFinaleArea( void ) const;

	bool IsMobRushAllowed( void ) const;								// return true if a new mob rush can be started
	void OnMobRushStart( void );										// invoked when a new mob rush is started
	int GetMobSize( void ) const;										// return maximum allowed size of a mob at this point in time
	float GetMobSpawnMinInterval( void ) const;							// return minimum interval in seconds between mob spawns
	float GetMobSpawnMaxInterval( void ) const;							// return maximum interval in seconds between mob spawns

	bool AreWanderersAllowed( void ) const;								// return true if wandering zombies can spawn right now

	int GetNumReservedWanderers( void ) const;							// return the current count of wandering zombies that are reserved and can't be absorbed for a mob.
	int GetDesiredNumReservedWanderers( void ) const;					// return the number of wandering zombies that should be reserved

	void AddReservedWanderer() 			{ m_nNumReservedWanderers++; }
	void SubtractReservedWanderer()		{ m_nNumReservedWanderers--; }

	virtual int GetMaxPlayerZombies( void ) const;								// return maximum allowed number of specials
	float GetTimeSinceSpecialZombieKilled( ZombieClassType zombieClass ) const;	// return time since this kind of special zombie was last killed by a Survivor
	void DelayNextSpecialBotSpawn( float flDelayTime );			

	virtual bool IsClassAllowed( ZombieClassType zombieClass ) const;	// return true if a zombie of given class can be spawned

	bool AllowSurvivorRescue( void ) const;
	bool AllowWitchesInCheckpoints( void ) const;

	void OnCheckpointReached( void );									// invoked when the survivors reach a checkpoint

	// These are only called for PZ's (both bot and human). These will not get called for common infected.
	void OnZombieAdded( CTerrorPlayer *zombie );						// invoked when a zombie is added to the environment
	void OnZombieRemoved( CTerrorPlayer *zombie );						// invoked when a zombie is removed from the environment

	// This is called when any infected (common or special) is killed.
	void OnInfectedKilled( const CBaseCombatCharacter* pInfected, const CTakeDamageInfo& info );

	void OnSurvivorAdded( CTerrorPlayer *zombie );						// invoked when a Survivor is added to the environment

	void OnPlayerDeath( CTerrorPlayer *player );						// invoked when player dies

	virtual void OnPlayerDisconnected( CTerrorPlayer *player );					// invoked when a player disconnects from the server
	void OnTeamChanged( CTerrorPlayer *player, int oldTeam );			// invoked when a player changes teams

	void OnWitchAdded( Infected *witch );								// invoked when a Witch infected is added to the environment
	void OnWitchRemoved( Infected *witch );								// invoked when a Witch infected is removed from the environment

	ZombieClassType GetThreatType( void );						// what threat should we place when encountering a threat area
	bool OnThreatEncountered( TerrorNavArea *area );			// the given "threat" area just entered the active area set - put something dangerous in it!

	void OnFirstSurvivorLeftSafeArea( CTerrorPlayer *player );	// one guy left the safe area
	void OnLastSurvivorLeftSafeArea( void );							// no-one is left in the safe area

	bool HasAnySurvivorLeftSafeArea( void );
// 	bool IsTeamFrozen( void ) { return m_isTeamFrozen; }

	bool IsAnySurvivorInStartArea( void ) const;						// instantaneous check if any survivors are in the initial checkpoint or start area.
	bool IsAnySurvivorInExitCheckpoint( void ) const;					// instantaneous check if any survivors are in the exit checkpoint.

	bool IsTempoRelaxing( void ) const;									// return true if tempo is "relaxing"
	bool IsTempoAtPeak( void ) const;									// return true if tempo is at its peak (SUSTAIN_PEAK or PEAK_FADE)
	float GetMaximumIntensity( void ) const;							// return the maximum intensity value of the Survivors

	virtual bool SurvivorsCanLevelChange( void );						// return true if survivors are allowed to win the current map and transition to next
	void StartScenarioExit( void );
	void FinishScenarioExit( void );
	void RestartScenarioFromVote( const char *pStartMapName );

	void PlayerAvatarResetAll();
	void PlayerAvatarSet( edict_t *pEntity, KeyValues *pAvatar );
	KeyValues * PlayerAvatarGet( edict_t *pEntity );
	
	void PlayerAvatarUnpack( KeyValues *pAvatarInfo, int &team, SurvivorCharacterType &character );

	void FadeOutOnAllTanksDead( CBaseEntity *pBaseEntity );
	void FadeOutAfterDelay( CBaseEntity *pBaseEntity, float flMinDelay, float flMaxDelay );

	enum PlayerCountType
	{
		HUMAN_ONLY,
		ALL_PLAYERS,
		ALL_PLAYERS_PLUS_TANK
	};
	int GetPlayerCount( int teamNumber, PlayerCountType playerType ) const;	// returns the number of players on the team that are in the game or transitioning
	int GetActivePlayerCount( int teamNumber, PlayerCountType playerType ) const;	// returns the number of players on the team that are actually in the game
	bool IsTeamFull( int teamNumber, PlayerCountType playerType ) const;	// returns false if there are open spaces on the given team

// 	void SetAllowBotTakeover( bool bAllow ) { m_bAllowBotTakeover = bAllow; }
// 	bool AllowBotTakeover( void ) { return m_bAllowBotTakeover; }
// 
	void SetForceTankSpawn( bool bSpawn ) { m_bForceTankSpawn = bSpawn; }
	bool ForceTankSpawn( void ) { return m_bForceTankSpawn; }

	float GetBaseCommonAttackDamage( void ) const;
	float GetZombieAttackDamage( CTerrorPlayer *target ) const;			// return amount of damage from a basic zombie strike against players
	float GetZombieBreakableDamage( void ) const;						// return amount of damage from a basic zombie strike against breakables
	float GetHunterAttackDamage( void ) const;							// return amount of damage Hunter zombie does with a normal strike
	float GetTankDamage( CBaseEntity *entity ) const;					// return amount of damage from a Tank to the given entity
	float GetTankHealth( void ) const;									// return max Tank health

	int GetTankCount( void ) const;
	int GetWitchCount( void ) const;
	int GetTankLimit( void ) const;
	int GetWitchLimit( void ) const;
	void SetTankFrustrationEnabled( const bool bEnabled );
	bool IsTankFrustrationEnabled( void ) const;


	float GetTimeUntilNextMob( void ) const;							// return duration until next scheduled mob spawns

	float GetTimeUntilNextGhostWave( float deadTime = 0.0f );
	bool AreGhostsAllowedInFinale( void ) const;
	bool SpecialsShouldAdvanceOnSurvivors( void ) const;
	bool SpecialsShouldAssault( void ) const;
	bool SpecialsShouldRetreatToCover( void ) const;

	const TerrorNavAreaVector &FindIngressAreas( const Vector &here, float minRange, float maxRange );	// find areas where mobs can start their rush, searching from given position

	void TryOfferingTankBot( CBaseEntity *pTank, bool bLockForTakeover = true );	// Spawned a Tank bot, offer him to a PZ
	void TryOfferingTankFromLastMap( void );							// Try to restart the tank countdown from the last map

	bool IsTankInPlay( void ) const;									// is there a Tank thumping around right now?
	bool IsAnySurvivorBypassingTank( void ) const;						// is there a Tank thumping around and has a survivor cut and run?
	CTerrorPlayer *GetAcceptedTankOffer( float *spawnTime = NULL ) const;
	bool ShouldPlayBossMusic( void ) const;

	int GetTankReservedUserID( void ) const
	{
		return m_tankReservedUserID;
	}
	void ResetTankTakeover( void )
	{
		m_tankReservedUserID = 0;
	}
	float GetTankLotteryEntryRatio( void ) const
	{
		return m_tankLotteryEntryTimer.GetRemainingRatio();
	}
	float GetTankLotterySelectionRatio( void ) const
	{
		return m_tankLotterySelectionTimer.GetRemainingRatio();
	}

	bool IsWitchInPlay( void ) const;									// is there a Witch lurking somewhere nearby?

	void DebugHulkOffers( void );

	KeyValues *GetPopulationData( void );
	bool IsInfectedModelAllowedInLowViolence( const char *modelName ) const;

	void OnPlayerNavAreaChanged( CTerrorPlayer *player, CNavArea *enteredArea, CNavArea *leftArea );	// invoked when given player has moved into a new nav area
	void OnNavAreaRemoved( TerrorNavArea *area );

	void DirectorChangelevel( const char *pNextMap, const char *pLandmark );
	void EndScenario( ScenarioRestartReason reason );
	void OnEndScenario( EndScenarioGameEventInfo_t *pEventInfo );
	void Restart( void );
	void Rematch( void );
	void StartRematchVote();

	virtual void OnRestartMap();
	void HideScoreboard();

	bool IsUpdatingTeams( void ) const
	{
		return m_isUpdatingTeams;
	}

	int GetMegaMobSize();
	int GetMaxPendingMobCount();
	float GetPanicWavePauseMin();
	float GetPanicWavePauseMax();
	bool ShouldPausePanicWhenRelaxing();
	
	enum TempoStateType
	{
		BUILD_UP,
		SUSTAIN_PEAK,
		PEAK_FADE,
		RELAX
	};
	TempoStateType GetTempoState( void ) const
	{
		return m_tempoState;
	}

	virtual bool ShouldLockTempo();

	CBaseEntity *GetClosestActivePipeBomb( const Vector &pos ) const;	// return active (beeping) pipe bomb closest to the given position
	bool IsActivePipeBombInPlay( void ) const;							// return true if there is a beeping pipe bomb in the world, ready to explode
	int GetRescueableSurvivorCount( void ) const;

	SurvivorResponseCachedInfo m_SurvivorCachedInfoForResponseRules;

	bool GameModeHasRounds();
	bool	InSecondHalfOfRound( void ) { return m_bInSecondHalfOfRound; }
	void	ClearTeamScores( bool bCampaign );
	void	ClearScavengeScores( bool bFullMatch );
	void	UpdateCampaignScores( void );

	int		GetTankPZAttempts( void ) { return m_iTankAttempts; }
	void	ResetTankPZAttempts( void ) { m_iTankAttempts = 0; }

//	bool IsScavengeRoundActive( void ) const;

	bool HaveAllSurvivorsLeftSafeArea( void ) const { return m_haveAllSurvivorsLeftSafeArea; }

	//-----------------------------------------------------
	// Core pace tuning variable accessors
	//-----------------------------------------------------
	float GetSpecialRespawnInterval();
	float GetSpecialSlotCountdownTime();

	float GetSpecialInhibitSpawnTimeRemaining( int zombieType ) const;
	float GetSpecialSlotTimeRemaining( int slot ) const;
	int GetNumSpecialSlots( void ) const { return m_specialSlots.Count(); }

	DIRECTOR_SCRIPT_HOOK_CONVAR( float, BuildUpMinInterval );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, RelaxMinInterval );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, RelaxMaxInterval );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, RelaxMaxFlowTravel );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, SustainPeakMinTime );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, SustainPeakMaxTime );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, MobMinSize );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, MobMaxSize );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, MobRechargeRate );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, IntensityThreshold );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, IntensityRelaxThreshold );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, GauntletMovementThreshold );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, GauntletMovementTimerLength );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, GauntletMovementBonus );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, GauntletMovementBonusMax );
	DIRECTOR_SCRIPT_HOOK_CONVAR( int, MusicDynamicMobSpawnSize );
	DIRECTOR_SCRIPT_HOOK_CONVAR( int, MusicDynamicMobStopSize );
	DIRECTOR_SCRIPT_HOOK_CONVAR( int, MusicDynamicMobScanStopSize );
	DIRECTOR_SCRIPT_HOOK_CONVAR( int, SurvivorMaxIncapacitatedCount );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, SpecialInitialSpawnDelayMin );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, SpecialInitialSpawnDelayMax );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, ZombieGhostDelayMin );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, ZombieGhostDelayMax );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, SurvivalSetupTime );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, SpawnBehindSurvivorsDistance );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, TankRunSpawnDelay );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, FinaleClearTimeout );
	DIRECTOR_SCRIPT_HOOK_CONVAR( int, FinaleClearCount );
	DIRECTOR_SCRIPT_HOOK_CONVAR( int, ZombieDontClear );
	DIRECTOR_SCRIPT_HOOK_CONVAR( float, ZombieDiscardRange );
	DIRECTOR_SCRIPT_HOOK_CONVAR( int, ClearedWandererRespawnChance );
	DIRECTOR_SCRIPT_HOOK_CONVAR_RAW( float, NearAcquireTime, NearAcquireTime );
	DIRECTOR_SCRIPT_HOOK_CONVAR_RAW( float, NearAcquireRange,NearAcquireRange );
	DIRECTOR_SCRIPT_HOOK_CONVAR_RAW( float, FarAcquireTime, FarAcquireTime );
	DIRECTOR_SCRIPT_HOOK_CONVAR_RAW( float, FarAcquireRange,FarAcquireRange );

	DIRECTOR_SCRIPT_HOOK( int, ShouldAllowSpecialsWithTank, false );
	DIRECTOR_SCRIPT_HOOK( int, ShouldAllowMobsWithTank, false );
	DIRECTOR_SCRIPT_HOOK( int, ShouldConstrainLargeVolumeSpawn, true );
	DIRECTOR_SCRIPT_HOOK( int, ShouldIgnoreClearStateForSpawn, false );


	float GetIntensityRelaxAllowWanderersThreshold();
	float GetAveragedSurvivorSpan() const  { return m_fAvgSurvivorSpan; }
	float GetAveragedSurvivorSpeed() const { return m_fAvgSurvivorSpeed; }

	float GetFurthestSurvivorFlow() const { return m_fFurthestSurvivorFlowDistance; }

	float GetHoldoutCooldownEndTime( void );
	void SetHoldoutCooldownEndTime( float fTime );
	void ForceNextStage(void);
	void ClearCachedBotQueries( void );

	//-----------------------------------------------------
	// Script support
	//-----------------------------------------------------
	enum ScriptLevels_t
	{
		BASE_SCRIPT,
		MAP_SCRIPT,
		LOCAL_SCRIPT,
		CHALLENGE_SCRIPT,

		NUM_SCRIPT_LEVELS,
	};

	virtual bool InitScripts();
	void TermScripts();
	void TermScriptLevel( int scriptLevel );
	void RunScript( const char *pszScript, ScriptLevels_t level );
	bool RunSingleScript( const char *pszScript, ScriptLevels_t level );
	void BeginLocalScript( const char *pszScript );
	void EndLocalScript();
	void InitChallengeScope();

	float GetScriptValue( const char *pszName, float defaultValue ); // @TODO: Optimize! [2/12/2009 tom]
	float GetScriptValue( const char *pszName, float defaultValue ) const { return (const_cast<CDirector *>(this))->GetScriptValue( pszName, defaultValue ); }

	int GetScriptValue( const char *pszName, int defaultValue ); // @TODO: Optimize! [2/12/2009 tom]
	int GetScriptValue( const char *pszName, int defaultValue ) const { return (const_cast<CDirector *>(this))->GetScriptValue( pszName, defaultValue ); }

	Vector GetScriptValue( const char *pszName, Vector defaultValue );
	Vector GetScriptValue( const char *pszName, Vector defaultValue ) const { return (const_cast<CDirector *>(this))->GetScriptValue( pszName, defaultValue ); }

	const char *GetScriptValue( const char *pszName, const char *pDefault, char *pBuffer, int nBufferBytes ); // @TODO: Optimize! [2/12/2009 tom]
	const char *GetScriptValue( const char *pszName, const char *pDefault, char *pBuffer, int nBufferBytes )  const { return (const_cast<CDirector *>(this))->GetScriptValue( pszName, pDefault, pBuffer, nBufferBytes ); }

	CScriptScope *GetScriptScope( ScriptLevels_t level );
	HSCRIPT GetScriptOptionsTable( void ) { return m_ScriptOptionsTable; }

	int ScriptGetPendingMobCount() const;
	int ScriptGetCommonInfectedCount() const;
	void ScriptUserDefinedEvent1() const;
	void ScriptUserDefinedEvent2() const;
	void ScriptUserDefinedEvent3() const;
	void ScriptUserDefinedEvent4() const;
	bool ScriptAreAllSurvivorsInBattlefield() const;
	HSCRIPT ScriptGetClosestCharacterWhoIsIT( HSCRIPT hActor ) const;
	HSCRIPT ScriptGetClosestSurvivorOrigin( const Vector &pos, bool includeIncap, bool includeOnRescueVehicle ) const;
	HSCRIPT ScriptGetHighestFlowSurvivor() const;
	HSCRIPT ScriptGetLowestFlowSurvivor() const;
	HSCRIPT ScriptGetRandomSurvivor() const;
	float ScriptGetTimeSinceSpecialZombieKilled( int zombieClass ) const;
	void ScriptRegisterForbiddenTarget( HSCRIPT hTarget );
	void ScriptUnregisterForbiddenTarget( HSCRIPT hTarget );
	HSCRIPT ScriptGetClosestActivePipeBomb( const Vector &pos ) const;
	void WarpAllSurvivorsToCheckpoint() const;
	void WarpAllSurvivorsToBattlefield() const;
	void WarpAllSurvivorsToFinale() const;
	void SetScavengeItemsRemaining( int count );						// keeps the director's count and the networked count in step

	void ResetMobTimer();
	void PlayMegaMobWarningSounds();
	void L4D1SurvivorGiveItem();
	bool L4D1SurvivorClaimItemGiveIfSet( void );
	void ResetSpecialTimers();

	//-----------------------------------------------------
	// Environmental Queries
	//-----------------------------------------------------
	bool IsLocationFoggedToSurvivors( const Vector &vecLocation ) const;

	void IncrementScavengeTeamScore( int iTeam, CBaseEntity *pPourActivator = NULL );
	void InitiateEndScenario();

	int GetCampaignRandomValue( void ) { return m_iCampaignRandomNum; }	// random 0-100 value that stays constant within a campaign

	EHANDLE GetLastPourActivator( void ) const { return m_hLastPourActivator; }

protected:
	void SwapTeams();

	void PlayerAvatarSet( XUID xuid, KeyValues *pAvatar );
	void OnPlayerAvatarUpdated( XUID xuid, KeyValues *pOld, KeyValues *pNew );

	void SetLotteryTank( CBaseEntity *pTank, bool bLockForTakeover );
	void ReleaseLotteryTank( void );

protected: // private:

	bool m_isUpdatingTeams;
	void RespawnPlayers( void );
	void ResetResponseRulesOnRoundStart( void );
	void QueueEntitiesToFadeOut( );
	void FadeOutQueuedEntities( );

protected:
	void ExitScenario();
	virtual void OnForcedRestart();
	virtual void CheckForSurvivorsLeavingSafeArea( void );
protected: // private:

	void RestartScenario();
	void OnFinaleWon();
	bool CheckConvarForcedRestart();
	void CheckForDeadPlayers();
	void SpawnAllScavengeItems( void );

	bool m_showedCredits;

	int m_iTankAttempts;

public:
	CUtlMap< XUID, KeyValues * > m_mapPlayerAvatars;			// player avatars assigned by matchmaking

protected: // private:
	struct FadeOutInfo_t
	{
		EHANDLE m_hEntity;
		float m_flFadeStartTime;	// Time when we will start trying to fade this prop (wait for players to look away from it, etc.)
		float m_flFadeTimeout;		// Time when we will go ahead and fade the prop unconditionally
	};

	CUtlVector< EHANDLE > m_hFadeOutOnTankDeath;
	CUtlVector< FadeOutInfo_t > m_hFadeOutNow;

	bool m_hasAnySurvivorLeftSafeArea;									// true if at least one Survivor has left the start spawn
	bool m_haveAllSurvivorsLeftSafeArea;								// true if all Survivors have left the start spawn
	
	enum EscapeStateType
	{
		ESCAPE_NOT_STARTED,
		ESCAPE_VEHICLE_WAITING,
		ESCAPE_VEHICLE_LEAVING,
		ESCAPE_VEHICLE_ESCAPED,
	};
	EscapeStateType m_escapeState;

protected:
	void FullRestart();
protected: // private:

	void NewPlayerPossessBot( DirectorNewPlayerType_t &data, SurvivorBot *bot );
	bool TryToTakeOverCharacter( DirectorNewPlayerType_t &data, SurvivorCharacterType character );
	bool NewPlayerFindAndPossessBot( DirectorNewPlayerType_t &data );
	void JoinNewPlayer( DirectorNewPlayerType_t &data );
	void JoinNewPlayerInternal( int iRequestedTeam, SurvivorCharacterType requestedCharacter, DirectorNewPlayerType_t &data );
	bool IsHumanSpectatorValid( SurvivorBot *pBot );

	void UpdateTestLoop();

protected:
	virtual void OnTeamsReady( void );

protected: // private:
// 	bool m_isTeamReady;													// Do we have a full survivor team that has had time to equip itself?
// 	CountdownTimer m_teamReadyCountdown;								// Time for survivors to equip themselves after everyone connects
// 	bool m_isTeamFrozen;												// Is survivor team frozen waiting for players to join
// 	float m_flTeamUnfreezeTime;											// Time at which we will unfreeze the team
// 	float m_flForceUnfreezeTime;										// Time to force the team to unfreeze
// 	bool m_bAllowBotTakeover;

	bool m_bForceTankSpawn;												// Forces a tank to spawn during FINALE_HORDE_ATTACK_1 (and moves to FINALE_HALFTIME_BOSS)

	CountdownTimer m_tankTimer;											// for limiting successive special zombies (ie: hulks)
	CountdownTimer m_tankLotteryEntryTimer;								// for setting up the selection for giving a tank to the PZs
	CountdownTimer m_tankLotterySelectionTimer;							// Time to display who wins the lottery, then award the tank.
	EHANDLE m_hLotteryTank;

	TempoStateType m_tempoState;
	CountdownTimer m_tempoTimer;										// time to stay in a state
	void OnTempoPeaked( void );											// when tempo changes from BUILD_UP to SUSTAIN_PEAK - a Survivor is pegged
	float m_relaxFlowAnchor;											// the highest team member flow when we entered the RELAX state

	TerrorNavAreaVector m_ingressAreas;									// list of previously computed ingress areas

	int m_witchCount;
	int m_tankCount;													// number of active Tanks
	float m_tankFlowAnchor;												// the highest team member flow when the most recent tank spawned
	int m_specialZombieCount;
	int m_humanZombieCount;
	CountdownTimer m_ghostWaveTimer;
	bool m_tankFrustrationEnabled;

	int m_iHordeEscapeCommonLimit;

	int m_iFlowTrackingIndex;
	float m_fMinSurvivorFlow[SURVIVOR_FLOW_TRACKING_GRANULARITY];
	float m_fMaxSurvivorFlow[SURVIVOR_FLOW_TRACKING_GRANULARITY];
	CountdownTimer m_flowCalculateTimer;

	float m_fAvgSurvivorSpan;		// Distance (along the flow) between the most and least progressed survivor, measured over the sampling window
	float m_fAvgSurvivorSpeed;		// Rate of movement along the flow, measured over the sampling window
	float m_fFurthestSurvivorFlowDistance;	// Furthest distance along the flow we've seen

	CountdownTimer m_orphanTimer;										// timer for checking for orphan zombies to discard

	CountdownTimer m_scenarioCheckTimer;								// timer to throttle end-of-scenario checks
	CountdownTimer m_scenarioRestartTimer;								// timer to delay scenario restart
	CountdownTimer m_scenarioExitTimer;									// exit the mission and return to the lobby
	bool m_isScenarioActive;											// is a game in progress?
	bool m_bHumanSurvivorsHadConnected;
	bool m_bHumansHadConnected;
	ScenarioRestartReason m_scenarioRestartReason;						// only valid while m_scenarioRestartTimer is valid

	int m_survivorCountAtLastCheckpoint;								// the number of survivors on the team at the previous checkpoint

	bool m_isTransitionPause;											// Are we paused while waiting for players to connect after a transition?
	bool m_anyPlayersTransitioned;										// True after a player transitions across a changelvel
	bool m_wasTransitioned;												// Flag that is set the entire map after a changelevel transition
	static bool m_isScenarioRestart;									// Are we restarting the entire scenario
	bool m_isMapRestart;												// Are we restarting the same map
	static bool m_isTransitioning;										// Edge-triggered flag that is true from before a changelevel is triggered until just after the map is loaded	
	bool ProcessTransitionRestoration( void );							// process post-transition restoration of state - return true if restore is in progress
	bool m_bIsPlayingIntro;
	bool m_bPlayingOuttroStats;

	CountdownTimer m_mobSpawnTimer;							// when to spawn mob
	CountdownTimer m_ambientMobSpawnTimer;
	IntervalTimer m_timeSinceSpecialKilled[ NUM_ZOMBIE_CLASSES ];	// timestamp when last special of given class died
	CountdownTimer m_inhibitSpawnTimer[ NUM_SPECIAL_ZOMBIES ];	// while these count down, dont spawn the associated type of zombie

	CUtlVectorFixedGrowable<CountdownTimer,3> m_specialSlots;

	CountdownTimer m_witchSpawnTimer;						// enforce minimum time between Witches

	float m_maxMobSize;										// maximum allowed mob size
	float m_maxMobGrowRate;

	float m_savedMobSpawnTime;								// time left in m_mobSpawnTimer when a transition started
	float m_savedTankTime;									// time left in m_tankTimer when a transition started
	int m_savedTankUserID;									// user ID of player waiting for tank spawn when a transition started
	int m_tankReservedUserID;								// user ID of player who has the right to control the active tank

	int m_nNumReservedWanderers;							// Expresses the number of reserved wanderers ALIVE in the map CURRENTLY.

	int m_nScavengeItemsRemaining;							// Current number of scavenge items in the map
	EHANDLE m_hLastPourActivator;

	void UpdateMobSpawns( void );								// spawn mobs of enemies that rush toward the Survivors
	void UpdateTankSpawns( void );								// spawn tanks that have accepted offers
protected:
	void RandomizeSpecialSpawnTimers( void );
	virtual void UpdateSpecialSpawns( void );				// spawn special zombies (Boomer, Smoker, etc)
	virtual bool ShouldAllowSpecialSpawns( void );			// Can we spawn specials right now?

protected: // private:
	void SpawnMobs( void );									// Actually spawn the zombie mobs

	IntervalTimer m_scenarioElapsedTime;					// Restarted when the scenario starts, increments across map transitions etc
	float m_previousScenarioElapsedTime;					// Used to transition elapsed time
	char m_originalMapName[MAX_MAP_NAME];
	void UpdateScenarioState( void );

	CountdownTimer m_rescueTimer;							// when to check for rescuable survivors
	CUtlVector< CHandle< CSurvivorRescue > > m_rescuableSurvivors;	// survivors who are calling for help
	void CreateRescuableSurvivors( void );					// checks for survivors eligible for rescue and activates a nearby info_survivor_rescue
	void TryToStartSurvivorRescue( bool isInFinaleOrBattlefield, CTerrorPlayer *survivorToRescue );

	CountdownTimer m_acceptedRespawnTimer;
	CUtlVector< CHandle< CTerrorPlayer > > m_acceptedOffers;	// Queue of zombies who have accepted e.g. hulk offers and are waiting for valid spawn spots

	KeyValues *m_populationData;
protected: // private:

	int m_missionRunID;										// Each "new game" in a session will have a new ID
	int m_missionRunIDInPlay;								// The ID of the last game to "officially start"

	int m_mapNumber;
	int m_nSessionStartMapNumber;

	CountdownTimer m_panicEventCooldownTimer;				// don't allow rapid-fire panic events
	CountdownTimer m_panicEventRestartThrottle;				// shorter time window throttle

	int m_missionWipes;

	enum { NUM_THREAT_TYPES = 3 };
	ZombieClassType m_threatRoster[ NUM_THREAT_TYPES ];
	int m_threatRosterIndex;
protected:
	virtual void ShuffleThreatRoster( ZombieClassType lastThreat = NUM_ZOMBIE_CLASSES ); 
protected: // private:


	CUtlVector< CHandle< CBaseEntity > > m_activePipeBombVector;		// updated periodically
	CountdownTimer m_pipeBombUpdateTimer;
	void AuditActivePipeBombs( void );

	CUtlVector< CBaseEntity * > m_forbiddenTargets;

	// Script support
	void PostRunScript();
	CScriptScope m_Scripts[NUM_SCRIPT_LEVELS];
	CScriptScope m_ScriptOptionsTable;
	HSCRIPT m_hScriptUpdateFuncs[NUM_SCRIPT_LEVELS];
	CountdownTimer m_ScriptUpdateTimer;
	float m_flScriptUpdateRate;

	bool m_bShowRoundEndScoreboard;
	bool	m_bInSecondHalfOfRound;			// Have we already restarted mid-round and flipped the teams on this level
	bool	m_bChangelevelOnRoundRestart;
	bool m_rematchVoteInProgress;
	CountdownTimer m_NewRoundTransitionPeriod;		// Don't bother checking states until this is over.

	bool m_bScriptRequestingL4D1SurvivorItemGive;


	friend void Cmd_FadeCrosshair_f( const CCommand &args );

	bool	m_bAllowThreatTank;
	int		m_iInfectedFirstSlot; //Used in Versus and Scavenge to randomize the first set of infected that will spawn.

	int m_iCampaignRandomNum;
	SurvivorCharacterType m_iIntroActor;
	bool m_bSetIntroActor;

public:
	// One-off check for which character performed the c6m1 intro (zoey or francis)
	SurvivorCharacterType GetIntroActor( void ) const { return m_iIntroActor; }

	int GetInfectedFirstSlot( void ) { return m_iInfectedFirstSlot; }
	int GetFinaleTankLimit();

	virtual bool ShouldReselectCustomFinale();

	virtual bool ShouldShowCredits() { return true; }

	virtual void DiscardOrphanInfected();

	virtual int GetBaseSpecialLimit( ZombieClassType zombieClass  ) const;
	virtual int GetDominatorLimit( void ) const;

	virtual int DrawDebug( int iLine ) { return iLine; }

	void SetShowRoundEndScoreboard() { m_bShowRoundEndScoreboard = true; }

public:
	CDirectorJournal	*AccessJournal()	{ return &m_Journal; }
protected: // private:
	CDirectorJournal	m_Journal;

private:
	CDirectorTacticalServices *m_pTacticalServices;
	CDirectorItemManager *m_pItemManager;
	CDirectorMusicBanks *m_pMusicBanks;
	CDirectorSessionManager *m_pSessionManager;
	CDirectorScriptedEventManager *m_pScriptedEventManager;
	CDirectorVersusMode *m_pVersusMode;
	CDirectorSurvivalMode *m_pSurvivalMode;
	CDirectorScavengeMode *m_pScavengeMode;
	CDirectorChallengeMode *m_pChallengeMode;
};

class CDirectorComponent : public CMemZeroOnNew
{
	DECLARE_CLASS_NOBASE( CDirectorComponent )
public:
	inline CDirector *GetOuter() const { return TheDirector; }

	CDirectorTacticalServices *GetTacticalServices() const			{ return GetOuter()->GetTacticalServices(); }
	CDirectorItemManager *GetItemManager() const					{ return GetOuter()->GetItemManager(); }
	CDirectorMusicBanks *GetMusicBanks() const						{ return GetOuter()->GetMusicBanks(); }
	CDirectorSessionManager *GetSessionManager() const				{ return GetOuter()->GetSessionManager(); }
	CDirectorScriptedEventManager *GetScriptedEventManager()  const	{ return GetOuter()->GetScriptedEventManager(); }
	CDirectorVersusMode *GetVersusMode()  const						{ return GetOuter()->GetVersusMode(); }
	CDirectorSurvivalMode *GetSurvivalMode()  const					{ return GetOuter()->GetSurvivalMode(); }
	CDirectorScavengeMode *GetScavengeMode()  const					{ return GetOuter()->GetScavengeMode(); }
};

class CInfoDirector : public CPointEntity
{
public:

	DECLARE_DATADESC();
	DECLARE_CLASS( CInfoDirector, CPointEntity );

	CInfoDirector();
	virtual ~CInfoDirector();
	void InputPanicEvent( inputdata_t &inputdata );
	void InputScriptedPanicEvent( inputdata_t &inputdata );
	void InputForcePanicEvent( inputdata_t &inputdata );
	void InputEndCustomScriptedStage( inputdata_t &inputdata );
	void InputForceSurvivorPositions( inputdata_t &inputdata );
	void InputReleaseSurvivorPositions( inputdata_t &inputdata );
	void InputStartIntro( inputdata_t &inputdata );
	void InputFinishIntro( inputdata_t &inputdata );
	void InputFireConceptToAny( inputdata_t &inputdata );
	void InputIncrementTeamScore( inputdata_t &inputdata );
	void InputBeginScript( inputdata_t &data );
	void InputEndScript( inputdata_t &data );
	void InputOpenJournalForWrite( inputdata_t &data );
	void InputWriteToJournal( inputdata_t &data );
	void InputExecuteJournalCategory( inputdata_t &data );
	void InputEnableTankFrustration( inputdata_t &inputdata );
	void InputDisableTankFrustration( inputdata_t &inputdata );
	void OnGameplayStart();
	void OnPanicEventFinished();
	void OnCustomPanicStageFinished();
	void OnTeamScored();

	void OnScavengeRoundStart();
	void OnScavengeOvertimeStart();
	void OnScavengeOvertimeCancel();
	void OnScavengeTimerExpired();
	void OnScavengeIntensityChanged( int nIntensity );
	void OnUserDefinedScriptEvent( int nEventNumber );	// NOTE: nEventNumber is 0-based, while the labels for these start at 1 in the fgd

	COutputEvent m_OnGameplayStart;
	COutputEvent m_OnPanicEventFinished;
	COutputEvent m_OnCustomPanicStageFinished;
	COutputEvent m_OnTeamScored;

	COutputEvent m_OnScavengeRoundStart;
	COutputEvent m_OnScavengeOvertimeStart;
	COutputEvent m_OnScavengeOvertimeCancel;
	COutputEvent m_OnScavengeTimerExpired;
	COutputInt	 m_OnScavengeIntensityChanged;

	const static int MAX_USER_DEFINED_SCRIPT_EVENTS = 4;
	COutputEvent m_OnOnUserDefinedScriptEvent[MAX_USER_DEFINED_SCRIPT_EVENTS];
};

class MissionWon
{
public:
	bool operator()( CTerrorPlayer *player );
};

//-------------------------------------------------------------------------------------------------
class RemoveWanderersScan
{
public:
	bool operator()( CNavArea *baseArea )
	{
		TerrorNavArea *area	= (TerrorNavArea *)baseArea;

		area->ClearSpawnCount();

		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
class AttackClosestSurvivor
{
public:
	AttackClosestSurvivor( void )
	{
		m_count = 0;
	}

	bool operator() ( INextBot *bot );

	int m_count;
};


inline bool CDirector::IsScenarioActive( void ) const
{
	return m_isScenarioActive;
}

inline bool CDirector::IsMissionPlaying( void ) const
{
	return m_missionRunID == m_missionRunIDInPlay;
}

inline bool CDirector::IsMissionOver( void ) const
{
	return m_scenarioRestartTimer.HasStarted();
}

inline void CDirector::SetHordeEscapeCommonLimit( int iLimit )
{
	m_iHordeEscapeCommonLimit = iLimit;
}

inline bool CDirector::IsTempoRelaxing( void ) const
{
	return (m_tempoState == RELAX) || (m_tempoState == PEAK_FADE);
}

inline bool CDirector::IsTempoAtPeak( void ) const
{
	return ( m_tempoState == SUSTAIN_PEAK || m_tempoState == PEAK_FADE );
}

inline int CDirector::GetMissionRunID( void ) const
{
	return m_missionRunID;
}

inline const char *CDirector::GetOriginalMapName( void ) const
{
	return m_originalMapName;
}

inline bool CDirector::IsTankInPlay( void ) const
{
	return ( m_tankCount > 0 );
}

inline int CDirector::GetTankCount( void ) const
{
	return m_tankCount;
}

inline int CDirector::GetWitchCount( void ) const
{
	return m_witchCount;
}

inline bool CDirector::IsWitchInPlay( void ) const
{
	return GetWitchCount() > 0;
}

inline float CDirector::GetTimeUntilNextMob( void ) const
{
	if ( m_mobSpawnTimer.HasStarted() )
	{
		return m_mobSpawnTimer.GetRemainingTime();
	}
	return 9999999.9f;
}

inline int CDirector::GetRescueableSurvivorCount( void ) const
{
	return m_rescuableSurvivors.Count();
}

inline bool CDirector::IsActivePipeBombInPlay( void ) const
{
	return ( m_activePipeBombVector.Count() > 0 );
}

inline void CDirector::SetTankFrustrationEnabled( const bool bEnabled )
{
	m_tankFrustrationEnabled = bEnabled;
}

inline bool CDirector::IsTankFrustrationEnabled( void ) const
{
	return m_tankFrustrationEnabled;
}


inline float SurvivorResponseCachedInfo::GetDistanceBetweenSurvivors( SurvivorCharacterType a, SurvivorCharacterType b ) const RESTRICT
{
	Assert( a < NUM_SURVIVOR_CHARACTERS );
	Assert( b < NUM_SURVIVOR_CHARACTERS );
	return m_SurvToSurvDistances[a][b];
};

inline int SurvivorResponseCachedInfo::NumSurvivorsInSafeRoom( void ) const RESTRICT 
{
	return m_survivorsInsideSafeRoom;
}

inline int SurvivorResponseCachedInfo::NumSurvivorsOutSafeRoom( void ) const RESTRICT 
{
	return m_survivorsOutsideSafeRoom;
}

inline int SurvivorResponseCachedInfo::NumLivingSurvivors( void ) const RESTRICT 
{
	return m_survivorsInsideSafeRoom + m_survivorsOutsideSafeRoom;
}




#endif // _DIRECTOR_H_
