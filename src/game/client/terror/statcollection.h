//===== Copyright © 1996-2008, Valve Corporation, All rights reserved. ======//
//
// Purpose: Gather and sort player stats for a map or campaign
//
//===========================================================================//

#ifndef STAT_COLLECTION_H
#define STAT_COLLECTION_H

#ifdef _WIN32
#pragma once
#endif

#define MAX_STAT_VALUE_LENGTH		256
#define MAX_STAT_PLAYERS			8
#define MAX_DISPLAYED_STAT_PLAYERS	4

// Request stats per checkpoint or per mission
enum eStatRange
{
	STAT_RANGE_CHECKPOINT,
	STAT_RANGE_MISSION,
};

// A single player entry for some stat
struct playerEntry_t
{
	char szName[MAX_PLAYER_NAME_LENGTH];
	int nStatValue;
	SurvivorCharacterType character;
	bool bIsLocalPlayer;
	bool bIsBot;
	bool bIsPlaceholder;
	bool bIsActive;
	bool bIsFirstManOut;
	uint32 friendsID;
};

// A complete stat with line scores for all players
struct statEntry_t
{
	char szValueString[MAX_STAT_VALUE_LENGTH];
	playerEntry_t players[MAX_STAT_PLAYERS];
	int cPlayers;
};

enum StatType
{
	// Survivor player stats
	STAT_SURVIVOR_FIRST,

	STAT_LEAST_FRIENDLY_FIRE = STAT_SURVIVOR_FIRST,						
	STAT_TOTAL_INFECTED_KILLED,
	STAT_MOST_SPECIAL_INFECTED_KILLED,
	STAT_MOST_SAVES,
	STAT_LEAST_DAMAGE_TAKEN,
	STAT_LEAST_INCAPS,
	STAT_MOST_TANK_DAMAGE,
	STAT_MOST_WITCH_DAMAGE,
	STAT_MOST_HEADSHOTS,
	STAT_MOST_INFECTED_KILLED,
	STAT_MOST_PROTECTS,
	STAT_MOST_ACCURATE,
	STAT_MOST_DEATHS,
	STAT_MOST_MEDKITS_USED,
	STAT_MOST_PILLS_USED,
	STAT_MOST_MOLOTOVS_USED,
	STAT_MOST_PIPEBOMBS_USED,
	STAT_MOST_BOOMER_BILES_USED,
	STAT_MOST_ADRENALINES_USED,
	STAT_MOST_DEFIBRILLATORS_USED,
	STAT_MOST_HUNTERS_KILLED,
	STAT_MOST_BOOMERS_KILLED,
	STAT_MOST_SMOKERS_KILLED,
	STAT_MOST_CHARGERS_KILLED,
	STAT_MOST_JOCKEYS_KILLED,
	STAT_MOST_SPITTERS_KILLED,
	STAT_MOST_WITCHES_KILLED,
	STAT_MOST_TANKS_KILLED,
	STAT_MOST_COMMON_INFECTED_KILLED,
	STAT_MOST_WITCH_DISTURBANCES,
	STAT_MOST_HEAL_OTHER,
	STAT_MOST_PILLS_SHARED,
	STAT_MOST_HEADSHOT_PERCENT,
	STAT_MOST_MELEE_KILLS,
	STAT_SURVIVOR_LAST = STAT_MOST_MELEE_KILLS,


	// PZ stats
	STAT_ZOMBIE_FIRST,

	STAT_MOST_DAMAGE = STAT_ZOMBIE_FIRST,
	STAT_MOST_INCAPS,
	STAT_MOST_TANKDAMAGE,
	STAT_MOST_HUNTERDAMAGE,
	STAT_MOST_SMOKERDAMAGE,
	STAT_MOST_BOOMERDAMAGE,
	STAT_MOST_JOCKEYDAMAGE,
	STAT_MOST_SPITTERDAMAGE,
	STAT_MOST_CHARGERDAMAGE,
	STAT_MOST_KILLS,
	STAT_MOST_POUNCES,
	STAT_MOST_PUSHES,	
	STAT_MOST_TANKPUNCHES,
	STAT_MOST_TANKTHROWS,
	STAT_MOST_HUNG,
	STAT_MOST_PULLED,
	STAT_MOST_BOMBED,
	STAT_MOST_VOMITED,

	STAT_BEST_HUNTER_POUNCE,
	STAT_BEST_SMOKER_PULL,
	STAT_BEST_JOCKEY_RIDE,
	STAT_MOST_BOOMER_VICTIMS,
	STAT_MOST_CHARGER_VICTIMS,

	STAT_ZOMBIE_LAST = STAT_MOST_CHARGER_VICTIMS,

	STAT_TEAM_LAST = STAT_MOST_CHARGER_VICTIMS,

	STAT_PLAYER_ZOEY,
	STAT_PLAYER_BILL,
	STAT_PLAYER_FRANCIS,
	STAT_PLAYER_LOUIS,

	STAT_DIFFICULTY,
	STAT_MISSION_TIME,
	STAT_RESTARTS,

	// Total stats
	STAT_COUNT,
};

//--------------------------------------------------------------------------------------------------------
class CStatCollection
{
public:
	CStatCollection();

	void Init( eStatRange range, int iTeam = TEAM_ANY );
	int GetStatVal( C_TerrorPlayer *player, StatType type, eStatRange range );
	bool GetTeamStat( statEntry_t &stat, StatType type );
	bool GetGameStat( statEntry_t &stat, StatType type );
	bool StatIsAllZeros( StatType type );
	int GetStatScore( StatType type );
private:

	// cached player data - we show stats during level transition and the game objects 
	// we normally get this data from are not available, so cache this data away
	struct PlayerData_t
	{
		SurvivorCharacterType character;
		bool isLocalPlayer;
		bool isBot;
		bool isPlaceholder;
		bool isActive;
		bool isFirstManOut;
		char playerName[MAX_PLAYER_NAME_LENGTH];
		int statVal[STAT_COUNT];
		uint32 friendsID;
	};

	bool m_bInitialized;
	CUtlVector< PlayerData_t > m_vecPlayerData;	// cached player data
	CUtlVector< PlayerData_t > m_vecCachedPlayerData;	// cached player data in the case a versus level restart is performed
};

#endif // STAT_COLLECTION_H
