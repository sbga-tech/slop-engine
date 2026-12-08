// TerrorGamerules.h
// Stub gamerules for Terror
// Copyright (c) 2006 Turtle Rock Studios, Inc.

#ifndef TERROR_GAMERULES_H
#define TERROR_GAMERULES_H

#ifdef _WIN32
#pragma once
#endif

#include "cs_gamerules.h"
#include "convar.h"
#include "cs_shareddefs.h"
#include "gamevars_shared.h"

#include "scriptedmode_hud.h"

#ifdef CLIENT_DLL
	#include "clientterrorplayer.h"
#else
	#include "terrorplayer.h"
	#include "steam/steam_gameserver.h"
#endif

#define MAX_SCAVENGE_ROUNDS 5

class CTerrorGameRulesProxy : public CCSGameRulesProxy
{
public:
	DECLARE_CLASS( CTerrorGameRulesProxy, CCSGameRulesProxy );
	DECLARE_NETWORKCLASS();
};


class CTerrorGameRules : public CCSGameRules
{
public:
	DECLARE_CLASS( CTerrorGameRules, CCSGameRules );

	CTerrorGameRules();

	virtual bool PlayersAllowedToAttack( void ) const;
	virtual float GetBuyTimeLength() const { return 0.0f; }
	virtual const CViewVectors* GetViewVectors( void ) const;

	virtual float GetAmmoDamage( CBaseEntity *pAttacker, CBaseEntity *pVictim, int nAmmoType );

	virtual const unsigned char *GetEncryptionKey( void ) { return NULL; } // both the client and server need this key.  we're using NULL, to avoid needing the .ctx files.

	static bool IsCoopMode();
	static bool IsRealismMode();
	static bool IsVersusMode();
	static bool IsSurvivalMode();
	static bool IsScavengeMode();
	static bool IsSoloMode();

	static bool HasPlayerControlledZombies();
	static bool IsTeamOnTeamMode();
	static bool IsSingleChapterMode();
	static bool AllowSurvivorRescue();

	static bool IsGenericCooperativeMode();
	static bool HasConfigurableDifficultySetting();

	bool IsInIntro();
	void SetInIntro( bool bInIntro );

	static KeyValues * GetMissionInfo();
	static KeyValues * GetMissionFirstMap( KeyValues **ppMissionInfo = NULL );
	static KeyValues * GetMissionCurrentMap( KeyValues **ppMissionInfo = NULL );
	static KeyValues * GetMissionNextMap( KeyValues **ppMissionInfo = NULL );
	static bool IsMissionFinalMap();
	static bool IsOriginalCampaign();
	static bool IsL4D1Campaign( int *pNum = NULL );
	static bool IsRiverCampaign();
	static bool	IsWeaponPrecacheAllowed( const char *pWeaponName );
	static int GetSurvivorSet( void );
	static int FastGetSurvivorSet( void );

	void	IncrementTeamScore( int iTeam );
	void	IncrementCampaignScore( int iTeam );
	void	RecordInfectedDamageForVersus( int iDamage );
	void	IncrementScavengeTeamScore( int iTeam );
	void	IncrementScavengeMatchScore( int iTeam );
	void	ClearTeamScores( bool bFullCampaign );
	void	ClearScavengeScores( bool bFullMatch );
	int		GetTeamScore( int iTeam, bool bFullCampaign );
	void	UpdateChapterScores( void );
	int		GetChapterScore( int iTeam );
	int		GetScavengeTeamScore( int iTeam, int iRound = -1 );
	int		GetScavengeRoundHalfScore( bool bFirstHalf, int iRound = -1 );
	int		GetScavengeMatchScore( int iTeam );
	float	GetTeamRoundTime( int iTeam );
	void	SetCampaignScores( int iTeamA, int iTeamB );
	void	SetTeamRoundTime( int iTeam, float flTime );
	void	InitVersusCompletionScore( void );
	int		GetVersusMaxCompletionScore( void );
	int		GetVersusTeamFor( int iTeam ) const;
	
	bool	IsCurrentRoundActive( void ) const;
	void	SetRoundStartTime( float flTime );
	void	SetRoundEndTime( float flTime );
	void	SetScavengeItemsRemaining( int nCount );
	void	SetScavengeItemsGoal( int nCount );
	float	GetRoundStartTime( void ) const;
	float	GetRoundEndTime( void ) const;
	float	GetRoundDuration( int iTeam ) const;
	float	CalculateRoundDuration( void ) const;
	void	OverrideRoundDuration( int iTeam, float flTime );
	float	GetTeamBestRoundTime( void ) const;
	float	GetAccumulatedTime( void ) const;
	float	GetRemainingAccumulatedTime( void ) const;
	int		GetScavengeItemsRemaining( void ) const;
	int		GetScavengeItemsGoal( void ) const;
	void	ClearAccumulatedTime( void );
	void	ClearRoundDurations( void );
	void	AccumulateTime( float flTime );

	void	IncrementRoundNumber( void );
	int		GetRoundNumber( void ) const;
	void	ResetRoundNumber( void );
	void	SetRoundLimit( int nLimit );
	int		GetRoundLimit( void ) const;
	void	SetWinningTeamNumber( int iTeam, int iRound = -1 );
	int		GetWinningTeamNumber( int iRound = -1 ) const;

	void OnMatchEvent( KeyValues *pEvent );

	float	GetSurvivalMedalTime( SurvivalMedal_t nMedal ) const;
	SurvivalMedal_t GetSurvivalMedalForTime( float flTime ) const;
	
	char const * GetSurvivalLeaderboardName( char *chBuffer, int nBytes );
	void	DownloadSurvivalStats( void );
#ifdef CLIENT_DLL
	void	OnSurvivalStatsDownloaded( int iPlayerSlot, uint64 uiValue );
#endif

	// @TODO: remove this and count on the generic HUD elements everywhere
	void	SetHoldoutCooldownEndTime( float flTime );
	float	GetHoldoutCooldownEndTime( void ) const;

	// someday all the above will become ScriptedMode, and it can go away, as can this comment
	// this is really a genericized HUD config for ScriptedMode, but here so it networks easily
	void	SetScriptedHUDInt( int iIdx, int iVal )				  { m_iScriptedHUDInts.Set( iIdx, iVal ); }
	int		GetScriptedHUDInt( int iIdx )						  { return m_iScriptedHUDInts[iIdx]; }
	void	SetScriptedHUDFloat( int iIdx, float fVal )			  { m_fScriptedHUDFloats.Set( iIdx, fVal); }
	float	GetScriptedHUDFloat( int iIdx )						  { return m_fScriptedHUDFloats[iIdx]; }
	void    SetScriptedHUDFlags( int iIdx, int iFlags )			  { m_iScriptedHUDFlags.Set( iIdx, iFlags ); }
	int		GetScriptedHUDFlags( int iIdx )						  { return m_iScriptedHUDFlags[iIdx]; }

	void    SetScriptedHUDPosX( int iIdx, float fVal )			  { m_fScriptedHUDPosX.Set( iIdx, fVal ); }
	float   GetScriptedHUDPosX( int iIdx )						  { return m_fScriptedHUDPosX[iIdx]; }
	void    SetScriptedHUDPosY( int iIdx, float fVal )			  { m_fScriptedHUDPosY.Set( iIdx, fVal ); }
	float   GetScriptedHUDPosY( int iIdx )						  { return m_fScriptedHUDPosY[iIdx]; }
	void    SetScriptedHUDPosWidth( int iIdx, float fVal )		  { m_fScriptedHUDWidth.Set( iIdx, fVal ); }
	float   GetScriptedHUDPosWidth( int iIdx )					  { return m_fScriptedHUDWidth[iIdx]; }
	void    SetScriptedHUDPosHeight( int iIdx, float fVal )		  { m_fScriptedHUDHeight.Set( iIdx, fVal ); }
	float   GetScriptedHUDPosHeight( int iIdx )					  { return m_fScriptedHUDHeight[iIdx]; }

	float   GetScriptedHUDTimer( int iTimerId );
	int     GetScriptedHUDTimerMode( int iTimerId )					  { return m_iScriptedHUDTimerMode[iTimerId]; }
	void    SetScriptedHUDTimerMode( int iTimerId, int iTimerMode );
	void    SetScriptedHUDTimerBase( int iTimerId, float iTimerBase ) { m_fScriptedHUDTimerBase.Set( iTimerId, iTimerBase ); }
	void    SetScriptedHUDTimerAdd( int iTimerId, float iTimerAdd )   { m_fScriptedHUDTimerAdd.Set( iTimerId, iTimerAdd ); }
	void    SetScriptedHUDTimerReset( int iTimerId );

	// I am worried bout whether this will work on Mac/Linux
	void    SetScriptedHUDStringSet( int iIdx, const char *szStr )   
	{ 
		sFixedStr tmp; 
		V_strncpy(tmp.m_szStr,szStr,sizeof(tmp)); 
		m_szScriptedHUDStringSet.Set( iIdx, tmp ); 
	}
	const char * GetScriptedHUDStringSet( int iIdx ) const           { return (const char *)m_szScriptedHUDStringSet[ iIdx ].m_szStr; }

#ifdef GAME_DLL
	void    ResetScriptedHUD( void );
#endif

	virtual void LevelInitPreEntity();
	virtual void LevelInitPostEntity();
	bool IsDedicatedServer( void ) { return m_bIsDedicatedServer; }

	virtual int Damage_GetTimeBased( void );
	virtual int Damage_GetShowOnHud( void );
	virtual int	Damage_GetNoPhysicsForce( void );

	virtual bool CheckAchievementsEnabled( int iAchievementID );

#ifdef GAME_DLL
	void	RunVersusTieBreaker( void );
	void	RecomputeTeamScores( bool bRoundIsOver );
	int		RecomputeVersusCompletion( bool bRoundIsOver );
	int		GetVersusCompletion( CTerrorPlayer *pPlayer );

	void	CalculateSurvivalMultiplier( bool bSurvivorsWon );
	void	OnFinaleEscape( const CUtlVector< CTerrorPlayer * > &survivors );

	virtual void	UpdateGameplayStatsFromSteam( void );

	bool	IsWinterHolidayActive( void ) { return m_bWinterHolidayActive; }
#endif

	int		GetVersusNumIncaps( void ) const { return m_iVersusNumIncaps; }
	bool	InSecondHalfOfRound( void ) const { return m_bInSecondHalfOfRound; }
	bool	IsTransitioningToNextMap( void ) const { return m_bIsTransitioningToNextMap; }
	bool	IsVersusVoteRestarting( void ) const { return m_bIsVersusVoteRestarting; }	


#ifdef GAME_DLL
	void	SetVersusCompletionPerCharacter( SurvivorCharacterType character, int iTeam, int iValue );
	void	SetVersusDeathDistancePerCharacter( SurvivorCharacterType character, int iTeam, int iValue );
	void	SetVersusSurvivalMultiplier( int iTeam, int iValue );
	void	IncrementVersusDefibsUsed( void );
#endif

	int		GetVersusCompletionPerCharacter( SurvivorCharacterType character, int iTeam = TEAM_SURVIVOR ) const;
	int		GetVersusDeathDistancePerCharacter( SurvivorCharacterType character, int iTeam = TEAM_SURVIVOR ) const;
	int		GetVersusTotalCompletion( int iTeam = TEAM_SURVIVOR ) const;
	int		GetVersusSurvivalMultiplier( int iTeam = TEAM_SURVIVOR ) const;
	int		GetVersusInfectedDamage( int iTeam = TEAM_SURVIVOR ) const;
	int		GetVersusDefibsUsed( int iTeam = TEAM_SURVIVOR ) const;

#ifdef GAME_DLL
	void	SetChallengeModeActive( bool bActive );
#endif

	bool	IsChallengeModeActive( void ) const;
	int     GetChallengeModeAchievementSlot( void ) const;


	bool HasSacrificeEscapees( void ) const;
	bool IsSacrificeEscapee(CTerrorPlayer *player) const;
#ifdef GAME_DLL
	void StoreSacrificeEscapees( void );
	void ClearSacrificeEscapees( void );
#endif

#ifdef CLIENT_DLL
	DECLARE_CLIENTCLASS_NOBASE(); // This makes datatables able to access our private vars.

public:
	int		GetServerRank( void ) { return m_iServerRank; }
	int		GetServerPlayerCount( void ) { return m_iServerPlayerCount; }
	int		GetServerSteamGroup( void ) { return m_iServerSteamGroupID; }

	bool	AreTeamsFlipped( void ) const;
	int		GetTotalCompletionScore( void ) const;

#else // GAME_DLL
	DECLARE_SERVERCLASS_NOBASE(); // This makes datatables able to access our private vars.

	virtual ~CTerrorGameRules();

	virtual const char *GetGameDescription( void ); // this is the game name that gets seen in the server browser
	virtual void CreateStandardEntities( void );
	virtual void InitScripts( void );
	virtual bool CheckWinConditions( void ) { return false; }
	virtual bool NeededPlayersCheck( bool &bNeededPlayers ) { return false; }
	virtual void CheckRestartRound( void );
	virtual void RestartRound( void );
	virtual void Think( void );
	virtual void CheckRoundTimeExpired( void ) {}
	virtual void TerminateRound( float tmDelay, int reason );
	virtual void CleanUpMap( void );
	virtual CBaseEntity *GetPlayerSpawnSpot( CBasePlayer *pPlayer );

	void FireGameModeOutputsPostSpawn( void );
	void FireGameModeOutputsPreRound( void );

	// trace line rules
	virtual float WeaponTraceEntity( CBaseEntity *pEntity, const Vector &vecStart, const Vector &vecEnd, unsigned int mask, trace_t *ptr );

	CBasePlayer *GetDeathScorer( CBaseEntity *pKiller, CBaseEntity *pInflictor );

	virtual const char *GetChatPrefix( bool bTeamOnly, CBasePlayer *pPlayer );
	virtual const char *GetChatLocation( bool bTeamOnly, CBasePlayer *pPlayer ) { return NULL; }
	virtual const char *GetChatFormat( bool bTeamOnly, CBasePlayer *pPlayer );

	virtual bool TeamFull( int team_id );
	virtual bool FPlayerCanRespawn( CBasePlayer *pPlayer );
	virtual void PlayerSpawn( CBasePlayer *pPlayer );
	virtual void PlayerKilled( CBasePlayer *pVictim, const CTakeDamageInfo &info );
	virtual float FlPlayerFallDamage( CBasePlayer *pPlayer );
	bool FShouldSwitchWeapon( CBasePlayer *pPlayer, CBaseCombatWeapon *pWeapon );

	virtual void OnBeginChangeLevel( const char *nextMapName );		///< called just before a trigger_changelevel starts a changelevel
	void PurgeTransitionRecords( void );			///< Clear the global trackers for keeping track of loading players and zombies

	// Client connection/disconnection
	// If ClientConnected returns FALSE, the connection is rejected and the user is provided the reason specified in
	//  svRejectReason
	// Only the client's name and remote address are provided to the dll for verification.
	virtual bool ClientConnected( edict_t *pEntity, const char *pszName, const char *pszAddress, char *reject, int maxrejectlen );
	virtual void ClientDisconnected( edict_t *pClient );
	virtual void ClientSettingsChanged( CBasePlayer *pPlayer );

	virtual int	GetAutoAimMode()	{ return AUTOAIM_ON_CONSOLE; }

	void OnPlayerTeleported( CTerrorPlayer *player );
	virtual void PopulateDeathEvent( IGameEvent *event, const CBaseEntity *attacker, const CBaseCombatCharacter *victim, const CTakeDamageInfo &info );
	virtual void PopulateDeathEvent( KeyValues *eventKeys, const CBaseEntity *attacker, const CBaseCombatCharacter *victim, const CTakeDamageInfo &info );
	virtual bool InRoundRestart( void );

	// versus mode stats tracking
	virtual void TrackPlayerZombieDamage( CTerrorPlayer *zombie, int amount, bool isAssist );
	virtual int GetPlayerZombieDamage( ZombieClassType ZombieClass, bool bAssist );
	virtual void ClearPlayerZombieDamage();

	// Assume the game doesn't care
	virtual int GetMaxHumanPlayers() const;

	void DeathNoticeForInfected( CBaseCombatCharacter *pVictim, const CTakeDamageInfo &info );

	void IncreaseSurvivalExploitAmount( float flAmount, const CBaseEntity *pExploiter );

public:
#if !defined(NO_STEAM)
	STEAM_GAMESERVER_CALLBACK( CTerrorGameRules, OnGSGetGameplayStatsResponse, GSGameplayStats_t, m_CallbackGSGetGameplayStatsResponse );
#endif

private:
	CHandle< CBasePlayer > m_hSurvivalExploiter;
	float m_fSurvivalExploitAmount;
	float m_fSurvivalExploitPreviousAmount;
	float m_fSurvivalExploitNextDecayTime;
	float m_fSurvivalExploitNextDamageTime;
	float m_fSurvivalExploitNextSpitTime;
	int m_nSurvivalExploitSpitCount;

	int m_iPlayerZombieDirectDamage[ NUM_ZOMBIE_CLASSES ];
	int m_iPlayerZombieAssistDamage[ NUM_ZOMBIE_CLASSES ];

protected:
	virtual bool DoesEntityBlockExplosions( CBaseEntity *entity ) const;

private:
	struct TeleportedPlayer
	{
		CHandle< CBasePlayer > player;
		float time;
	};
	CUtlVector< TeleportedPlayer > m_teleportedPlayers;
#endif

private:
	int	GetScavengeScoreInternal( int iTeam, int iRound );

	// Team scores for Versus mode
	CNetworkArray( int,	m_iSurvivorScore, 2 );
	CNetworkArray( int,	m_iCampaignScore, 2 );		// here to be networked down to the client
	CNetworkArray( int, m_iChapterScore, 2 );
	CNetworkArray( int, m_iChapterDamage, 2 );
	CNetworkArray( int,	m_iScavengeTeamScore, 2 * MAX_SCAVENGE_ROUNDS );
	CNetworkArray( int,	m_iScavengeMatchScore, 2 );
	CNetworkArray( float, m_flTeamRoundTime, 2 );
	CNetworkArray( int, m_iVersusDistancePerSurvivor, NUM_SURVIVOR_CHARACTERS * 2 );
	CNetworkArray( int, m_iVersusSurvivorDeathDistance, NUM_SURVIVOR_CHARACTERS * 2 );
	bool m_bEscapedOnRescueVehicle[NUM_SURVIVOR_CHARACTERS];
	int m_iVersusDistance;
	CNetworkArray( int, m_iVersusSurvivalMultiplier, 2 );
	CNetworkArray( int, m_iVersusDefibsUsed, 2 );
	CNetworkVar( int,	m_iVersusNumIncaps );

	CNetworkVar( bool, m_bInIntro );

	CNetworkVar( float,	m_flRoundStartTime );
	CNetworkVar( float,	m_flRoundEndTime );
	CNetworkVar( float, m_flAccumulatedTime );
	CNetworkVar( int,	m_nRoundNumber );
	CNetworkVar( int,	m_nRoundLimit );
	CNetworkArray( int,	m_iWinningTeamNumber, MAX_SCAVENGE_ROUNDS );
	CNetworkVar( float,	m_flTeamBestRoundTime );
	CNetworkArray( float, m_flRoundDuration, 2 );
	CNetworkVar( int,	m_nScavengeItemsRemaining );
	CNetworkVar( int,	m_nScavengeItemsGoal );

	CNetworkVar( int,	m_iServerRank );
	CNetworkVar( int,	m_iServerPlayerCount );
	CNetworkVar( bool,  m_bIsDedicatedServer );
	CNetworkVar( int,	m_iServerSteamGroupID );

	CNetworkVar( bool, m_bAreTeamsFlipped );
	CNetworkVar( bool, m_bInSecondHalfOfRound );
	CNetworkVar( bool, m_bIsTransitioningToNextMap );
	CNetworkVar( bool, m_bIsVersusVoteRestarting );

	CNetworkVar( bool, m_bChallengeModeActive );

	CNetworkVar( unsigned int, m_iSacrificeEscapees );

	CNetworkVar( float, m_flHoldoutCooldownEndTime );

	CNetworkArray( int, m_iScriptedHUDInts, NUM_HUD_SLOTS );
	CNetworkArray( float, m_fScriptedHUDFloats, NUM_HUD_SLOTS );
	CNetworkArray( int, m_iScriptedHUDFlags, NUM_HUD_SLOTS );

	// ok, admittedly, a bunch of data that is rarely used, but hey, wont consume much bandwidth either...
	CNetworkArray( float, m_fScriptedHUDPosX, NUM_HUD_SLOTS );
	CNetworkArray( float, m_fScriptedHUDPosY, NUM_HUD_SLOTS );
	CNetworkArray( float, m_fScriptedHUDWidth, NUM_HUD_SLOTS );
	CNetworkArray( float, m_fScriptedHUDHeight, NUM_HUD_SLOTS );

	// these are the 4 "system timers" - networked so that they can be displayed in the UI on the client
	CNetworkArray( int, m_iScriptedHUDTimerMode, MAX_SCRIPTED_TIMERS );
	CNetworkArray( float , m_fScriptedHUDTimerBase, MAX_SCRIPTED_TIMERS );
	CNetworkArray( float , m_fScriptedHUDTimerAdd, MAX_SCRIPTED_TIMERS );

	typedef struct sFixedStr { char m_szStr[128]; } sFixedStr;
	CNetworkArray( sFixedStr, m_szScriptedHUDStringSet, NUM_HUD_SLOTS );

#ifdef GAME_DLL
	float	m_flRecomputeVersusScoreAt;

	bool m_bWinterHolidayActive;
#endif

	int m_iVersusMaxCompletionScore;
};

#ifdef CLIENT_DLL
	typedef CTerrorGameRules C_TerrorGameRules;
	typedef CTerrorGameRulesProxy C_TerrorGameRulesProxy;
#else

class CTraceFilterOnlyPhysicsDamage : public CTraceFilterSimple
{
public:
	CTraceFilterOnlyPhysicsDamage( const IHandleEntity *passentity, int collisionGroup ) :
	  CTraceFilterSimple( passentity, collisionGroup ) {}

	virtual bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask );
	virtual TraceType_t GetTraceType() const { return TRACE_ENTITIES_ONLY; }
};

extern bool CanCausePlayerPhysicsDamage( CBaseEntity *pPhysics );
#endif

inline CTerrorGameRules* TerrorGameRules()
{
	return static_cast<CTerrorGameRules*>(g_pGameRules);
}

void TerrorGameRulesListener_Init();
void TerrorGameRulesListener_Shutdown();

#endif // TERROR_GAMERULES_H
