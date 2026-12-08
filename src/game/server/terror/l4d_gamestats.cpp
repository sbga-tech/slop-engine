//====== Copyright © 1996-2006, Valve Corporation, All rights reserved. =======//
/**
*		Each corresponding enum and string array MUST be kept in sync.
*		On start up, each corresponding enum and string array are verified to be sync'd
*		I do this by making sure each object has the same number of elements in it.
*/
//=============================================================================//

#include "cbase.h"
#include "l4d_gamestats.h"
#include "usermessages.h"
#include "player_resource.h"
#include "terrorplayer.h"
#include "terrorgamerules.h"
#include "weapons/terrorweapon.h"
#include "sharedfunctorutils.h"
#include <tier0/icommandline.h>
#include <tier1/fmtstr.h>
#include "icvar.h"
#include "playercollector.h"
#include "weapon_csbase.h"
#include "director.h"
#include "award.h"
#include "weapons/terrormeleeweapon.h"
#include "zombiebot/infected/infected.h"
#include "matchmaking/left4dead/imatchext_l4d.h"
#include "matchmaking/imatchframework.h"
#include "terror/survivorbot/survivorbot.h"
#include "steamworks_gamestats.h"
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-------------------------------------------------------------------------------------------------
/**
*		Global data access
*/

extern bool IsInCommentaryMode( void );
CL4DGameStats CL4D_GameStats;
extern CDirector* TheDirector;

// Must run with -gamestats to be able to turn on/off ALL stats with ConVars below.
// These ConVars control what stats get added and sent 
static ConVar l4d_stats_track( "l4d_stats_track", "1", FCVAR_HIDDEN, "Turn on//off L4D stats tracking." );

// These ConVars bypass various checks to display data that may otherwise be filtered out
ConVar l4d_stats_nogameplaycheck( "l4d_stats_nogameplaycheck", "0", FCVAR_REPLICATED , "Disable normal check for valid gameplay, send stats regardless." );

CSteamWorksGameStatsUploader &steamGameStats = GetSteamWorksSGameStatsUploader();

//-------------------------------------------------------------------------------------------------
/**
*		On start up, each corresponding enum and string array are verified to be sync'd
*		I do this by making sure each object has the same number of elements in it. If they are not
*		sync'd, then Stat Tracking is disabled as an out of bounds crash might occur, due to using
*		the enum to index into the array
*
*		NOTE: Now using the handy macro: COMPILE_TIME_ASSERT
*/
namespace L4D_STATS
{
	// MapDataIndex and MapDataTitle MUST be kept in sync
	static const char* MapDataTitle[] = {
		"WitchHarassed",
		"WitchSpawn",
		"SpawnMOB",
		"DirectorRelax",
		"LastSurvivor",
		"LastSurvivorPanic",
		"CarAlarm", // This is for panic events (bad naming, but database already has data so work around it :( )
		"CarAlarmActive", // This is solely for car alarms
		"InClosetMapEnd",
		"Rescued",
		"Commentary",
		"MissionLost",
		"StarRating",
		"PillsConvertedToHealth",
		"AliveSurvivors",
		"TanksSpawned",
		"GameMode",
		"PillsConvertedToDefib"
	};

	// SurvivorDataIndex and SurvivorDataTitle MUST be kept in sync
	static const char* SurvivorDataTitle[] = {
		"MedkitsUsed",
		"PillsUsed",
		"DamageTaken",
		"ReviveOther",
		"Incaps",		
		"Deaths",
		"IncapKills",
		"FFDamage",
		"FFHits",	//missing from table
		"FFIncaps",
		"SelfHealCount",
		"FriendHealCount",	
		"AverageHealAmount",
		"MaxDeadTime",
		"TotalDeadTime",
		"Protected",
		"PillsShared",
		"ThirdStrike",
		"ItemsScavenged",
		"TotalItems",
		"FFHitsTaken",
		"ZombieKills",
		"FFIncapsDealt",
		"AdrenalineUsed",
		"AdrenalineShared",
		"DefibrillatorUsed",
		"Defibrillated",

		"PercentTraveled",
		"CommonKills",
		"SmokerKills",
		"BoomerKills",
		"HunterKills",
		"SpitterKills",
		"JockeyKills",
		"ChargerKills",
		"WitchKills",
		"TankKills",
		"IncendiaryBulletsFired",
		"ExplosiveBulletsFired",
		"TotalMeleeKills",

	};

	// ZombieDataIndex and ZombieDataTitle MUST be kept in sync
	static const char* ZombieDataTitle[] = {
		"SpawnNormal",
		"SpawnSmoker",
		"SpawnBoomer",
		"SpawnHunter",
		"SpawnSpitter",
		"SpawnJockey",
		"SpawnCharger",
		"SpawnWitch",
		"SpawnTank",
		"PounceIncaps",
		"ChokeIncaps",
		"WitchIncaps",
		"BoomerIncaps",
		"TankIncaps",
		"JockeyIncaps",
		"ChargerIncaps",
		"SpitterIncaps",

		"SmokerDamage",
		"BoomerDamage",
		"HunterDamage",
		"TankDamage",
		"JockeyDamage",
		"SpitterDamage",
		"ChargerDamage",
		"SmokerAssistDamage",
		"BoomerAssistDamage",
		"HunterAssistDamage",
		"TankAssistDamage",
		"JockeyAssistDamage",
		"SpitterAssistDamage",
		"ChargerAssistDamage",
	};

	// WeaponDataIndex and WeaponDataTitle MUST be kept in sync
	static const char* WeaponDataTitle[] = {
		"ShotsFired",
		"Hit",
		"Damage",
		"Headshots",
		"Kills",
	};

	// WeaponDataIndex and WeaponDataTitle MUST be kept in sync
	static const char* GameStatsDataTitle[] = {
		"GameMode",
		"Team1Wins",
		"Team2Wins",
		"Team1Score",
		"Team2Score",
		"TeamsTie",
		"XboxDedicated",
		"MapID",
		
	};

} // namespace L4D_STATS

namespace L4D_WEAPON_STATS
{
	// This list needs to be in sync with the above WeaponStatsIndex enum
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
		"golfclub",	 // Melee weapons end

		"incendiary_ammo", // Ammo type start
		"explosive_ammo",  // Ammo type end
		NULL
	};
};

static const int INVALID_WEAPON_ID = -1;
static const int ZOMBIE_TEAM_MASK = (1 << 30);
static const int WORLD_DEATH_MASK = ZOMBIE_TEAM_MASK - 1;
//--------------------------------------------------------------------------------------------------------
//
// Given a weaponName, return the associated weapon ID. Never call this function with a string you need to delete (weaponName pointer gets modified)
//
static int WeaponNameToIDForStats( CTerrorPlayer *pPlayer, const char *weaponName )
{
	if ( !weaponName || !pPlayer || (pPlayer && pPlayer->GetTeamNumber() == TEAM_ZOMBIE) )
		return INVALID_WEAPON_ID;

	// The minigun is a prop and doesn't have "weapon_" prepended to the name and won't get classified
	if ( pPlayer->IsUsingMountedGun() || !Q_stricmp( "prop_minigun", weaponName ) || !Q_stricmp( "prop_minigun_l4d1", weaponName ) )
	{
		return L4D_WEAPON_STATS::STAT_WEAPON_MINI_GUN;
	}
	
	if ( strncmp( weaponName, "weapon_", 7 ) == 0 )
	{
		weaponName += 7;
	}

	// If the weapon is a "melee" weapon, we need to do some extra work to get the name
	if ( !Q_stricmp( "melee", weaponName ) )
	{
		CTerrorMeleeWeapon *pMeleeWeapon = ToTerrorMeleeWeapon( pPlayer->GetActiveTerrorWeapon() );
		if ( pMeleeWeapon )
		{
			CMeleeWeaponInfo *pWeaponInfo = pMeleeWeapon->GetMeleeWeaponInfo();
			if ( pWeaponInfo )
			{
				weaponName = pWeaponInfo->GetWeaponName();
			}
		}			
	}

	// Now that we have prepped the weaponName, let's search for it and return it's index.
	if ( weaponName )
	{
		for( int i=0; L4D_WEAPON_STATS::WeaponStatsTitle[i] != NULL; ++i )
		{
			if ( !Q_stricmp( L4D_WEAPON_STATS::WeaponStatsTitle[i], weaponName ) )
				return i;
		}
	}

	return INVALID_WEAPON_ID;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Constructor
*/
CL4DGameStats::CL4DGameStats()
{
	Clear();	
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Deconstructor
*/
CL4DGameStats::~CL4DGameStats()
{
	m_SurvivorStats.PurgeAndDeleteElements();
	Clear();
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Resets all the data to be 0
*/
void CL4DGameStats::Clear( void )
{
	m_bEndofSession = false;
	m_MapStartTime = 0;
	m_iTotalTime = 0;
	ResetWeaponStats();
	m_MapData.Reset();

	// Clear out the survivor stats...
	m_SurvivorStats.PurgeAndDeleteElements();
	m_ZombieDurationAttacks.Purge();
	m_Deaths.Purge();
	m_StuckPositions.Purge();

	m_CompetitiveStats.Reset();
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Clear out the weapon data
*/
void CL4DGameStats::ResetWeaponStats( void )
{
	for ( int i=0; i < ARRAYSIZE(m_Weapons) ; ++i )
	{
		m_Weapons[i].Reset();
	}

	for ( int k=0; k < MAX_PLAYERS ; ++k )
	{
		for ( int i=0; i < ARRAYSIZE(m_ClientWeapons[k]) ; ++i )
		{
			m_ClientWeapons[k][i].Reset();
		}
	}
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Increments the mob spawned counter, so we know how many mobs were spawned
*/
void CL4DGameStats::Event_MobSpawned( void )
{
	++m_MapData.m_Data[L4D_STATS::MOB_CNT];
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Tracks how many of each type of zombie is spawned.
*/
void CL4DGameStats::Event_SpawnZombie( ZombieClassType type, int cnt )
{
	Assert( ((int)type) < ((int)L4D_STATS::ZOMBIE_DATA_COUNT) );

	if ( type < NUM_ZOMBIE_CLASSES )
	{
		m_MapData.m_ZombieData.m_Data[(L4D_STATS::ZombieDataIndex)type] += cnt;
	}
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Tracks how often the Director enters it's RELAXED mode
*/
void CL4DGameStats::Event_DirectorRelaxed( void )
{
	++m_MapData.m_Data[L4D_STATS::DIRECTOR_RELAX_CNT];
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Returns our internal report for this player.
*	Input:		The userID to get the report for
*/
L4D_PlayerStatData* CL4DGameStats::FindOrCreateStatReport( CTerrorPlayer *player )
{
	if ( !player )
	{
		return 0;
	}

	L4D_PlayerStatData *internalReport = 0;
	
	int userID = player->GetUserID();

	// Search our survivor list to see if we have saved this report before.
	FOR_EACH_LL( CL4D_GameStats.m_SurvivorStats, it )
	{
		L4D_PlayerStatData *report = CL4D_GameStats.m_SurvivorStats[ it ];

		if ( report->m_SurvivorData.m_UserID == userID )
		{
			internalReport = report;
			break;
		}
	}

	// If no stat report for this player, lets create one. 
	if ( !internalReport )
	{
		internalReport = new L4D_PlayerStatData;
		
		// If this fails, then we have serious problems.
		Assert( internalReport );
		if ( internalReport )
		{
			internalReport->m_SurvivorData.m_UserID = userID;
			CL4D_GameStats.m_SurvivorStats.AddToTail( internalReport );
		}
	}

	return internalReport;
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Re-factored code, so that we can say which user and which stat and what value.
*				By default, value has a value of 1
*/
void CL4DGameStats::IncrementStatForSurvivor( CTerrorPlayer *player, int statIndex, int value )
{
	if ( player && player->GetTeamNumber() == TEAM_SURVIVOR && statIndex < L4D_STATS::SURVIVOR_DATA_COUNT && statIndex >= 0 )
	{
		L4D_PlayerStatData *playerStat = FindOrCreateStatReport( player );

		Assert( playerStat );
		if ( playerStat )
		{
			playerStat->m_SurvivorData.m_Data[statIndex] += value;
		}
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Re-factored code, so that we can say which weapon and which stat and what value.
*				Added client-side weapon tracking since we no longer network the weapon_fire events
*/
void CL4DGameStats::IncrementWeaponStat( CTerrorPlayer *player, int weaponID, int statType, int count )
{
	if ( !player )
		return;

	int index = player->entindex() - 1;	// convert to [0..MAX_PLAYERS-1]

	Assert( index >= 0 && index < MAX_PLAYERS );
	Assert( weaponID >= 0 && weaponID < ARRAYSIZE(m_Weapons) );
	Assert( statType >= 0 && statType < L4D_STATS::WEAPON_DATA_COUNT );

	if ( index >= 0 && index < MAX_PLAYERS &&
		weaponID >= 0 && weaponID < ARRAYSIZE(m_Weapons) &&
		statType >= 0 && statType < L4D_STATS::WEAPON_DATA_COUNT )
	{
		m_Weapons[weaponID].m_Data[statType] += count;
		m_ClientWeapons[index][weaponID].m_Data[statType] += count;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Resets the stat tracking report. This is called when a player switches teams (survivor-spectator)
*				as well as when a bot takes over for a player and vice versa
*/
void CL4DGameStats::ResetReport( CTerrorPlayer *player )
{
	Assert( player );
	if ( player )
	{
		// reset the stat tracking report
		L4D_PlayerStatData *report = FindOrCreateStatReport( player );
		if ( report )
		{
			report->Reset();
		}
	}
}



//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Sends the survivor stats
*/
void CL4DGameStats::AddSurvivorStats( bool bothTeams )
{
	PlayerCollector survivors( bothTeams ? TEAM_ANY : TEAM_SURVIVOR, PlayerCollector::DEAD|PlayerCollector::ALIVE|PlayerCollector::GHOST, NUM_ZOMBIE_CLASSES, PlayerCollector::HUMAN );
	ForEachTerrorPlayer( survivors );

	for ( int i=0; i<survivors.m_playerVector.Count(); ++i )
	{

		CTerrorPlayer *player = survivors.m_playerVector[i];

		Assert( player );
		// Sanity check, should NEVER occur
		if ( !player )
		{
			continue;
		}

		L4D_PlayerStatData *internalReport = FindOrCreateStatReport( player );

		Assert( internalReport );
		// Sanity check, should NEVER occur
		if ( !internalReport)
		{
			continue;
		}

		L4D_Stat_SurvivorStat *survivor = &internalReport->m_SurvivorData;
		if ( !survivor )
			continue;
			
		KeyValues *pKVData = new KeyValues( "L4D2SurvivorData" );
		

		bool bIsBot = player->IsBot();
		Assert( !bIsBot );
		// If we are collecting details, then we can send the bot stats, otherwise we only want human survivor stats
		if ( !bIsBot  )
		{
			pKVData->SetInt( "IsBot", bIsBot );
			if ( !CTerrorGameRules::HasPlayerControlledZombies() )
			{
				pKVData->SetInt( "CharacterID", player->GetCharacter() );
			}
			else
			{
				// The database won't allow duplicate entries for this table and it uses the CharacterID to determine this, so we need to add a constant
				pKVData->SetInt( "CharacterID", player->GetCharacter() + (NUM_SURVIVOR_CHARACTERS*(player->GetTeamNumber()-2)) );
			}
			pKVData->SetInt( "Difficulty", GetDifficulty() );

			if ( CTerrorGameRules::IsVersusMode() )
			{
				if ( TerrorGameRules() )
				{
					float denom = TerrorGameRules()->GetVersusMaxCompletionScore() >> 2;
					float flCompletion = 0;
					if ( denom )
					{
						flCompletion = (float)TerrorGameRules()->GetVersusCompletionPerCharacter( player->GetCharacter(), player->GetTeamNumber() ) /(denom) * 100;
					}
					survivor->m_Data[L4D_STATS::PERCENT_TRAVELED] = flCompletion;
				}
			}
			else 
			{
				if ( TheTerrorNavMesh() )
				{
					float flFlowDistance = MAX( 0, player->GetFlowDistance() );
					int flFlowPercent = clamp( flFlowDistance / TheTerrorNavMesh()->GetMaxNonCheckpointFlowDistance(), 0.0f, 1.0f ) * 100;
					survivor->m_Data[L4D_STATS::PERCENT_TRAVELED] = flFlowPercent;
				}
			}

			survivor->m_Data[L4D_STATS::PERCENT_TRAVELED] = MAX( 0, survivor->m_Data[L4D_STATS::PERCENT_TRAVELED] );
			// extract the stats that CTerrorPlayer tracks
			internalReport->m_SurvivorData.ExtractStats( *player );

			// Determine how much our average heal was. This will eventually let us know if players are 
			// healing too soon.
			survivor->m_Data[L4D_STATS::AVERAGE_HEAL_AMOUNT] = 0;
			if ( survivor->m_Data[L4D_STATS::SELF_HEAL_CNT] )
			{
				survivor->m_Data[L4D_STATS::AVERAGE_HEAL_AMOUNT] = survivor->m_HealTotal / survivor->m_Data[L4D_STATS::SELF_HEAL_CNT];
			}

			// Need to copy the map's total available items into the survivors so we can get a percentage that each player finds
			survivor->m_Data[L4D_STATS::TOTAL_ITEMS] = m_MapData.m_TotalItems;

			// Send the survivor stats
			survivor->SaveStatsToKeyValue( pKVData );
			pKVData->SetInt( "TimeSubmitted", steamGameStats.GetTimeSinceEpoch() );	
			
			if ( engine )
			{
				// We want to include the GUID (XUID for Xbox and SteamID for PC, both uint64) for the survivor.
				pKVData->SetUint64( "AccountIDPlayer", engine->GetClientXUID( player->edict() ) );	
			}

			steamGameStats.AddStatsForUpload( pKVData );	
		}

		// Reset data, since the data that comes from CTerrorPlayer is already per map.
		survivor->Reset();

	}
}


void CL4DGameStats::GatherPlayerZombieDamages()
{
	// grab versus mode PZ damages from the gamerules
	if ( TerrorGameRules() )
	{
		m_MapData.m_ZombieData.m_Data[L4D_STATS::DAMAGE_SMOKER] += TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_SMOKER, false );
		m_MapData.m_ZombieData.m_Data[L4D_STATS::DAMAGE_BOOMER] += TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_BOOMER, false );
		m_MapData.m_ZombieData.m_Data[L4D_STATS::DAMAGE_HUNTER] += TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_HUNTER, false );
		m_MapData.m_ZombieData.m_Data[L4D_STATS::DAMAGE_JOCKEY] += TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_JOCKEY, false );
		m_MapData.m_ZombieData.m_Data[L4D_STATS::DAMAGE_SPITTER]+= TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_SPITTER, false );
		m_MapData.m_ZombieData.m_Data[L4D_STATS::DAMAGE_CHARGER]+= TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_CHARGER, false );
		m_MapData.m_ZombieData.m_Data[L4D_STATS::DAMAGE_TANK]   += TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_TANK, false );

		m_MapData.m_ZombieData.m_Data[L4D_STATS::ASSIST_DAMAGE_SMOKER] += TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_SMOKER, true );
		m_MapData.m_ZombieData.m_Data[L4D_STATS::ASSIST_DAMAGE_BOOMER] += TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_BOOMER, true );
		m_MapData.m_ZombieData.m_Data[L4D_STATS::ASSIST_DAMAGE_HUNTER] += TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_HUNTER, true );
		m_MapData.m_ZombieData.m_Data[L4D_STATS::ASSIST_DAMAGE_JOCKEY] += TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_JOCKEY, true );
		m_MapData.m_ZombieData.m_Data[L4D_STATS::ASSIST_DAMAGE_SPITTER] += TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_SPITTER, true );
		m_MapData.m_ZombieData.m_Data[L4D_STATS::ASSIST_DAMAGE_CHARGER] += TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_CHARGER, true );
		m_MapData.m_ZombieData.m_Data[L4D_STATS::ASSIST_DAMAGE_TANK]   += TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_TANK, true );

		TerrorGameRules()->ClearPlayerZombieDamage();
	}
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Sends the zombie stats
*/
void CL4DGameStats::AddZombieStats( )
{
	GatherPlayerZombieDamages();
	
	KeyValues *pKVData = new KeyValues( "L4D2ZombieData" );
	m_MapData.m_ZombieData.SaveStatsToKeyValue( pKVData );
	
	pKVData->SetInt( "TimeSubmitted", steamGameStats.GetTimeSinceEpoch() );	
	steamGameStats.AddStatsForUpload( pKVData );	
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Adds our data to the gamestats data that gets uploaded. 
*				Returns true if we added data, false if we didn't
*/
bool CL4DGameStats::AddDataForSend( KeyValues *pKV, StatSendType_t sendType )
{
	// we only have data to send at level shutdown
	if ( sendType != STATSEND_LEVELSHUTDOWN )
	{
		return false;
	}

	// Check to see if there's any more maps in the campaign to play. If not, then our "session" is over
	if ( !m_bEndofSession && (CTerrorGameRules::IsVersusMode() || CTerrorGameRules::IsCoopMode() || CTerrorGameRules::IsRealismMode()) )
	{
		if ( g_pMatchExtL4D && g_pMatchFramework && g_pMatchFramework->GetMatchNetworkMsgController() )
		{
			KeyValues *pGameSettings = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( NULL );
			if ( pGameSettings )
			{
				KeyValues::AutoDelete autodelete_pGameSettings( pGameSettings );

				int nChapter = pGameSettings->GetInt( "Game/chapter" );
				pGameSettings->SetInt( "Game/chapter", 1 + nChapter );
				KeyValues *pNextMapInfo = g_pMatchExtL4D->GetMapInfo( pGameSettings );
				if ( !pNextMapInfo )
				{
					// If there's no next map our "session" is done, so send the stats
					m_bEndofSession = true;
					steamGameStats.SetExitStatus( k_EGameStatsExitFinishedMission );
				}
			}
		}
	}

	// If we are on a listen server and I press "Return to Main Menu" we need to check for it.
	if ( !m_bEndofSession && g_pMatchFramework && !g_pMatchFramework->GetMatchSession() && engine && !engine->IsDedicatedServerForXbox() && !engine->IsDedicatedServer() )
	{
		m_bEndofSession = true;
		steamGameStats.SetExitStatus( k_EGameStatsExitReturnToMainMenu );
	}

	// If we don't have valid game play stats we don't want to send them, UNLESS we are at the end of our session
	if ( (!m_MapData.m_bValidData || !l4d_stats_track.GetBool()) && !m_bEndofSession )
	{
		Clear();
		return false;
	}

	// Add cheats here so that all subkeys can get it later when we process the stats.
	if ( pKV )
	{
		ConVarRef sv_cheats( "sv_cheats" );
		pKV->SetInt( "Cheats", sv_cheats.GetInt() );
	}

	AddMapStats();

	AddZombieStats();

	if ( !CTerrorGameRules::HasPlayerControlledZombies() )
	{
		AddSurvivorStats( false );
	}

	if ( steamGameStats.IsCollectingDetails() )
	{
		AddWeaponStats();
	}

	AddAchievementStats(); 

	AddZombieDurationAttackStats(); 

	AddDeathStats();

	AddStuckStats();

	// Scavenge mode submits their own competitive stats. If we don't skip it here, it will send an empty entry on SCENARIO_SCAVENGE_MATCH_FINISHED
	if ( CTerrorGameRules::IsVersusMode() )
	{
		AddCompetitiveStats();
	}

	// If this flag is set, then the server is ending it's current session
	if ( m_bEndofSession )
	{
		steamGameStats.SendSessionStats();
	}

	Clear();

	return true;
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Verify that the L4D_STATS namespace enum and string tables are the same length.
*
*/
void CL4DGameStats::VerifyDataTables( void )
{
	COMPILE_TIME_ASSERT( ARRAYSIZE(L4D_STATS::MapDataTitle) == L4D_STATS::MAP_DATA_COUNT );
	COMPILE_TIME_ASSERT( ARRAYSIZE(L4D_STATS::SurvivorDataTitle) == L4D_STATS::SURVIVOR_DATA_COUNT );
	COMPILE_TIME_ASSERT( ARRAYSIZE(L4D_STATS::ZombieDataTitle) == L4D_STATS::ZOMBIE_DATA_COUNT );
	COMPILE_TIME_ASSERT( ARRAYSIZE(L4D_STATS::WeaponDataTitle) == L4D_STATS::WEAPON_DATA_COUNT );	
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Sends the player their weapon stat data. Weapon stat data is not normally networked
*				so we needed another mechanism to get the clients the info so that they could update
*				their steam stats. We send the data at the end of the players game (finale finished, kicked, etc)
*				
*/
void CL4DGameStats::SendClientWeaponStats( CTerrorPlayer *player )
{
	// If we are on a Xbox DS, then we don't need to send any data
	if ( engine && engine->IsDedicatedServerForXbox() )
		return;

	if ( player && player->IsBot() == false )
	{
		int entIndex = player->entindex() - 1;
		int totalWeapons = ARRAYSIZE(m_ClientWeapons[entIndex]);

		bool anyWeaponDataToSend = false;
		for ( int weaponID=0; weaponID < totalWeapons ; ++weaponID )
		{
			// Does this weapon have any valid data? We MUST have a shot fired before we can have any other info
			if ( m_ClientWeapons[entIndex][weaponID].m_Data[L4D_STATS::SHOT_FIRED] )
			{
				anyWeaponDataToSend = true;
				break;
			}
		}

		// We don't have any valid weapon data so don't even send to client
		if ( anyWeaponDataToSend == false )
		{
			return;
		}

		CSingleUserRecipientFilter filter ( player ); // set recipient
		filter.MakeReliable();  // reliable transmission
		UserMessageBegin( filter, "SteamWeaponStatData" ); // create message	
		
		for ( int weaponID=0; weaponID < totalWeapons ; ++weaponID )
		{
				// Does this weapon have any valid data? We MUST have a shot fired before we can have any other info
				if ( m_ClientWeapons[entIndex][weaponID].m_Data[L4D_STATS::SHOT_FIRED] )
				{
					WRITE_BYTE( weaponID ); // We only send weapon info for weapons that have valid data (to reduce the packet size), so we need to add the weaponID
					WRITE_BYTE( m_ClientWeapons[entIndex][weaponID].m_Data[L4D_STATS::SHOT_FIRED] ); // Shots
					WRITE_BYTE( m_ClientWeapons[entIndex][weaponID].m_Data[L4D_STATS::HIT] ); // Shots
					WRITE_BYTE( m_ClientWeapons[entIndex][weaponID].m_Data[L4D_STATS::HEAD_SHOT] ); // Head Hits
					WRITE_BYTE( m_ClientWeapons[entIndex][weaponID].m_Data[L4D_STATS::KILLS] ); // Kills
					WRITE_BYTE( m_ClientWeapons[entIndex][weaponID].m_Data[L4D_STATS::DAMAGE] ); // Damage
				}

				// After we send the client their weapon stat info, we need to reset their data on the server.
				// This prevents accumulation from inflating their stats
				m_ClientWeapons[entIndex][weaponID].Reset();
		}

		MessageEnd(); //send message

	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Used to track the position/name of "stuck" characters
*				
*/
void CL4DGameStats::AddStuckPlayerData( CTerrorPlayer *pPlayer )
{
#ifndef _X360
	if ( pPlayer && pPlayer->GetTeamNumber() == TEAM_ZOMBIE )
	{
		m_StuckPositions.AddToTail( L4D2_StuckPosition_Data( pPlayer->GetAbsOrigin(), pPlayer->GetClass() ) );
	}
#endif
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	The vomitjar doesn't use the traditional methods to notify when infected are hit by it, so we track it here
*				
*/
void CL4DGameStats::Event_OnHitByVomitJar( CBaseCombatCharacter *pAttacker )
{
#ifndef _X360
	if ( !pAttacker )
		return;

	// We increment "kills", but we are really tracking "hits". This is to make the backend database easier to deal with
	// since molotovs/pipebombs track "shots" and "kills" and the vomitjar is the same as them.
	CTerrorPlayer *pPlayer = ToTerrorPlayer( pAttacker );

	// Just making sure the player is a survivor
	if ( pPlayer && pPlayer->GetTeamNumber() == TEAM_SURVIVOR )
	{
		IncrementWeaponStat( pPlayer, L4D_WEAPON_STATS::STAT_WEAPON_VOMITJAR, L4D_STATS::KILLS, 1 );
	}
#endif
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Tracks when a survivor bot won't help an incapped player. Stores the names and positions of the survivors
*				
*/
void CL4DGameStats::SurvivorBotNotHelpIncap( SurvivorBot *helper, CTerrorPlayer *target )
{
#ifndef _X360
	if ( !helper || !target || m_BotsWontHelpTimer.GetElapsedTime() < 120 )
	{
		return;
	}
	
	Vector vecHelperPos = helper->GetAbsOrigin();
	Vector vecTargetPos = target->GetAbsOrigin();

	KeyValues *pKVData = new KeyValues( "L4D2BotsWontHelp" );
	pKVData->SetInt( "TimeSubmitted", steamGameStats.GetTimeSinceEpoch() );
	pKVData->SetString( "MapID", gpGlobals->mapname.ToCStr() );
	if ( helper->GetDebugName() )
	{
		pKVData->SetString( "HelperName", helper->GetDebugName() );
	}
	pKVData->SetFloat( "HelperX", vecHelperPos.x );
	pKVData->SetFloat( "HelperY", vecHelperPos.y );
	pKVData->SetFloat( "HelperZ", vecHelperPos.z );

	if ( target->GetDebugName() )
	{
		pKVData->SetString( "TargetName", target->GetDebugName() );
	}
	pKVData->SetFloat( "TargetX", vecTargetPos.x );
	pKVData->SetFloat( "TargetY", vecTargetPos.y );
	pKVData->SetFloat( "TargetZ", vecTargetPos.z );

	// Reset our timer
	m_BotsWontHelpTimer.Reset();
	steamGameStats.AddStatsForUpload( pKVData );	
#endif
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	The server doesn't send vote_passed events any more so we need to directly handle it
*				
*/
void CL4DGameStats::HandleVotePassed( const char *pszMessage )
{
	if ( !pszMessage )
		return;

	if ( FStrEq( "#L4D_vote_passed_return_to_lobby", pszMessage ) )
	{
		steamGameStats.SetExitStatus( k_EGameStatsExitVoteReturnToLobby );
		m_bEndofSession = true;
		SpoofMapTransitionAndSendStats();
	}
	else if ( FStrEq( "#L4D_vote_passed_mission_change", pszMessage ) )
	{
		steamGameStats.SetExitStatus( k_EGameStatsExitVoteChangeMission );
		m_bEndofSession = true;
		SpoofMapTransitionAndSendStats();
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Sets up the events we want to listen to.
*				
*				NOTE: IF THIS FUNCTION RETURNS FALSE, THE GAME WILL NOT RUN!!!!!!!!!!!!!......
*/
bool CL4DGameStats::Init( void )
{
	// Disable server stats on the Xbox
#ifndef _X360
	VerifyDataTables();

	gamestats = this;
	ListenForGameEvent( "weapon_fire" );
	ListenForGameEvent( "infected_hurt" );
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "weapon_given" );
	ListenForGameEvent( "witch_harasser_set" );
	ListenForGameEvent( "revive_success" );
	ListenForGameEvent( "create_panic_event" );
	ListenForGameEvent( "survivor_rescued" );
	ListenForGameEvent( "item_pickup" );
	ListenForGameEvent( "achievement_earned" );
	ListenForGameEvent( "heal_success" );
	ListenForGameEvent( "player_bot_replace" );
	ListenForGameEvent( "bot_player_replace" );
	ListenForGameEvent( "player_team" );
	ListenForGameEvent( "player_incapacitated_start" );
	ListenForGameEvent( "award_earned" );	
	ListenForGameEvent( "choke_stopped" );	
	ListenForGameEvent( "pounce_stopped" );		 

	ListenForGameEvent( "player_spawn" );
	ListenForGameEvent( "player_now_it" );

	ListenForGameEvent( "player_first_spawn" );
	
	// Used to know when to send the weapon stat data to the clients
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "round_end" );
	ListenForGameEvent( "finale_vehicle_leaving" );
	ListenForGameEvent( "mission_lost" );

	
	ListenForGameEvent( "jockey_ride_end" );
	ListenForGameEvent( "adrenaline_used" );
	ListenForGameEvent( "defibrillator_used" );
	
#endif
	return true;
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	To track the map start time
*/
void CL4DGameStats::Event_LevelInit( void )
{
	extern ConVar mp_gamemode;
	
	// clean the slate.
	Clear();

	// Reset the bot timer
	m_BotsWontHelpTimer.Reset();

	// Start the level timer.
	m_MapStartTime = gpGlobals->curtime;


	// Only get this one time per game.
	if ( gpGlobals && !m_CompetitiveStats.m_Map[0] )
	{
		Q_FileBase( gpGlobals->mapname.ToCStr(), m_CompetitiveStats.m_Map, ARRAYSIZE( m_CompetitiveStats.m_Map ) );
	}

	if ( engine )
	{
		m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_IS_DEDICATED_FOR_XBOX] = engine->IsDedicatedServerForXbox();
	}

	if ( CTerrorGameRules::IsCoopMode() )
	{
		m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_GAME_MODE] = 5;

		if ( g_pMatchFramework )
		{
			if ( IMatchSession *pIMatchSession = g_pMatchFramework->GetMatchSession() )
			{
				// The only difference between single player and coop is network access...
				if ( !Q_stricmp( pIMatchSession->GetSessionSettings()->GetString( "system/network" ), "LIVE" ) )
				{
					m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_GAME_MODE] = 0;
				}
			}
			else if ( engine && ( engine->IsDedicatedServerForXbox() || engine->IsDedicatedServer() ) )
			{
				// Dedicated server's don't have MM session info. Since you can't play SP on a DS, checking to see if we're on a DS is sufficient
				m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_GAME_MODE] = 0;
			}
		}
	}
	else if ( CTerrorGameRules::IsVersusMode() )
	{
		m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_GAME_MODE] = 1;
	}
	else if ( CTerrorGameRules::IsSurvivalMode() )
	{
		m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_GAME_MODE] = 2;
	}
	else if ( CTerrorGameRules::IsScavengeMode() )
	{
		m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_GAME_MODE] = 3;
	}
	else if ( CTerrorGameRules::IsRealismMode() )
	{
		m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_GAME_MODE] = 4;
	}

	// If the game mode is not one of the base game modes, then we are in a mutation mode.
	const char *pzGameMode = mp_gamemode.GetString();
	if ( pzGameMode )
	{
		if ( FStrEq( "mutation12", pzGameMode ) )
		{
			m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_GAME_MODE] = 7;
		}
		else if ( !( FStrEq( "coop", pzGameMode ) ||
				FStrEq( "realism", pzGameMode ) ||
				FStrEq( "survival", pzGameMode ) ||
				FStrEq( "versus", pzGameMode ) ||
				FStrEq( "teamversus", pzGameMode ) ||
				FStrEq( "scavenge", pzGameMode ) ||
				FStrEq( "teamscavenge", pzGameMode )) )
		{
			m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_GAME_MODE] = 6;
		}
	}

	// @HOLDOUT_TODO : Add this mode to gamestats.

	m_MapData.m_Data[L4D_STATS::GAME_MODE] = m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_GAME_MODE];
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Check to see if we have valid game play data to send
*	Input:		flElapsed, for backwards compatibility. We calculate the elapsed time
*/
void CL4DGameStats::Event_LevelShutdown( float flElapsed )
{
	flElapsed = gpGlobals->curtime - m_MapStartTime;
	m_iTotalTime += (int) flElapsed;

	UpdateValidGamePlayCheck();
}


//-------------------------------------------------------------------------------------------------
void CL4DGameStats::Event_ActorKilled( CBaseCombatCharacter *dyingActor, const CTakeDamageInfo &info )
{
	// This function gets called directly from ZombieBot\Infected\infected.cpp and stores a list of death positions.
	// The list get's cleared, but only if the base gamestats is pointing to CL4DGameStats (the base system drives this class and is in 
	// charge of calling the send and level init/exit functions). Need to disable this function if gamestats isn't pointing to CL4DGameStats
#ifndef _X360

	CTerrorPlayer *victim = ToTerrorPlayer( dyingActor );
	CBaseEntity *pInflictor = info.GetInflictor();
	CBaseEntity *pKiller = info.GetAttacker();
	CTerrorPlayer *attacker = ToTerrorPlayer( TerrorGameRules()->GetDeathScorer( pKiller, pInflictor ) );
	int damageType = info.GetDamageType();
	Vector vDeathPos(0,0,0);
	int iVictimData = 0;
	int iAttackerData = 0;
	bool bValidDeath = true;

	// if there's no victim, then it's a common or witch (non-playable characters)
	if ( !victim )
	{
		if ( dyingActor && dyingActor->MyInfectedPointer() )
		{
			if ( ZOMBIE_NORMAL == dyingActor->MyInfectedPointer()->GetClass() )
			{
				IncrementStatForSurvivor( attacker, L4D_STATS::COMMON_KILLS, 1 );
			}
			else if ( ZOMBIE_WITCH == dyingActor->MyInfectedPointer()->GetClass() )
			{ 
				IncrementStatForSurvivor( attacker, L4D_STATS::WITCH_KILLS, 1 );
			}

			vDeathPos = dyingActor->GetAbsOrigin();
			iVictimData = dyingActor->MyInfectedPointer()->GetClass();

			// The only death we don't want to track is when a common dies
			if ( iVictimData == ZOMBIE_NORMAL )
			{
				bValidDeath = false;
			}

			iVictimData |= ZOMBIE_TEAM_MASK;
		}
	}
	

	if ( victim )
	{
		if ( victim->GetTeamNumber() == TEAM_ZOMBIE )
		{
			iVictimData = victim->GetClass();
			iVictimData |= ZOMBIE_TEAM_MASK;
		}
		else if ( victim->GetTeamNumber() == TEAM_SURVIVOR )
		{
			iVictimData = victim->GetCharacter();
		}

		vDeathPos = victim->GetDeathPosition();
		if ( victim->GetTeamNumber() == TEAM_ZOMBIE )
		{
			switch ( victim->GetClass() )
			{
			case ZOMBIE_BOOMER: IncrementStatForSurvivor( attacker, L4D_STATS::BOOMER_KILLS, 1 ); 
				break;
			case ZOMBIE_SMOKER: IncrementStatForSurvivor( attacker, L4D_STATS::SMOKER_KILLS, 1 ); 
				break;
			case ZOMBIE_HUNTER: IncrementStatForSurvivor( attacker, L4D_STATS::HUNTER_KILLS, 1 ); 
				break;
			case ZOMBIE_SPITTER: IncrementStatForSurvivor( attacker, L4D_STATS::SPITTER_KILLS, 1 ); 
				break;
			case ZOMBIE_JOCKEY: IncrementStatForSurvivor( attacker, L4D_STATS::JOCKEY_KILLS, 1 ); 
				break;
			case ZOMBIE_CHARGER: IncrementStatForSurvivor( attacker, L4D_STATS::CHARGER_KILLS, 1 ); 
				break;
			case ZOMBIE_TANK: IncrementStatForSurvivor( attacker, L4D_STATS::TANK_KILLS, 1 ); 
				break;
			};
		}
		else if ( victim->GetTeamNumber() == TEAM_SURVIVOR )
		{
			// check to see if we are on a "LastSurvivor" case
			// Need to check against the value 2, because we are technically not
			// the last survivor for another frame
			if ( 2 == GetAliveSurvivorCount() )
			{
				++m_MapData.m_Data[L4D_STATS::LAST_SURVIVOR];
			}
		}
	}

	if ( attacker )
	{
		if ( attacker->GetTeamNumber() == TEAM_ZOMBIE )
		{
			iAttackerData = attacker->GetClass();
			iAttackerData |= ZOMBIE_TEAM_MASK;
		}
		else if ( attacker->GetTeamNumber() == TEAM_SURVIVOR )
		{
			iAttackerData = attacker->GetCharacter();
		}
	}
	else if ( pKiller && pKiller->MyInfectedPointer() )
	{
		iAttackerData = pKiller->MyInfectedPointer()->GetClass();
		iAttackerData |= ZOMBIE_TEAM_MASK;
	}
	// This is world deaths
	else
	{
		iAttackerData = WORLD_DEATH_MASK;
	}
	
	// Only a common death won't be valid, everything else is tracked
	if ( bValidDeath )
	{
		m_Deaths.AddToTail( L4D_Death_Position_Data( vDeathPos, iVictimData, iAttackerData, 0, damageType, steamGameStats.GetTimeSinceEpoch() ) );
	}

	// A zombie was killed.
	if ( iVictimData >= ZOMBIE_TEAM_MASK )
	{
		++m_MapData.m_ZombiesKilled;
	}

	// Credit the survivor's weapon with the kill, so we can determine weapon popularity
	int weaponID = INVALID_WEAPON_ID;

	if ( attacker && attacker->GetTeamNumber() == TEAM_SURVIVOR )
	{
		// mark how many zombies this survivor has killed 
		IncrementStatForSurvivor( attacker, L4D_STATS::ZOMBIEKILLS, 1 );

		// pipe bomb
		if ( damageType & DMG_BLAST && damageType & DMG_BLAST_SURFACE )
		{
			weaponID = L4D_WEAPON_STATS::STAT_WEAPON_PIPE_BOMB;
		}
		// grenade launcher
		else if ( damageType & DMG_BLAST && damageType & DMG_FULLGIB )
		{
			weaponID = L4D_WEAPON_STATS::STAT_WEAPON_GRENADE_LAUNCHER;
		}
		else if ( damageType & DMG_BULLET )
		{
			// incendiary
			if (damageType & DMG_BURN )
			{
				IncrementWeaponStat( attacker, L4D_WEAPON_STATS::STAT_WEAPON_AMMO_FIRE, L4D_STATS::KILLS, 1 );
			}
			// explosive
			else if (damageType & DMG_BLAST)
			{
				IncrementWeaponStat( attacker, L4D_WEAPON_STATS::STAT_WEAPON_AMMO_EXPLOSIVE, L4D_STATS::KILLS, 1 );
			}
		}
		else if (damageType & DMG_BURN )
		{
			// molotov
			weaponID = L4D_WEAPON_STATS::STAT_WEAPON_MOLOTOV;
		}

		if ( weaponID == INVALID_WEAPON_ID )
		{
			CTerrorWeapon *weapon = attacker->GetActiveTerrorWeapon();
			if ( weapon )
			{
				const char *pzWeaponName = weapon->GetName();
				if ( FStrEq( pzWeaponName, "weapon_melee" ) )
				{
					IncrementStatForSurvivor( attacker, L4D_STATS::TOTAL_MELEE_KILLS, 1 ); 
				}

				weaponID = WeaponNameToIDForStats( attacker, pzWeaponName );
			}
		}
	

		if ( INVALID_WEAPON_ID != weaponID )
		{
			IncrementWeaponStat( attacker, weaponID, L4D_STATS::KILLS, 1 );
		}
	}			
#endif
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Our event listener, and the main logic part of the Stat system. Events are arranged
*				in order to prevent the least amount of checks. Generally, a weapon_fire event is 
*				generated before infected_hurt and player_hurt.
*/
void CL4DGameStats::FireGameEvent( IGameEvent *event )
{
	const char *pEventName = event->GetName();

	if ( FStrEq( "weapon_fire", pEventName ) )
	{
		int userid = event->GetInt("userid");

		// World damage id. Don't even bother trying to find a CTerrorPlayer
		if ( 0 == userid )
		{
			return;
		}

		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( userid );

		// not interested in zombie attacks, as they are tracked by CTerrorPlayer
		// AND the zombie attacks generate multiple "weapon_fire" events (Hunter pounce generates 9 "weapon_fire" events)
		if ( !attacker || (attacker && attacker->GetTeamNumber() == TEAM_ZOMBIE) )
		{
			return;
		}

		int weaponID = INVALID_WEAPON_ID;
		CTerrorWeapon *weapon = attacker->GetActiveTerrorWeapon();

		// sanity check
		if ( weapon )
		{
			// The "ammo" types also get incremented along side the regular weapons
			if ( weapon->HasUpgrade( UPGRADE_WEAPON_INCENDIARY_AMMO ) )
			{
				IncrementWeaponStat( attacker, L4D_WEAPON_STATS::STAT_WEAPON_AMMO_FIRE, L4D_STATS::SHOT_FIRED, 1 );
				IncrementStatForSurvivor( attacker, L4D_STATS::INCENDIARY_BULLETS_FIRED, 1 ); 
			}
			else if ( weapon->HasUpgrade( UPGRADE_WEAPON_EXPLOSIVE_AMMO ) )
			{
				IncrementWeaponStat( attacker, L4D_WEAPON_STATS::STAT_WEAPON_AMMO_EXPLOSIVE, L4D_STATS::SHOT_FIRED, 1 );
				IncrementStatForSurvivor( attacker, L4D_STATS::EXPLOSIVE_BULLETS_FIRED, 1 ); 
			}

			weaponID = WeaponNameToIDForStats( attacker, weapon->GetName() );
		}

		if ( INVALID_WEAPON_ID != weaponID )
		{
			IncrementWeaponStat( attacker, weaponID, L4D_STATS::SHOT_FIRED, 1 );
		}
	}
	else if ( FStrEq( pEventName, "infected_hurt" ) || FStrEq( pEventName, "player_hurt" ) )
	{
		int attackID = event->GetInt( "attacker" );

		// Filter out world damage ASAP
		if ( 0 == attackID )
		{
			return;
		}

		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( attackID );

		// Sanity check, since we should not be getting world damage in this section nor do we want zombie-zombie damage
		if ( !attacker || (attacker && attacker->GetTeamNumber() == TEAM_ZOMBIE) )
		{
			// If this is a player_hurt event, lets track the damage dealt by the zombie
			if ( pEventName[0] == 'p' )
			{
				IncrementSpecialZombieBotDamageStats( attacker, event->GetInt( "dmg_health" ) );
			}
			return;
		}

		int damageType = event->GetInt( "type" );

		// Depending on which type of event, we get damage slightly differentl
		float damage = 0;
		if ( pEventName[0] == 'i' )
		{
			damage = event->GetInt( "amount" );
		}
		else if ( pEventName[0] == 'p' )
		{
			damage = event->GetInt( "dmg_health" );
		}

		int weaponID = INVALID_WEAPON_ID;

		bool headShot = event->GetInt( "hitgroup" ) == HITGROUP_HEAD;
		// If from a bullet, lets quickly check for explosive or incendiary ammo
		if ( damageType & DMG_BULLET )
		{
			// incendiary
			if (damageType & DMG_BURN )
			{
				IncrementWeaponStat( attacker, L4D_WEAPON_STATS::STAT_WEAPON_AMMO_FIRE, L4D_STATS::HIT, 1 );
				IncrementWeaponStat( attacker, L4D_WEAPON_STATS::STAT_WEAPON_AMMO_FIRE, L4D_STATS::DAMAGE, damage );
				if ( headShot )
				{
					IncrementWeaponStat( attacker, L4D_WEAPON_STATS::STAT_WEAPON_AMMO_FIRE, L4D_STATS::HEAD_SHOT, 1 );
				}
			}
			// explosive
			else if (damageType & DMG_BLAST)
			{
				IncrementWeaponStat( attacker, L4D_WEAPON_STATS::STAT_WEAPON_AMMO_EXPLOSIVE, L4D_STATS::HIT, 1 );
				IncrementWeaponStat( attacker, L4D_WEAPON_STATS::STAT_WEAPON_AMMO_EXPLOSIVE, L4D_STATS::DAMAGE, damage );
				if ( headShot )
				{
					IncrementWeaponStat( attacker, L4D_WEAPON_STATS::STAT_WEAPON_AMMO_EXPLOSIVE, L4D_STATS::HEAD_SHOT, 1 );
				}
			}
		}
		// molotov
		else if (damageType & DMG_BURN )
		{
			weaponID = L4D_WEAPON_STATS::STAT_WEAPON_MOLOTOV;
		}
		// pipe_bomb
		else if (damageType & DMG_BLAST)
		{
			weaponID = L4D_WEAPON_STATS::STAT_WEAPON_PIPE_BOMB;
		}

		// Now let's determine which weaponID we are using
		if ( INVALID_WEAPON_ID == weaponID )
		{
			CTerrorWeapon *weapon = attacker->GetActiveTerrorWeapon();
			if ( weapon )
			{
				weaponID = WeaponNameToIDForStats( attacker, weapon->GetName() );
			}
		}

		if ( INVALID_WEAPON_ID != weaponID )
		{
			IncrementWeaponStat( attacker, weaponID, L4D_STATS::HIT, 1 );

			// Add the amount of damage this weapon has caused
			IncrementWeaponStat( attacker, weaponID, L4D_STATS::DAMAGE, damage );

			if ( headShot )
			{
				IncrementWeaponStat( attacker, weaponID, L4D_STATS::HEAD_SHOT, 1 );
			}
		}

		// If this is a "player_hurt" event, we need to track FF
		if ( pEventName[0] == 'p' )
		{
			CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
			IncrementStatForSurvivor( victim, L4D_STATS::FF_HITS_TAKEN, 1 );

			if ( victim && victim->GetTeamNumber() == TEAM_SURVIVOR )
			{
				// increment Friendly Fire counters
				IncrementStatForSurvivor( attacker, L4D_STATS::FF_HITS, 1 );
				IncrementStatForSurvivor( attacker, L4D_STATS::FF_DMG, damage );
			}
		}
	}
	else if ( FStrEq( "player_spawn", pEventName ) )
	{
		// In campaign mode, the zombies are managed by the ZombieManagaer, which calls Event_SpawnZombie.
		// In Versus mode, we need to track this ourselves.
		int userid = event->GetInt( "userid" );
		CTerrorPlayer *playerSpawning = (CTerrorPlayer *)UTIL_PlayerByUserId( userid );
		if ( playerSpawning && playerSpawning->GetTeamNumber() == TEAM_ZOMBIE && CTerrorGameRules::HasPlayerControlledZombies() )
		{
 			Event_SpawnZombie( playerSpawning->GetClass(), 1 );
		}

	}
	else if ( FStrEq( "player_now_it", pEventName ) )
	{
		if ( event->GetBool( "by_boomer" ) )
		{
			int userid = event->GetInt( "userid" );
			CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByUserId( userid );
			if ( player )
			{
				m_ZombieDurationAttacks.AddToTail( L4D_ChokePounce_Stat_Data( L4D_STATS::DURATION_ZOMBIE_PUKE, player->GetTimeLeftAsIT(), 0 ) );
			}
		}
		else
		{
			// This is from a vomit_jar and "kills" are actually zombies hit with it
			CTerrorPlayer *pPlayer = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
			IncrementWeaponStat( pPlayer, L4D_WEAPON_STATS::STAT_WEAPON_VOMITJAR, L4D_STATS::KILLS, 1 );			
		}
	}	

	
	else if ( FStrEq( "heal_success", pEventName ) )
	{
		int doHealed = event->GetInt( "userid" );
		int gotHealed = event->GetInt( "subject" );

		CTerrorPlayer *healer = (CTerrorPlayer *)UTIL_PlayerByUserId( doHealed );
		
		//sanity check, someone MUST be the healer
		if ( !healer )
		{
			return;
		}

		// we have a self heal
		if ( doHealed == gotHealed )
		{
			IncrementStatForSurvivor( healer, L4D_STATS::SELF_HEAL_CNT, 1 );

			L4D_PlayerStatData *playerStat = FindOrCreateStatReport( healer );
			if ( playerStat )
			{
				int healValue = event->GetInt( "health_restored" );
				++playerStat->m_SurvivorData.m_HealTotal += healValue;
			}
		}
		// some one healed a different survivor
		else
		{
			IncrementStatForSurvivor( healer, L4D_STATS::FRIEND_HEAL_CNT, 1 );
		}
	}
	else if ( FStrEq( "award_earned", pEventName ) )
	{
		AwardType award = (AwardType)(event->GetInt( "award" ));
		if ( AWARD_PROTECTOR == award )
		{
			int userid = event->GetInt("userid");
			CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByUserId( userid );
			IncrementStatForSurvivor( player, L4D_STATS::PROTECTED, 1 );
		}
	}
	else if ( FStrEq( "weapon_given", pEventName ) )
	{
		int weaponID = event->GetInt( "weapon" );

		if ( WEAPON_PAIN_PILLS == weaponID )
		{
			int giver = event->GetInt( "giver" );
			CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByUserId( giver );
			IncrementStatForSurvivor( player, L4D_STATS::PILLS_SHARED, 1 );
		}
		else if ( WEAPON_ADRENALINE == weaponID )
		{
			int giver = event->GetInt( "giver" );
			CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByUserId( giver );
			IncrementStatForSurvivor( player, L4D_STATS::ADRENALINE_SHARED, 1 );
		}
	}
	else if ( FStrEq( "item_pickup", pEventName ) )
	{
		// need to filter out the items that the player is given when the first
		// map of a campaign starts. Using the current game timer, we will filter it out.
		// Can't use the player_left_start_area, because that's ONLY true for the first map
		// and we need a general/consistent solution
		if ( (gpGlobals->curtime - m_MapStartTime) > 60 )
		{
			int userid = event->GetInt("userid");
			CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByUserId( userid );
			IncrementStatForSurvivor( player, L4D_STATS::SCAVENGED, 1 );			
		}
	}	
	else if ( FStrEq( "player_incapacitated_start", pEventName ) )
	{
		int userid = event->GetInt("userid");
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( userid );
		if ( !victim )
			return;

		if ( victim->IsPounceVictim() )
		{
			++m_MapData.m_ZombieData.m_Data[L4D_STATS::POUNCE_INCAPS];
		}
		else if ( victim->IsTongueVictim() )
		{
			++m_MapData.m_ZombieData.m_Data[L4D_STATS::CHOKE_INCAPS];
		}
		else if ( victim->IsIT() )
		{
			++m_MapData.m_ZombieData.m_Data[L4D_STATS::BOOMER_INCAPS];
		}
		else if ( victim->IsJockeyVictim() )
		{
			++m_MapData.m_ZombieData.m_Data[L4D_STATS::JOCKEY_INCAPS];
		}
		// Lets see if this is a friendly fire incap, witch or tank incap
		else
		{
			CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt("attacker") );

			// Did we get incap'd by a tank or other survivor?
			if ( attacker )
			{
				if ( attacker->GetTeamNumber() == TEAM_ZOMBIE )
				{
					if ( attacker->GetClass() == ZOMBIE_TANK )
					{
						++m_MapData.m_ZombieData.m_Data[L4D_STATS::TANK_INCAPS];
					}
					else if ( attacker->GetClass() == ZOMBIE_SPITTER )
					{
						++m_MapData.m_ZombieData.m_Data[L4D_STATS::SPITTER_INCAPS];
					}
					else if ( attacker->GetClass() == ZOMBIE_CHARGER )
					{
						++m_MapData.m_ZombieData.m_Data[L4D_STATS::CHARGER_INCAPS];
					}
				}
				// we do have a friendly fire incap, so inc the attacker's counter
				else if ( attacker->GetTeamNumber() == TEAM_SURVIVOR )
				{
					IncrementStatForSurvivor( attacker, L4D_STATS::FF_INCAPS, 1 );
				}
			}
			// If we are here, then we either got incap'd by a witch or common infected
			else
			{
				CBaseEntity *pAttacker = CBaseEntity::Instance( event->GetInt( "attackerentid" ) );
				if ( pAttacker && pAttacker->MyCombatCharacterPointer() )
				{
					if ( pAttacker->MyCombatCharacterPointer()->IsA( ZOMBIE_WITCH ) )
					{
						++m_MapData.m_ZombieData.m_Data[L4D_STATS::WITCH_INCAPS];
					}
				}
			}
		}
	}
	else if ( FStrEq( "pounce_stopped", pEventName ) )
	{
		// Tracking the time of pounce durations
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt("victim") );
		if ( victim )
		{
			// Savior could be a Tank, and we ONLY and we really want a survivor in order to count as being saved
			bool wasSaved = false;
			CTerrorPlayer *savior = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt("userid") );
			if ( savior && savior->IsOnASurvivorTeam() )
			{
				wasSaved = true;
			}

			m_ZombieDurationAttacks.AddToTail( L4D_ChokePounce_Stat_Data( L4D_STATS::DURATION_ZOMBIE_POUNCE_DURATION, victim->GetPounceDuration(), wasSaved ) );
		}
	}	
	else if ( FStrEq( "choke_stopped", pEventName ) )
	{
		// Tracking the time of choke durations
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt("victim") );
		if ( victim )
		{
			// Savior could be a Tank, and we ONLY and we really want a survivor in order to count as being saved
			bool wasSaved = false;
			CTerrorPlayer *savior = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt("userid") );
			if ( savior && savior->IsOnASurvivorTeam() )
			{
				wasSaved = true;
			}

			m_ZombieDurationAttacks.AddToTail( L4D_ChokePounce_Stat_Data( L4D_STATS::DURATION_ZOMBIE_CHOKE_DURATION, victim->GetChokeDuration(), wasSaved ) );
		}
	}
	else if ( FStrEq( "create_panic_event", pEventName ) )
	{
		++m_MapData.m_Data[L4D_STATS::CAR_ALARM];
	}
	else if ( FStrEq( "witch_harasser_set", pEventName ) )
	{
		++m_MapData.m_Data[L4D_STATS::WITCHES_HARASSED];
	}
	else if ( FStrEq( "revive_success", pEventName ) )
	{

		if ( event->GetBool("lastlife") )
		{
			int userid = event->GetInt( "subject" );
			CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByUserId( userid );
			IncrementStatForSurvivor( player, L4D_STATS::THIRD_STRIKE, 1 );
		}
	}
	else if ( FStrEq( "survivor_rescued", pEventName ) )
	{
		++m_MapData.m_Data[L4D_STATS::SURVIVOR_RESCUED];
	}
	else if ( FStrEq( "achievement_earned", pEventName ) )
	{
		int achievementID = event->GetInt( "achievement" );
		m_MapData.m_Achievements.m_Data.AddToTail( achievementID );
	}
	else if ( FStrEq( "player_bot_replace", pEventName ) )
	{
		// reset the stat report for the bot
		int userid = event->GetInt( "player" );
		CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByUserId( userid );
		ResetReport( player );

	}
	else if ( FStrEq( "bot_player_replace", pEventName ) )
	{
		// reset the stat report for the player
		int userid = event->GetInt( "bot" );
		CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByUserId( userid );
		ResetReport( player );
	}
	else if ( FStrEq( "player_team", pEventName ) )
	{
		// reset the stat report for the player
		int userid = event->GetInt( "userid" );
		CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByUserId( userid );
		ResetReport( player );
	}
	else if ( FStrEq( "round_end", pEventName ) || FStrEq( "map_transition", pEventName ) || FStrEq( "finale_vehicle_leaving", pEventName ) || FStrEq( "mission_lost", pEventName ) )
	{
		// If we are in a round_end event, let's skip the "SCENARIO_RESTART" event since there's multiple round_end events for a single map
		// map_transition isn't called in versus mode, so we need to use round_end instead. Additionally, only survivors need the weapon
		// stats on a round_end. Map_transition is called in co-op and again only the survivors need their weapon stats. 
		if ( FStrEq( "mission_lost", pEventName ) )
		{
			// The survivors failed...Unless otherwise, we state that they win
			++m_MapData.m_Data[L4D_STATS::MISSION_LOST];
		}

		// Send weapon stats to all survivors
		PlayerCollector survivors( TEAM_SURVIVOR, PlayerCollector::DEAD | PlayerCollector::ALIVE );
		ForEachTerrorPlayer( survivors );

		for ( int i=0; i<survivors.m_playerVector.Count(); ++i )
		{
			CTerrorPlayer *player = survivors.m_playerVector[i];
			SendClientWeaponStats( player );
		}

		if ( FStrEq( "round_end", pEventName ) && TerrorGameRules() )
		{
			int iReason = event->GetInt( "reason" );
			if ( CTerrorGameRules::IsVersusMode() )
			{
				if ( iReason == SCENARIO_VERSUS_FLIP )
				{
					if ( TerrorGameRules()->InSecondHalfOfRound() )
					{
						m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM2_SCORE] = TerrorGameRules()->GetTeamScore( TerrorGameRules()->GetVersusTeamFor( TEAM_SURVIVOR), false );
					}
					else
					{
						m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM1_SCORE] = TerrorGameRules()->GetTeamScore( TerrorGameRules()->GetVersusTeamFor( TEAM_SURVIVOR), false );
					}				
				}
				else if ( iReason == SCENARIO_VERSUS_CHANGELEVEL )
				{
					// Now we have the "survivor" score for each team. Did the first team score more than the second?
					if ( m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM1_SCORE] > m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM2_SCORE] )
					{
						++m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM1_WINS];
					}
					else if ( m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM1_SCORE] < m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM2_SCORE] )
					{
						++m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM2_WINS];
					}
					else
					{
						++m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAMS_TIE];
					}

					AddSurvivorStats( true );
				}
			}
			else if ( CTerrorGameRules::IsScavengeMode() )
			{
				if ( iReason == SCENARIO_SCAVENGE_FLIP || iReason == SCENARIO_SCAVENGE_MATCH_FINISHED )
				{
					if ( TerrorGameRules()->InSecondHalfOfRound() )
					{
						m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM2_SCORE] = TerrorGameRules()->GetScavengeTeamScore( TEAM_SURVIVOR );

						// Now that we have both teams scores, then see which team won the round
						if ( m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM1_SCORE] > m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM2_SCORE] )
						{
							++m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM1_WINS];
						}
						else if ( m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM1_SCORE] < m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM2_SCORE] )
						{
							++m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM2_WINS];
						}
						else
						{
							++m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAMS_TIE];
						}

						// Every round we want the competitive stats sent
						AddCompetitiveStats();
						AddSurvivorStats(true);

						if ( iReason == SCENARIO_SCAVENGE_MATCH_FINISHED )
						{
							// We need to spoof a map transition so that we can get the map bases stats. Scavenge mode doesn't have map transitions
							// so this is why we need to do this
							SpoofMapTransitionAndSendStats();

							// In case the players vote to replay, we need to get the level init data again
							Event_LevelInit();
						}
					}
					else
					{
						m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM1_SCORE] = TerrorGameRules()->GetScavengeTeamScore( TEAM_SURVIVOR );
					}
				}
			}

			// This happens when we don't have enough player's for the game mode, therefore, the session will be ending
			if ( CTerrorGameRules::HasPlayerControlledZombies() && (iReason == SCENARIO_SCAVENGE_SHUTDOWN_SERVER || iReason == SCENARIO_VERSUS_SHUTDOWN_SERVER ) )
			{
				m_bEndofSession = true;
				steamGameStats.SetExitStatus( k_EGameStatsExitNoHumanPlayers );
				SpoofMapTransitionAndSendStats();
			}
		}
	}
	else if ( FStrEq( "jockey_ride_end", pEventName ) )
	{
		m_ZombieDurationAttacks.AddToTail( L4D_ChokePounce_Stat_Data( L4D_STATS::DURATION_ZOMBIE_RIDE, event->GetFloat( "ride_length"), event->GetInt( "rescuer") != 0 ) );
	}
	else if ( FStrEq( "adrenaline_used", pEventName ) )
	{
		CTerrorPlayer *user = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt("userid") );
		IncrementStatForSurvivor( user, L4D_STATS::ADRENALINE_USED, 1 );
	}

	else if ( FStrEq( "defibrillator_used", pEventName ) )
	{
		CTerrorPlayer *user = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *subject = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "subject" ) );

		IncrementStatForSurvivor( user, L4D_STATS::DEFIBRILLATOR_USED, 1 );
		IncrementStatForSurvivor( subject, L4D_STATS::DEFIBRILLATED, 1 );
	}
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	To extract the data that is already tracked by a CTerrorPlayer
*/
void L4D_Stat_SurvivorStat::ExtractStats( CTerrorPlayer &player )
{
	// WARNING!!! For bots this will be different across map transitions
	m_UserID = player.GetUserID();

	m_Data[L4D_STATS::KITS_USED] = player.GetCheckpointMedkitsUsed();
	m_Data[L4D_STATS::PILLS_USED] = player.GetCheckpointPillsUsed();
	m_Data[L4D_STATS::REVIVE_OTHER] = player.GetCheckpointReviveOtherCount();
	m_Data[L4D_STATS::INCAPS] = player.GetCheckpointIncaps();
	m_Data[L4D_STATS::DEATHS] = player.GetCheckpointDeaths();
	m_Data[L4D_STATS::DMG_TAKEN] = player.GetCheckpointDamageTaken();
	m_Data[L4D_STATS::INCAP_KILLS] = player.GetkillsWhileIncapacitated();

	// This value CAN be negative from CTerrorPlayer. FIX IT!!!
	m_Data[L4D_STATS::MAX_DEAD_TIME] = player.GetMaxDeadDuration();
	if ( m_Data[L4D_STATS::MAX_DEAD_TIME] < 0 )
	{
		m_Data[L4D_STATS::MAX_DEAD_TIME] = 0;
	}

	// This value CAN be negative from CTerrorPlayer. FIX IT!!!
	m_Data[L4D_STATS::TOTAL_DEAD_TIME] = player.GetTotalDeadDuration();
	if ( m_Data[L4D_STATS::TOTAL_DEAD_TIME] < 0 )
	{
		m_Data[L4D_STATS::TOTAL_DEAD_TIME] = 0;
	}
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Reset all data members to default values
*/
void L4D_Stat_SurvivorStat::Reset( void )
{
	m_HealTotal = 0;
	for ( int k=0; k < L4D_STATS::SURVIVOR_DATA_COUNT ; ++k )
	{
		m_Data[k] = 0;
	}
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	To save the stats to a key value so that we can send them to the server
*/
void L4D_Stat_SurvivorStat::SaveStatsToKeyValue( KeyValues *pKV ) const
{
	for ( int k=0; k < L4D_STATS::SURVIVOR_DATA_COUNT ; ++k )
	{
		pKV->SetInt( L4D_STATS::SurvivorDataTitle[k], m_Data[k] );
	}

	pKV->SetString( "MapID", gpGlobals->mapname.ToCStr() );
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	To save the weapon stats to a key value so that we can send them to the server
*/
void CL4DGameStats::AddWeaponStats()
{
	// Send all the weapon data away!
	for ( int k=0; k < ARRAYSIZE(m_Weapons) ; ++k )
	{
		KeyValues *pKVWeapon = new KeyValues( "WeaponData" );
		pKVWeapon->SetInt( "weaponid", k );
		m_Weapons[k].SaveStatsToKeyValue( pKVWeapon );
		pKVWeapon->SetInt( "TimeSubmitted", steamGameStats.GetTimeSinceEpoch() );	
		steamGameStats.AddStatsForUpload( pKVWeapon );		
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	To save the map stats to a key value so that we can send them to the server
*/
void CL4DGameStats::AddMapStats()
{
	// Always want to send the map data
	KeyValues *pKVData = new KeyValues( "L4D2MapData" );
	pKVData->SetInt( "TotalTime", m_iTotalTime );
	pKVData->SetInt( "Difficulty", GetDifficulty() );

	// Let's fill in the commentary value
	m_MapData.m_Data[L4D_STATS::COMMENTARY] = IsInCommentaryMode();
	m_MapData.m_Data[L4D_STATS::SURVIVOR_IN_CLOSET_MAP_END] = TheDirector ? TheDirector->GetRescueableSurvivorCount() : 0;
	m_MapData.m_Data[L4D_STATS::WITCHES_SPAWNED] = m_MapData.m_ZombieData.m_Data[L4D_STATS::SPAWN_WITCH];	
	m_MapData.m_Data[L4D_STATS::TANKS_SPAWNED] = m_MapData.m_ZombieData.m_Data[L4D_STATS::SPAWN_TANK];	
	

	// How many survivors are alive at the map transition?
	PlayerCollector survivors( TEAM_SURVIVOR, PlayerCollector::ALIVE );
	ForEachTerrorPlayer( survivors );
	m_MapData.m_Data[L4D_STATS::ALIVE_SURVIVORS] = survivors.m_playerVector.Count();

	for ( int k=0; k < L4D_STATS::MAP_DATA_COUNT ; ++k )
	{
		pKVData->SetInt( L4D_STATS::MapDataTitle[k], m_MapData.m_Data[k] );
	}

	pKVData->SetString( "MapID", gpGlobals->mapname.ToCStr() );
	pKVData->SetInt( "TimeSubmitted", steamGameStats.GetTimeSinceEpoch() );	
	steamGameStats.AddStatsForUpload( pKVData );
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	To save the position of the survivors and special zombies when they die so that heat maps can later be created
*/
void CL4DGameStats::AddDeathStats()
{
	for ( int k=0; k < m_Deaths.Count(); ++k )
	{
		// Always want to send the death data
		KeyValues *pKVData = new KeyValues( "Deaths" );

		pKVData->SetInt( "XCoord", m_Deaths[k].m_Pos.x );
		pKVData->SetInt( "YCoord", m_Deaths[k].m_Pos.y );
		pKVData->SetInt( "ZCoord", m_Deaths[k].m_Pos.z );
		pKVData->SetInt( "Team", m_Deaths[k].m_Team );
		pKVData->SetInt( "SessionTime", m_Deaths[k].m_Time );
		pKVData->SetInt( "DeathCause", m_Deaths[k].m_Type );
		pKVData->SetInt( "DeathParam", m_Deaths[k].m_DeathParam );
		pKVData->SetString( "DeathMap", gpGlobals->mapname.ToCStr() );
		steamGameStats.AddStatsForUpload( pKVData );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	To save the position of the survivors and special zombies when they get "stuck"
*/
void CL4DGameStats::AddStuckStats()
{
	for ( int k=0; k < m_StuckPositions.Count(); ++k )
	{
		// Always want to send the stuck data
		KeyValues *pKVData = new KeyValues( "L4D2Stuck" );

		pKVData->SetInt( "XCoord", m_StuckPositions[k].m_Pos.x );
		pKVData->SetInt( "YCoord", m_StuckPositions[k].m_Pos.y );
		pKVData->SetInt( "ZCoord", m_StuckPositions[k].m_Pos.z );
		pKVData->SetInt( "Type", m_StuckPositions[k].m_Type );
		pKVData->SetString( "MapID", gpGlobals->mapname.ToCStr() );
		pKVData->SetInt( "TimeSubmitted", steamGameStats.GetTimeSinceEpoch() );	
		steamGameStats.AddStatsForUpload( pKVData );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Tracks competitive stats and adds them to their own table
*/
void CL4DGameStats::AddCompetitiveStats()
{
	KeyValues *pKVData = new KeyValues( "L4D2CompetitiveStats" );

	pKVData->SetInt( "GameMode", m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_GAME_MODE] );
	pKVData->SetInt( "Team1Wins", m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM1_WINS] );
	pKVData->SetInt( "Team2Wins", m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM2_WINS] );
	pKVData->SetInt( "Team1Score", m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM1_SCORE] );
	pKVData->SetInt( "Team2Score", m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM2_SCORE] );
	pKVData->SetInt( "TeamsTie", m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAMS_TIE] );
	pKVData->SetInt( "XboxDedicated", m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_IS_DEDICATED_FOR_XBOX] );
	pKVData->SetString( "MapID", m_CompetitiveStats.m_Map );	
	pKVData->SetInt( "TimeSubmitted", steamGameStats.GetTimeSinceEpoch() );
	steamGameStats.AddStatsForUpload( pKVData );

	// Set the scores to invalid values so that we can determine if both teams finish a round
	m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM1_SCORE] = -1;
	m_CompetitiveStats.m_Data[L4D_STATS::GAMESTAT_TEAM2_SCORE] = -1;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	To save the map stats to a key value so that we can send them to the server
*/
void CL4DGameStats::AddAchievementStats()
{
	for ( int k=0; k < m_MapData.m_Achievements.m_Data.Count(); ++k )
	{
		KeyValues *pKVData = new KeyValues( "AchievementData" );
		pKVData->SetInt( "AchievementID", m_MapData.m_Achievements.m_Data[k] );
		pKVData->SetString( "MapID", gpGlobals->mapname.ToCStr() );
		pKVData->SetInt( "TimeSubmitted", steamGameStats.GetTimeSinceEpoch() );
		steamGameStats.AddStatsForUpload( pKVData );
	}
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	To save the choke/pounce stats to a key value so that we can send them to the server
*/
void CL4DGameStats::AddZombieDurationAttackStats()
{
	for ( int k=0; k < m_ZombieDurationAttacks.Count(); ++k )
	{
		KeyValues *pKVData = new KeyValues( "L4D2DurationAttacks" );
		pKVData->SetInt( "TypeID", m_ZombieDurationAttacks[k].m_Type );
		pKVData->SetFloat( "Duration", m_ZombieDurationAttacks[k].m_Duration );
		pKVData->SetInt( "WasSaved", m_ZombieDurationAttacks[k].m_WasSaved );
		pKVData->SetString( "MapID", gpGlobals->mapname.ToCStr() );
		pKVData->SetInt( "TimeSubmitted", steamGameStats.GetTimeSinceEpoch() );
		steamGameStats.AddStatsForUpload( pKVData );
	}
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	How many times a panic event occurs (mini-finale, car alarms, finale) and there is
*				only 1 survivor alive
*/
void CL4DGameStats::Event_PanicEventOver( void )
{
	if ( 1 == GetAliveSurvivorCount() )
	{
		++m_MapData.m_Data[L4D_STATS::LAST_SURVIVOR_PANIC];
	}
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	How many times a car alarm is set off
*/
void CL4DGameStats::Event_CarAlarm( void )
{
	++m_MapData.m_Data[L4D_STATS::CAR_ALARM_ACTIVE];
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	How many times the Director converted pain pills to first aid kits
*/
void CL4DGameStats::Event_ConvertedPills( void )
{
	++m_MapData.m_Data[L4D_STATS::PILLS_CONVERTED];
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	How many times the Director converted pain pills to first aid kits
*/
void CL4DGameStats::Event_ConvertedHealthItemToDefibrillator( void )
{
	++m_MapData.m_Data[L4D_STATS::PILLS_CONVERTED_TO_DEFIB];
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Tracks the damage done by bot specials
*/
void CL4DGameStats::IncrementSpecialZombieBotDamageStats( CTerrorPlayer *attacker, int damage )
{
	if ( !attacker || attacker->GetTeamNumber() != TEAM_ZOMBIE || !attacker->IsBot() )
	{
		return;
	}

	switch ( attacker->GetClass() )
	{
	case ZOMBIE_SMOKER:		m_MapData.m_ZombieData.m_Data[L4D_STATS::DAMAGE_SMOKER] += damage; break;
	case ZOMBIE_BOOMER:		m_MapData.m_ZombieData.m_Data[L4D_STATS::DAMAGE_BOOMER] += damage; break;
	case ZOMBIE_HUNTER:		m_MapData.m_ZombieData.m_Data[L4D_STATS::DAMAGE_HUNTER] += damage; break;
	case ZOMBIE_SPITTER:	m_MapData.m_ZombieData.m_Data[L4D_STATS::DAMAGE_SPITTER] += damage; break;
	case ZOMBIE_JOCKEY:		m_MapData.m_ZombieData.m_Data[L4D_STATS::DAMAGE_JOCKEY] += damage; break;
	case ZOMBIE_CHARGER:	m_MapData.m_ZombieData.m_Data[L4D_STATS::DAMAGE_CHARGER] += damage; break;
	case ZOMBIE_TANK:		m_MapData.m_ZombieData.m_Data[L4D_STATS::DAMAGE_TANK] += damage; break;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	The old gamestats system uses level transition to send stats, but with L4D2 we have game modes
*				where map transition's don't occur (Scavenge) so we need to spoof the system 
*/
void CL4DGameStats::SpoofMapTransitionAndSendStats( void )
{
	m_iTotalTime += (int)gpGlobals->curtime - m_MapStartTime;
	m_MapStartTime = gpGlobals->curtime;

	// Check to see if we have valid game play
	UpdateValidGamePlayCheck();

	// We are going to pretend we have a map transition and collect/send the stats
	AddDataForSend( NULL, STATSEND_LEVELSHUTDOWN );	
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Checks to see if we have valid game play and sets the flag accordingly
*/
void CL4DGameStats::UpdateValidGamePlayCheck( void )
{
	// Get all the stats for survivors
	PlayerCollector survivors( TEAM_SURVIVOR, PlayerCollector::DEAD | PlayerCollector::ALIVE );
	ForEachTerrorPlayer( survivors );

	int minZombiesKilled = 30;
	int minSurvivorCount = 1;

	int totalZombiesKilled = 0;
	int survivorCount = 0;

	for ( int i=0; i < survivors.m_playerVector.Count() ; ++i )
	{
		if ( false == survivors.m_playerVector[i]->IsBot() )
		{
			++survivorCount;
		}
	}

	totalZombiesKilled = m_MapData.m_ZombiesKilled;

	// Sanity-check that this looks like real game play -- minimum time and minimum zombies killed at least 1 survivor and have taken at least one hit (prevent GOD mode).
	bool bIsRealGameplay = ( (m_iTotalTime >= 1.5 * 60) && 
		(totalZombiesKilled >= minZombiesKilled) && (survivorCount >= minSurvivorCount) );

	if ( bIsRealGameplay || l4d_stats_nogameplaycheck.GetBool() )
	{
		// if this looks like real game play, add it to stats
		m_MapData.m_bValidData = true;
	}

	// If we are a dedicated server of any type we want the data
	if ( engine )
	{
		m_MapData.m_bValidData |= engine->IsDedicatedServer();
		m_MapData.m_bValidData |= engine->IsDedicatedServerForXbox();
	}

	// If we have 0 playtime regardless of the server type, we don't want the data (it will be all 0's and a waste).
	if ( !m_iTotalTime )
	{
		m_MapData.m_bValidData = false;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Utility function to get the number of alive survivors
*/
int CL4DGameStats::GetAliveSurvivorCount( void )
{
	PlayerCollector survivors( TEAM_SURVIVOR, PlayerCollector::ALIVE );
	ForEachTerrorPlayer( survivors );

	return survivors.m_playerVector.Count();
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Utility function to know when a player disconnects so we can reset their weapon stats.
*/
void CL4DGameStats::Event_PlayerDisconnected( CBasePlayer *pBasePlayer )
{
	CTerrorPlayer *pPlayer = ToTerrorPlayer( pBasePlayer );

	if ( pPlayer )
	{
		int entIndex = pPlayer->entindex() - 1;

		if ( entIndex < 0 || entIndex >= ARRAYSIZE(m_ClientWeapons) )
			return;

		int totalWeapons = ARRAYSIZE(m_ClientWeapons[entIndex]);
		for ( int weaponID=0; weaponID < totalWeapons ; ++weaponID )
		{
			m_ClientWeapons[entIndex][weaponID].Reset();
		}
	}

	if ( !m_bEndofSession && !CTerrorGameRules::HasPlayerControlledZombies() )
	{
		// Now lets check to see if the game is about to end because we don't have enough connected players
		PlayerCollector connectedSurvivors( TEAM_SURVIVOR, PlayerCollector::DEAD | PlayerCollector::ALIVE | PlayerCollector::GHOST, NUM_ZOMBIE_CLASSES, PlayerCollector::HUMAN );
		ForEachTerrorPlayer( connectedSurvivors );

		// Do we have the required number of survivors (independent of game mode)
		if ( !connectedSurvivors.m_playerVector.Count() )
		{
			m_bEndofSession = true;
			steamGameStats.SetExitStatus( k_EGameStatsExitNoHumanPlayers );
			SpoofMapTransitionAndSendStats();

			// We need to reset the flag because all data will be cleared out inside the spoofmap call
			m_bEndofSession = true;
		}
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	To save the stats to a key value so that we can send them to the server
*/
void L4D_Stat_ZombieStat::SaveStatsToKeyValue( KeyValues *pKV ) const
{
	for ( int k=0 ; k < L4D_STATS::ZOMBIE_DATA_COUNT ; ++k )
	{
		pKV->SetInt( L4D_STATS::ZombieDataTitle[k], m_Data[k] );
	}

	pKV->SetString( "MapID", gpGlobals->mapname.ToCStr() );
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Reset all data members to default values
*/
void L4D_Stat_ZombieStat::Reset( void )
{
	for ( int k=0; k < L4D_STATS::ZOMBIE_DATA_COUNT ; ++k )
	{
		m_Data[k] = 0;
	}
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Reset all data members to default values
*/
void L4D_Map_Stat_Data::Reset( void )
{
	m_bValidData = false;

	for ( int k=0; k < L4D_STATS::MAP_DATA_COUNT ; ++k )
	{
		m_Data[k] = 0;
	}

	m_TotalItems = 0;
	m_Achievements.Reset();
	m_ZombieData.Reset();
	m_ZombiesKilled = 0;
	m_Achievements.m_Data.Purge();

}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Fills up the m_Data vector based on the enum MapDataIndex
*/
L4D_Map_Stat_Data::L4D_Map_Stat_Data()
{
	for ( int k=0; k < L4D_STATS::MAP_DATA_COUNT ; ++k )
	{
		m_Data[k] = 0;
	}

	Reset();
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Deconstructor
*/
L4D_Map_Stat_Data::~L4D_Map_Stat_Data()
{
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Fills up the m_Data vector based on the enum SurvivorDataIndex
*/
L4D_Stat_SurvivorStat::L4D_Stat_SurvivorStat()
{
	for ( int k=0; k < L4D_STATS::SURVIVOR_DATA_COUNT ; ++k )
	{
		m_Data[k] = 0;
	}

	Reset();
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Deconstructor
*/
L4D_Stat_SurvivorStat::~L4D_Stat_SurvivorStat()
{
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Save the weapon stats to the keyvalue
*/
void L4D_Weapon_Stat_Data::SaveStatsToKeyValue( KeyValues *pKV ) const
{
	for ( int k=0; k < L4D_STATS::WEAPON_DATA_COUNT ; ++k )
	{
		pKV->SetInt( L4D_STATS::WeaponDataTitle[k], m_Data[k] );
	}
	
	pKV->SetString( "MapID", gpGlobals->mapname.ToCStr() );
}

