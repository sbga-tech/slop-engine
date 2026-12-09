#include "cbase.h"
#include "c_l4d_steamstats.h"
#include "terrorgamerules.h"
#include "clientterrorplayer.h"
#include "clientterrorplayerresource.h"
#include "filesystem.h"
#include "iclientmode.h"

#ifndef	NO_STEAM
#include	"CegClientWrapper.h"
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

static ConVar steam_stats_write_to_keyvalue( "steam_stats_write_to_keyvalue", "0", FCVAR_DEVELOPMENTONLY, "If enabled, steam stats will be written to a keyvalue." );
static const char *CURRENT_STATS_FILE_NAME = "activesteamstats.dat";
static const char *DEFAULT_STEAM_STAT_FILE_NAME = "steamstats.dat";
static const char *WEAPON_STATS_FILE_NAME = "steamweaponstats.dat";
static const char *DEFAULT_DIRECTORY = "MOD";
static const int INVALID_ID = -1;

using namespace L4D_STEAM_STATS;
using namespace L4D_WEAPON_STATS;
//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	This is specific client-side versus stats. Each client will upload a survivor and zombie versus
*				data tables
*/
namespace L4D_STEAM_STATS
{
	static const char* pzStatPrefix = "Stat";

	static const char* SpecialZombieStatsTitle[] = {
		"MostDamage1Life",
		"AvgLifeSpan",
		"TotalSpawns",
		"TotalLifeSpan",
		"SpecAttack",
		"SpecAttackInScavenge",
		"MostDamage1LifeInScavenge",
		"MostPoursInterrupted",
	};

	static const char* FavoriteStatsTitle[] = {
		"WeaponIDLvl1",
		"WeaponIDLvl2",
		"KillPercentLvl1",
		"KillPercentLvl2",
		"CampaignID",
		"CharacterID",
		"PlayTimePercent",
		"CharacterPlayedPercent",
	};

	static const char* RecentStatsTitle[] = {
		"Escaped",
		"PlayTime",
		"CampaignID",
		"Difficulty",
		"GameMode",
	};

	static const char* VersusStatsTitle[] = {
		"GamesPlayed",
		"FinaleFinished",
		"PointsMost",
		"GamesWon",
		"GamesLost",
		"PointsMostID",
	};

	static const char* AvgStatsTitle[] = {
		"InfectedKilledHour",
		"KitsUsed",
		"KitsShared",
		"PillsUsed",
		"WasRevived",
		"WasProtected",
		"FFDamageGame",
		"PillsShared",
		"TeamRevived",
		"TeamProtected",
		"AdrenalineUsed",
		"AdrenalineShared",
		"DefibrillatorsUsed",
	};

	static const char* DiffStatsTitle[] = {
		"TeamRevivedMost",
		"TeamProtectedMost",
		"FFDamageGameMost",
	};

	static const char* SurvivorStatsTitle[] = {
		"InfectedKilled",
		"KitsUsed",
		"PillsUsed",
		"KitsShared",
		"TeamRevivedMost",
		"TeamProtectedMost",
		"WasRevived",
		"WasProtected",
		"FFDamage",
		"FFDamageGameMost",
#if defined(L4D2_SURVIVORS)
		"PlayedNick",
		"PlayedRochelle",
		"PlayedCoach",
		"PlayedEllis",
#else
		"PlayedZoey",
		"PlayedFrancis",
		"PlayedBill",
		"PlayedLouis",
#endif
		"HighestSurvivorScore",
		"PillsShared",
		"TeamRevived",
		"TeamProtected",
		"AdrenalineUsed",
		"AdrenalineShared",
		"DefibrillatorsUsed",
		"Defibrillated",
	};

	static const char* MapStatsTitle[] = {
		"GamesPlayed",
		"FinaleFinished",
		"DeadCenterPlayTime",
		"DarkCarnivalPlayTime",
		"SwampFeverPlayTime",
		"HardRainPlayTime",
		"TheParishPlayTime",
		"TotalPlayTime",
		"SurvivalGamesPlayed",
		"ScavengeGamesPlayed",
		"RealismGamesPlayed",
	};

	static const char* WeaponCategoryTitle[] = {
		"Shots",
		"Head",
		"Kills",
		"Accuracy",
		"HeadAccuracy",
		"Hit",
		"Damage",
	};

	static const char* SpecialZombieCategoryTitle[] = {
		"Boomer",
		"Hunter",
		"Smoker",
		"Tank",
		"Spitter",
		"Jockey",
		"Charger",
	};
	
	static const char* ScavengeStatsTitle[] = {
		"RoundsWon",
		"RoundsLost",
		"RoundsTied",
		"MatchesWon",
		"MatchesLost",
		"TotalTime",
		"TotalRounds",
		"TotalPoints",
		"TotalForceDrops",
		"GasCanDestroyedSurvivor",
		"GasCanDestroyedInfected",
		"PerfectGames",
		"HighestRoundScore",
		"HighestMatchScore",
	};

	static const char* ScavengeMapsStatsTitle[] = {
		"c1m4_atrium",
		"c2m1_highway",
		"c3m1_plankcountry",
		"c4m1_milltown_a",
		"c4m2_sugarmill_a",
		"c5m2_park",
		"c6m1_riverbank",
		"c6m2_bedlam",
		"c6m3_port",
		"unknown",
	};

	static const char* VoteRematchStatsTitle[] = {
		"TeamSuccessVersus",
		"TeamSuccessScavenge",
		"TeamFailVersus",
		"TeamFailScavenge",

		"MySuccessVersus",
		"MySuccessScavenge",
		"MyFailVersus",
		"MyFailScavenge",
	};
}

namespace L4D_WEAPON_STATS
{
	// These are the weapon names that get stored on the steam stats backend
	static const char* WeaponStatsTitle[] = {
		"pistol", // level 1 start
		"smg",
		"smg_silenced",
		"pumpshotgun",
		"shotgun_chrome", // level 1 end

		"autoshotgun", // level 2 start
		"shotgun_spas",
		"rifle",
		"rifle_desert",
		"rifle_ak47",
		"hunting_rifle",
		"sniper_military",
		"pistol_magnum",
		"grenade_launcher",
		"rifle_m60",
		"machinegun", // level 2 end

		"molotov", // thrown weapon start
		"pipe_bomb",
		"vomitjar", // thrown weapon end

		"baseball_bat", // Melee weapons start
		"chainsaw",
		"cricket_bat",
		"crowbar",
		"electric_guitar",
		"fireaxe",
		"frying_pan",
		"katana",
		"machete",
		"tonfa", 
		"golfclub",	// Melee weapons end

		"incendiary_ammo", // Ammo type start
		"explosive_ammo",  // Ammo type end
	};
};

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Converts the ZombieClassType to our internal zombie ID's
*/
static int ConvertZombieClass( ZombieClassType zombieClass )
{
	switch( zombieClass )
	{
	case ZOMBIE_BOOMER:		return 0;
	case ZOMBIE_HUNTER:		return 1;
	case ZOMBIE_SMOKER:		return 2;
	case ZOMBIE_TANK:		return 3;
	case ZOMBIE_SPITTER:	return 4;
	case ZOMBIE_JOCKEY:		return 5;
	case ZOMBIE_CHARGER:	return 6;
	default:				return -1;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Converts a campaign name to a numeric value
*/
int C_SteamUserStats::GetCampaignID( void )
{
	if ( KeyValues *pMissionInfo = CTerrorGameRules::GetMissionInfo() )
	{
		const char *szName = pMissionInfo->GetString( "name" );
		if ( char const *szCampaignIdx = StringAfterPrefix( szName, "L4D2C" ) )
		{
			int idx = atoi( szCampaignIdx );
			if ( idx < 1 || idx > 5 )
				return -1;

			return idx;
		}
	}

	return -1;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Sets the map index for the scavenge stats so that they can be bucketed by map.
*/
int C_SteamUserStats::GetScavengeMapIndex( void )
{
	int iScavengeMapIndex = SM_UNKNOWN;
	if ( engine )
	{
		char mapName[64] = {0};
		Q_FileBase( engine->GetLevelName(), mapName, ARRAYSIZE( mapName ) );

		for ( int k=0; k < ARRAYSIZE(ScavengeMapsStatsTitle); ++k )
		{
			if ( FStrEq(mapName, ScavengeMapsStatsTitle[k]) )
			{
				iScavengeMapIndex = k;
				break;
			}
		}
	}

	return iScavengeMapIndex;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Constructor
*/
C_SteamUserStats::C_SteamUserStats()
{
	COMPILE_TIME_ASSERT( ARRAYSIZE(SpecialZombieStatsTitle) == SPECIAL_ZOMBIE_STATS_CNT );
	COMPILE_TIME_ASSERT( ARRAYSIZE(FavoriteStatsTitle) == FAVORITE_STATS_CNT );
	COMPILE_TIME_ASSERT( ARRAYSIZE(RecentStatsTitle) == RECENT_STATS_CNT );
	COMPILE_TIME_ASSERT( ARRAYSIZE(VersusStatsTitle) == VERSUS_STATS_CNT );
	COMPILE_TIME_ASSERT( ARRAYSIZE(AvgStatsTitle) == AVG_STATS_CNT );
	COMPILE_TIME_ASSERT( ARRAYSIZE(DiffStatsTitle) == DIFF_STATS_CNT );
	COMPILE_TIME_ASSERT( ARRAYSIZE(WeaponStatsTitle) == STAT_WEAPON_STAT_CNT );
	COMPILE_TIME_ASSERT( ARRAYSIZE(SurvivorStatsTitle) == SURVIVOR_STAT_CNT );
	COMPILE_TIME_ASSERT( ARRAYSIZE(MapStatsTitle) == MAP_STAT_CNT );
	COMPILE_TIME_ASSERT( ARRAYSIZE(WeaponCategoryTitle) == WPN_STAT_CNT );
	COMPILE_TIME_ASSERT( ARRAYSIZE(SpecialZombieCategoryTitle) == ZOMB_CATEGORY_CNT );
	COMPILE_TIME_ASSERT( ARRAYSIZE(ScavengeStatsTitle) == SCAVENGE_STAT_CNT );
	COMPILE_TIME_ASSERT( ARRAYSIZE(VoteRematchStatsTitle) == VOTE_REMATCH_STAT_CNT );

#if !defined(NO_STEAM)
	m_CallbackSteamUserStatsReceived.Register( this, &C_SteamUserStats::Steam_OnSteamUserStatsReceived );
	m_CallbackSteamUserStatsStored.Register( this, &C_SteamUserStats::Steam_OnSteamUserStatsStored );
#endif

	Clear();
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Resets all data to default values. Default values are zero, except for the 
*				m_TempStats[TEMP_LAST_ZOMBIE_TYPE], which is INVALID_ID (-1).
*/
void C_SteamUserStats::Clear( void )
{
	for ( int k=0; k<ARRAYSIZE(m_SpecialZombieStats); ++k )
	{
		m_SpecialZombieStats[k].Clear();
	}

	m_FavoriteStats.Clear();
	m_RecentStats.Clear();
	m_VersusStats.Clear();
	m_AvgStats.Clear();
	m_DiffStats.Clear();
	for ( int k=0; k<ARRAYSIZE(m_WeaponCategoryStats); ++k )
	{
		m_WeaponCategoryStats[k].Clear();
	}

	m_SurvivorStats.Clear();
	m_MapStats.Clear();
	m_TempStats.Clear();
	for ( int k=0; k < ARRAYSIZE(m_ScavengeStats); ++k )
	{
		m_ScavengeStats[k].Clear();
	}

	m_VoteRematchStats.Clear();

	m_TempStats[TEMP_LAST_ZOMBIE_TYPE] = INVALID_ID;
	m_RequestedStats = false;
	m_ReceivedStats = false;

	if ( m_KVStatData )
	{
		m_KVStatData->Clear();
	}

	m_KVStatData = NULL;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Either sets the stat to the steam server or writes it to a key value depending on 
*				the debug utility convar steam_stats_write_to_keyvalue.
*/
bool C_SteamUserStats::WriteIntStat( const char* statName, int value )
{
	if ( steam_stats_write_to_keyvalue.GetBool() )
	{
		m_KVStatData->SetInt( statName, value );
		return true;
	}
	else
	{
		return steamapicontext->SteamUserStats()->SetStat( statName, value );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Either sets the stat to the steam server or writes it to a key value depending on 
*				the debug utility convar steam_stats_write_to_keyvalue.
*/
bool C_SteamUserStats::WriteFloatStat( const char* statName, float value )
{
	if ( steam_stats_write_to_keyvalue.GetBool() )
	{
		m_KVStatData->SetFloat( statName, value );
		return true;
	}
	else
	{
		return steamapicontext->SteamUserStats()->SetStat( statName, value );
	}	
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Retrieves the stat from the steam server
*/
bool C_SteamUserStats::ReadIntStat( const char* statName, int* value )
{
	if ( !value )
	{
		return false;
	}

	bool ret = steamapicontext->SteamUserStats()->GetStat( statName, value );

	if ( false == ret )
	{
		DevMsg( "Failed Reading Steam User Stats: %s\n", statName );
	}

	return ret;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Retrieves the stat from the steam server
*/
bool C_SteamUserStats::ReadFloatStat( const char* statName, float* value )
{
	if ( !value )
	{
		return false;
	}

	bool ret = steamapicontext->SteamUserStats()->GetStat( statName, value );

	if ( false == ret )
	{
		DevMsg( "Failed Reading Steam User Stats: %s\n", statName );
	}

	return ret;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Sets all stats to their default value, then uploads the stats. 
*/
void C_SteamUserStats::ResetSteamStats( void )
{
	Clear();

	// Save current setting
	bool bReceivedStats = m_ReceivedStats;
	
	// Need to bypass this flag so that we can upload the resetted stats
	m_ReceivedStats = true;
	UploadStats();
	UploadWeaponStats();

	// Restore flag
	m_ReceivedStats = bReceivedStats;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Prints the current value of the stats to the file CURRENT_STATS_FILE_NAME. This is used
*				to debug the state of the stats.
*/
void C_SteamUserStats::PrintSteamStats( void )
{
	if ( m_KVStatData == NULL )
	{
		m_KVStatData = new KeyValues( "l4d_SteamStatData" );
	}

	// Save current convar value, then set it to true
	bool setting = steam_stats_write_to_keyvalue.GetBool();
	steam_stats_write_to_keyvalue.SetValue( true );

	SetSpecialZombieStats();
	SetFavoriteStats();
	SetRecentStats();
	SetVersusStats();
	SetAvgStats();
	SetDiffStats();
	SetWeaponStats();
	SetSurvivorStats();
	SetMapStats();
	SetScavengeStats();
	SetVoteRematchStats();

	// Restore previous convar value
	steam_stats_write_to_keyvalue.SetValue( setting );

	//
	if ( m_KVStatData && filesystem )
	{
		CUtlBuffer buf( 0, 0, CUtlBuffer::TEXT_BUFFER );
		m_KVStatData->RecursiveSaveToFile( buf, 0 );
		// write file for debugging
		filesystem->WriteFile( CURRENT_STATS_FILE_NAME, DEFAULT_DIRECTORY, buf );
		m_KVStatData->Clear();
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Called after we requested steam's stats and stores the "special zombie" category stats into memory.
*/
void C_SteamUserStats::GetSpecialZombieStats( void )
{
#if !defined(NO_STEAM) && defined(USE_CEG)
		Steamworks_TestSecret() ; 
#endif
	// For all the different zombie types
	for ( int k=0; k < ARRAYSIZE(m_SpecialZombieStats) ; ++k )
	{
		// Lets read in all of the zombie data
		for ( int h=0; h < SPECIAL_ZOMBIE_STATS_CNT ; ++h )
		{
			char statName[128] = {0};
			Q_snprintf( statName, sizeof( statName ), "%s.%s.%s", pzStatPrefix, SpecialZombieStatsTitle[h], SpecialZombieCategoryTitle[k] );
			ReadIntStat( statName, &m_SpecialZombieStats[k][h] );
		}
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Called after we requested steam's stats and stores the "favorite" category stats into memory.
*/
void C_SteamUserStats::GetFavoriteStats( void )
{
	for ( int k=0; k < FAVORITE_STATS_CNT; ++k )
	{
		char statName[128] = {0};
		Q_snprintf( statName, sizeof( statName ), "%s.%s.Fav", pzStatPrefix, FavoriteStatsTitle[k] );
		ReadIntStat( statName, &m_FavoriteStats[k] );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Called after we requested steam's stats and stores the "recent" category stats into memory.
*/
void C_SteamUserStats::GetRecentStats( void )
{
	for ( int k=0; k < RECENT_STATS_CNT; ++k )
	{
		char statName[128] = {0};
		Q_snprintf( statName, sizeof( statName ), "%s.%s.Recent", pzStatPrefix, RecentStatsTitle[k] );
		ReadIntStat( statName, &m_RecentStats[k] );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Called after we requested steam's stats and stores the "versus" category stats into memory.
*/
void C_SteamUserStats::GetVersusStats( void )
{
	for ( int k=0; k < VERSUS_STATS_CNT; ++k )
	{
		char statName[128] = {0};
		Q_snprintf( statName, sizeof( statName ), "%s.%s.Versus", pzStatPrefix, VersusStatsTitle[k] );
		ReadIntStat( statName, &m_VersusStats[k] );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Called after we requested steam's stats and stores the "avg" category stats into memory.
*/
void C_SteamUserStats::GetAvgStats( void )
{
	for ( int k=0; k < AVG_STATS_CNT; ++k )
	{
		char statName[128] = {0};
		Q_snprintf( statName, sizeof( statName ), "%s.%s.Avg", pzStatPrefix, AvgStatsTitle[k] );
		ReadFloatStat( statName, &m_AvgStats[k] );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Called after we requested steam's stats and stores the "difficulty" category stats into memory.
*				The difficulty stats denote which difficulty the game was set to when various stats were obtained.
*/
void C_SteamUserStats::GetDiffStats( void )
{
	for ( int k=0; k < DIFF_STATS_CNT; ++k )
	{
		char statName[128] = {0};
		Q_snprintf( statName, sizeof( statName ), "%s.%s.Diff", pzStatPrefix, DiffStatsTitle[k] );
		ReadIntStat( statName, &m_DiffStats[k] );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Called after we requested steam's stats and stores the "weapon" category stats into memory.
*/
void C_SteamUserStats::GetWeaponStats( void )
{
	// Lets read in all of the weapon data.
	for ( int h=0; h<ARRAYSIZE(m_WeaponCategoryStats); ++h )
	{
		for ( int k=STAT_WEAPON_PROJECTILE_STATS_START; k <= STAT_WEAPON_PROJECTILE_STATS_END ; ++k )
		{
			char statName[128] = {0};
			Q_snprintf( statName, sizeof( statName ), "%s.%s.%s.Total", pzStatPrefix, WeaponStatsTitle[k], WeaponCategoryTitle[h] );
			ReadIntStat( statName, &m_WeaponCategoryStats[h][k] );
		}

		for ( int k=STAT_WEAPON_MELEE_START; k < STAT_WEAPON_MELEE_END ; ++k )
		{
			char statName[128] = {0};
			Q_snprintf( statName, sizeof( statName ), "%s.%s.%s.Total", pzStatPrefix, WeaponStatsTitle[k], WeaponCategoryTitle[h] );
			ReadIntStat( statName, &m_WeaponCategoryStats[h][k] );
		}

		for ( int k=STAT_WEAPON_AMMO_START; k < STAT_WEAPON_AMMO_END ; ++k )
		{
			char statName[128] = {0};
			Q_snprintf( statName, sizeof( statName ), "%s.%s.%s.Total", pzStatPrefix, WeaponStatsTitle[k], WeaponCategoryTitle[h] );
			ReadIntStat( statName, &m_WeaponCategoryStats[h][k] );
		}
	}

	// Lets read in the stats for the partial weapons (molotov and pipebomb)
	for ( int k=STAT_WEAPON_THROWN_STATS_START; k < STAT_WEAPON_THROWN_STATS_END ; ++k )
	{
		char statName[128] = {0};
		Q_snprintf( statName, sizeof( statName ), "%s.%s.Shots.Total", pzStatPrefix, WeaponStatsTitle[k] );
		ReadIntStat( statName, &m_WeaponCategoryStats[WPN_TOTAL_SHOTS][k] );

		Q_snprintf( statName, sizeof( statName ), "%s.%s.Kills.Total", pzStatPrefix, WeaponStatsTitle[k] );
		ReadIntStat( statName, &m_WeaponCategoryStats[WPN_KILLS][k] );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Called after we requested steam's stats and stores the "survivor" category stats into memory.
*/
void C_SteamUserStats::GetSurvivorStats( void )
{
	// Lets read in all of the weapon data
	for ( int k=0; k < SURVIVOR_STAT_CNT ; ++k )
	{
		char statName[128] = {0};
		Q_snprintf( statName, sizeof( statName ), "%s.%s.Total", pzStatPrefix, SurvivorStatsTitle[k] );
		ReadIntStat( statName, &m_SurvivorStats[k] );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Called after we requested steam's stats and stores the "map" category stats into memory.
*/
void C_SteamUserStats::GetMapStats( void )
{
	// Lets read in all of the map data
	for ( int k=0; k < MAP_STAT_CNT ; ++k )
	{
		char statName[128] = {0};
		Q_snprintf( statName, sizeof( statName ), "%s.%s.Total", pzStatPrefix, MapStatsTitle[k] );
		ReadIntStat( statName, &m_MapStats[k] );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Called after we requested steam's stats and stores the "scavenge" category stats into memory.
*/
void C_SteamUserStats::GetScavengeStats( void )
{
	// Lets read in all of the scavenge data
	for ( int h=0; h < SM_STAT_CNT; ++h )
	{
		for ( int k=0; k < SCAVENGE_STAT_CNT ; ++k )
		{
			char statName[128] = {0};
			Q_snprintf( statName, sizeof( statName ), "%s.%s.Scavenge.%s", pzStatPrefix, ScavengeStatsTitle[k], ScavengeMapsStatsTitle[h] );
			ReadIntStat( statName, &m_ScavengeStats[h][k] );
		}
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Called after we requested steam's stats and stores the "scavenge" category stats into memory.
*/
void C_SteamUserStats::GetVoteRematchStats( void )
{
	// Lets read in all of the scavenge data
	for ( int k=0; k < VOTE_REMATCH_STAT_CNT ; ++k )
	{
		char statName[128] = {0};
		Q_snprintf( statName, sizeof( statName ), "%s.%s.VoteRematch", pzStatPrefix, VoteRematchStatsTitle[k] );
		ReadIntStat( statName, &m_VoteRematchStats[k] );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Uploads the "special zombie" category stats to the local users steam stats.
*/
void C_SteamUserStats::SetSpecialZombieStats( void )
{
	// For all the different zombie types
	for ( int k=0; k < ARRAYSIZE(m_SpecialZombieStats) ; ++k )
	{
		// Lets read in all of the zombie data
		for ( int h=0; h < SPECIAL_ZOMBIE_STATS_CNT ; ++h )
		{
			char statName[128] = {0};
			Q_snprintf( statName, sizeof( statName ), "%s.%s.%s", pzStatPrefix, SpecialZombieStatsTitle[h], SpecialZombieCategoryTitle[k] );
			WriteIntStat( statName, m_SpecialZombieStats[k][h] );
		}
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Uploads the "favorite" category stats to the local users steam stats.
*/
void C_SteamUserStats::SetFavoriteStats( void )
{
	for ( int k=0; k < FAVORITE_STATS_CNT; ++k )
	{
		char statName[128] = {0};
		Q_snprintf( statName, sizeof( statName ), "%s.%s.Fav", pzStatPrefix, FavoriteStatsTitle[k] );
		WriteIntStat( statName, m_FavoriteStats[k] );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Uploads the "recent" category stats to the local users steam stats. The recent category
*				saves off the most recent game details and is a snap shot of the last game played.
*/
void C_SteamUserStats::SetRecentStats( void )
{
	for ( int k=0; k < RECENT_STATS_CNT; ++k )
	{
		char statName[128] = {0};
		Q_snprintf( statName, sizeof( statName ), "%s.%s.Recent", pzStatPrefix, RecentStatsTitle[k] );
		WriteIntStat( statName, m_RecentStats[k] );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Uploads the "versus" category stats to the local users steam stats.
*/
void C_SteamUserStats::SetVersusStats( void )
{
	for ( int k=0; k < VERSUS_STATS_CNT; ++k )
	{
		char statName[128] = {0};
		Q_snprintf( statName, sizeof( statName ), "%s.%s.Versus", pzStatPrefix, VersusStatsTitle[k] );
		WriteIntStat( statName, m_VersusStats[k] );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Uploads the "avg" category stats to the local users steam stats.
*/
void C_SteamUserStats::SetAvgStats( void )
{
	// We skip the first element, because that's an AVGRATE element
	int zombiesKilled = m_SurvivorStats[SURV_INFECTED_KILLED];
	steamapicontext->SteamUserStats()->UpdateAvgRateStat( "Stat.InfectedKilledHour.Avg", zombiesKilled, 3600  );
	
	for ( int k=AVG_STAT_START; k < AVG_STAT_END; ++k )
	{
		char statName[128] = {0};
		Q_snprintf( statName, sizeof( statName ), "%s.%s.Avg", pzStatPrefix, AvgStatsTitle[k] );
		WriteFloatStat( statName, m_AvgStats[k] );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Uploads the "difficulty" category stats to the local users steam stats.
*/
void C_SteamUserStats::SetDiffStats( void )
{
	for ( int k=0; k < DIFF_STATS_CNT; ++k )
	{
		char statName[128] = {0};
		Q_snprintf( statName, sizeof( statName ), "%s.%s.Diff", pzStatPrefix, DiffStatsTitle[k] );
		WriteIntStat( statName, m_DiffStats[k] );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Uploads the "weapon" category stats to the local users steam stats.
*/
void C_SteamUserStats::SetWeaponStats( void )
{
	// Lets write in all of the weapon data
	for ( int h=0; h<ARRAYSIZE(m_WeaponCategoryStats); ++h )
	{
		for ( int k=STAT_WEAPON_PROJECTILE_STATS_START; k <= STAT_WEAPON_PROJECTILE_STATS_END ; ++k )
		{
			char statName[128] = {0};
			Q_snprintf( statName, sizeof( statName ), "%s.%s.%s.Total", pzStatPrefix, WeaponStatsTitle[k], WeaponCategoryTitle[h] );
			WriteIntStat( statName, m_WeaponCategoryStats[h][k] );
		}

		for ( int k=STAT_WEAPON_MELEE_START; k < STAT_WEAPON_MELEE_END ; ++k )
		{
			char statName[128] = {0};
			Q_snprintf( statName, sizeof( statName ), "%s.%s.%s.Total", pzStatPrefix, WeaponStatsTitle[k], WeaponCategoryTitle[h] );
			WriteIntStat( statName, m_WeaponCategoryStats[h][k] );
		}

		for ( int k=STAT_WEAPON_AMMO_START; k < STAT_WEAPON_AMMO_END ; ++k )
		{
			char statName[128] = {0};
			Q_snprintf( statName, sizeof( statName ), "%s.%s.%s.Total", pzStatPrefix, WeaponStatsTitle[k], WeaponCategoryTitle[h] );
			WriteIntStat( statName, m_WeaponCategoryStats[h][k] );
		}
	}

	// Now let's handle the thrown weapon stats
	for ( int k=STAT_WEAPON_THROWN_STATS_START; k < STAT_WEAPON_THROWN_STATS_END; ++k )
	{
		char statName[128] = {0};
		Q_snprintf( statName, sizeof( statName ), "%s.%s.Shots.Total", pzStatPrefix, WeaponStatsTitle[k] );
		WriteIntStat( statName, m_WeaponCategoryStats[WPN_TOTAL_SHOTS][k] );

		Q_snprintf( statName, sizeof( statName ), "%s.%s.Kills.Total", pzStatPrefix, WeaponStatsTitle[k] );
		WriteIntStat( statName, m_WeaponCategoryStats[WPN_KILLS][k] );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Uploads the "survivor" category stats to the local users steam stats.
*/
void C_SteamUserStats::SetSurvivorStats( void )
{
#if !defined(NO_STEAM) && defined(USE_CEG)
	Steamworks_TestSecret() ; 
#endif
	// Lets read in all of the weapon data
	for ( int k=0; k < SURVIVOR_STAT_CNT ; ++k )
	{
		char statName[128] = {0};
		Q_snprintf( statName, sizeof( statName ), "%s.%s.Total", pzStatPrefix, SurvivorStatsTitle[k] );
		WriteIntStat( statName, m_SurvivorStats[k] );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Uploads the "map" category stats to the local users steam stats.
*/
void C_SteamUserStats::SetMapStats( void )
{
	// Lets read in all of the map data
	for ( int k=0; k < MAP_STAT_CNT ; ++k )
	{
		char statName[128] = {0};
		Q_snprintf( statName, sizeof( statName ), "%s.%s.Total", pzStatPrefix, MapStatsTitle[k] );
		WriteIntStat( statName, m_MapStats[k] );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Uploads the "scavenge" category stats to the local users steam stats.
*/
void C_SteamUserStats::SetScavengeStats( void )
{
	for ( int h=0; h < SM_STAT_CNT; ++h )
	{
		// Lets read in all of the scavenge data
		for ( int k=0; k < SCAVENGE_STAT_CNT; ++k )
		{
			char statName[128] = {0};
			Q_snprintf( statName, sizeof( statName ), "%s.%s.Scavenge.%s", pzStatPrefix, ScavengeStatsTitle[k], ScavengeMapsStatsTitle[h] );
			WriteIntStat( statName, m_ScavengeStats[h][k] );
		}
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Uploads the "scavenge" category stats to the local users steam stats.
*/
void C_SteamUserStats::SetVoteRematchStats( void )
{
	// Lets read in all of the scavenge data
	for ( int k=0; k < VOTE_REMATCH_STAT_CNT; ++k )
	{
		char statName[128] = {0};
		Q_snprintf( statName, sizeof( statName ), "%s.%s.VoteRematch", pzStatPrefix, VoteRematchStatsTitle[k] );
		WriteIntStat( statName, m_VoteRematchStats[k] );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Performs all calculations on the stats, then uploads them to the user's steam account.
*				If steam_stats_write_to_keyvalue is true, then instead of upload the stats to steam, the 
*				stats will be written to the "steamstats.dat" file. The "steamstats.dat" file can be found
*				in the "game" directory.
*/
void C_SteamUserStats::UploadStats( void )
{
	// In the rare case that we want to upload our stats, but haven't received them, exit out. This is because all of the stats
	// are persistent, and if we haven't received them before uploading, then we basically are replacing the lifetime stats
	// with the current play stats
	if ( false == m_ReceivedStats )
	{
		return;
	}

	if ( steamapicontext && steamapicontext->SteamUserStats() )
	{
		// Allocate the keyvalue if we already haven't done so. 
		if ( steam_stats_write_to_keyvalue.GetBool() && m_KVStatData == NULL )
		{
			m_KVStatData = new KeyValues( "l4d_SteamStatData" );
		}

		// CalculateTempStats must be called first, since it calculates various other stat categories
		CalculateTempStats();
		CalculateAvgStats();
		CalculateFavStats();
		CalculateZombieStats();
		CalculateVersusStats();
		CalculateFFStats();

		SetSpecialZombieStats();
		SetFavoriteStats();
		SetRecentStats();
		SetVersusStats();
		SetAvgStats();
		SetDiffStats();
		SetSurvivorStats();
		SetMapStats();
		SetScavengeStats();
		SetVoteRematchStats();
		
		// Write the stats to the file if all necessary items are valid
		if ( steam_stats_write_to_keyvalue.GetBool() && m_KVStatData && filesystem )
		{
			CUtlBuffer buf( 0, 0, CUtlBuffer::TEXT_BUFFER );
			m_KVStatData->RecursiveSaveToFile( buf, 0 );
			// write file for debugging
			filesystem->WriteFile( DEFAULT_STEAM_STAT_FILE_NAME, DEFAULT_DIRECTORY, buf );
			m_KVStatData->Clear();
		}
		else
		{
			// This call actually performs the finalization of the stats uploading.
			// This MUST be called in order for the user's stats to be updated.
			steamapicontext->SteamUserStats()->StoreStats();
		}
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Since the user's weapon stats come directly from the server (there's no way for the client
*				to track them, since "weapon_fire" isn't networked), we need to upload them separately. The
*				weapon stats are uploaded every map transition, finale win or round end.
*				If the user uses the UI to exit the game, then the weapon stats won't be uploaded. This is due
*				to the fact that when the player returns to the main menu, they no longer have a local player, thus,
*				they can't receive the usermessage that gets sent to them.
*
*/
void C_SteamUserStats::UploadWeaponStats( void )
{
	if ( steamapicontext && steamapicontext->SteamUserStats() )
	{
		if ( steam_stats_write_to_keyvalue.GetBool() && m_KVStatData == NULL )
		{
			m_KVStatData = new KeyValues( "l4d_WeaponStatData" );
		}

		CalculateWeaponStats();
		SetWeaponStats();

		if ( steam_stats_write_to_keyvalue.GetBool() && m_KVStatData && filesystem )
		{
			CUtlBuffer buf( 0, 0, CUtlBuffer::TEXT_BUFFER );
			m_KVStatData->RecursiveSaveToFile( buf, 0 );
			// write file for debugging
			filesystem->WriteFile( WEAPON_STATS_FILE_NAME, DEFAULT_DIRECTORY, buf );
			m_KVStatData->Clear();
		}
		else
		{
			steamapicontext->SteamUserStats()->StoreStats();
		}
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	The steam callback functions will call ALL the functions that request stats. This means
*				that when ever the Achievement system requests stats, this function also gets called. Therefore,
*				we raise a flag when we actually request our stats.
*/
void C_SteamUserStats::RequestSteamStats( void )
{
	// Let's get our steam user stats. This function will callback
	if ( steamapicontext && steamapicontext->SteamUserStats() )
	{
		steamapicontext->SteamUserStats()->RequestCurrentStats();
		m_RequestedStats = true;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the number of times the player plays as each character.
*				This function is called once per play session
*/
void C_SteamUserStats::IncCharacterPlayed( int id )
{

	// Determine which character we are and inc that stat counter
	switch( id )
	{
#if defined(L4D2_SURVIVORS)
	case SURVIVOR_GAMBLER:	++m_SurvivorStats[SURV_PLAYED_NICK]; break;
	case SURVIVOR_PRODUCER:	++m_SurvivorStats[SURV_PLAYED_ROCHELLE]; break;
	case SURVIVOR_COACH:	++m_SurvivorStats[SURV_PLAYED_COACH]; break;
	case SURVIVOR_MECHANIC:	++m_SurvivorStats[SURV_PLAYED_ELLIS]; break;
#else
	case SURVIVOR_NAMVET:	++m_SurvivorStats[SURV_PLAYED_BILL]; break;
	case SURVIVOR_TEENGIRL:	++m_SurvivorStats[SURV_PLAYED_ZOEY]; break;
	case SURVIVOR_BIKER:	++m_SurvivorStats[SURV_PLAYED_FRANCIS]; break;
	case SURVIVOR_MANAGER:	++m_SurvivorStats[SURV_PLAYED_LOUIS]; break;
#endif
	default: break;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the number of games played. This is called once per game. We separately track
*				the number of versus games and the total number of games played.
*/
void C_SteamUserStats::IncGamesPlayed( )
{
	if ( CTerrorGameRules::IsVersusMode() )
	{
		++m_VersusStats[VERSUS_GAMES_PLAYED];
		m_RecentStats[RECENT_GAME_MODE] = 1;
	}
	else if ( CTerrorGameRules::IsSurvivalMode() )
	{
		++m_MapStats[MAP_SURVIVAL_GAMES_PLAYED];
		m_RecentStats[RECENT_GAME_MODE] = 2;
	}
	else if ( CTerrorGameRules::IsScavengeMode() )
	{
		++m_MapStats[MAP_SCAVENGE_GAMES_PLAYED];
		m_RecentStats[RECENT_GAME_MODE] = 3;
	}
	else if ( CTerrorGameRules::IsRealismMode() )
	{
		++m_MapStats[MAP_REALISM_GAMES_PLAYED];
		m_RecentStats[RECENT_GAME_MODE] = 4;
	}
	else
	{
		m_RecentStats[RECENT_GAME_MODE] = 0;
	}
	// We always increment the life time total games played
	++m_MapStats[MAP_TOTAL_GAMES_PLAYED];
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of how long each campaign is played. This also includes the versus campaigns.
*				This is called once per game and additionally saves the "recent" game time.
*/
void C_SteamUserStats::IncGamePlayTime( int time )
{
	// Tally up our total life time play time
	m_MapStats[MAP_TOTAL_PLAY_TIME] += time;

	// Determine which campaign we are playing and total life time play time
	switch( m_RecentStats[RECENT_CAMPAIGN_ID] )
	{
	case 1: m_MapStats[MAP_DEAD_CENTER_PLAY_TIME] += time;		break;
	case 2: m_MapStats[MAP_DARK_CARNIVAL_PLAY_TIME] += time;	break;
	case 3: m_MapStats[MAP_SWAMP_FEVER_PLAY_TIME] += time;		break;
	case 4: m_MapStats[MAP_HARD_RAIN_PLAY_TIME] += time;		break;
	case 5: m_MapStats[MAP_THE_PARISH_PLAY_TIME] += time;		break;
	default:													break;
	}

	m_RecentStats[RECENT_PLAY_TIME] = time;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of how many times we have finished a finale. We separately track if this is 
*				a versus finale win as well as the total number of finales finished. This is called once
*				per game provided that a finale is finished. This is ONLY called if the survivor finishes a 
*				finale.
*/
void C_SteamUserStats::IncFinaleFinished( bool isVersus )
{
	if ( isVersus )
	{
		++m_VersusStats[VERSUS_FINALE_FINISHED];
	}

	// We always increment the lifetime finale finished stat
	++m_MapStats[MAP_TOTAL_FINALE_FINISHED];

	m_RecentStats[RECENT_ESCAPED] = true;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total number of pills the player has eaten. This is called each time
*				pills are eaten.
*/
void C_SteamUserStats::IncPillsUsed( int amount )
{
	m_SurvivorStats[SURV_PILLS_USED] += amount;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total number of adrenaline the player has eaten. This is called each time
*				adrenaline is used.
*/
void C_SteamUserStats::IncAdrenalineUsed( int amount )
{
	m_SurvivorStats[SURV_ADRENALINE_USED] += amount;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total number of first aid kits the player has used. This is called each
*				time we use a kit.
*/
void C_SteamUserStats::IncKitsUsed( int amount )
{
	m_SurvivorStats[SURV_KITS_USED] += amount;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the number of times we used a first aid kit on another team mate. This is called each
*				time we use a kit.
*/
void C_SteamUserStats::IncKitsShared( int amount )
{
	m_SurvivorStats[SURV_KITS_SHARED] += amount;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total number of common infected killed. This is called once per map.
*/
void C_SteamUserStats::IncZombiesKilled( int amount )
{
	m_SurvivorStats[SURV_INFECTED_KILLED] += amount;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total number of times we revive a downed team mate. This is called once per map.	
*/
void C_SteamUserStats::IncReviveOther( int amount )
{
	m_TempStats[TEMP_REVIVED_TEAM] += amount;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of our highest survivor score when in versus mode. This is called once per game.
*/
void C_SteamUserStats::IncSurvivorScoreHighest( int amount )
{
	if ( amount > m_SurvivorStats[SURV_HIGHEST_SURVIVOR_SCORE] )
	{
		m_SurvivorStats[SURV_HIGHEST_SURVIVOR_SCORE] = amount;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total number of times the local players protects a team mate. This is called every time the player protects a mate.
*/
void C_SteamUserStats::IncProtectedTeam( int amount )
{
	m_TempStats[TEMP_PROTECTED_TEAM] += amount;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total number of times the local player WAS protected by a team mate. This is called eveyr time the player is protected
*/
void C_SteamUserStats::IncWasProtected( int amount )
{
	m_SurvivorStats[SURV_WAS_PROTECTED] += amount;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total number of times the local player was revived (from being incapped). This is called time the player is revived.
*/
void C_SteamUserStats::IncWasRevived( int amount )
{
	m_SurvivorStats[SURV_WAS_REVIVED] += amount;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of how many times the local player spawns as each special infected. This is called each time the player spawns as an infected.
*/
void C_SteamUserStats::IncSpecZombieSpawn( int amount )
{
	// This stat only tracks in Versus mode
	if ( !CTerrorGameRules::IsVersusMode() )
	{
		return;
	}

	C_TerrorPlayer	*localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer )
	{
		return;
	}

	int currentType = m_TempStats[TEMP_LAST_ZOMBIE_TYPE];
	if ( currentType == INVALID_ID || currentType >= ARRAYSIZE(m_SpecialZombieStats) )
	{
		return;
	}

	m_SpecialZombieStats[currentType][SPEC_TOTAL_SPAWNS] += amount;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total number of times the local player pounced a survivor. This is called once per map.
*/
void C_SteamUserStats::IncPounceAttacks( int amount )
{
	if ( CTerrorGameRules::IsVersusMode() )
	{
		m_SpecialZombieStats[ZOMB_HUNTER][SPEC_ATTACK] += amount;
	}
	else
	{
		m_SpecialZombieStats[ZOMB_HUNTER][SPEC_ATTACK_IN_SCAVENGE] += amount;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total number of times the local player chokes a survivor. This is called once per map.
*/
void C_SteamUserStats::IncChokeAttacks( int amount )
{
	if ( CTerrorGameRules::IsVersusMode() )
	{
		m_SpecialZombieStats[ZOMB_SMOKER][SPEC_ATTACK] += amount;
	}
	else
	{
		m_SpecialZombieStats[ZOMB_SMOKER][SPEC_ATTACK_IN_SCAVENGE] += amount;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total number of times the local player pukes/explodes a survivor. This is called once per map.
*/
void C_SteamUserStats::IncPukeAttacks( int amount )
{
	if ( CTerrorGameRules::IsVersusMode() )
	{
		m_SpecialZombieStats[ZOMB_BOOMER][SPEC_ATTACK] += amount;
	}
	else
	{
		m_SpecialZombieStats[ZOMB_BOOMER][SPEC_ATTACK_IN_SCAVENGE] += amount;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total number of times the local player hits a survivor with a thrown rock. This is called once per map.
*/
void C_SteamUserStats::IncRockThrowAttacks( int amount )
{
	if ( CTerrorGameRules::IsVersusMode() )
	{
		m_SpecialZombieStats[ZOMB_TANK][SPEC_ATTACK] += amount;
	}
	else
	{
		m_SpecialZombieStats[ZOMB_TANK][SPEC_ATTACK_IN_SCAVENGE] += amount;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total number of times the local player hits a survivor with a spit attack. This is called once per map.
*/
void C_SteamUserStats::IncSpitAttacks( int amount )
{
	if ( CTerrorGameRules::IsVersusMode() )
	{
		m_SpecialZombieStats[ZOMB_SPITTER][SPEC_ATTACK] += amount;
	}
	else
	{
		m_SpecialZombieStats[ZOMB_SPITTER][SPEC_ATTACK_IN_SCAVENGE] += amount;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total number of times the local player is able to jockey a survivor. This is called once per map.
*/
void C_SteamUserStats::IncJockeyAttacks( int amount )
{
	if ( CTerrorGameRules::IsVersusMode() )
	{
		m_SpecialZombieStats[ZOMB_JOCKEY][SPEC_ATTACK] += amount;
	}
	else
	{
		m_SpecialZombieStats[ZOMB_JOCKEY][SPEC_ATTACK_IN_SCAVENGE] += amount;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total number of times the local player hits a survivor with a charge. This is called once per map.
*/
void C_SteamUserStats::IncChargeAttacks( int amount )
{
	if ( CTerrorGameRules::IsVersusMode() )
	{
		m_SpecialZombieStats[ZOMB_CHARGER][SPEC_ATTACK] += amount;
	}
	else
	{
		m_SpecialZombieStats[ZOMB_CHARGER][SPEC_ATTACK_IN_SCAVENGE] += amount;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total damage that the local player causes to team mates. This is called every time the player causes FF.
*/
void C_SteamUserStats::IncFFDamageGiven( int amount )
{
	m_TempStats[TEMP_FF_GIVEN] += amount;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total number of pills given to team mates. This is called each time when the local player gives pills.
*/
void C_SteamUserStats::IncPillsGiven( int amount )
{
	m_SurvivorStats[SURV_PILLS_SHARED] += amount;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total number of pills given to team mates. This is called each time when the local player gives pills.
*/
void C_SteamUserStats::IncAdrenalineGiven( int amount )
{
	m_SurvivorStats[SURV_ADRENALINE_SHARED] += amount;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total number defibrillators used on team mates.
*/
void C_SteamUserStats::IncDefibrillatorUsed( int amount )
{
	m_SurvivorStats[SURV_DEFIBRILLATOR_USED] += amount;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total number defibrillators used on us.
*/
void C_SteamUserStats::IncDefibrillated( int amount )
{
	m_SurvivorStats[SURV_DEFIBRILLATED] += amount;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of the total number defibrillators used on us.
*/
void C_SteamUserStats::IncPourInterruptedScore( int amount )
{
	C_TerrorPlayer	*localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer )
	{
		return;
	}

	// Get zombie type
	int zombieIndex = ConvertZombieClass( localPlayer->GetClass() );;
	switch( zombieIndex )
	{
	case ZOMBIE_BOOMER:		zombieIndex = TEMP_BOOMER_POUR_SCORE;
	case ZOMBIE_HUNTER:		zombieIndex = TEMP_HUNTER_POUR_SCORE;
	case ZOMBIE_SMOKER:		zombieIndex = TEMP_SMOKER_POUR_SCORE;
	case ZOMBIE_TANK:		zombieIndex = TEMP_TANK_POUR_SCORE;
	case ZOMBIE_SPITTER:	zombieIndex = TEMP_SPITTER_POUR_SCORE;
	case ZOMBIE_JOCKEY:		zombieIndex = TEMP_JOCKEY_POUR_SCORE;
	case ZOMBIE_CHARGER:	zombieIndex = TEMP_CHARGER_POUR_SCORE;
	default:				zombieIndex = -1;
	}
	
	if ( zombieIndex == -1 || zombieIndex >= ARRAYSIZE(m_TempStats.m_Data) )
		return;

	// Increment that zombie types pour score
	m_TempStats[zombieIndex] += amount;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Keeps track of our current zombie type. This is a helper function used to obtain our score for the last zombie life. Since
*				a zombie can score points after death, we need to know what type of zombie they were last so we can credit their score to that type of zombie.
*/
void C_SteamUserStats::SetCurrentZombieType( void )
{
	C_TerrorPlayer	*localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer )
	{
		m_TempStats[TEMP_LAST_ZOMBIE_TYPE] = INVALID_ID;
		return;
	}

	// Convert the TerrorPlayer's zombie ID to the steam stats ID type. 
	int currentType = ConvertZombieClass( localPlayer->GetClass() );
	m_TempStats[TEMP_LAST_ZOMBIE_TYPE] = currentType;

	// bounds check the value.
	if ( currentType >= ARRAYSIZE(m_SpecialZombieStats) )
	{
		currentType = INVALID_ID;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	We track the most "recent" game details and this is a helper function to store the difficulty and campaign ID.
*/
void C_SteamUserStats::StoreRecentGameDetails( void )
{
	m_RecentStats[RECENT_DIFFICULTY] = GetDifficulty();
	m_RecentStats[RECENT_CAMPAIGN_ID] = GetCampaignID();
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Called when a player is about to become a tank. This is used to help determine our "last life" zombie score. Switching to a tank
*				ends our scoring for our previous zombie type. Also sets us up to start recording the Tanks damage given (player's score)
*/
void C_SteamUserStats::SwitchingToTank( void )
{
	C_TerrorPlayer	*localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer )
	{
		return;
	}

	// Set our current zombie type
	SetCurrentZombieType();

	// Update our score for previous zombie
	UpdateLastLifeZombieScore();

	// Increment our zombie type spawn
	IncSpecZombieSpawn( 1 );

	// Update our life span for previous zombie
	ZombiePlayerDeath();
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	We track the life span for each zombie class and this lets us know when we die.
*/
void C_SteamUserStats::ZombiePlayerDeath( void )
{
	// We only track total life span in versus mode
	if ( !CTerrorGameRules::IsVersusMode() )
	{
		return;
	}
	
	int currentType = m_TempStats[TEMP_LAST_ZOMBIE_TYPE];

	if ( currentType != INVALID_ID )
	{
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( localPlayer )
		{
			m_SpecialZombieStats[currentType][SPEC_TOTAL_LIFE_SPAN] += gpGlobals->curtime - localPlayer->GetLastSpawnTime( TEAM_ZOMBIE );
		}
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	We track how much we score as each zombie type, so this lets us calculate that. Every death (or map transition if still alive), we track our
*				total score. Our last life score then becomes our total score minus our last known total score. We then save this last life score for each 
*				zombie type.
*/
void C_SteamUserStats::UpdateLastLifeZombieScore( void )
{
	// If a user types "quit" on the command line, there's an edge case where we can get into here
	if ( m_TempStats[TEMP_LAST_ZOMBIE_TYPE] == INVALID_ID )
	{
		return;
	}

	C_TerrorPlayer	*localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer )
	{
		return;
	}

	// Get our last known zombie type
	int currentType = m_TempStats[TEMP_LAST_ZOMBIE_TYPE];
	IGameResources *gr = GameResources();
	if ( gr )
	{
		// My current score
		int myScoreTotal = gr->GetPlayerScore( localPlayer->entindex() );

		// Our "last life" score is the total score minus our last tracked score
		int lastLifeScore = myScoreTotal - m_TempStats[TEMP_ROUND_SCORE];		

		// We track our "highest" score for each zombie type, so lets check if we scored more than ever before.
		if ( currentType == ZOMB_BOOMER )
		{
			// Boomer
			if ( lastLifeScore > m_TempStats[TEMP_BOOMER_SCORE] )
			{
				m_TempStats[TEMP_BOOMER_SCORE] = lastLifeScore;
			}
		}
		else if ( currentType == ZOMB_HUNTER )
		{
			// Hunter
			if ( lastLifeScore > m_TempStats[TEMP_HUNTER_SCORE] )
			{
				m_TempStats[TEMP_HUNTER_SCORE] = lastLifeScore;
			}
		}
		else if ( currentType == ZOMB_SMOKER )
		{
			// Smoker
			if ( lastLifeScore > m_TempStats[TEMP_SMOKER_SCORE] )
			{
				m_TempStats[TEMP_SMOKER_SCORE] = lastLifeScore;
			}
		}
		else if ( currentType == ZOMB_TANK )
		{
			// Tank
			if ( lastLifeScore > m_TempStats[TEMP_TANK_SCORE] )
			{
				m_TempStats[TEMP_TANK_SCORE] = lastLifeScore;
			}
		}
		else if ( currentType == ZOMB_SPITTER )
		{
			// Spitter
			if ( lastLifeScore > m_TempStats[TEMP_SPITTER_SCORE] )
			{
				m_TempStats[TEMP_SPITTER_SCORE] = lastLifeScore;
			}
		}
		else if ( currentType == ZOMB_JOCKEY )
		{
			// Jockey
			if ( lastLifeScore > m_TempStats[TEMP_JOCKEY_SCORE] )
			{
				m_TempStats[TEMP_JOCKEY_SCORE] = lastLifeScore;
			}
		}
		else if ( currentType == ZOMB_CHARGER )
		{
			// Charger
			if ( lastLifeScore > m_TempStats[TEMP_CHARGER_SCORE] )
			{
				m_TempStats[TEMP_CHARGER_SCORE] = lastLifeScore;
			}
		}

		// Store off our total score so that we can obtain our "last life" score next time.
		m_TempStats[TEMP_ROUND_SCORE] = myScoreTotal;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Called once a game, this lets us track how many versus games we win and lose. This needs
*				to be called after the scores have been finalized, since the multipliers drastically change the score.
*/
void C_SteamUserStats::UpdateVersusGameWin( void )
{
	// The versus game is over, so lets see if we actually won it.
	C_TerrorPlayer	*localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( 0 );
	if ( localPlayer )
	{
		int teamScore, enemyScore;
		int enemyTeamID = (localPlayer->GetVersusTeam() == 1) ? 2 : 1;
		enemyScore = TerrorGameRules()->GetTeamScore( enemyTeamID, true );

		// Our Score
		teamScore = TerrorGameRules()->GetTeamScore( localPlayer->GetVersusTeam(), true );

		// Did we score more than ever before?
		IncSurvivorScoreHighest( teamScore );

		if ( teamScore > enemyScore )
		{
			// We won!!!
			++m_VersusStats[VERSUS_GAMES_WON];
		}
		else if ( enemyScore > teamScore )
		{
			// We lost :(
			++m_VersusStats[VERSUS_GAMES_LOST];
		}
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Returns the unique session ID, which is the total number of games played so far.
*				This will help correlate the client side gamestats data.
*/
int C_SteamUserStats::GetUniqueSessionID( void )
{
	return m_MapStats[MAP_TOTAL_GAMES_PLAYED];
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	All of the Average stats are divided by the total number of games we have ever played.
*/
void C_SteamUserStats::CalculateAvgStats( void )
{
	int totalGames = m_MapStats[MAP_TOTAL_GAMES_PLAYED];

	// Sanity check
	if ( 0 == totalGames )
	{
		return;
	}

	m_AvgStats[AVG_KITS_USED] = float(m_SurvivorStats[SURV_KITS_USED]) / totalGames;
	m_AvgStats[AVG_KITS_SHARED] = float(m_SurvivorStats[SURV_KITS_SHARED]) / totalGames;
	m_AvgStats[AVG_PILLS_USED] = float(m_SurvivorStats[SURV_PILLS_USED]) / totalGames;
	m_AvgStats[AVG_WAS_REVIVED] = float(m_SurvivorStats[SURV_WAS_REVIVED]) / totalGames;
	m_AvgStats[AVG_WAS_PROTECTED] = float(m_SurvivorStats[SURV_WAS_PROTECTED]) / totalGames;
	m_AvgStats[AVG_PILLS_SHARED] = float(m_SurvivorStats[SURV_PILLS_SHARED]) / totalGames;
	m_AvgStats[AVG_TEAM_REVIVED] = float(m_SurvivorStats[SURV_TEAM_REVIVED]) / totalGames;
	m_AvgStats[AVG_TEAM_PROTECTED] = float(m_SurvivorStats[SURV_TEAM_PROTECTED]) / totalGames;
	
	// New L4D2 stats
	m_AvgStats[AVG_ADRENALINE_USED] = float(m_SurvivorStats[SURV_ADRENALINE_USED]) / totalGames;
	m_AvgStats[AVG_ADRENALINE_SHARED] = float(m_SurvivorStats[SURV_ADRENALINE_SHARED]) / totalGames;
	m_AvgStats[AVG_DEFIBRILLATOR_USED] = float(m_SurvivorStats[SURV_DEFIBRILLATOR_USED]) / totalGames;

}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	We track stats for our favorite campaign, survivor character, level 1 and 2 weapons. 
*				The campaign is calculated based on total play time.
*				The character is calculated based on the toal number of plays as each character.
*				The level 1 and 2 weapons are based on the total number of kills for the weapons.
*
*				After determining the favorites, we then calculate percentages for each favorite.
*/
void C_SteamUserStats::CalculateFavStats( void )
{
	int mostTime = 0;
	int iTotalOfficalMapPlayTime = 0;
	for ( int k=MAP_PLAY_TIME_START; k < MAP_PLAY_TIME_END; ++k )
	{
		iTotalOfficalMapPlayTime += m_MapStats[k];
		if ( m_MapStats[k] > mostTime )
		{
			mostTime = m_MapStats[k];
		}
	}

	// We have the most campaign time, so let's now get the percent of time played
	if ( iTotalOfficalMapPlayTime != 0 )
	{
		int percentGameTime = 100.f * (float)mostTime / (float)iTotalOfficalMapPlayTime;
		m_FavoriteStats[FAV_PLAYTIME_PERCENT] = percentGameTime;
	}

	 // Now we need to determine the campaign ID that we enjoyed playing the most.
	int favoriteCampaignID = 0;
	if ( mostTime == m_MapStats[MAP_DEAD_CENTER_PLAY_TIME] )
	{
		favoriteCampaignID = 1;
	}
	else if ( mostTime == m_MapStats[MAP_DARK_CARNIVAL_PLAY_TIME] )
	{
		favoriteCampaignID = 2;
	}
	else if ( mostTime == m_MapStats[MAP_SWAMP_FEVER_PLAY_TIME] )
	{
		favoriteCampaignID = 3;
	}
	else if ( mostTime == m_MapStats[MAP_HARD_RAIN_PLAY_TIME] )
	{
		favoriteCampaignID = 4;
	}
	else if ( mostTime == m_MapStats[MAP_THE_PARISH_PLAY_TIME] )
	{
		favoriteCampaignID = 5;
	}
	m_FavoriteStats[FAV_FAVORITE_CAMPAIGN_ID] = favoriteCampaignID;


	// Now lets determine which character we played the most
	int totalCharacterPlays = 0;
	int mostPlayedCharacter = INVALID_ID;
	for ( int k=SURV_CHARACTER_START; k < SURV_CHARACTER_END; ++k )
	{
		totalCharacterPlays += m_SurvivorStats[k];
		if ( m_SurvivorStats[k] > mostPlayedCharacter )
		{
			mostPlayedCharacter = m_SurvivorStats[k];
		}
	}

	// Next, we need to calculate the percent that we played as our favorite character
	if ( totalCharacterPlays > 0 )
	{
		int percentCharacterPlayed = 100.f * (float)mostPlayedCharacter / (float)totalCharacterPlays;
		m_FavoriteStats[FAV_CHARACTER_PLAYED_PERCENT] = percentCharacterPlayed;
	}

	// Finally, let's determine the character ID that we played the most
	int favoriteCharacterID = 0;
#if defined(L4D2_SURVIVORS)
	if ( mostPlayedCharacter == m_SurvivorStats[SURV_PLAYED_NICK] )
	{
		favoriteCharacterID = SURVIVOR_GAMBLER;
	}
	else if ( mostPlayedCharacter == m_SurvivorStats[SURV_PLAYED_ROCHELLE] )
	{
		favoriteCharacterID = SURVIVOR_PRODUCER;
	}
	else if ( mostPlayedCharacter == m_SurvivorStats[SURV_PLAYED_COACH] )
	{
		favoriteCharacterID = SURVIVOR_COACH;
	}
	else if ( mostPlayedCharacter == m_SurvivorStats[SURV_PLAYED_ELLIS] )
	{
		favoriteCharacterID = SURVIVOR_MECHANIC;
	}	
#else
	if ( mostPlayedCharacter == m_SurvivorStats[SURV_PLAYED_BILL] )
	{
		favoriteCharacterID = SURVIVOR_NAMVET;
	}
	else if ( mostPlayedCharacter == m_SurvivorStats[SURV_PLAYED_ZOEY] )
	{
		favoriteCharacterID = SURVIVOR_TEENGIRL;
	}
	else if ( mostPlayedCharacter == m_SurvivorStats[SURV_PLAYED_FRANCIS] )
	{
		favoriteCharacterID = SURVIVOR_BIKER;
	}
	else if ( mostPlayedCharacter == m_SurvivorStats[SURV_PLAYED_LOUIS] )
	{
		favoriteCharacterID = SURVIVOR_MANAGER;
	}	
#endif//L4D2_SURVIVORS
	m_FavoriteStats[FAV_CHARACTER_ID] = favoriteCharacterID;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Handles the zombie player stats, more specifically, this updates our "highest" score for each zombie type and
*				our average life span for each type.
*/
void C_SteamUserStats::CalculateZombieStats( void )
{
	// Lets calculate our average life span using our total life span and number of spawns
	for ( int k=0; k < ARRAYSIZE(m_SpecialZombieStats) ; ++k )
	{
		int numerator, denominator;
		numerator = m_SpecialZombieStats[k][SPEC_TOTAL_LIFE_SPAN];
		denominator = m_SpecialZombieStats[k][SPEC_TOTAL_SPAWNS];
		if ( denominator != 0 )
		{
			m_SpecialZombieStats[k][SPEC_AVG_LIFE_SPAN] = numerator / denominator;
		}
	}

	int index = SPEC_MOST_DAMAGE_1_LIFE;
	if ( CTerrorGameRules::IsScavengeMode() )
	{
		index = SPEC_MOST_DAMAGE_1_LIFE_IN_SCAVENGE;
	}
	// Check to see if we have new "Most Damage in One Life" scores
	m_SpecialZombieStats[ZOMB_BOOMER][index] = MAX( m_TempStats[TEMP_BOOMER_SCORE], 
		m_SpecialZombieStats[ZOMB_BOOMER][index] );

	m_SpecialZombieStats[ZOMB_HUNTER][index] = MAX( m_TempStats[TEMP_HUNTER_SCORE], 
		m_SpecialZombieStats[ZOMB_HUNTER][index] );

	m_SpecialZombieStats[ZOMB_SMOKER][index] = MAX( m_TempStats[TEMP_SMOKER_SCORE], 
		m_SpecialZombieStats[ZOMB_SMOKER][index] );

	m_SpecialZombieStats[ZOMB_TANK][index] = MAX( m_TempStats[TEMP_TANK_SCORE], 
		m_SpecialZombieStats[ZOMB_TANK][index] );

	m_SpecialZombieStats[ZOMB_SPITTER][index] = MAX( m_TempStats[TEMP_SPITTER_SCORE], 
		m_SpecialZombieStats[ZOMB_SPITTER][index] );

	m_SpecialZombieStats[ZOMB_JOCKEY][index] = MAX( m_TempStats[TEMP_JOCKEY_SCORE], 
		m_SpecialZombieStats[ZOMB_JOCKEY][index] );

	m_SpecialZombieStats[ZOMB_CHARGER][index] = MAX( m_TempStats[TEMP_CHARGER_SCORE], 
		m_SpecialZombieStats[ZOMB_CHARGER][index] );

	// Check to see if we have new "Most Pours Interuppted" scores
	index = SPEC_MOST_POURS_INTERUPPTED;
	m_SpecialZombieStats[ZOMB_BOOMER][index] = MAX( m_TempStats[TEMP_BOOMER_POUR_SCORE], 
		m_SpecialZombieStats[ZOMB_BOOMER][index] );

	m_SpecialZombieStats[ZOMB_HUNTER][index] = MAX( m_TempStats[TEMP_HUNTER_POUR_SCORE], 
		m_SpecialZombieStats[ZOMB_HUNTER][index] );

	m_SpecialZombieStats[ZOMB_SMOKER][index] = MAX( m_TempStats[TEMP_SMOKER_POUR_SCORE], 
		m_SpecialZombieStats[ZOMB_SMOKER][index] );

	m_SpecialZombieStats[ZOMB_TANK][index] = MAX( m_TempStats[TEMP_TANK_POUR_SCORE], 
		m_SpecialZombieStats[ZOMB_TANK][index] );

	m_SpecialZombieStats[ZOMB_SPITTER][index] = MAX( m_TempStats[TEMP_SPITTER_POUR_SCORE], 
		m_SpecialZombieStats[ZOMB_SPITTER][index] );

	m_SpecialZombieStats[ZOMB_JOCKEY][index] = MAX( m_TempStats[TEMP_JOCKEY_POUR_SCORE], 
		m_SpecialZombieStats[ZOMB_JOCKEY][index] );

	m_SpecialZombieStats[ZOMB_CHARGER][index] = MAX( m_TempStats[TEMP_CHARGER_POUR_SCORE], 
		m_SpecialZombieStats[ZOMB_CHARGER][index] );
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Lots of stats what the "highest" or "greatest" values so we need to temporarily store the values
*				and compare them to the known best scores. The temp stats store data for lots of different categories.
*				This was to keep the categories as clean as possible. 
*/
void C_SteamUserStats::CalculateTempStats( void )
{
	int difficulty = GetDifficulty();

	// Do we have more protected events this game compared to other games?
	int amount = m_TempStats[TEMP_PROTECTED_TEAM];

	// Add to our total number of protects
	m_SurvivorStats[SURV_TEAM_PROTECTED] += amount;

	// Did we have more protects than ever before?
	if ( amount > m_SurvivorStats[SURV_TEAM_PROTECTED_MOST] )
	{
		m_SurvivorStats[SURV_TEAM_PROTECTED_MOST] = amount;
		m_DiffStats[DIFF_TEAM_PROTECTED_MOST] = difficulty;
	}

	// Do we have more revived events this game compared to other games?
	amount = m_TempStats[TEMP_REVIVED_TEAM];

	// Add to our total number of revives
	m_SurvivorStats[SURV_TEAM_REVIVED] += amount;

	// Did we have more revives than ever before?
	if ( amount > m_SurvivorStats[SURV_TEAM_REVIVED_MOST] )
	{
		m_SurvivorStats[SURV_TEAM_REVIVED_MOST] = amount;

		// We have a new record for reviving others, so let's track the difficulty in which we obtained it
		m_DiffStats[DIFF_TEAM_REVIVED_MOST] = difficulty;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Calculates our versus stats, more specifically, check to see if we have a new best score as
*				a zombie. If we do, then we track the zombie type and the score.
*/
void C_SteamUserStats::CalculateVersusStats( void )
{
	// Let's check to see if we have a new high score in versus as a zombie
	int curHighScore = m_VersusStats[VERSUS_POINTS_MOST];
	int mostScoreID = INVALID_ID;
	for ( int k=0; k<ARRAYSIZE(m_SpecialZombieStats); ++k )
	{
		if ( m_SpecialZombieStats[k][SPEC_MOST_DAMAGE_1_LIFE] > curHighScore )
		{
			curHighScore = m_SpecialZombieStats[k][SPEC_MOST_DAMAGE_1_LIFE];
			mostScoreID = k;
		}
	}
	
	if ( mostScoreID != INVALID_ID )
	{
		m_VersusStats[VERSUS_POINTS_MOST] = curHighScore;
		m_VersusStats[VERSUS_POINTS_MOST_ID] = mostScoreID;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	We track a few stats regarding FF. This checks to see if we have a new "highest" FF damage score.
*				Additionally, we track the average FF per game. We need to track the average here, because we add
*				this games "temp" FF score here to the life time total.
*/
void C_SteamUserStats::CalculateFFStats( void )
{
	// Add our current game damage to our total damage given
	m_SurvivorStats[SURV_FF_DAMAGE] += m_TempStats[TEMP_FF_GIVEN];

	// Did we hurt survivors more this game than any other game?
	if ( m_TempStats[TEMP_FF_GIVEN] > m_SurvivorStats[SURV_FF_DAMAGE_GAME_MOST] )
	{
		m_SurvivorStats[SURV_FF_DAMAGE_GAME_MOST] = m_TempStats[TEMP_FF_GIVEN];
		m_DiffStats[DIFF_FF_DAMAGE_GAME_MOST] = GetDifficulty();
	}

	// Now lets calculate our avg FF damage per game
	int totalGames = m_MapStats[MAP_TOTAL_GAMES_PLAYED];
	if ( 0 != totalGames )
	{
		m_AvgStats[AVG_FF_DAMAGE_GAME] = m_SurvivorStats[SURV_FF_DAMAGE] / totalGames;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	We determine if we have new favorite lvl 1 and 2 weapons. If we do have new favorites
*				we track their kill percentage
*/
void C_SteamUserStats::CalculateWeaponStats( void )
{
	// Now lets determine our favorite Lvl 1 weapon and it's killed percent
	int killsCnt = 0;
	int totalKills = 0;
	for ( int k=STAT_WEAPON_LVL1_START; k<STAT_WEAPON_LVL1_END; ++k )
	{
		totalKills += m_WeaponCategoryStats[WPN_KILLS][k];
		if ( m_WeaponCategoryStats[WPN_KILLS][k] > killsCnt )
		{
			killsCnt = m_WeaponCategoryStats[WPN_KILLS][k];
			m_FavoriteStats[FAV_WEAPON_ID_LVL1] = k;
		}
	}

	// If we have some kills, lets determine the percentage that the lvl1 favorite weapon killed
	if ( 0 != totalKills )
	{
		m_FavoriteStats[FAV_KILL_PERCENT_LVL1] = 100 * killsCnt / totalKills;
	}

	killsCnt = 0;
	totalKills = 0;
	// Now lets determine our favorite Lvl 2 weapon and it's killed percent
	for ( int k=STAT_WEAPON_LVL2_START; k<STAT_WEAPON_LVL2_END; ++k )
	{
		totalKills += m_WeaponCategoryStats[WPN_KILLS][k];
		if ( m_WeaponCategoryStats[WPN_KILLS][k] > killsCnt )
		{
			killsCnt = m_WeaponCategoryStats[WPN_KILLS][k];
			m_FavoriteStats[FAV_WEAPON_ID_LVL2] = k;
		}
	}

	// If we have some kills, lets determine the percentage that the lvl2 favorite weapon killed
	if ( 0 != totalKills )
	{
		m_FavoriteStats[FAV_KILL_PERCENT_LVL2] = 100 * killsCnt / totalKills;
	}

	// Now calculate the accuracy for each weapon
	for ( int k=0; k<STAT_WEAPON_STAT_CNT; ++k )
	{
		// the denominator is the total shots fired
		int denominator = m_WeaponCategoryStats[WPN_TOTAL_SHOTS][k];

		// Adjust the denominator for the shotguns. Regular shotgun shoots 8 pellets, autoshotgun shoots 9 pellets.
		if ( k == STAT_WEAPON_SHOTGUN || k == STAT_WEAPON_SHOTGUN_CHROME )
		{
			denominator *= 8;
		}
		else if ( k == STAT_WEAPON_AUTO_SHOTGUN || k == STAT_WEAPON_SHOTGUN_SPAS )
		{
			denominator *= 9;
		}		
			
		if ( 0 != denominator )
		{
			// Calculating weapon accuracy
			m_WeaponCategoryStats[WPN_TOTAL_ACCURACY][k] = 100 * m_WeaponCategoryStats[WPN_HITS][k] / denominator;

			// Just the head shots for the numerator this time
			m_WeaponCategoryStats[WPN_HEAD_ACCURACY][k] = 100 * m_WeaponCategoryStats[WPN_HEAD_SHOTS][k] / denominator;


		}
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Called when stat download is complete
*/
#if !defined(NO_STEAM)
void C_SteamUserStats::Steam_OnSteamUserStatsReceived( UserStatsReceived_t *pUserStatsReceived )
{
	// If we don't have access to the steam api or if we haven't requested stats, don't do anything
	if ( !steamapicontext || !steamapicontext->SteamUserStats() || !m_RequestedStats )
	{
		return;
	}

	if ( pUserStatsReceived->m_eResult != k_EResultOK )
	{
		// Don't emit a devmsg for stats retrieval failure when not running under Steam
		static ConVarRef sv_lan( "sv_lan" );

		if ( !sv_lan.GetBool() )
		{
			DevMsg( "C_CL4DGameStats: failed to download stats from Steam, EResult %d\n", pUserStatsReceived->m_eResult );
		}

		return;
	}

	// Let's clear out the stats in the event that the player plays multiple game sessions in one sitting, where he used
	// cheats on a previous game.
	Clear();

	// Let's store off our steam stats
	GetSpecialZombieStats();
	GetFavoriteStats();
	//GetRecentStats(); // No need to call this since it always get's overwritten with the most recent game details.
	GetVersusStats();
	GetAvgStats();
	GetDiffStats();
	GetWeaponStats();
	GetSurvivorStats();
	GetMapStats();
	GetScavengeStats();
	GetVoteRematchStats();

	// We have gotten our requested stats...Yay!
	m_RequestedStats = false;

	// Flag used to track that we received the stats, used to know if it's ok to submit new stats
	m_ReceivedStats = true;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Called when stat upload is complete
*/
void C_SteamUserStats::Steam_OnSteamUserStatsStored( UserStatsStored_t *pUserStatsStored )
{
	if ( k_EResultOK != pUserStatsStored->m_eResult )
	{
		DevMsg( "C_CL4DGameStats: failed to upload stats to Steam, EResult %d\n", pUserStatsStored->m_eResult );
	} 
}
#endif //!defined(NO_STEAM)
