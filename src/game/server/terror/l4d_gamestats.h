//====== Copyright © 1996-2006, Valve Corporation, All rights reserved. =======//
//
// Purpose: 
//
//=============================================================================//
#ifndef L4D_GAMESTATS_H
#define L4D_GAMESTATS_H
#ifdef _WIN32
#pragma once
#endif

#include "gamestats.h"
#include "gameeventlistener.h"
#include "terrorplayer.h"
#include "utlvector.h"
#include "utllinkedlist.h"


struct L4D_PlayerStatData;
struct L4D_ChokePounce_Stat_Data;
struct L4D_Death_Position_Data; 
struct L4D2_StuckPosition_Data; 

typedef CUtlLinkedList<  L4D_PlayerStatData* > PlayerStatList;
typedef CUtlVector<  L4D_ChokePounce_Stat_Data > DurationStatList;
typedef CUtlVector<  L4D_Death_Position_Data > DeathPositionList;
typedef CUtlVector<  L4D2_StuckPosition_Data > StuckPositionList;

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

namespace L4D_STATS
{
	// MapDataIndex and MapDataTitle MUST be kept in sync
	// MapDataTitle is found in l4d_gamestats.cpp
	enum MapDataIndex
	{
		WITCHES_HARASSED = 0,
		WITCHES_SPAWNED,
		MOB_CNT,
		DIRECTOR_RELAX_CNT,
		LAST_SURVIVOR,
		LAST_SURVIVOR_PANIC,
		CAR_ALARM, //This is for ALL panic events
		CAR_ALARM_ACTIVE, // This is solely for car alarms
		SURVIVOR_IN_CLOSET_MAP_END,
		SURVIVOR_RESCUED,
		COMMENTARY,
		MISSION_LOST,
		STAR_RATING,
		PILLS_CONVERTED,
		ALIVE_SURVIVORS,
		TANKS_SPAWNED,
		GAME_MODE,
		PILLS_CONVERTED_TO_DEFIB,
		MAP_DATA_COUNT

	};

	// SurvivorDataIndex and SurvivorDataTitle MUST be kept in sync
	// SurvivorDataTitle is found in l4d_gamestats.cpp
	enum SurvivorDataIndex
	{
		KITS_USED = 0,
		PILLS_USED,
		DMG_TAKEN,
		REVIVE_OTHER,
		INCAPS,
		DEATHS,
		INCAP_KILLS,
		FF_DMG,
		FF_HITS,
		FF_INCAPS,
		SELF_HEAL_CNT,
		FRIEND_HEAL_CNT,
		AVERAGE_HEAL_AMOUNT,
		MAX_DEAD_TIME,
		TOTAL_DEAD_TIME,
		PROTECTED,
		PILLS_SHARED,
		THIRD_STRIKE,
		SCAVENGED,
		TOTAL_ITEMS,
		FF_HITS_TAKEN,
		ZOMBIEKILLS,
		FF_INCAPS_DEALT,
		ADRENALINE_USED,
		ADRENALINE_SHARED,
		DEFIBRILLATOR_USED,
		DEFIBRILLATED,

		PERCENT_TRAVELED,
		COMMON_KILLS,
		SMOKER_KILLS,
		BOOMER_KILLS,
		HUNTER_KILLS,
		SPITTER_KILLS,
		JOCKEY_KILLS,
		CHARGER_KILLS,
		WITCH_KILLS,
		TANK_KILLS,
		INCENDIARY_BULLETS_FIRED,
		EXPLOSIVE_BULLETS_FIRED,
		TOTAL_MELEE_KILLS,

		SURVIVOR_DATA_COUNT

	};


	// ZombieDataIndex and ZombieDataTitle MUST be kept in sync
	// ZombieDataTitle is found in l4d_gamestats.cpp
	enum ZombieDataIndex
	{
		SPAWN_NORMAL = 0,
		SPAWN_SMOKER,
		SPAWN_BOOMER,
		SPAWN_HUNTER,
		SPAWN_SPITTER,
		SPAWN_JOCKEY,		
		SPAWN_CHARGER,
		SPAWN_WITCH,
		SPAWN_TANK,
		POUNCE_INCAPS,
		CHOKE_INCAPS,
		WITCH_INCAPS,
		BOOMER_INCAPS,
		TANK_INCAPS,
		JOCKEY_INCAPS,
		CHARGER_INCAPS,
		SPITTER_INCAPS,

		// versus mode damage tracking:
		DAMAGE_SMOKER,
		DAMAGE_BOOMER,
		DAMAGE_HUNTER,
		DAMAGE_TANK,
		DAMAGE_JOCKEY,
		DAMAGE_SPITTER,
		DAMAGE_CHARGER,
		ASSIST_DAMAGE_SMOKER,
		ASSIST_DAMAGE_BOOMER,
		ASSIST_DAMAGE_HUNTER,
		ASSIST_DAMAGE_TANK,
		ASSIST_DAMAGE_JOCKEY,
		ASSIST_DAMAGE_SPITTER,
		ASSIST_DAMAGE_CHARGER,

		ZOMBIE_DATA_COUNT

	};

	// WeaponDataIndex and WeaponDataTitle MUST be kept in sync
	// WeaponDataTitle is found in l4d_gamestats.cpp
	enum WeaponDataIndex
	{
		SHOT_FIRED = 0,
		HIT,
		DAMAGE,
		HEAD_SHOT,
		KILLS,

		WEAPON_DATA_COUNT
	};

	// DurationDataIndex and DurationDataTitle MUST be kept in sync
	// DurationDataTitle is found in l4d_gamestats.cpp
	enum ChokePounceDataIndex
	{
		DURATION_ZOMBIE_POUNCE_DURATION = 0,
		DURATION_ZOMBIE_CHOKE_DURATION,
		DURATION_ZOMBIE_PUKE,
		DURATION_ZOMBIE_RIDE,
		DURATION_DATA_COUNT
	};

	// CompetitivePlayStatsDataIndex is used to track the stats that are competitive in nature
	enum CompetitivePlayStatsDataIndex
	{
		GAMESTAT_GAME_MODE,
		GAMESTAT_TEAM1_WINS,
		GAMESTAT_TEAM2_WINS,
		GAMESTAT_TEAM1_SCORE,
		GAMESTAT_TEAM2_SCORE,
		GAMESTAT_TEAMS_TIE,
		GAMESTAT_IS_DEDICATED_FOR_XBOX,

		GAMESTAT_DATA_COUNT
	};

	enum DeathReasons
	{
		DEATH_UNKNOWN,
		DEATH_BY_INFECTED,
		DEATH_BY_SURVIVOR,
	};

} // namespace L4D_STATS

//-------------------------------------------------------------------------------------------------
/**
*		Used to track survivor deaths so that we can create heat maps
*/
struct L4D_Death_Position_Data
{
	L4D_Death_Position_Data( const Vector &pos, int team = 0, int type = 0 , int reason = 0, int param = 0, RTime32 time = 0 )
		: m_Pos(pos), m_Team(team), m_Type(type), m_DeathReason(reason), m_DeathParam(param), m_Time(time) {}
	Vector m_Pos;
	int m_Team;
	int m_Type;
	int m_DeathReason;
	int m_DeathParam;
	RTime32 m_Time;
};

//-------------------------------------------------------------------------------------------------
/**
*		Used to track the position/name of characters that get "stuck"
*/
struct L4D2_StuckPosition_Data
{
	L4D2_StuckPosition_Data( const Vector &pos, int classType ) : m_Pos(pos), m_Type(classType) {}
	Vector m_Pos;
	int m_Type;
};

//-------------------------------------------------------------------------------------------------
/**
*		Time based stat data. For items that we want to record the length of time based on the data
*/
struct L4D_ChokePounce_Stat_Data
{
	L4D_ChokePounce_Stat_Data( int type, float duration, bool wasSaved ) : m_Type(type), m_Duration(duration), m_WasSaved(wasSaved) {}
	int		m_Type;
	float	m_Duration;
	bool	m_WasSaved;
};


//-------------------------------------------------------------------------------------------------
/**
*		Weapon Stat tracking data.
*/
struct L4D_Weapon_Stat_Data
{
	L4D_Weapon_Stat_Data() { Reset(); }
	void Reset( void )
	{
		for ( int i=0; i < L4D_STATS::WEAPON_DATA_COUNT ; ++i )
			m_Data[i] = 0;
	}
	
	void SaveStatsToKeyValue( KeyValues *kv ) const;

	int	m_Data[L4D_STATS::WEAPON_DATA_COUNT];
};


//-------------------------------------------------------------------------------------------------
/**
*		Stores the achievement ID for any achievement earned on the map by any player
*/
struct L4D_Achievement_Stat_Data
{
	L4D_Achievement_Stat_Data() {}
	~L4D_Achievement_Stat_Data() {}
	void Reset( void ) { m_Data.Purge(); }


	// Data
	CUtlVector< int >		m_Data;

};


//-------------------------------------------------------------------------------------------------
/**
*		Zombie specific stat data. 
*		TODO_CAB: so far, there are no specific zombie data, that hasn't already been generalized
*		to be part of other data (weapon attack data)
*/
struct L4D_Stat_ZombieStat
{
	L4D_Stat_ZombieStat() { Reset(); }
	void Reset( void );
	void SaveStatsToKeyValue( KeyValues *kv ) const;

	int	 m_Data[L4D_STATS::ZOMBIE_DATA_COUNT];	// The data that we track for the map.

};


//-------------------------------------------------------------------------------------------------
/**
*		Survivor data.
*/
struct L4D_Stat_SurvivorStat  
{
	L4D_Stat_SurvivorStat();
	~L4D_Stat_SurvivorStat();

	void ExtractStats( CTerrorPlayer &player );

	void Reset( void );
	void SaveStatsToKeyValue( KeyValues *kv ) const;

	// Data
	int						m_UserID;
	int						m_HealTotal;
	
	// The data that we track for the survivors.
	int						m_Data[L4D_STATS::SURVIVOR_DATA_COUNT]; 
};


//-------------------------------------------------------------------------------------------------
/**
*		The player data, since players can be zombies or survivors during the same game...hopefully.
*		If the versus mode gets cut, then this object will not be needed
*/
struct L4D_PlayerStatData
{
	L4D_PlayerStatData() {}
	void Reset( void )
	{
		m_SurvivorData.Reset();
	}

	struct L4D_Stat_SurvivorStat	m_SurvivorData;
};


//-------------------------------------------------------------------------------------------------
/**
*		Look for MapDataIndex and MapDataTitle to see what we track.
*/
struct L4D_Map_Stat_Data
{
	L4D_Map_Stat_Data();
	~L4D_Map_Stat_Data();

	int							m_TotalItems;						// The total number of available items on a map
	int							m_ZombiesKilled;					// used to help determine real game play from dev work
	bool						m_bValidData;						// Indicates if we have data to send to the server after map transition
	int							m_Data[L4D_STATS::MAP_DATA_COUNT];	// The data that we track for the map.
	L4D_Achievement_Stat_Data	m_Achievements;						// Culmination of achievement ID's earned on the map by any player
	struct L4D_Stat_ZombieStat	m_ZombieData;						// There's isn't enough zombie specific data, so we clump it together

	void Reset( void );
};

struct PlayerNameTeamID
{
	char	m_Name[32];
	int		m_InitialTeamID;
};

struct CompetitivePlayStats
{
	void Reset( void )
	{
		for ( int k=0; k < ARRAYSIZE(m_Data) ; ++k )
		{
			m_Data[k] = 0;
		}

		// We use -1 as the reset value because 0 can be a valid score
		m_Data[L4D_STATS::GAMESTAT_TEAM1_SCORE] = -1;
		m_Data[L4D_STATS::GAMESTAT_TEAM2_SCORE] = -1;

		m_Map[0] = NULL;
	}

	int								m_Data[L4D_STATS::GAMESTAT_DATA_COUNT];
	char							m_Map[MAX_PATH];
};

//-------------------------------------------------------------------------------------------------
/**
*		We track stats on a per map basis, per weapon and per player (survivor and zombie)
*/
class CL4DGameStats : public CBaseGameStats, public CGameEventListener, public CAutoGameSystem
{
public:

	// Constructor/Destructor.
	CL4DGameStats( void );
	~CL4DGameStats( void );

	virtual void Clear( void );

	virtual bool UseOldFormat() { return false; }
	virtual bool AddDataForSend( KeyValues *pKV, StatSendType_t sendType );

	virtual bool Init( void );

	// Events.
	virtual void Event_LevelInit( void );
	virtual void Event_LevelShutdown( float flElapsed );
	virtual void FireGameEvent( IGameEvent * event );
	virtual void Event_PlayerDisconnected( CBasePlayer *pBasePlayer );

	void	Event_MobSpawned( void );
	void	Event_SpawnZombie( ZombieClassType type, int cnt );
	void	Event_DirectorRelaxed( void );
	void	Event_PanicEventOver( void );
	void	Event_CarAlarm( void );
	void	Event_ConvertedPills( void );
	void	Event_ConvertedHealthItemToDefibrillator( void );
	void	Event_ActorKilled( CBaseCombatCharacter *dyingActor, const CTakeDamageInfo &info );
	void	SendClientWeaponStats( CTerrorPlayer *player );
	void	AddStuckPlayerData( CTerrorPlayer *pPlayer );
	void	Event_OnHitByVomitJar( CBaseCombatCharacter *pAttacker );
	void	SurvivorBotNotHelpIncap( SurvivorBot *helper, CTerrorPlayer *target );
	void	HandleVotePassed( const char *pszMessage );

	// So we can know the total number of items spawned.
	// Rather just have the director tell me, instead of walking a circular
	// list and then counting the inner circular list of items
	void	TotalEquippableItemsSpawned( int numItems )
	{
		m_MapData.m_TotalItems = numItems > 0 ? numItems : 0;
	}

	// Utilities.
	int		GetAliveSurvivorCount( void );

	void	SetStarRating( int rating );
	
private:
	
	L4D_PlayerStatData*	FindOrCreateStatReport( CTerrorPlayer *player );
	void IncrementStatForSurvivor( CTerrorPlayer *player, int statIndex, int value = 1 );
	void IncrementWeaponStat( CTerrorPlayer *player, int weaponID, int statType, int count );
	void ResetReport( CTerrorPlayer *player );
	void ResetWeaponStats( void );
	void GatherPlayerZombieDamages();

	// Send functions.
	void AddAchievementStats( void );
	void AddZombieDurationAttackStats( void );
	void AddSurvivorStats( bool bothTeams );
	void AddZombieStats( void );	
	void AddWeaponStats( void );
	void AddMapStats( void );
	void AddDeathStats( void );
	void AddStuckStats( void );
	void AddCompetitiveStats( void );
	
	void VerifyDataTables( void );

	void IncrementSpecialZombieBotDamageStats( CTerrorPlayer *attacker, int damage );
	void SpoofMapTransitionAndSendStats( void );
	void UpdateValidGamePlayCheck();


	bool						m_bEndofSession;
	int							m_MapStartTime;				// Map start time
	int							m_iTotalTime;				// Total map play time
	L4D_Weapon_Stat_Data		m_Weapons[L4D_WEAPON_STATS::STAT_WEAPON_STAT_CNT];		// Stat tracking for the weapons
	PlayerStatList				m_SurvivorStats;			// Stat tracking for the survivors
	L4D_Map_Stat_Data			m_MapData;					// Encapsulate the general map data.
	DurationStatList			m_ZombieDurationAttacks;	// The time duration of the choke/pounce and if you were saved
	DeathPositionList			m_Deaths;					// Tracks survivor death positions for the heat maps
	StuckPositionList			m_StuckPositions;			// Used to track the position/name of characters that get "stuck"

	IntervalTimer				m_BotsWontHelpTimer;		// Bots spew the message about not helping an incapped player so we only want to take one every 2 minutes
	CompetitivePlayStats		m_CompetitiveStats;			// Used to track the stats relating to competitive play.

	L4D_Weapon_Stat_Data		m_ClientWeapons[MAX_PLAYERS][L4D_WEAPON_STATS::STAT_WEAPON_STAT_CNT];		// We no longer network weapon_fire events, so clients can't track their weapon useage. Instead have the server tell them.
};

extern CL4DGameStats CL4D_GameStats;

#endif // L4D_GAMESTATS_H


