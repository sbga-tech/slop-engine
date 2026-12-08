//====== Copyright © 1996-2006, Valve Corporation, All rights reserved. =======//
//
// Purpose: 
//
//=============================================================================//
#ifndef L4D_CLIENTGAMESTATS_H
#define L4D_CLIENTGAMESTATS_H
#ifdef _WIN32
#pragma once
#endif

#include "gamestats.h"
#include "c_l4d_steamstats.h"
#include "gameeventlistener.h"
#include "steam/steam_api.h"
#include "tier1/utlbuffer.h"

namespace L4D_SESSION_STATS
{
	// SessionStatDataIndex and MapDataTitle MUST be kept in sync
	// SessionStatDataTitle is found in c_l4d_gamestats.cpp
	// ONLY numeric type data can be stored in this enum
	enum SessionStatDataIndex
	{
		FF_TAKEN,
		STEAM_FRIEND_CNT,	
		DIFFICULTY,			
		ACHIEVEMENT_CNT,	
		IS_LOBBY_LEADER,
		WAS_KICKED,	
		FINALE_FINISHED,
		TOTAL_PLAY_TIME,
		GAME_TYPE,
		SESSION_STAT_DATA_COUNT

	};

	// SessionVoteData and SessionVoteDataTitle MUST be kept in sync
	// SessionVoteDataTitle is found in c_l4d_gamestats.cpp
	// ONLY numeric type data can be stored in this enum
	enum SessionVoteData
	{
		VOTE_ID,
		VOTES_YES,
		VOTES_NO,
		VOTES_PASS,
		VOTES_FAIL,
		VOTES_TOTAL,
		VOTES_INITIATED,
		SESSION_VOTE_DATA_COUNT
	};

	enum VoteIssueID
	{
		VOTE_UNKNOWN,
		VOTE_ISSUE_START,

		VOTE_KICK_ISSUE = VOTE_ISSUE_START,
		VOTE_DIFFICULTY_ISSUE,
		VOTE_RESTART_ISSUE,
		VOTE_LOBBY_ISSUE,
		VOTE_CHANGE_CAMPAIGN,
		VOTE_ALL_TALK,
		VOTE_VERSUS_LEVEL_RESTART,

		SESSION_VOTE_ISSUE_COUNT
	};

	enum ConfigDataIndex
	{
		CONFIG_STRING_DATA_START,
		
		CONFIG_STEAM_LANGUAGE = CONFIG_STRING_DATA_START,
		CONFIG_GAME_AUDIO_LANGUAGE,
		CONFIG_GAME_COUNTRY_CODE,
		
		CONFIG_STRING_DATA_END,

		CONFIG_NUMERIC_DATA_START = CONFIG_STRING_DATA_END,
		
		CONFIG_REVERSE_MOUSE = CONFIG_NUMERIC_DATA_START,
		CONFIG_ALLOW_CONSOLE,
		CONFIG_ALLOW_GAMEPAD,
		CONFIG_GORE_SETTING,
		CONFIG_OPEN_MIC,
		CONFIG_COLOR_BLIND,
		CONFIG_CAPTIONS,
		COINFIG_LOW_VIOLENCE,
		CONFIG_NUMERIC_DATA_END,
		
		CONFIG_DATA_COUNT = CONFIG_NUMERIC_DATA_END,
	};
}

namespace L4D_VERSUS_STATS
{
	// SurvivorVersusDataIndex and SurvivorVersusDataTitle MUST be kept in sync
	// SurvivorVersusDataTitle is found in c_l4d_gamestats.cpp
	// ONLY numeric type data can be stored in this enum
	enum SurvivorVersusDataIndex
	{
		SV_FINISHED_MAP,
		SV_SCORE,
		SV_SPECIAL_KILLED,
		SV_PILLS_USED,
		SV_KITS_USED,
		SV_MOLOTOV_USED,
		SV_PIPEBOMB_USED,
		SV_WEAPON_MAPEND,
		SV_CHARACTER_ID,
		SV_INCAPS,
		SV_DEATHS,
		SV_DATA_COUNT,
	};


	// ZombieVersusDataIndex and ZombieVersusDataTitle MUST be kept in sync
	// ZombieVersusDataTitle is found in c_l4d_gamestats.cpp
	// ONLY numeric type data can be stored in this enum
	enum ZombieVersusDataIndex
	{
		ZV_WIPED_SURVIVORS,
		ZV_SURVIVOR_INCAPS,
		ZV_SURVIVOR_DEATHS,
		ZV_MAX_DEAD_TIME,
		ZV_TOTAL_DEAD_TIME,
		ZV_TOTAL_SPAWN_TIME,
		ZV_DEATHS,
		ZV_PUKES,
		ZV_POUNCES,
		ZV_TONGUES,
		ZV_CHOKES,
		ZV_ENEMY_SCORE,
		ZV_CHARGES,
		ZV_SPITS,
		ZV_RIDES,
		ZV_DATA_COUNT,
	};
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Encapsulates the vote data. By design, the first object is used as a default (unknown) bucket.
*				This prevents edge cases by having a default valid place to store data. This is because the vote
*				data comes in multiple places and possibly out of order (due to network packets).
*/
struct C_SessionVoteStats
{
	void	Clear( void );
	int		m_Data[L4D_SESSION_STATS::SESSION_VOTE_DATA_COUNT];
};

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Encapsulates the user's config data. 
*/
struct C_ConfigStats
{
	void	Clear( void )
	{
		for ( int k=0; k<ARRAYSIZE(m_Data); ++k )
		{
			m_Data[k] = 0;
		}

		m_TextLanguage[0] = 0;
		m_AudioLanguage[0] = 0;
		m_CountryCode[0] = 0;
	}

	char	m_TextLanguage[64];
	char	m_AudioLanguage[64];
	char	m_CountryCode[3];
	int		m_Data[L4D_SESSION_STATS::CONFIG_DATA_COUNT];
};
//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	This is all the session based data, including the vote data. 
*/
struct C_SessionStats
{
	void Clear( void );
	void UpdateFriendCnt( void );
	void UpdateIsLobbyLeader( void );

	bool							m_SendData;
	char							m_MapStart[MAX_PATH];
	char							m_MapEnd[MAX_PATH];
	int								m_Data[L4D_SESSION_STATS::SESSION_STAT_DATA_COUNT];
	C_SessionVoteStats				m_VoteData[L4D_SESSION_STATS::SESSION_VOTE_ISSUE_COUNT];
	L4D_SESSION_STATS::VoteIssueID	m_CurrentVoteID;
	CSteamID						m_SteamID;
	C_ConfigStats					m_ConfigStats;
	bool							m_bPlayesAsSurvivor;
	bool							m_bPlayesAsInfected;
};

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Encapsulates all the survivor-versus data. 
*/
struct C_SurvivorVersusStats
{
	void	Clear( void );
	int		m_Data[L4D_VERSUS_STATS::SV_DATA_COUNT];
};

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Encapsulates all the zombie-versus data. 
*/
struct C_ZombieVersusStats
{
	void	Clear( void );
	int		m_Data[L4D_VERSUS_STATS::ZV_DATA_COUNT];
};

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	This is the main client-based stat tracking object. Use this for ALL client-based stat
*				tracking. Clients normally send their stat data on all map transitions, but some data
*				(the session-based data) is sent every play session. A play session is defined as any
*				time a game starts, then the end of the session is returning to the lobby, main menu or
*				app shutdown. Any session based stat will detect the previous 3 cases and send it's data
*				accordingly. All other data is sent every map transition!
*/
class C_CL4DGameStats : public CBaseGameStats, public CGameEventListener, public CAutoGameSystem
{
public:

	// Constructor/Destructor.
	C_CL4DGameStats( void );

	virtual ~C_CL4DGameStats( void )
	{
	}

	virtual void Event_LevelInit( void );
	virtual void Event_LevelShutdown( float flElapsed );
	virtual bool UseOldFormat() { return false; }
	virtual void CleaSurvivorInfectedMapStats( void );
	virtual bool AddDataForSend( KeyValues *pKV, StatSendType_t sendType );
	virtual bool Init( void );
	virtual void FireGameEvent( IGameEvent * event );
			void ParseHUDDisplayMsg( int type, C_TerrorPlayer* attacker, C_TerrorPlayer* target );
			void ResetSteamStats( void );
			void PrintSteamStats( void );
			void SteamWeaponStatData( bf_read &msg );
			void IncGamesPlayed( void )
			{
				m_SteamStats.IncGamesPlayed();
			}
			void IncRematchTeamPassed( void );
			void IncRematchTeamFailed( void );

			void IncRematchMyVotePassed( void );
			void IncRematchMyVoteFailed( void );

			CUtlBuffer m_DeathDataForBugs;

private:

	void ClearSessionStats( void );
	void AddVoteStatData( void );
	void AddSessionStatData( void );
	void AddSurvivorVersusStatData( void );
	void AddZombieVersusStatData( void );
	void AddConfigData( void );
	void GatherSurvivorVersusStats( void );
	void GatherZombieVersusStats( void );
	bool HaveUnsentSessionData( void );
	void GetInitialSpawnData( void );
	void UploadSteamUserStats( void );
	void UpdateScavengeRoundStats( void );
	void SendSurvivorInfectedMapStats( void );
	
	bool					m_bValidData;
	bool					m_TrackDeathDataForBugs;
	C_SessionStats			m_SessionStats;
	C_SurvivorVersusStats	m_SVStats;
	C_ZombieVersusStats		m_ZVStats;
	C_SteamUserStats		m_SteamStats;
	IntervalTimer			m_WeaponStatTimer;
};

extern C_CL4DGameStats C_CL4D_GameStats;

#endif

