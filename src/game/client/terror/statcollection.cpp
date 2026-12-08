//========= Copyright � 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: Gather and sort player stats for a map or campaign
//
//=============================================================================//

#include "cbase.h"
#include "statcollection.h"
#include "clientterrorplayer.h"
#include "clientterrorplayerresource.h"
#include "survivorbot/survivorbotclient.h"
#include "terrorgamerules.h"
#include "vgui/ilocalize.h"
#include "fmtstr.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define INVALID_STAT	INT_MIN

struct StatInfo_t
{
	StatType type;
	bool bSortDescending;
};

StatInfo_t g_statInfo[] = 
{
	{ STAT_LEAST_FRIENDLY_FIRE, false },
	{ STAT_TOTAL_INFECTED_KILLED, true },
	{ STAT_MOST_SPECIAL_INFECTED_KILLED, true },
	{ STAT_MOST_SAVES, true },
	{ STAT_LEAST_DAMAGE_TAKEN, false },
	{ STAT_LEAST_INCAPS, false },
	{ STAT_MOST_TANK_DAMAGE, true },
	{ STAT_MOST_WITCH_DAMAGE, true },
	{ STAT_MOST_HEADSHOTS, true },
	{ STAT_MOST_INFECTED_KILLED, true },
	{ STAT_MOST_PROTECTS, true },
	{ STAT_MOST_ACCURATE, true },
	{ STAT_MOST_DEATHS, false },
	{ STAT_MOST_MEDKITS_USED, true },
	{ STAT_MOST_PILLS_USED, true },
	{ STAT_MOST_MOLOTOVS_USED, true },
	{ STAT_MOST_PIPEBOMBS_USED, true },
	{ STAT_MOST_BOOMER_BILES_USED, true },
	{ STAT_MOST_ADRENALINES_USED, true },
	{ STAT_MOST_DEFIBRILLATORS_USED, true },
	{ STAT_MOST_HUNTERS_KILLED, true },
	{ STAT_MOST_BOOMERS_KILLED, true },
	{ STAT_MOST_SMOKERS_KILLED, true },
	{ STAT_MOST_CHARGERS_KILLED, true },
	{ STAT_MOST_JOCKEYS_KILLED, true },
	{ STAT_MOST_SPITTERS_KILLED, true },
	{ STAT_MOST_WITCHES_KILLED, true },
	{ STAT_MOST_TANKS_KILLED, true },
	{ STAT_MOST_COMMON_INFECTED_KILLED, true },
	{ STAT_MOST_WITCH_DISTURBANCES, true },
	{ STAT_MOST_HEAL_OTHER, true },
	{ STAT_MOST_PILLS_SHARED, true },
	{ STAT_MOST_HEADSHOT_PERCENT, true },
	{ STAT_MOST_MELEE_KILLS, true },

	{ STAT_MOST_DAMAGE, true },
	{ STAT_MOST_INCAPS, true },
	{ STAT_MOST_TANKDAMAGE, true },
	{ STAT_MOST_HUNTERDAMAGE, true },
	{ STAT_MOST_SMOKERDAMAGE, true },
	{ STAT_MOST_BOOMERDAMAGE, true },
	{ STAT_MOST_JOCKEYDAMAGE, true },
	{ STAT_MOST_SPITTERDAMAGE, true },
	{ STAT_MOST_CHARGERDAMAGE, true },
	{ STAT_MOST_KILLS, true },
	{ STAT_MOST_POUNCES, true },
	{ STAT_MOST_PUSHES, true },	
	{ STAT_MOST_TANKPUNCHES, true },
	{ STAT_MOST_TANKTHROWS, true },
	{ STAT_MOST_HUNG, true },
	{ STAT_MOST_PULLED, true },
	{ STAT_MOST_BOMBED, true },
	{ STAT_MOST_VOMITED, true },

	{ STAT_BEST_HUNTER_POUNCE, true },
	{ STAT_BEST_SMOKER_PULL, true },
	{ STAT_BEST_JOCKEY_RIDE, true },
	{ STAT_MOST_BOOMER_VICTIMS, true },
	{ STAT_MOST_CHARGER_VICTIMS, true },
};

//--------------------------------------------------------------------------------------------------------
CStatCollection::CStatCollection()
{
	m_bInitialized = false;
}

//--------------------------------------------------------------------------------------------------------
void CStatCollection::Init( eStatRange range, int iTeam )
{
	// Remove any previously cached data
	m_vecPlayerData.RemoveAll();

	// cache all the data we will need 
	C_TerrorPlayerResource *playerResource = TerrorPlayerResource();
	if ( !playerResource )
		return;

	RandomSeed( playerResource->GetSharedRandomSeed() );

	// If we are vote restarting, then we want to copy over the cached map stats (from previous map) and exit out.
	// If they joined mid game and don't have cached data, we'll set a flag and fill in all data with 0's.
	bool bShouldZeroData = false;
	if ( TerrorGameRules()->IsVersusVoteRestarting() && range == STAT_RANGE_CHECKPOINT )
	{
		if ( m_vecCachedPlayerData.Count() )
		{
			m_vecPlayerData.CopyArray( m_vecCachedPlayerData.Base(), m_vecCachedPlayerData.Count() );
			m_bInitialized = true;
			return;
		}
		else
		{
			bShouldZeroData = true;
		}
	}

	for ( int i=1; i<=gpGlobals->maxClients; ++i )
	{
		if ( !playerResource->IsConnected( i ) )
			continue;

		C_TerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
		if ( !player || player->GetTeamNumber() == TEAM_SPECTATOR )
			continue;

		// Only get players for the desired team
		if ( iTeam != TEAM_ANY && player->GetTeamNumber() != iTeam )
			continue;

		// Skip infected bots
		if ( player->GetTeamNumber() == TEAM_ZOMBIE && player->IsBot() )
			continue;

		// cache player name and character
		PlayerData_t &playerData = m_vecPlayerData[m_vecPlayerData.AddToTail()];
		Q_strncpy( playerData.playerName, player->GetPlayerName(), ARRAYSIZE( playerData.playerName ) );
		playerData.character = player->GetCharacter();
		playerData.isBot = player->IsBot();
		playerData.isActive = player->IsAlive() && !player->IsIncapacitated();
		playerData.isFirstManOut = player->IsFirstManOut();
		playerData.isLocalPlayer = false;
		playerData.isPlaceholder = false;


		// Brock H. - TRS - 08/10/2010
		// For the river campaign end credits crawl, 
		// we allow incapped players that made it out on the bridge to be "alive", 
		// and assume others are 'in memory of...'. 
		if ( TerrorGameRules()->HasSacrificeEscapees() )		
		{
			if ( range == STAT_RANGE_MISSION && iTeam == TEAM_SURVIVOR )	
			{
				playerData.isActive = TerrorGameRules()->IsSacrificeEscapee( player );
			}
		}


		player_info_t pi;
		if ( engine->GetPlayerInfo( player->entindex(), &pi ) )
		{
			playerData.friendsID = pi.friendsID;
		}
		else
		{
			playerData.friendsID = 0;
		}

		FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
		{
			if ( C_BasePlayer::GetLocalPlayer( hh ) == player )
			{
				playerData.isLocalPlayer = true;
			}
		}

		// If this is a bot holding a player's spot, use the player's stats 
		if ( playerData.isBot )
		{
			C_SurvivorBot *pBot = ToSurvivorBot( player );
			if ( pBot )
			{
				C_TerrorPlayer *specPlayer = ToTerrorPlayer( pBot->GetHumanSpectator() );
				if ( specPlayer )
				{
					playerData.isPlaceholder = true;
					player = specPlayer;
				}
			}
		}

		// cache player stat data for all highlights
		for ( int iHighlight = 0; iHighlight <= STAT_ZOMBIE_LAST; iHighlight++ )
		{
			// Don't collect stats for bots that are on the opposite team from the stat type.
			// Human players can have stats for both teams in versus, and can show up in either
			// stat panel. Bots look out of place because their names aren't consistent across teams.
			int iTeamExpected = TEAM_SURVIVOR;
			if ( iHighlight >= STAT_ZOMBIE_FIRST && iHighlight <= STAT_ZOMBIE_LAST )
			{
				iTeamExpected = TEAM_ZOMBIE;
			}

			if ( player->IsBot() && player->GetTeamNumber() != iTeamExpected )
			{
				playerData.statVal[iHighlight] = INVALID_STAT;
			}
			else
			{
				// Check to see if we want 0's or the actual data.
				playerData.statVal[iHighlight] = bShouldZeroData ? 0 : GetStatVal( player, (StatType)iHighlight, range );
			}
		}
	}

	// Clear out any cached data we have and if we're in the correct game mode we'll cache the current data
	m_vecCachedPlayerData.RemoveAll();

	// Copy the current player data into the cached player data in the event we vote restart a versus level
	if ( TerrorGameRules()->IsVersusMode() && range == STAT_RANGE_CHECKPOINT )
	{
		m_vecCachedPlayerData.CopyArray( m_vecPlayerData.Base(), m_vecPlayerData.Count() );
	}

	m_bInitialized = true;
}

inline bool IntGreaterThan( int const &lhs, int const &rhs)			{ return ( lhs >= rhs  );  }

//--------------------------------------------------------------------------------------------------------
// Note this function may get called during level transition where most game objects you expect
// are not guaranteed to be around -- don't try to use PlayerResource, client player entities, etc.
//--------------------------------------------------------------------------------------------------------
bool CStatCollection::GetTeamStat( statEntry_t &stat, StatType type )
{
	// Could initialize this here, but for what range?
	if ( !m_bInitialized )
		return false;

	// if we have no cached player data, nothing to do
	if ( m_vecPlayerData.Count() == 0 )
		return false;

	if ( type > STAT_TEAM_LAST )
	{
		// Not a team stat
		AssertMsg( false, "Invalid stat type in GetTeamStat()" );
		return false;
	}

	// shuffle players so that players with tied stats show up in different order for different highlights
	CUtlVector<int> vecShuffledOrder; 
	for ( int i=0; i < m_vecPlayerData.Count(); i++ )
	{
		if ( RandomInt( 0, 100 ) < 50 )
		{
			vecShuffledOrder.AddToTail( i );
		}
		else
		{
			vecShuffledOrder.AddToHead( i );
		}
	}

	// get info about the stat
	StatInfo_t &statInfo = g_statInfo[type];
	Assert( statInfo.type == type );

	// build a map of how each player did on this stat
	int maxStatVal = 0;
	CUtlMap<int,int> mapPlayerValues;

	// sort depending on the stat
	if ( statInfo.bSortDescending )
	{
		mapPlayerValues.SetLessFunc( IntGreaterThan );
	}
	else
	{
		SetDefLessFunc( mapPlayerValues );
	}

	// get the value of this stat for each player
	int numPlayers = 0;
	for ( int i=0; i < vecShuffledOrder.Count() ; ++i )
	{
		int iLocalIndex = vecShuffledOrder[i];
		int statVal = m_vecPlayerData[iLocalIndex].statVal[type];
		if( statVal != INVALID_STAT )
		{
			maxStatVal = MAX( statVal, maxStatVal );
			mapPlayerValues.Insert( statVal, iLocalIndex );
			numPlayers++;
		}
	}

	stat.cPlayers = numPlayers;

	int indexCur = mapPlayerValues.FirstInorder();
	for ( int i = 0; i < MAX_STAT_PLAYERS && i < numPlayers; ++i )
	{
		int statVal = mapPlayerValues.Key( indexCur );
		int iLocalIndex = mapPlayerValues.Element( indexCur );

		playerEntry_t &player = stat.players[i];
		Q_strncpy( player.szName, m_vecPlayerData[iLocalIndex].playerName, MAX_PLAYER_NAME_LENGTH );
		player.friendsID = m_vecPlayerData[iLocalIndex].friendsID;
		player.character = m_vecPlayerData[iLocalIndex].character;
		player.bIsLocalPlayer = m_vecPlayerData[iLocalIndex].isLocalPlayer;
		player.bIsBot = m_vecPlayerData[iLocalIndex].isBot;
		player.bIsPlaceholder = m_vecPlayerData[iLocalIndex].isPlaceholder;
		player.bIsActive = m_vecPlayerData[iLocalIndex].isActive;
		player.bIsFirstManOut = m_vecPlayerData[iLocalIndex].isFirstManOut;
		player.nStatValue = statVal;

		indexCur = mapPlayerValues.NextInorder( indexCur );
	}

	return true;
}

//--------------------------------------------------------------------------------------------------------
// Note this function does not cache this stat data
//--------------------------------------------------------------------------------------------------------
bool CStatCollection::GetGameStat( statEntry_t &stat, StatType type )
{
	switch ( type )
	{
		case STAT_DIFFICULTY:
		{
			const char *pDifficulty;
			if ( CTerrorGameRules::IsVersusMode() )
			{
				pDifficulty = "#L4D_Versus";
			}
			else
			{
				pDifficulty = GetDifficultyDisplayString( GetDifficulty() );
			}

			if ( pDifficulty )
			{
				Q_strncpy( stat.szValueString, pDifficulty, MAX_STAT_VALUE_LENGTH );
				return true;
			}
			return false;
		}

		case STAT_MISSION_TIME:
		{
			C_TerrorPlayerResource *playerResource = TerrorPlayerResource();
			if ( !playerResource )
				return false;

			int seconds = playerResource->GetMissionDuration();
			int minutes = seconds / 60;
			int hours = minutes / 60;
			minutes = minutes % 60;
			const wchar_t *pHoursString;
			if ( hours == 1 )
			{
				pHoursString = g_pVGuiLocalize->FindSafe( "#L4D_Hour" );
			}
			else
			{
				pHoursString = g_pVGuiLocalize->FindSafe( "#L4D_Hours" );
			}

			const wchar_t *pMinutesString;
			if ( minutes == 1 )
			{
				pMinutesString = g_pVGuiLocalize->FindSafe( "#L4D_Minute" );
			}
			else
			{
				pMinutesString = g_pVGuiLocalize->FindSafe( "#L4D_Minutes" );
			}

			wchar_t wszTimeFormat[32];
#ifdef WIN32
			_snwprintf( wszTimeFormat, sizeof( wszTimeFormat ) / 2, L"%d %s, %d %s", hours, pHoursString, minutes, pMinutesString );
#else
			_snwprintf( wszTimeFormat, sizeof( wszTimeFormat ) / 2, L"%d %S, %d %S", hours, pHoursString, minutes, pMinutesString );
#endif
			g_pVGuiLocalize->ConvertUnicodeToANSI( wszTimeFormat,stat.szValueString, sizeof( stat.szValueString ) );
			return true;
		}

		case STAT_RESTARTS:
		{
			C_TerrorPlayerResource *playerResource = TerrorPlayerResource();
			if ( playerResource )
			{
				Q_snprintf( stat.szValueString, MAX_STAT_VALUE_LENGTH, "%d", playerResource->GetMissionWipes() );
				return true;
			}
			return false;
		}

		default:
			Assert( 0 );
			return false;
	}
}

//--------------------------------------------------------------------------------------------------------
bool CStatCollection::StatIsAllZeros( StatType type )
{
	if ( m_bInitialized )
	{
		for ( int iPlayer = 0; iPlayer < m_vecPlayerData.Count(); iPlayer++ )
		{
			int statVal = m_vecPlayerData[iPlayer].statVal[type];
			if ( statVal > 0 )
				return false;
		}
	}
	return true;
}

//--------------------------------------------------------------------------------------------------------
int CStatCollection::GetStatScore( StatType type )
{
	int total = 0;
	if ( m_bInitialized )
	{
		for ( int iPlayer = 0; iPlayer < m_vecPlayerData.Count(); iPlayer++ )
		{
			total += m_vecPlayerData[iPlayer].statVal[type];
		}
	}
	return total;
}

//--------------------------------------------------------------------------------------------------------
// Returns value for this stat type for this player
int CStatCollection::GetStatVal( C_TerrorPlayer *player, StatType type, eStatRange range )
{
	// TODO: Differentiate between checkpoint and campaign stats
	if ( range == STAT_RANGE_CHECKPOINT )
	{
		switch ( type )
		{
		case STAT_LEAST_FRIENDLY_FIRE:
			return player->GetCheckpointAwardCountByType( AWARD_FRIENDLY_FIRE );
		case STAT_TOTAL_INFECTED_KILLED:
			return player->GetCheckpointZombieKillsByType(NUM_ZOMBIE_CLASSES);
		case STAT_MOST_SPECIAL_INFECTED_KILLED:
			return player->GetCheckpointZombieKillsByType(ZOMBIE_SMOKER) +
				player->GetCheckpointZombieKillsByType(ZOMBIE_BOOMER) +
				player->GetCheckpointZombieKillsByType(ZOMBIE_HUNTER) +
				player->GetCheckpointZombieKillsByType(ZOMBIE_WITCH) +
				player->GetCheckpointZombieKillsByType(ZOMBIE_JOCKEY) +
				player->GetCheckpointZombieKillsByType(ZOMBIE_CHARGER) +
				player->GetCheckpointZombieKillsByType(ZOMBIE_SPITTER) +
				player->GetCheckpointZombieKillsByType(ZOMBIE_TANK);
		case STAT_MOST_SAVES:
			return player->GetCheckpointReviveOtherCount();
		case STAT_LEAST_DAMAGE_TAKEN:
			return player->GetCheckpointDamageTaken();
		case STAT_LEAST_INCAPS:
			return player->GetCheckpointIncaps();
		case STAT_MOST_TANK_DAMAGE:
			return player->GetCheckpointDamageToTank();
		case STAT_MOST_WITCH_DAMAGE:	
			return player->GetCheckpointDamageToWitch();
		case STAT_MOST_HEADSHOTS:
			return player->GetCheckpointHeadshots();
		case STAT_MOST_INFECTED_KILLED:
			return player->GetCheckpointZombieKillsByType( NUM_ZOMBIE_CLASSES );
		case STAT_MOST_PROTECTS:
			return player->GetCheckpointAwardCountByType( AWARD_PROTECTOR );
		case STAT_MOST_ACCURATE:
			return player->GetCheckpointAccuracy();
		case STAT_MOST_DEATHS:
			return player->GetCheckpointDeaths();
		case STAT_MOST_MEDKITS_USED:
			return player->GetCheckpointMedkitsUsed();
		case STAT_MOST_PILLS_USED:
			return player->GetCheckpointPillsUsed();
		case STAT_MOST_MOLOTOVS_USED:
			return player->GetCheckpointMolotovsUsed();
		case STAT_MOST_PIPEBOMBS_USED:
			return player->GetCheckpointPipebombsUsed();
		case STAT_MOST_BOOMER_BILES_USED:
			return player->GetCheckpointBoomerBilesUsed();
		case STAT_MOST_ADRENALINES_USED:
			return player->GetCheckpointAdrenalinesUsed();
		case STAT_MOST_DEFIBRILLATORS_USED:
			return player->GetCheckpointDefibrillatorsUsed();
		case STAT_MOST_HUNTERS_KILLED:
			return player->GetCheckpointZombieKillsByType( ZOMBIE_HUNTER );
		case STAT_MOST_BOOMERS_KILLED:
			return player->GetCheckpointZombieKillsByType( ZOMBIE_BOOMER );
		case STAT_MOST_SMOKERS_KILLED:
			return player->GetCheckpointZombieKillsByType( ZOMBIE_SMOKER );
		case STAT_MOST_CHARGERS_KILLED:
			return player->GetCheckpointZombieKillsByType( ZOMBIE_CHARGER );
		case STAT_MOST_JOCKEYS_KILLED:
			return player->GetCheckpointZombieKillsByType( ZOMBIE_JOCKEY );
		case STAT_MOST_SPITTERS_KILLED:
			return player->GetCheckpointZombieKillsByType( ZOMBIE_SPITTER );
		case STAT_MOST_WITCHES_KILLED:
			return player->GetCheckpointZombieKillsByType( ZOMBIE_WITCH );
		case STAT_MOST_TANKS_KILLED:
			return player->GetCheckpointZombieKillsByType( ZOMBIE_TANK );
		case STAT_MOST_COMMON_INFECTED_KILLED:
			return player->GetCheckpointZombieKillsByType( ZOMBIE_NORMAL );
		case STAT_MOST_WITCH_DISTURBANCES:
			return player->GetCheckpointAwardCountByType( AWARD_WITCH_HARASSMENT );
		case STAT_MOST_HEAL_OTHER:
			return player->GetCheckpointAwardCountByType( AWARD_MEDIC );
		case STAT_MOST_PILLS_SHARED:
			return player->GetCheckpointFirstAidShared();
		case STAT_MOST_HEADSHOT_PERCENT:
			return player->GetCheckpointHeadshotAccuracy();
		case STAT_MOST_DAMAGE:
			return player->GetCheckpointPZTotalDamage();
		case STAT_MOST_INCAPS:
			return player->GetCheckpointPZIncaps();
		case STAT_MOST_TANKDAMAGE:
			return player->GetCheckpointPZTankDamage();
		case STAT_MOST_HUNTERDAMAGE:
			return player->GetCheckpointPZHunterDamage();
		case STAT_MOST_SMOKERDAMAGE:
			return player->GetCheckpointPZSmokerDamage();
		case STAT_MOST_BOOMERDAMAGE:
			return player->GetCheckpointPZBoomerDamage();
		case STAT_MOST_JOCKEYDAMAGE:
			return player->GetCheckpointPZJockeyDamage();
		case STAT_MOST_SPITTERDAMAGE:
			return player->GetCheckpointPZSpitterDamage();
		case STAT_MOST_CHARGERDAMAGE:
			return player->GetCheckpointPZChargerDamage();
		case STAT_MOST_KILLS:
			return player->GetCheckpointPZKills();
		case STAT_MOST_POUNCES:
			return player->GetCheckpointPZPounces();
		case STAT_MOST_PUSHES:
			return player->GetCheckpointPZPushes();
		case STAT_MOST_TANKPUNCHES:
			return player->GetCheckpointPZTankPunches();
		case STAT_MOST_TANKTHROWS:
			return player->GetCheckpointPZTankThrows();
		case STAT_MOST_HUNG:
			return player->GetCheckpointPZHung();
		case STAT_MOST_PULLED:
			return player->GetCheckpointPZPulled();
		case STAT_MOST_BOMBED:
			return player->GetCheckpointPZBombed();
		case STAT_MOST_VOMITED:
			return player->GetCheckpointPZVomited();
		case STAT_MOST_MELEE_KILLS:
			return player->GetCheckpointMeleeKills();

		case STAT_BEST_HUNTER_POUNCE:
			return player->GetCheckpointHighestDamagePounce();
		case STAT_BEST_SMOKER_PULL:
			return player->GetCheckpointLongestSmokerGrab();
		case STAT_BEST_JOCKEY_RIDE:
			return player->GetCheckpointLongestJockeyRide();
		case STAT_MOST_BOOMER_VICTIMS:
			return player->GetCheckpointNumVomitVictims();
		case STAT_MOST_CHARGER_VICTIMS:
			return player->GetCheckpointNumberOfChargeVictims();

		default:
			return INVALID_STAT;
		}
	}
	else if ( range == STAT_RANGE_MISSION )
	{
		switch ( type )
		{
		case STAT_LEAST_FRIENDLY_FIRE:
			return player->GetMissionAwardCountByType( AWARD_FRIENDLY_FIRE );
		case STAT_TOTAL_INFECTED_KILLED:
			return player->GetMissionZombieKillsByType(NUM_ZOMBIE_CLASSES);
		case STAT_MOST_SPECIAL_INFECTED_KILLED:
			return player->GetMissionZombieKillsByType(ZOMBIE_SMOKER) +
				player->GetMissionZombieKillsByType(ZOMBIE_BOOMER) +
				player->GetMissionZombieKillsByType(ZOMBIE_HUNTER) +
				player->GetMissionZombieKillsByType(ZOMBIE_SPITTER) +
				player->GetMissionZombieKillsByType(ZOMBIE_JOCKEY) +
				player->GetMissionZombieKillsByType(ZOMBIE_CHARGER) +
				player->GetMissionZombieKillsByType(ZOMBIE_WITCH) +
				player->GetMissionZombieKillsByType(ZOMBIE_TANK);
		case STAT_MOST_SAVES:
			return player->GetMissionReviveOtherCount();
		case STAT_LEAST_DAMAGE_TAKEN:
			return player->GetMissionDamageTaken();
		case STAT_LEAST_INCAPS:
			return player->GetMissionIncaps();
		case STAT_MOST_INFECTED_KILLED:
			return player->GetMissionZombieKillsByType( NUM_ZOMBIE_CLASSES );
		case STAT_MOST_PROTECTS:
			return player->GetMissionAwardCountByType( AWARD_PROTECTOR );
		case STAT_MOST_ACCURATE:
			return player->GetMissionAccuracy();
		case STAT_MOST_DEATHS:
			return player->GetMissionDeaths();
		case STAT_MOST_MEDKITS_USED:
			return player->GetMissionMedkitsUsed();
		case STAT_MOST_PILLS_USED:
			return player->GetMissionPillsUsed();
		case STAT_MOST_MOLOTOVS_USED:
			return player->GetMissionMolotovsUsed();
		case STAT_MOST_PIPEBOMBS_USED:
			return player->GetMissionPipebombsUsed();
		case STAT_MOST_BOOMER_BILES_USED:
			return player->GetMissionBoomerBilesUsed();
		case STAT_MOST_ADRENALINES_USED:
			return player->GetMissionAdrenalinesUsed();
		case STAT_MOST_DEFIBRILLATORS_USED:
			return player->GetMissionDefibrillatorsUsed();
		case STAT_MOST_HUNTERS_KILLED:
			return player->GetMissionZombieKillsByType( ZOMBIE_HUNTER );
		case STAT_MOST_BOOMERS_KILLED:
			return player->GetMissionZombieKillsByType( ZOMBIE_BOOMER );
		case STAT_MOST_SMOKERS_KILLED:
			return player->GetMissionZombieKillsByType( ZOMBIE_SMOKER );
		case STAT_MOST_CHARGERS_KILLED:
			return player->GetMissionZombieKillsByType( ZOMBIE_CHARGER );
		case STAT_MOST_JOCKEYS_KILLED:
			return player->GetMissionZombieKillsByType( ZOMBIE_JOCKEY );
		case STAT_MOST_SPITTERS_KILLED:
			return player->GetMissionZombieKillsByType( ZOMBIE_SPITTER );
		case STAT_MOST_WITCHES_KILLED:
			return player->GetMissionZombieKillsByType( ZOMBIE_WITCH );
		case STAT_MOST_TANKS_KILLED:
			return player->GetMissionZombieKillsByType( ZOMBIE_TANK );
		case STAT_MOST_COMMON_INFECTED_KILLED:
			return player->GetMissionZombieKillsByType( ZOMBIE_NORMAL );
		case STAT_MOST_WITCH_DISTURBANCES:
			return player->GetMissionAwardCountByType( AWARD_WITCH_HARASSMENT );
		case STAT_MOST_HEAL_OTHER:
			return player->GetMissionAwardCountByType( AWARD_MEDIC );
		case STAT_MOST_PILLS_SHARED:
			return player->GetMissionFirstAidShared();
		case STAT_MOST_HEADSHOT_PERCENT:
			return player->GetMissionHeadshotAccuracy();
		case STAT_MOST_MELEE_KILLS:
			return player->GetMissionMeleeKills();

		default:
			return INVALID_STAT;
		}
	}
	else
	{
		Assert( false );
		return 0;
	}
}
