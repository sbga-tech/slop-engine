//====== Copyright © 1996-2006, Valve Corporation, All rights reserved. =======//
//
// Purpose: 
//
//=============================================================================//
#ifndef L4D_CLIENTSTEAMSTATS_H
#define L4D_CLIENTSTEAMSTATS_H
#ifdef _WIN32
#pragma once
#endif

#include "steam/steam_api.h"


// These stats are visible on a users steam profile page
namespace L4D_STEAM_STATS
{
	// This enum MUST be kept in sync with SpecialZombieStatsTitle.
	// Failure to do so results in a compile time error.
	enum SpecialZombieStatsIndex
	{
		SPEC_MOST_DAMAGE_1_LIFE,
		SPEC_AVG_LIFE_SPAN,
		SPEC_TOTAL_SPAWNS,
		SPEC_TOTAL_LIFE_SPAN,
		SPEC_ATTACK,
		SPEC_ATTACK_IN_SCAVENGE,
		SPEC_MOST_DAMAGE_1_LIFE_IN_SCAVENGE,
		SPEC_MOST_POURS_INTERUPPTED,
		SPECIAL_ZOMBIE_STATS_CNT,
	};

	// This enum MUST be kept in sync with FavoriteStatsTitle.
	// Failure to do so results in a compile time error.
	enum FavoriteStatsIndex
	{
		FAV_WEAPON_ID_LVL1,
		FAV_WEAPON_ID_LVL2,
		FAV_KILL_PERCENT_LVL1,
		FAV_KILL_PERCENT_LVL2,
		FAV_FAVORITE_CAMPAIGN_ID,
		FAV_CHARACTER_ID,
		FAV_PLAYTIME_PERCENT,
		FAV_CHARACTER_PLAYED_PERCENT,
		FAVORITE_STATS_CNT,
	};

	// This enum MUST be kept in sync with RecentStatsTitle.
	// Failure to do so results in a compile time error.
	enum RecentStatsIndex
	{
		RECENT_ESCAPED,
		RECENT_PLAY_TIME,
		RECENT_CAMPAIGN_ID,
		RECENT_DIFFICULTY,
		RECENT_GAME_MODE,
		RECENT_STATS_CNT,
	};

	// This enum MUST be kept in sync with VersusStatsTitle.
	// Failure to do so results in a compile time error.
	enum VersusStatsIndex
	{
		VERSUS_GAMES_PLAYED,
		VERSUS_FINALE_FINISHED,
		VERSUS_POINTS_MOST,
		VERSUS_GAMES_WON,
		VERSUS_GAMES_LOST,
		VERSUS_POINTS_MOST_ID,
		VERSUS_STATS_CNT,
	};

	// This enum MUST be kept in sync with AvgStatsTitle.
	// Failure to do so results in a compile time error.
	enum AvgStatsIndex
	{
		AVG_AVGRATE_START,
		AVG_INFECTED_KILLED_HOUR = AVG_AVGRATE_START,
		AVG_AVGRATE_END,
		
		AVG_STAT_START = AVG_AVGRATE_END,
		AVG_KITS_USED = AVG_STAT_START,
		AVG_KITS_SHARED,
		AVG_PILLS_USED,
		AVG_WAS_REVIVED,
		AVG_WAS_PROTECTED,
		AVG_FF_DAMAGE_GAME,
		AVG_PILLS_SHARED,
		AVG_TEAM_REVIVED,
		AVG_TEAM_PROTECTED,
		AVG_ADRENALINE_USED,
		AVG_ADRENALINE_SHARED,
		AVG_DEFIBRILLATOR_USED,
		AVG_STAT_END,
		AVG_STATS_CNT = AVG_STAT_END,
	};

	// This enum MUST be kept in sync with DiffStatsTitle.
	// Failure to do so results in a compile time error.
	enum DiffStatsIndex
	{
		DIFF_TEAM_REVIVED_MOST,
		DIFF_TEAM_PROTECTED_MOST,
		DIFF_FF_DAMAGE_GAME_MOST,
		DIFF_STATS_CNT,
	};

	// This enum MUST be kept in sync with SurvivorStatsTitle.
	// Failure to do so results in a compile time error.
	enum SurvivorStatsIndex
	{
		SURV_INFECTED_KILLED,
		SURV_KITS_USED,
		SURV_PILLS_USED,
		SURV_KITS_SHARED,
		SURV_TEAM_REVIVED_MOST,
		SURV_TEAM_PROTECTED_MOST,
		SURV_WAS_REVIVED,
		SURV_WAS_PROTECTED,
		SURV_FF_DAMAGE,
		SURV_FF_DAMAGE_GAME_MOST,

		SURV_CHARACTER_START,
#if defined(L4D2_SURVIVORS)
		SURV_PLAYED_NICK = SURV_CHARACTER_START,
		SURV_PLAYED_ROCHELLE,
		SURV_PLAYED_COACH,
		SURV_PLAYED_ELLIS,
#else
		SURV_PLAYED_ZOEY = SURV_CHARACTER_START,
		SURV_PLAYED_FRANCIS,
		SURV_PLAYED_BILL,
		SURV_PLAYED_LOUIS,
#endif
		SURV_CHARACTER_END,

		SURV_HIGHEST_SURVIVOR_SCORE = SURV_CHARACTER_END,
		SURV_PILLS_SHARED,
		SURV_TEAM_REVIVED,
		SURV_TEAM_PROTECTED,
		
		SURV_ADRENALINE_USED,
		SURV_ADRENALINE_SHARED,
		SURV_DEFIBRILLATOR_USED,
		SURV_DEFIBRILLATED,

		SURVIVOR_STAT_CNT,
	};

	// This enum MUST be kept in sync with MapStatsTitle.
	// Failure to do so results in a compile time error.
	enum MapStatsIndex
	{
		MAP_TOTAL_GAMES_PLAYED,
		MAP_TOTAL_FINALE_FINISHED,
		
		MAP_PLAY_TIME_START,
		MAP_DEAD_CENTER_PLAY_TIME = MAP_PLAY_TIME_START,
		MAP_DARK_CARNIVAL_PLAY_TIME,
		MAP_SWAMP_FEVER_PLAY_TIME,
		MAP_HARD_RAIN_PLAY_TIME,
		MAP_THE_PARISH_PLAY_TIME,
		MAP_PLAY_TIME_END,

		MAP_TOTAL_PLAY_TIME = MAP_PLAY_TIME_END,
		MAP_SURVIVAL_GAMES_PLAYED,
		MAP_SCAVENGE_GAMES_PLAYED,
		MAP_REALISM_GAMES_PLAYED,
		MAP_STAT_CNT,
	};

	enum TempStatsIndex
	{
		TEMP_PROTECTED_TEAM,
		TEMP_REVIVED_TEAM,
		TEMP_BOOMER_SCORE,
		TEMP_HUNTER_SCORE,
		TEMP_SMOKER_SCORE,
		TEMP_TANK_SCORE,
		TEMP_ROUND_SCORE,
		TEMP_FF_GIVEN,
		TEMP_LAST_ZOMBIE_TYPE,
		TEMP_SPITTER_SCORE,
		TEMP_JOCKEY_SCORE,
		TEMP_CHARGER_SCORE,

		TEMP_BOOMER_POUR_SCORE,
		TEMP_HUNTER_POUR_SCORE,
		TEMP_SMOKER_POUR_SCORE,
		TEMP_TANK_POUR_SCORE,
		TEMP_SPITTER_POUR_SCORE,
		TEMP_JOCKEY_POUR_SCORE,
		TEMP_CHARGER_POUR_SCORE,
		SCAVENGE_TEMP_SCORE,
		TEMP_STAT_CNT,
	};

	// This enum MUST be kept in sync with WeaponCategoryTitle.
	// Failure to do so results in a compile time error.
	enum WeaponCategoryIndex
	{
		WPN_TOTAL_SHOTS,
		WPN_HEAD_SHOTS,
		WPN_KILLS,
		WPN_TOTAL_ACCURACY,
		WPN_HEAD_ACCURACY,
		WPN_HITS,
		WPN_DAMAGE,
		WPN_STAT_CNT,
	};

	// This enum MUST be kept in sync with SpecialZombieCategoryIndex.
	// Failure to do so results in a compile time error.
	enum SpecialZombieCategoryIndex
	{
		ZOMB_BOOMER,
		ZOMB_HUNTER,
		ZOMB_SMOKER,
		ZOMB_TANK,
		ZOMB_SPITTER,
		ZOMB_JOCKEY,
		ZOMB_CHARGER,
		ZOMB_CATEGORY_CNT,
	};

	
	// This enum MUST be kept in sync with ScavengeStatsTitle.
	// Failure to do so results in a compile time error.
	enum ScavengeStatsIndex
	{
		SCAVENGE_ROUNDS_WON,
		SCAVENGE_ROUNDS_LOST,
		SCAVENGE_ROUNDS_TIED,
		SCAVENGE_MATCH_WON,
		SCAVENGE_MATCH_LOST,
		SCAVENGE_TOTAL_TIME,
		SCAVENGE_ROUNDS_PLAYED,
		SCAVENGE_POINTS_TOTAL,
		SCAVENGE_FORCE_DROPS,
		SCAVENGE_GASCAN_DESTROYED_SURVIVOR,
		SCAVENGE_GASCAN_DESTROYED_INFECTED,
		SCAVENGE_PERFECT_GAMES,
		SCAVENGE_HIGHEST_ROUND_SCORE,
		SCAVENGE_HIGHEST_MATCH_SCORE,

		SCAVENGE_STAT_CNT,
	};

	// This enum MUST be kept in sync with VoteRematchStatsTitle.
	// Failure to do so results in a compile time error.
	enum VoteRematchStatsIndex
	{
		VOTE_REMATCH_TEAM_SUCCESS_VERSUS,
		VOTE_REMATCH_TEAM_SUCCESS_SCAVENGE,
		VOTE_REMATCH_TEAM_FAIL_VERSUS,
		VOTE_REMATCH_TEAM_FAIL_SCAVENGE,

		VOTE_REMATCH_MY_SUCCESS_VERSUS,
		VOTE_REMATCH_MY_SUCCESS_SCAVENGE,
		VOTE_REMATCH_MY_FAIL_VERSUS,
		VOTE_REMATCH_MY_FAIL_SCAVENGE,

		VOTE_REMATCH_STAT_CNT,
	};

	// This enum MUST be kept in sync with ScavengeMapsStatsTitle.
	// Failure to do so results in a compile time error.
	enum ScavengeMapsStatsIndex
	{
		SM_C1M4_ATRIUM,
		SM_C2M1_HIGHWAY,
		SM_C3M1_PLANKCOUNTRY,
		SM_C4M1_MILLTOWN_A,
		SM_C4M2_SUGARMILL_A,
		SM_C5M2_PARK,
		SM_C6M1_RIVERBANK,
		SM_C6M2_BEDLAM,
		SM_C6M3_PORT,
		SM_UNKNOWN,

		SM_STAT_CNT,
	};
}

namespace L4D_WEAPON_STATS
{
	// These are the weapon stats that the server networks to the client so they can update their steam stats.
	enum WeaponStatsIndex
	{
		STAT_WEAPON_PROJECTILE_STATS_START,

		STAT_WEAPON_LVL1_START = STAT_WEAPON_PROJECTILE_STATS_START,
		STAT_WEAPON_PISTOL = STAT_WEAPON_LVL1_START,
		STAT_WEAPON_SMG,
		STAT_WEAPON_SMG_SILENCED,	
		STAT_WEAPON_SHOTGUN,
		STAT_WEAPON_SHOTGUN_CHROME,	
		STAT_WEAPON_LVL1_END,

		STAT_WEAPON_LVL2_START = STAT_WEAPON_LVL1_END,
		STAT_WEAPON_AUTO_SHOTGUN = STAT_WEAPON_LVL2_START,
		STAT_WEAPON_SHOTGUN_SPAS,
		STAT_WEAPON_RIFLE,
		STAT_WEAPON_RIFLE_DESERT,
		STAT_WEAPON_RIFLE_AK47,
		STAT_WEAPON_SNIPER,
		STAT_WEAPON_SNIPER_MILITARY,
		STAT_WEAPON_MAGNUM,
		STAT_WEAPON_GRENADE_LAUNCHER,
		STAT_WEAPON_RIFLE_M60,
		STAT_WEAPON_LVL2_END,

		STAT_WEAPON_MINI_GUN = STAT_WEAPON_LVL2_END,
		STAT_WEAPON_PROJECTILE_STATS_END = STAT_WEAPON_LVL2_END,

		STAT_WEAPON_THROWN_STATS_START,
		STAT_WEAPON_MOLOTOV = STAT_WEAPON_THROWN_STATS_START,
		STAT_WEAPON_PIPE_BOMB,
		STAT_WEAPON_VOMITJAR,
		STAT_WEAPON_THROWN_STATS_END,

		STAT_WEAPON_MELEE_START = STAT_WEAPON_THROWN_STATS_END,
		STAT_WEAPON_MELEE_BASEBALL_BAT = STAT_WEAPON_MELEE_START,
		STAT_WEAPON_MELEE_CHAINSAW,
		STAT_WEAPON_MELEE_CRICKET_BAT,
		STAT_WEAPON_MELEE_CROWBAR,
		STAT_WEAPON_MELEE_ELECTRIC_GUITAR,
		STAT_WEAPON_MELEE_FIREAXE,
		STAT_WEAPON_MELEE_FRYING_PAN,
		STAT_WEAPON_MELEE_KATANA,
		STAT_WEAPON_MELEE_MACHETE,
		STAT_WEAPON_MELEE_TONFA,
		STAT_WEAPON_MELEE_GOLFCLUB,
		STAT_WEAPON_MELEE_END,

		STAT_WEAPON_AMMO_START = STAT_WEAPON_MELEE_END,
		STAT_WEAPON_AMMO_FIRE = STAT_WEAPON_AMMO_START,
		STAT_WEAPON_AMMO_EXPLOSIVE,
		STAT_WEAPON_AMMO_END,

		STAT_WEAPON_STAT_CNT = STAT_WEAPON_AMMO_END,
	};
}

template< typename T,int size >
struct NumericStats
{
	void Clear( void )
	{
		for ( int k=0; k<ARRAYSIZE(m_Data); ++k )
		{
			m_Data[k] = 0;
		}
	}

	inline T& operator[]( unsigned int index )
	{
		assert(index<size);
		return m_Data[index];
	}

	T m_Data[size];
};


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	
*/
class C_SteamUserStats
{
public:
	friend class C_CL4DGameStats;
	C_SteamUserStats( void );
	void	Clear( void );

#if !defined(NO_STEAM)
	STEAM_CALLBACK_MANUAL( C_SteamUserStats, Steam_OnSteamUserStatsReceived, UserStatsReceived_t, m_CallbackSteamUserStatsReceived );
	STEAM_CALLBACK_MANUAL( C_SteamUserStats, Steam_OnSteamUserStatsStored, UserStatsStored_t, m_CallbackSteamUserStatsStored );
#endif

	void	UploadStats( void );
	void	UploadWeaponStats( void );
	void	RequestSteamStats( void );

	// Increments the associated stats. 
	void	IncMapsPlayed( int amount );
	void	IncCharacterPlayed( int id );
	void	IncGamesPlayed( void );
	void	IncGamePlayTime( int time );
	void	IncFinaleFinished( bool isVersus );
	void	IncPillsUsed( int amount );
	void	IncKitsUsed( int amount );
	void	IncKitsShared( int amount );
	void	IncZombiesKilled( int amount );
	void	IncReviveOther( int amount );
	void	IncSurvivorScoreHighest( int amount );
	void	IncProtectedTeam( int amount );
	void	IncWasProtected( int amount );
	void	IncWasRevived( int amount );
	void	IncSpecZombieSpawn( int amount );
	void	IncPounceAttacks( int amount );
	void	IncChokeAttacks( int amount );
	void	IncPukeAttacks( int amount );
	void	IncRockThrowAttacks( int amount );
	void	IncSpitAttacks( int amount );
	void	IncJockeyAttacks( int amount );
	void	IncChargeAttacks( int amount );
	void	IncFFDamageGiven( int amount );
	void	IncPillsGiven( int amount );
	
	void	IncAdrenalineUsed( int amount );
	void	IncAdrenalineGiven( int amount );
	void	IncDefibrillatorUsed( int amount );
	void	IncDefibrillated( int amount );
	void	IncPourInterruptedScore( int amount );

	// Public utility functions
	void	SetCurrentZombieType( void );
	void	StoreRecentGameDetails( void );
	void	SwitchingToTank( void );
	void	ZombiePlayerDeath( void );
	void	UpdateLastLifeZombieScore( void );
	void	UpdateVersusGameWin( void );
	int		GetUniqueSessionID( void );
	int		GetCampaignID( void );
	int		GetScavengeMapIndex();

private:

	// Stat data containers
	NumericStats<int, L4D_STEAM_STATS::SPECIAL_ZOMBIE_STATS_CNT>	m_SpecialZombieStats[L4D_STEAM_STATS::ZOMB_CATEGORY_CNT];
	NumericStats<int, L4D_STEAM_STATS::FAVORITE_STATS_CNT>			m_FavoriteStats;
	NumericStats<int, L4D_STEAM_STATS::RECENT_STATS_CNT>			m_RecentStats;
	NumericStats<int, L4D_STEAM_STATS::VERSUS_STATS_CNT>			m_VersusStats;
	NumericStats<float, L4D_STEAM_STATS::AVG_STATS_CNT>				m_AvgStats;
	NumericStats<int, L4D_STEAM_STATS::DIFF_STATS_CNT>				m_DiffStats;
	NumericStats<int, L4D_WEAPON_STATS::STAT_WEAPON_STAT_CNT>		m_WeaponCategoryStats[L4D_STEAM_STATS::WPN_STAT_CNT];
	NumericStats<int, L4D_STEAM_STATS::SURVIVOR_STAT_CNT>			m_SurvivorStats;
	NumericStats<int, L4D_STEAM_STATS::MAP_STAT_CNT>				m_MapStats;
	NumericStats<int, L4D_STEAM_STATS::TEMP_STAT_CNT>				m_TempStats;
	NumericStats<int, L4D_STEAM_STATS::SCAVENGE_STAT_CNT>			m_ScavengeStats[L4D_STEAM_STATS::SM_STAT_CNT];
	NumericStats<int, L4D_STEAM_STATS::VOTE_REMATCH_STAT_CNT>		m_VoteRematchStats;

	// Utility data members
	bool		m_RequestedStats;
	bool		m_ReceivedStats;
	KeyValues	*m_KVStatData;

	// Handles the actually uploading/downloading of data
	bool	WriteIntStat( const char* statName, int value );
	bool	WriteFloatStat( const char* statName, float value );
	bool	ReadIntStat( const char* statName, int* value );
	bool	ReadFloatStat( const char* statName, float* value );
	
	// Debug and utility functions
	void	ResetSteamStats( void );
	void	PrintSteamStats( void );
	void	ClearWeaponStats( void );

	// Functions to handle the steam request stat callback
	void	GetSpecialZombieStats( void );
	void	GetFavoriteStats( void );
	void	GetRecentStats( void );
	void	GetVersusStats( void );
	void	GetAvgStats( void );
	void	GetDiffStats( void );
	void	GetWeaponStats( void );
	void	GetSurvivorStats( void );
	void	GetMapStats( void );
	void	GetScavengeStats( void );
	void	GetVoteRematchStats( void );

	// Functions to store the store the stats to the steam account
	void	SetSpecialZombieStats( void );
	void	SetFavoriteStats( void );
	void	SetRecentStats( void );
	void	SetVersusStats( void );
	void	SetAvgStats( void );
	void	SetDiffStats( void );
	void	SetWeaponStats( void );
	void	SetSurvivorStats( void );
	void	SetMapStats( void );
	void	SetScavengeStats( void );
	void	SetVoteRematchStats( void );

	// Performs calculations stats to determine other stats
	void	CalculateAvgStats( void );
	void	CalculateFavStats( void );
	void	CalculateZombieStats( void );
	void	CalculateTempStats( void );
	void	CalculateVersusStats( void );
	void	CalculateFFStats( void );
	void	CalculateWeaponStats( void );
};


#endif

