#include "cbase.h"
#include "c_l4d_gamestats.h"
#include "usermessages.h"
#include "clientterrorplayer.h"
#include <vgui/ilocalize.h>
#include "vgui/isystem.h"
#include "steam/isteamfriends.h"
#include "steam/isteamutils.h"
#include "terrorgamerules.h"
#include "matchmaking/imatchframework.h"
#include "weapons/terrorweapon.h"
#include "playercollector.h"
#include "clientterrorplayerresource.h"
#include "hud_macros.h"
#include "matchmaking/left4dead/imatchext_l4d.h"
#include "matchmaking/imatchframework.h"
#include "steamworks_gamestats.h"
// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

extern const ConVar *sv_cheats;
extern vgui::ILocalize *g_pVGuiLocalize;
extern ConVar in_joystick;
C_CL4DGameStats C_CL4D_GameStats;

CSteamWorksGameStatsUploader &steamGameStats = GetSteamWorksSGameStatsUploader();
//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Debug utility function to reset the user's steam stat data. This should NOT be available to consumers.
*/
static void ResetSteamStats( void )
{
	C_CL4D_GameStats.ResetSteamStats();
}
static ConCommand Reset_Steam_Stats( "Reset_Steam_Stats", ResetSteamStats, "Resets your currently signed in Steam stats!!!", FCVAR_DEVELOPMENTONLY );

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Debug utility function to write a file containing the current state of the client's steam stat data.
*				This should NOT be available to consumers.
*/
static void PrintSteamStats( void )
{
	C_CL4D_GameStats.PrintSteamStats();
}
static ConCommand Print_Steam_Stats( "Print_Steam_Stats", PrintSteamStats, "Prints the current state of the steam stats to file.", FCVAR_DEVELOPMENTONLY );

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Receives the local clients weapon stat data from the server. Now we need to pass this
*				data to the m_SteamStats object.
*/
void __MsgFunc_SteamWeaponStatData( bf_read &msg )
{
	C_CL4D_GameStats.SteamWeaponStatData( msg );
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Any data that is inside the L4D_SESSION_STATS is ONLY uploaded once per play session
*				and NOT on a per map basis that most client side stats use.
*/
namespace L4D_SESSION_STATS
{
	// SessionStatDataIndex and SessionStatDataTitle MUST be kept in sync
	// ONLY numeric data titles can be kept in this array
	static const char* SessionStatDataTitle[] = {
		"FFTaken",		
		"FriendCount",
		"Difficulty",	
		"AchievementCount",
		"IsLobbyLeader",
		"WasKicked",
		"FinaleFinished",
		"TotalPlayTime",
		"GameType",
	};
	
	// SessionVoteDataIndex and SessionVoteDataTitle MUST be kept in sync
	// ONLY numeric data titles can be kept in this array
	static const char* SessionVoteDataTitle[] = {
		"VoteID",
		"VoteYes",
		"VoteNo",
		"VotePass",
		"VoteFail",
		"VotesTotal",
		"VotesInitiated",
	};

	// ConfigDataIndex and ConfigDataTitle MUST be kept in sync
	static const char* ConfigDataTitle[] = {
		"TextLanguage",
		"AudioLanguage",
		"CountryCode",
		"ReverseMouse",
		"AllowConsole",
		"AllowGamePad",
		"GoreSetting",
		"IsOpenMic",
		"IsColorBlind",
		"CaptionSetting",
		"IsLowViolence",
	};

	// Game modes
	enum GameModeDataIndex
	{
		GAMEMODE_COOP,
		GAMEMODE_VERSUS,
		GAMEMODE_SURVIVAL,
		GAMEMODE_SCAVENGE,
		GAMEMODE_REALISM,
		GAMEMODE_SP,
		GAMEMODE_MUTATION,
		GAMEMODE_RV,
	};
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	This is specific client-side versus stats. Each client will upload a survivor and zombie versus
*				data tables
*/
namespace L4D_VERSUS_STATS
{
	// SurvivorVersusDataIndex and SurvivorVersusDataTitle MUST be kept in sync
	// ONLY numeric data titles can be kept in this array
	static const char* SurvivorVersusDataTitle[] = {
		"FinishedMap",
		"TeamScore",
		"SpecialKilled",
		"PillsUsed",
		"KitsUsed",
		"MolotovsUsed",
		"PipeBombsUsed",
		"WeaponMapEnd",
		"CharacterID",
		"Incaps",
		"Deaths",
	};

	// ZombieVersusDataIndex and ZombieVersusDataTitle MUST be kept in sync
	// ONLY numeric data titles can be kept in this array
	static const char* ZombieVersusDataTitle[] = {
		"WipedSurvivors",
		"SurvivorIncaps",
		"SurvivorDeaths",
		"MaxDeadTime",
		"TotalDeadTime",
		"TotalSpawnTime",
		"Deaths",
		"Pukes",
		"Pounces",
		"Tongues",
		"Chokes",
		"EnemyScore",
		"Charges",
		"Spits",
		"Rides",
	};
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	In versus mode, it's difficult for a client to determine if they successfully finished a map
*				and didn't team wipe. Therefore, on a round_end event, we check how many alive survivors there are
*				and that will determine if the survivors finished or not. This returns the number of alive HUMAN survivors.
*/
static int GetAliveHumanSurvivorCnt( void )
{
	int aliveHumanSurvivor = 0;

	PlayerCollector survivors( TEAM_SURVIVOR, PlayerCollector::ALIVE );
	ForEachTerrorPlayer( survivors );

	for ( int i=0; i<survivors.m_playerVector.Count(); ++i )
	{
		C_TerrorPlayer *player = survivors.m_playerVector[i];
		if ( player && player->IsBot() == false && player->IsIncapacitated() == false )
		{
			++aliveHumanSurvivor;
		}
	}

	return aliveHumanSurvivor;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Determines if the user is signed into steam.
*/
static bool LoggedIntoSteam( void )
{

	return ( steamapicontext && steamapicontext->SteamUser() && steamapicontext->SteamFriends() && 
		steamapicontext->SteamMatchmaking() && steamapicontext->SteamUser()->BLoggedOn() );
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Reset the survivor versus stats
*/
void C_SurvivorVersusStats::Clear( void )
{
	for ( int k=0; k < L4D_VERSUS_STATS::SV_DATA_COUNT ; ++k )
	{
		m_Data[k] = 0;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Reset the zombie versus stats
*/
void C_ZombieVersusStats::Clear( void )
{
	for ( int k=0; k < L4D_VERSUS_STATS::ZV_DATA_COUNT ; ++k )
	{
		m_Data[k] = 0;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Reset the session vote stats
*/
void C_SessionVoteStats::Clear( void )
{
	for ( int k=0; k < L4D_SESSION_STATS::SESSION_VOTE_DATA_COUNT ; ++k )
	{
		m_Data[k] = 0;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Reset the session stats
*/
void C_SessionStats::Clear( void )
{
	for ( int k=0; k < L4D_SESSION_STATS::SESSION_STAT_DATA_COUNT ; ++k )
	{
		m_Data[k] = 0;
	}

	// Clear the vote data
	for ( int k=0; k < L4D_SESSION_STATS::SESSION_VOTE_ISSUE_COUNT ; ++k )
	{
		m_VoteData[k].Clear();

		// Store the vote issue ID
		m_VoteData[k].m_Data[0] = k;
	}

	// set to the default ID
	m_CurrentVoteID = L4D_SESSION_STATS::VOTE_UNKNOWN;

	m_MapStart[0] = NULL;
	m_MapEnd[0] = NULL;
	
	m_ConfigStats.Clear();

	m_bPlayesAsSurvivor = false;
	m_bPlayesAsInfected = false;
	m_SendData = false;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	To determine how many Steam friends are in the current game with the player. 
*/
void C_SessionStats::UpdateFriendCnt( void )
{
	// Get the number of steam friends in game
	int friendsInOurGame = 0;

	// Do we have access to the steam API?
	if ( LoggedIntoSteam() )
	{
		// Let's get our game info so we can use that to test if our friends are connected to the same game as us
		FriendGameInfo_t myGameInfo;
		steamapicontext->SteamFriends()->GetFriendGamePlayed( m_SteamID, &myGameInfo );
		CSteamID myLobby = steamapicontext->SteamMatchmaking()->GetLobbyOwner( myGameInfo.m_steamIDLobby );

		// This returns the number of friends that are playing a game
		int activeFriendCnt = steamapicontext->SteamFriends()->GetFriendCount( k_EFriendFlagImmediate );
		
		// Check each active friend's lobby ID to see if they are in our game
		for ( int h=0; h< activeFriendCnt ; ++h )
		{
			FriendGameInfo_t friendInfo;
			CSteamID friendID = steamapicontext->SteamFriends()->GetFriendByIndex( h, k_EFriendFlagImmediate );

			if ( steamapicontext->SteamFriends()->GetFriendGamePlayed( friendID, &friendInfo ) )
			{
				// Does our friend have a valid lobby ID?
				if ( friendInfo.m_gameID.IsValid() )
				{
					// Get our friend's lobby info
					CSteamID friendLobby = steamapicontext->SteamMatchmaking()->GetLobbyOwner( friendInfo.m_steamIDLobby );

					// Double check the validity of the friend lobby ID then check to see if they are in our game
					if ( friendLobby.IsValid() && myLobby == friendLobby )
					{
						++friendsInOurGame;
					}
				}
			}
		}
	}

	m_Data[L4D_SESSION_STATS::STEAM_FRIEND_CNT] = friendsInOurGame;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Determines if the local player is the lobby leader for the current game
*/
void C_SessionStats::UpdateIsLobbyLeader( void )
{
	if ( LoggedIntoSteam() )
	{
		// Lets get our game info and check to see if we are the lobby owner
		FriendGameInfo_t myGameInfo;
		steamapicontext->SteamFriends()->GetFriendGamePlayed( m_SteamID, &myGameInfo );
		CSteamID lobbyID = steamapicontext->SteamMatchmaking()->GetLobbyOwner( myGameInfo.m_steamIDLobby );

		// are we the lobby leader?
		if ( m_SteamID == lobbyID )
		{
			m_Data[L4D_SESSION_STATS::IS_LOBBY_LEADER] = true;
		}
	}
}

C_CL4DGameStats::C_CL4DGameStats() : m_DeathDataForBugs( 0, 0, CUtlBuffer::TEXT_BUFFER )
{
	m_TrackDeathDataForBugs = false;
	CleaSurvivorInfectedMapStats();
	ClearSessionStats();
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Creates the vote stat table entry and adds it to the base key value object
*/
void C_CL4DGameStats::AddVoteStatData( void )
{
	// There are multiple types of votes
	for ( int k=L4D_SESSION_STATS::VOTE_ISSUE_START; k < L4D_SESSION_STATS::SESSION_VOTE_ISSUE_COUNT ; ++k )
	{
		// For all the vote issue data
		KeyValues *pKVVote = new KeyValues( "L4D2VoteData" );
		for ( int j=0; j < L4D_SESSION_STATS::SESSION_VOTE_DATA_COUNT ; ++j )
		{
			pKVVote->SetInt( L4D_SESSION_STATS::SessionVoteDataTitle[ j ], m_SessionStats.m_VoteData[ k ].m_Data[ j ] );
		}
		pKVVote->SetInt( "TimeSubmitted", steamGameStats.GetTimeSinceEpoch() );	
		steamGameStats.AddStatsForUpload( pKVVote );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Creates the session stat table entry and adds it to the base key value object
*/
void C_CL4DGameStats::AddSessionStatData( void )
{
	KeyValues *pKVSession = new KeyValues( "L4D2SessionData" );

	// Get the difficulty
	m_SessionStats.m_Data[L4D_SESSION_STATS::DIFFICULTY] = GetDifficulty();

	// Add all the numeric session stats
	for ( int k=0; k < L4D_SESSION_STATS::SESSION_STAT_DATA_COUNT ; ++k )
	{
		pKVSession->SetInt( L4D_SESSION_STATS::SessionStatDataTitle[ k ], m_SessionStats.m_Data[ k ] );
	}

	// Add the string based session stats
	pKVSession->SetString( "MapStartID", m_SessionStats.m_MapStart );
	pKVSession->SetString( "MapEndID", m_SessionStats.m_MapEnd );
	pKVSession->SetInt( "TimeSubmitted", steamGameStats.GetTimeSinceEpoch() );	
	steamGameStats.AddStatsForUpload( pKVSession );
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Creates the survivor versus stat table entry and adds it to the base key value object
*/
void C_CL4DGameStats::AddSurvivorVersusStatData( void )
{
	GatherSurvivorVersusStats();

	// Create the table and add the stats
	KeyValues *SV_Data = new KeyValues( "L4D2SurvivorVersusData" );
	for ( int j=0; j < L4D_VERSUS_STATS::SV_DATA_COUNT ; ++j )
	{
		SV_Data->SetInt( L4D_VERSUS_STATS::SurvivorVersusDataTitle[ j ], m_SVStats.m_Data[ j ] );
	}
	SV_Data->SetString( "MapID", m_SessionStats.m_MapEnd );
	SV_Data->SetInt( "TimeSubmitted", steamGameStats.GetTimeSinceEpoch() );	
	steamGameStats.AddStatsForUpload( SV_Data );	
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Creates the zombie versus stat table entry and adds it to the base key value object
*/
void C_CL4DGameStats::AddZombieVersusStatData( void )
{
	GatherZombieVersusStats();

	// Create the table and add the stats
	KeyValues *ZV_Data = new KeyValues( "L4D2ZombieVersusData" );
	for ( int j=0; j < L4D_VERSUS_STATS::ZV_DATA_COUNT ; ++j )
	{
		ZV_Data->SetInt( L4D_VERSUS_STATS::ZombieVersusDataTitle[ j ], m_ZVStats.m_Data[ j ] );
	}
	ZV_Data->SetString( "MapID", m_SessionStats.m_MapEnd );
	ZV_Data->SetInt( "TimeSubmitted", steamGameStats.GetTimeSinceEpoch() );	
	steamGameStats.AddStatsForUpload( ZV_Data );
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Creates the config stat table entry and adds it to the base key value object
*/
void C_CL4DGameStats::AddConfigData( void )
{
	// Create the table and add the stats
	KeyValues *configData = new KeyValues( "L4D2ConfigData" );

	// sanity check 
	if ( m_SessionStats.m_ConfigStats.m_TextLanguage[0] != NULL )
	{
		configData->SetString( L4D_SESSION_STATS::ConfigDataTitle[0], m_SessionStats.m_ConfigStats.m_TextLanguage );
	}

	// sanity check 
	if ( m_SessionStats.m_ConfigStats.m_AudioLanguage[0] != NULL )
	{
		configData->SetString( L4D_SESSION_STATS::ConfigDataTitle[1], m_SessionStats.m_ConfigStats.m_AudioLanguage );
	}

	// sanity check 
	if ( m_SessionStats.m_ConfigStats.m_CountryCode[0] != NULL )
	{
		configData->SetString( L4D_SESSION_STATS::ConfigDataTitle[2], m_SessionStats.m_ConfigStats.m_CountryCode );
	}
	else
	{
		configData->SetString( L4D_SESSION_STATS::ConfigDataTitle[2], "00" );
	}

	for ( int j=L4D_SESSION_STATS::CONFIG_NUMERIC_DATA_START; j < L4D_SESSION_STATS::CONFIG_NUMERIC_DATA_END ; ++j )
	{
		configData->SetInt( L4D_SESSION_STATS::ConfigDataTitle[ j ], m_SessionStats.m_ConfigStats.m_Data[ j ] );
	}

	configData->SetInt( "TimeSubmitted", steamGameStats.GetTimeSinceEpoch() );	
	steamGameStats.AddStatsForUpload( configData );
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	To obtain the survivor versus stats that are tracked else where. This is primarily used
*				to get the remaining survivor stats before we switch to the infected side
*/
void C_CL4DGameStats::GatherSurvivorVersusStats( void )
{
	// Get some survivor stats
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( localPlayer )
	{
		// Lets get the number of pills, kits, molotovs and pipe bombs used this map
		m_SVStats.m_Data[L4D_VERSUS_STATS::SV_PILLS_USED] = localPlayer->GetCheckpointPillsUsed();
		m_SVStats.m_Data[L4D_VERSUS_STATS::SV_KITS_USED] = localPlayer->GetCheckpointMedkitsUsed();
		m_SVStats.m_Data[L4D_VERSUS_STATS::SV_MOLOTOV_USED] = localPlayer->GetCheckpointMolotovsUsed();
		m_SVStats.m_Data[L4D_VERSUS_STATS::SV_PIPEBOMB_USED] = localPlayer->GetCheckpointPipebombsUsed();
		m_SVStats.m_Data[L4D_VERSUS_STATS::SV_CHARACTER_ID] = localPlayer->GetCharacter();
		m_SVStats.m_Data[L4D_VERSUS_STATS::SV_INCAPS] = localPlayer->GetCheckpointIncaps();
		m_SVStats.m_Data[L4D_VERSUS_STATS::SV_DEATHS] = localPlayer->GetCheckpointDeaths();
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	To obtain the zombie versus stats that are tracked else where. This is primarily used
*				to get the remaining zombie stats before we switch to the survivor side
*/
void C_CL4DGameStats::GatherZombieVersusStats( void )
{
	// Get some zombie stats
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( localPlayer )
	{
		m_ZVStats.m_Data[L4D_VERSUS_STATS::ZV_MAX_DEAD_TIME] = localPlayer->GetMaxDeadDuration();
		m_ZVStats.m_Data[L4D_VERSUS_STATS::ZV_TOTAL_DEAD_TIME] = localPlayer->GetTotalDeadDuration();
		m_ZVStats.m_Data[L4D_VERSUS_STATS::ZV_SURVIVOR_DEATHS] = localPlayer->GetCheckpointPZKills();
		m_ZVStats.m_Data[L4D_VERSUS_STATS::ZV_DEATHS] = localPlayer->GetCheckpointDeaths();
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Determines if we have any unset session data. Depending on how we exit the game, we may 
*				have session data that we need to send, or we could have sent our data and one of the edge
*				cases will send session data at app shutdown, if this function returns true.
*/
bool C_CL4DGameStats::HaveUnsentSessionData( void )
{
	// If they have any play time accumulated, then we want their stats
	if ( 0 != m_SessionStats.m_Data[L4D_SESSION_STATS::TOTAL_PLAY_TIME] )
	{
		return true;
	}

	// It's possible to NOT have play time accumulated (quitting on starting map), but still have valid data
	// Check to see if they have ANY vote data. Vote data starts at 1 (0 is for the default bucket)
	for ( int k=L4D_SESSION_STATS::VOTE_ISSUE_START; k < L4D_SESSION_STATS::SESSION_VOTE_ISSUE_COUNT ; ++k )
	{
		for ( int j=0; j < L4D_SESSION_STATS::SESSION_VOTE_DATA_COUNT ; ++j )
		{
			// They have some valid vote data, so no need to continue further
			if ( m_SessionStats.m_VoteData[k].m_Data[L4D_SESSION_STATS::VOTES_TOTAL] )
			{
				return true;
			}
		}
	}

	// They have no valid vote data, nor any other session based data
	return false;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Gets all the initial spawn data, such as starting map name, checks for lobby leader status and steam friend count
*/
void C_CL4DGameStats::GetInitialSpawnData( void )
{
	// If we have already gotten this info, exit out. Checking the starting map name is sufficient
	if ( m_SessionStats.m_MapStart[0] != NULL )
	{
		return;
	}

	// Starting a new campaign, so clear out the Session stats
	ClearSessionStats();

	// Store recent game details since this is the first time we are spawning in this mission
	m_SteamStats.StoreRecentGameDetails();

	HOOK_MESSAGE( SteamWeaponStatData );

	// We are starting a game, so let's get our steam stats.
	m_SteamStats.RequestSteamStats();

	// Is the gamepad enabled?
	if ( in_joystick.GetInt() )
	{
		m_SessionStats.m_ConfigStats.m_Data[L4D_SESSION_STATS::CONFIG_ALLOW_GAMEPAD] = true;
	}


	// Lets get the steam language
	if ( engine && steamapicontext && steamapicontext->SteamApps() && steamapicontext->SteamUtils() )
	{
		// We want to track the country code to help with localization
		const char * countryCode = steamapicontext->SteamUtils()->GetIPCountry();
		if ( countryCode != NULL )
		{
			V_strncpy( m_SessionStats.m_ConfigStats.m_CountryCode, countryCode, ARRAYSIZE( m_SessionStats.m_ConfigStats.m_CountryCode ) );
		}

		engine->GetUILanguage( m_SessionStats.m_ConfigStats.m_TextLanguage, sizeof( m_SessionStats.m_ConfigStats.m_TextLanguage ) );
		
		// Have steam tell us which audio language we are using
		const char* audioLanguage = steamapicontext->SteamApps()->GetCurrentGameLanguage();
		if ( audioLanguage )
		{
			V_strncpy( m_SessionStats.m_ConfigStats.m_AudioLanguage, audioLanguage, ARRAYSIZE(m_SessionStats.m_ConfigStats.m_AudioLanguage) );
		}
		else
		{
			V_strncpy( m_SessionStats.m_ConfigStats.m_AudioLanguage, "unknown", ARRAYSIZE(m_SessionStats.m_ConfigStats.m_AudioLanguage) );
		}
	}
	else
	{
		V_strncpy( m_SessionStats.m_ConfigStats.m_AudioLanguage, "unknown", ARRAYSIZE(m_SessionStats.m_ConfigStats.m_AudioLanguage) );
		V_strncpy( m_SessionStats.m_ConfigStats.m_TextLanguage, "unknown", ARRAYSIZE(m_SessionStats.m_ConfigStats.m_TextLanguage) );
	}

	static ConVarRef m_pitch("m_pitch");
	static ConVarRef con_enable("con_enable");
	static ConVarRef closecaption("closecaption");
	static ConVarRef cl_colorblind("cl_colorblind");
	static ConVarRef voice_vox("voice_vox");
	
	//static ConVarRef ZombieWoundClientDisabled("ZombieWoundClientDisabled");
	extern ConVar ZombieWoundClientDisabled;

	// Now lets check if "reverse mouse" is enabled
	if ( m_pitch.IsValid() && m_pitch.GetFloat() < 0.0f )
	{
		m_SessionStats.m_ConfigStats.m_Data[L4D_SESSION_STATS::CONFIG_REVERSE_MOUSE] = true;
	}

	// Now lets check if "enable console" is enabled
	if ( con_enable.IsValid() && con_enable.GetBool() )
	{
		m_SessionStats.m_ConfigStats.m_Data[L4D_SESSION_STATS::CONFIG_ALLOW_CONSOLE] = true;
	}

	// Now lets get our caption value (0,1 or 2)
	if ( cl_colorblind.IsValid() )
	{
		m_SessionStats.m_ConfigStats.m_Data[L4D_SESSION_STATS::CONFIG_COLOR_BLIND] = cl_colorblind.GetInt();
	}

	// Now lets get our voice communication style
	if ( voice_vox.IsValid() )
	{
		m_SessionStats.m_ConfigStats.m_Data[L4D_SESSION_STATS::CONFIG_OPEN_MIC] = voice_vox.GetInt();
	}

	m_SessionStats.m_ConfigStats.m_Data[L4D_SESSION_STATS::COINFIG_LOW_VIOLENCE] = UTIL_IsLowViolence();
	m_SessionStats.m_ConfigStats.m_Data[L4D_SESSION_STATS::CONFIG_GORE_SETTING] = ZombieWoundClientDisabled.GetInt();


	// Get the starting map name
	if ( engine )
	{
		Q_FileBase( engine->GetLevelName(), m_SessionStats.m_MapStart, ARRAYSIZE( m_SessionStats.m_MapStart ) );

		// There's an edge case where not finishing the first map will prevent us from detecting a valid map end
		Q_FileBase( engine->GetLevelName(), m_SessionStats.m_MapEnd, ARRAYSIZE( m_SessionStats.m_MapEnd ) );
	}

	// Store off the local player's unique steam ID
	if ( LoggedIntoSteam() )
	{
		m_SessionStats.m_SteamID = steamapicontext->SteamUser()->GetSteamID();

		// If we have a valid steam ID, then lets determine if we are the lobby leader and how many friends we have in game
		if ( m_SessionStats.m_SteamID.IsValid() )
		{
			// Check to see if we are the lobby leader
			m_SessionStats.UpdateIsLobbyLeader();

			// Mike Ambinder said he only wanted to track the number of friends at start up.
			m_SessionStats.UpdateFriendCnt();
		}
	}

	// Get the game type
	if ( CTerrorGameRules::IsCoopMode() )
	{
		m_SessionStats.m_Data[L4D_SESSION_STATS::GAME_TYPE] = L4D_SESSION_STATS::GAMEMODE_SP;

		if ( g_pMatchFramework )
		{
			if ( IMatchSession *pIMatchSession = g_pMatchFramework->GetMatchSession() )
			{
				// The only difference between single player and coop is network access...
				if ( !Q_stricmp( pIMatchSession->GetSessionSettings()->GetString( "system/network" ), "LIVE" ) )
				{
					m_SessionStats.m_Data[L4D_SESSION_STATS::GAME_TYPE] = L4D_SESSION_STATS::GAMEMODE_COOP;
				}
			}
		}	
	}
	else if ( CTerrorGameRules::IsVersusMode() )
	{
		m_SessionStats.m_Data[L4D_SESSION_STATS::GAME_TYPE] = L4D_SESSION_STATS::GAMEMODE_VERSUS;
	}
	else if ( CTerrorGameRules::IsSurvivalMode() )
	{
		m_SessionStats.m_Data[L4D_SESSION_STATS::GAME_TYPE] = L4D_SESSION_STATS::GAMEMODE_SURVIVAL;
	}
	else if ( CTerrorGameRules::IsScavengeMode() )
	{
		m_SessionStats.m_Data[L4D_SESSION_STATS::GAME_TYPE] = L4D_SESSION_STATS::GAMEMODE_SCAVENGE;
	}
	else if ( CTerrorGameRules::IsRealismMode() )
	{
		m_SessionStats.m_Data[L4D_SESSION_STATS::GAME_TYPE] = L4D_SESSION_STATS::GAMEMODE_REALISM;
	}

	// If the game mode is not one of the base game modes, then we are in a mutation mode.
	extern ConVar mp_gamemode;
	const char *pzGameMode = mp_gamemode.GetString();
	if ( pzGameMode )
	{
		if ( FStrEq( "mutation12", pzGameMode ) )
		{
			m_SessionStats.m_Data[L4D_SESSION_STATS::GAME_TYPE] = L4D_SESSION_STATS::GAMEMODE_RV;
		}
		else if ( !( FStrEq( "coop", pzGameMode ) ||
			FStrEq( "realism", pzGameMode ) ||
			FStrEq( "survival", pzGameMode ) ||
			FStrEq( "versus", pzGameMode ) ||
			FStrEq( "teamversus", pzGameMode ) ||
			FStrEq( "scavenge", pzGameMode ) ||
			FStrEq( "teamscavenge", pzGameMode )) )
		{
			m_SessionStats.m_Data[L4D_SESSION_STATS::GAME_TYPE] = L4D_SESSION_STATS::GAMEMODE_MUTATION;
		}
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Uploads session bases user stats to their steam profile
*/
void C_CL4DGameStats::UploadSteamUserStats( void )
{
	if ( !LoggedIntoSteam() )
	{
		DevMsg( "Not logged into steam\n" );
		return;
	}

	// If they played in Versus/Scavenge, then they must play on both sides
	if ( CTerrorGameRules::HasPlayerControlledZombies() && (!m_SessionStats.m_bPlayesAsInfected || !m_SessionStats.m_bPlayesAsSurvivor) )
	{
		// erase this game's stats since we aren't going to use them
		m_SteamStats.Clear();
		return;
	}

	// Lets make sure they played the game long enough to consider it valid
	if ( m_SessionStats.m_Data[L4D_SESSION_STATS::TOTAL_PLAY_TIME] < 120 )
	{
		// erase this game's stats since we aren't going to use them
		m_SteamStats.Clear();
		return;
	}

	// Only works for player slot 0!!!
	HACK_GETLOCALPLAYER_GUARD( "C_CL4DGameStats::UploadSteamUserStats" );

	// Time to get the misc steam stats that we did NOT get game events for
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( localPlayer )
	{
		m_SteamStats.IncGamePlayTime( m_SessionStats.m_Data[L4D_SESSION_STATS::TOTAL_PLAY_TIME] );

		// Survival mode tracks it's games played and character played differently (uses survival_round_start event) since it automatically restarts the map
		if ( !CTerrorGameRules::IsSurvivalMode() )
		{
			m_SteamStats.IncCharacterPlayed( localPlayer->GetCharacter() );	
		}

		// This call actually writes the new stat values
		m_SteamStats.UploadStats();
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Session stats need to be manually reset at the end of a session. By default, clients
*				reset all their stats on a per map basis
*/
void C_CL4DGameStats::SendSurvivorInfectedMapStats( void )
{
	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		AddSurvivorVersusStatData();
		AddZombieVersusStatData();

		// Clear all map based stats
		CleaSurvivorInfectedMapStats();
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Used to track if we won a round in Scavenge mode. There's two different paths that need to check
*				this. Round flips, but when on the final round, it's in match end.
*/
void C_CL4DGameStats::UpdateScavengeRoundStats( void )
{
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

	if ( !localPlayer || !TerrorGameRules() )
		return;

	int iScavengeMapIndex = m_SteamStats.GetScavengeMapIndex();
				
	// Get the team scores and determine if we won/lost/tied
	int iYourTeam = TerrorPlayerResource()->GetTeam( GetLocalPlayerIndex() );
	int iEnemyTeam = (iYourTeam == TEAM_SURVIVOR) ? TEAM_ZOMBIE : TEAM_SURVIVOR;

	int myScore = TerrorGameRules()->GetScavengeTeamScore( iYourTeam );
	m_SteamStats.m_TempStats[L4D_STEAM_STATS::SCAVENGE_TEMP_SCORE] += myScore;
	if( myScore > m_SteamStats.m_ScavengeStats[iScavengeMapIndex][L4D_STEAM_STATS::SCAVENGE_HIGHEST_ROUND_SCORE] )
	{
		m_SteamStats.m_ScavengeStats[iScavengeMapIndex][L4D_STEAM_STATS::SCAVENGE_HIGHEST_ROUND_SCORE] = myScore;
	}
	int enemyScore = TerrorGameRules()->GetScavengeTeamScore( iEnemyTeam );

	int maxPossiblePoints = TerrorGameRules()->GetScavengeItemsGoal();

	
	// Did we score all possible points?
	if ( myScore == maxPossiblePoints )
	{
		++m_SteamStats.m_ScavengeStats[iScavengeMapIndex][L4D_STEAM_STATS::SCAVENGE_PERFECT_GAMES];
	}

	if ( myScore == enemyScore )
	{
		// check the times and bump scores accordingly
		int myTime = TerrorGameRules()->GetRoundDuration( iYourTeam );
		int enemyTime = TerrorGameRules()->GetRoundDuration( iEnemyTeam );
		
		int scoreAdjuster = (myScore==0) ? -1 : 1;
		
		// The team that scores quicker gets the point IF we scored ANY points
		if ( myTime < enemyTime )
		{
			myScore += scoreAdjuster;
		}
		else
		{
			myScore -= scoreAdjuster;
		}
	}
	
	// Did we win or lost that round?
	if ( myScore > enemyScore )
	{
		++m_SteamStats.m_ScavengeStats[iScavengeMapIndex][L4D_STEAM_STATS::SCAVENGE_ROUNDS_WON];
	}
	else
	{
		++m_SteamStats.m_ScavengeStats[iScavengeMapIndex][L4D_STEAM_STATS::SCAVENGE_ROUNDS_LOST];
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Session stats need to be manually reset at the end of a session. By default, clients
*				reset all their stats on a per map basis
*/
void C_CL4DGameStats::ClearSessionStats( void )
{
	m_SessionStats.Clear();
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Called at the beginning of every map
*				
*/
void C_CL4DGameStats::Event_LevelInit( void )
{

	GetInitialSpawnData();

	// Reset the weapon timer
	m_WeaponStatTimer.Reset();

	if ( engine )
	{
		// Every new map is possibly our last, so grab the map name here so that we don't have to deal with all the edge cases of exiting a game (restart, return to lobby, type 'quit' on console, etc...)
		Q_FileBase( engine->GetLevelName(), m_SessionStats.m_MapEnd, ARRAYSIZE( m_SessionStats.m_MapEnd ) );
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Called at the end of every map. Used to determine if we have any valid data to send.
*				
*/
void C_CL4DGameStats::Event_LevelShutdown( float flElapsed )
{
	// Wipe the death data used when submitting bugs on map transition
	m_DeathDataForBugs.Clear();

	// If we are connected to SteamBeta we always want our stats
	if ( steamapicontext && steamapicontext->SteamUtils() && (steamapicontext->SteamUtils()->GetConnectedUniverse() == k_EUniverseBeta) )
	{
		m_bValidData = true;
	}

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( 0 );
	if ( localPlayer )
	{
		m_SteamStats.IncZombiesKilled( localPlayer->GetCheckpointZombieKillsByType(NUM_ZOMBIE_CLASSES) );
		m_SteamStats.IncReviveOther( localPlayer->GetCheckpointReviveOtherCount() );
		m_SteamStats.IncPounceAttacks( localPlayer->GetCheckpointPZPounces() );
		m_SteamStats.IncChokeAttacks( localPlayer->GetCheckpointPZPulled() );
		m_SteamStats.IncPukeAttacks( localPlayer->GetCheckpointPZVomited() + localPlayer->GetCheckpointPZBombed() );
		m_SteamStats.IncRockThrowAttacks( localPlayer->GetCheckpointPZTankThrows() );

		// New L4D2 stats
		m_SteamStats.IncChargeAttacks( localPlayer->GetCheckpointNumberOfChargeVictims() );
	}

	// If we just finished a finale map while in versus mode, lets determine who won.
	if ( TerrorPlayerResource() && CTerrorGameRules::IsVersusMode() &&
		 CTerrorGameRules::IsMissionFinalMap() )
	{
		m_SteamStats.UpdateVersusGameWin();
	}

	m_SessionStats.m_Data[L4D_SESSION_STATS::TOTAL_PLAY_TIME] += int(flElapsed);

	// Are we bypassing the checks to see if we have valid game play?
	static ConVarRef l4d_stats_nogameplaycheck( "l4d_stats_nogameplaycheck" );
	if ( l4d_stats_nogameplaycheck.IsValid() )
	{
		m_bValidData |= l4d_stats_nogameplaycheck.GetBool();
	}

	if ( m_SessionStats.m_Data[L4D_SESSION_STATS::TOTAL_PLAY_TIME] >= (1.5 * 60) )
	{
		// if this looks like real game play, add it to stats
		m_bValidData = true;
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Clear any member variables. Called at every map transition, so only clear data
*				that you want reset every map (the vote and Session data are session based, so they 
*				don't get cleared every map transition).
*				
*/
void C_CL4DGameStats::CleaSurvivorInfectedMapStats( void )
{
	m_bValidData = true;
	m_SVStats.Clear();
	m_ZVStats.Clear();
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Called at map transition. Determine if any data to send and if so, what data. This
*				is for SPECIFIC client data. All base client data MUST go in gamestats.cpp.
*				
*/
bool C_CL4DGameStats::AddDataForSend( KeyValues *pKV, StatSendType_t sendType )
{
	// If we haven't already raised the flag to end our session, lets check to see if we are about to end the session.
	if ( !m_SessionStats.m_SendData )
	{
		// If there's no next map, then we are done with our session.
		if ( CTerrorGameRules::IsVersusMode() || CTerrorGameRules::IsCoopMode() || CTerrorGameRules::IsRealismMode() )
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
						m_SessionStats.m_SendData = true;
						steamGameStats.SetExitStatus( k_EGameStatsExitFinishedMission );
					}
				}
			}
		}

		if ( !m_SessionStats.m_SendData)
		{
			// This checks for the case when the user clicks the "Return to Main Menu" button. VERY IMPORTANT CHECK!!! 
			char nextMap[MAX_PATH+1]="";
			Q_FileBase( engine->GetLevelName(), nextMap, ARRAYSIZE( nextMap ) );
			if ( !nextMap[0] )
			{
				m_SessionStats.m_SendData = true;
				steamGameStats.SetExitStatus( k_EGameStatsExitReturnToMainMenu );
			}
		}
	}

	// We want to track certain Session stats that send data differently than normal clients.
	// First check to see if we want this client's Session stat data, then perform the logic
	// to see if we are finishing a finale or exiting the game.
	// Clients need to submit their Session stats after finishing a finale,returning to lobby or returning to main menu
	if ( (sendType == STATSEND_LEVELSHUTDOWN && m_SessionStats.m_SendData) || (sendType == STATSEND_APPSHUTDOWN && HaveUnsentSessionData()) )
	{
		// Lets upload the session based steam stats
		UploadSteamUserStats();
		
		AddVoteStatData();
		AddSessionStatData();
		AddConfigData();
		ClearSessionStats();

		// This is the end of our current "session" so signal the steamworks game stats to send its data
		steamGameStats.SendSessionStats();
	}

	return true;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Hook into any events that we want to take action on and initialize the hook for the
*				base game stats. The base game stats takes care of calling the AddDataForSend, Clear,
*				Event_LevelInit and Event_LevelShutdown functions.
*				
*				NOTE: IF THIS FUNCTION RETURNS FALSE, THE GAME WILL NOT RUN!!!!!!!!!!!!!......
*/
bool C_CL4DGameStats::Init( void )
{

	// Client side stats are disabled on the 360
#ifndef _X360	

	// Make sure that the arrays are equal size so we can index without fear
	COMPILE_TIME_ASSERT( ARRAYSIZE(L4D_SESSION_STATS::SessionStatDataTitle) == L4D_SESSION_STATS::SESSION_STAT_DATA_COUNT );
	COMPILE_TIME_ASSERT( ARRAYSIZE(L4D_SESSION_STATS::SessionVoteDataTitle) == L4D_SESSION_STATS::SESSION_VOTE_DATA_COUNT );
	COMPILE_TIME_ASSERT( ARRAYSIZE(L4D_VERSUS_STATS::SurvivorVersusDataTitle) == L4D_VERSUS_STATS::SV_DATA_COUNT );
	COMPILE_TIME_ASSERT( ARRAYSIZE(L4D_VERSUS_STATS::ZombieVersusDataTitle) == L4D_VERSUS_STATS::ZV_DATA_COUNT );
	COMPILE_TIME_ASSERT( ARRAYSIZE(L4D_SESSION_STATS::ConfigDataTitle) == L4D_SESSION_STATS::CONFIG_DATA_COUNT );
	
	
	// Can't return false from this function...
	if ( !LoggedIntoSteam() )
	{
		return true;
	}

	gamestats = this;

	m_SessionStats.Clear();

	ListenForGameEvent( "finale_win" );
	ListenForGameEvent( "finale_vehicle_leaving" );
	

	ListenForGameEvent( "achievement_earned" );
	ListenForGameEvent( "ghost_spawn_time" );
	
	ListenForGameEvent( "player_hurt_concise" );
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "player_death" );

	ListenForGameEvent( "vote_cast_no" );
	ListenForGameEvent( "vote_cast_yes" );
	ListenForGameEvent( "vote_failed" );
	ListenForGameEvent( "vote_passed" );
	ListenForGameEvent( "vote_started" );

	ListenForGameEvent( "tongue_grab" );
	ListenForGameEvent( "lunge_pounce" );
	ListenForGameEvent( "player_now_it" );
	ListenForGameEvent( "choke_start" );

	ListenForGameEvent( "heal_success" );
	ListenForGameEvent( "tank_spawn" );

	ListenForGameEvent( "weapon_given" );
	
	ListenForGameEvent( "defibrillator_used" );
	ListenForGameEvent( "gas_can_forced_drop" );
	ListenForGameEvent( "gascan_pour_completed" );
	ListenForGameEvent( "jockey_ride" );
	ListenForGameEvent( "entered_spit" );

	ListenForGameEvent( "scavenge_round_start" );
	ListenForGameEvent( "scavenge_round_finished" );
	ListenForGameEvent( "scavenge_match_finished" );

	ListenForGameEvent( "survival_round_start" );
	ListenForGameEvent( "adrenaline_used" );
	ListenForGameEvent( "pills_used" );
	ListenForGameEvent( "scavenge_gas_can_destroyed" );
	ListenForGameEvent( "difficulty_changed" );
	ListenForGameEvent( "player_first_spawn" );

	// Used to know when we should accept our weapon stats
	ListenForGameEvent( "round_end" );

	// Used to track the zombie spawn data
	ListenForGameEvent( "player_spawn" );
	ListenForGameEvent( "gascan_pour_interrupted" );

	// used to track PZ attacks
	ListenForGameEvent( "jockey_ride" );
	ListenForGameEvent( "charger_charge_start" );
	ListenForGameEvent( "spit_burst" );
	
#endif
	return true;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	This is where we catch the game events and take action on them.
*				
*/
void C_CL4DGameStats::FireGameEvent( IGameEvent * event )
{
	if ( !event )
	{
		return;
	}

	if ( engine->IsPlayingDemo() )
		return;

	const char *pEventName = event->GetName();
	
	if ( FStrEq( "player_hurt_concise", pEventName ) )
	{
		int victimID = event->GetInt( "userid" );
		int attackID = event->GetInt( "attackerentid" );
		int damage = event->GetInt( "dmg_health" );

		// Don't care about world damage or bot FF (bot FF does no damage)
		if ( attackID == 0 || damage == 0 )
		{
			return;
		}

		// Need to get the attacker by the entity ID
		C_TerrorPlayer *attacker = ToTerrorPlayer( C_BaseEntity::Instance( event->GetInt( "attackerentid" ) ) );
		
		if ( attacker && attacker->IsOnASurvivorTeam() )
		{
			C_TerrorPlayer *victim = (C_TerrorPlayer *)UTIL_PlayerByUserId( victimID );
			if ( victim && victim->IsOnASurvivorTeam() )
			{
				// Need to check to see if victim is the local player
				C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
				if ( localPlayer == victim )
				{
					// we have a friendly fire damage where WE got hit
					++m_SessionStats.m_Data[L4D_SESSION_STATS::FF_TAKEN];
				}
				else if ( localPlayer == attacker )
				{
					// We have just injured a fellow survivor...tsk
					m_SteamStats.IncFFDamageGiven( damage );
				}
			}
		}
	}
	else if ( FStrEq( "player_incapacitated", pEventName ) )
	{
		// if we aren't in versus/scavenge mode, clients don't need to do anything with this event
		if ( !CTerrorGameRules::HasPlayerControlledZombies() )
		{
			return;
		}

		// If there is no local player, or if the local player is a survivor we don't care (we want to track the number of survivor incaps, by a zombie
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( !localPlayer || (localPlayer && localPlayer->GetTeamNumber() == TEAM_SURVIVOR ) )
		{
			return;
		}

		// we are the zombie that just incapped a survivor
		if ( event->GetInt( "attacker" ) == localPlayer->GetUserID() )
		{
			++m_ZVStats.m_Data[L4D_VERSUS_STATS::ZV_SURVIVOR_INCAPS];
		}

	}
	else if ( FStrEq( "player_death", pEventName ) )
	{
		C_TerrorPlayer *victim = (C_TerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if ( m_TrackDeathDataForBugs && victim )
		{
			Vector vecPos = victim->GetAbsOrigin();
			m_DeathDataForBugs.Printf( "%s\tsetpos %4.2f %4.2f %4.2f\n", victim->GetCharacterDisplayName(), vecPos.x, vecPos.y, vecPos.z );
		}

		// Reset the death data on a team wipe.
		if ( 0 == GetAliveHumanSurvivorCnt() )
		{
			m_DeathDataForBugs.Clear();
		}

		// if we aren't in versus/scavenge mode, clients don't need to do anything with this event
		if ( !CTerrorGameRules::HasPlayerControlledZombies() )
		{
			return;
		}

		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( !localPlayer )
		{
			return;
		}

		// If we are not the attacker, we don't do anything (this applies to both teams)
		C_TerrorPlayer *attacker = (C_TerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		

		if ( localPlayer == victim && localPlayer->GetTeamNumber() == TEAM_ZOMBIE )
		{
			// We need to update our previous life score right before we spawn, because as a boomer or smoker, we can cause damage after our death
			m_SteamStats.SetCurrentZombieType();
			m_SteamStats.UpdateLastLifeZombieScore();
			m_SteamStats.IncSpecZombieSpawn( 1 );
			m_SteamStats.ZombiePlayerDeath();
		}

		// We didn't kill this player, so don't do anything
		if ( localPlayer != attacker || victim == NULL )
		{
			return;
		}

		// On versus game team switches, the player kills themselves...in order to change sides
		if ( localPlayer == victim )
		{
			return;
		}

		if ( localPlayer->GetTeamNumber() == TEAM_SURVIVOR && victim->GetTeamNumber() == TEAM_ZOMBIE )
		{
			// We have killed a human zombie :)
			++m_SVStats.m_Data[L4D_VERSUS_STATS::SV_SPECIAL_KILLED];
		}
	}	
	else if ( FStrEq( "finale_vehicle_leaving", pEventName ) )
	{
		// If we are a survivor and we get this message, lets increment some finale finished stats.
		// We need to check to see if we are a survivor, because in versus mode, we get this event
		// when we are zombies and the survivors finish. In that case, we don't want to do anything.
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( localPlayer && localPlayer->GetTeamNumber() == TEAM_SURVIVOR )
		{
			// We just beat the finale, but lets check that we actually had surviving players
			if ( GetAliveHumanSurvivorCnt() > 0 )
			{
				m_SessionStats.m_Data[L4D_SESSION_STATS::FINALE_FINISHED] = true;
			}

			m_SteamStats.IncFinaleFinished( CTerrorGameRules::IsVersusMode() );
		}
	}
	else if ( FStrEq( "vote_cast_no", pEventName ) )
	{
		// Make sure that we only count the local user's vote
		if ( GetLocalPlayerIndex() == event->GetInt( "entityid" ) )
		{
			++m_SessionStats.m_VoteData[m_SessionStats.m_CurrentVoteID].m_Data[L4D_SESSION_STATS::VOTES_NO];
		}
	}
	else if ( FStrEq( "vote_cast_yes", pEventName ) )
	{
		// Make sure that we only count the local user's vote
		if ( GetLocalPlayerIndex() == event->GetInt( "entityid" ) )
		{
			++m_SessionStats.m_VoteData[m_SessionStats.m_CurrentVoteID].m_Data[L4D_SESSION_STATS::VOTES_YES];
		}
	}
	else if ( FStrEq( "vote_failed", pEventName ) )
	{
		++m_SessionStats.m_VoteData[m_SessionStats.m_CurrentVoteID].m_Data[L4D_SESSION_STATS::VOTES_FAIL];

		// Clear out the current vote ID
		m_SessionStats.m_CurrentVoteID = L4D_SESSION_STATS::VOTE_UNKNOWN;
	}
	else if ( FStrEq( "vote_passed", pEventName ) )
	{
		++m_SessionStats.m_VoteData[m_SessionStats.m_CurrentVoteID].m_Data[L4D_SESSION_STATS::VOTES_PASS];

		// We are quitting this game session so we want to send our Session stats
		if ( m_SessionStats.m_CurrentVoteID == L4D_SESSION_STATS::VOTE_LOBBY_ISSUE )
		{
			steamGameStats.SetExitStatus( k_EGameStatsExitVoteReturnToLobby );
			m_SessionStats.m_SendData = true;
		}
		else if ( m_SessionStats.m_CurrentVoteID == L4D_SESSION_STATS::VOTE_CHANGE_CAMPAIGN )
		{
			steamGameStats.SetExitStatus( k_EGameStatsExitVoteChangeMission );
			m_SessionStats.m_SendData = true;
		}

		// Need to get the details of the vote and check to see if we are the player getting kicked
		const char *pszResult = event->GetString( "details", "" );

		// See what we just voted on
		if ( FStrEq( "#L4D_vote_passed_kick_player", pszResult ) )
		{
			// shouldn't be NULL, but you never know...
			if ( engine )
			{
				// The clients still get the username sent to them in the "vote_passed" event when kicking a player. The server
				// now uses the userID of the player instead of the name. This is a bug fix for players changing their name and 
				// avoiding a kick.

				// Get the steam name of the kicked player
				const char *pszParam1 = event->GetString( "param1", "" );

				// Did we just get kicked? Get our steam nickname and check
				player_info_t pi;
				engine->GetPlayerInfo( engine->GetLocalPlayer(), &pi );
				if ( FStrEq( pi.name, pszParam1 ) )
				{
					m_SessionStats.m_Data[L4D_SESSION_STATS::WAS_KICKED] = true;
					steamGameStats.SetExitStatus( k_EGameStatsExitVoteKicked );
					m_SessionStats.m_SendData = true;
				}
			}
		}

		// Clear out the current vote ID
		m_SessionStats.m_CurrentVoteID = L4D_SESSION_STATS::VOTE_UNKNOWN;
	}
	else if ( FStrEq( "vote_started", pEventName ) )
	{
		const char* currentVoteIssue = event->GetString( "issue", "" );

		if ( FStrEq( "#L4D_vote_kick_player", currentVoteIssue ) )
		{
			m_SessionStats.m_CurrentVoteID = L4D_SESSION_STATS::VOTE_KICK_ISSUE;
		}
		else if ( FStrEq( "#L4D_vote_change_difficulty", currentVoteIssue ) )
		{
			m_SessionStats.m_CurrentVoteID = L4D_SESSION_STATS::VOTE_DIFFICULTY_ISSUE;
		}
		else if ( FStrEq( "#L4D_vote_restart_game", currentVoteIssue ) )
		{
			m_SessionStats.m_CurrentVoteID = L4D_SESSION_STATS::VOTE_RESTART_ISSUE;
		}
		else if ( FStrEq( "#L4D_vote_return_to_lobby", currentVoteIssue ) )
		{
			m_SessionStats.m_CurrentVoteID = L4D_SESSION_STATS::VOTE_LOBBY_ISSUE;
		}
		else if ( FStrEq( "#L4D_vote_mission_change", currentVoteIssue ) )
		{
			m_SessionStats.m_CurrentVoteID = L4D_SESSION_STATS::VOTE_CHANGE_CAMPAIGN;
		}
		else if ( FStrEq( "#L4D_vote_alltalk_change", currentVoteIssue ) )
		{
			m_SessionStats.m_CurrentVoteID = L4D_SESSION_STATS::VOTE_ALL_TALK;
		}
		else if ( FStrEq( "#L4D_vote_versus_level_restart", currentVoteIssue ) )
		{
			m_SessionStats.m_CurrentVoteID = L4D_SESSION_STATS::VOTE_VERSUS_LEVEL_RESTART;
		}
		else
		{
			m_SessionStats.m_CurrentVoteID = L4D_SESSION_STATS::VOTE_UNKNOWN;
		}

		// increment the appropriate vote's total counter
		++m_SessionStats.m_VoteData[m_SessionStats.m_CurrentVoteID].m_Data[L4D_SESSION_STATS::VOTES_TOTAL];

		// check to see if the local player initiated the vote
		if ( GetLocalPlayerIndex() == event->GetInt( "initiator" ) )
		{
			++m_SessionStats.m_VoteData[m_SessionStats.m_CurrentVoteID].m_Data[L4D_SESSION_STATS::VOTES_INITIATED];
		}
		
	}
	else if ( FStrEq( "achievement_earned", pEventName ) )
	{
		// Check the entity index to make sure that we are the player that got the achievement
		if ( GetLocalPlayerIndex() == event->GetInt( "player" ) )
		{
			++m_SessionStats.m_Data[L4D_SESSION_STATS::ACHIEVEMENT_CNT];
		}
	}
	else if ( FStrEq( "round_end", pEventName ) )
	{
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

		if ( !localPlayer || !TerrorGameRules() )
			return;

		if ( CTerrorGameRules::HasPlayerControlledZombies() && localPlayer )
		{
			if ( localPlayer->GetTeamNumber() == TEAM_SURVIVOR )
			{
				// Get our score
				if ( CTerrorGameRules::IsVersusMode() )
				{
					m_SVStats.m_Data[L4D_VERSUS_STATS::SV_SCORE] = TerrorGameRules()->GetTeamScore( localPlayer->GetVersusTeam(), false );
				}
				else if ( CTerrorGameRules::IsScavengeMode() )
				{
					int iYourTeam = TerrorPlayerResource()->GetTeam( GetLocalPlayerIndex() );
					m_SVStats.m_Data[L4D_VERSUS_STATS::SV_SCORE] = TerrorGameRules()->GetScavengeTeamScore( iYourTeam );
				}

				// If we are on the survivor team and we have ANY alive human survivors, then we MUST have finished the map!
				if ( GetAliveHumanSurvivorCnt() )
				{
					m_SVStats.m_Data[L4D_VERSUS_STATS::SV_FINISHED_MAP] = true;
				}
			}
			else if ( localPlayer->GetTeamNumber() == TEAM_ZOMBIE )
			{
				// Get our enemy's score
				int enemyTeamID = (localPlayer->GetVersusTeam() == 1) ? 2 : 1;
				if ( CTerrorGameRules::IsVersusMode() )
				{
					m_ZVStats.m_Data[L4D_VERSUS_STATS::ZV_ENEMY_SCORE] = TerrorGameRules()->GetTeamScore( enemyTeamID, false );
				}
				else if ( CTerrorGameRules::IsScavengeMode() )
				{
					m_ZVStats.m_Data[L4D_VERSUS_STATS::ZV_ENEMY_SCORE] = TerrorGameRules()->GetScavengeTeamScore( enemyTeamID );
				}

				// If there are NO alive human survivors, then we MUST have defeated them!
				if ( 0 == GetAliveHumanSurvivorCnt() )
				{
					m_ZVStats.m_Data[L4D_VERSUS_STATS::ZV_WIPED_SURVIVORS] = true;
				}
			}
		}
		
		int iReason = event->GetInt( "reason" );
		// If we are in scavenge/versus mode at round_end, we need to update our versus stats and track our last life score
		if ( (iReason == SCENARIO_VERSUS_FLIP || iReason == SCENARIO_SCAVENGE_FLIP || iReason == SCENARIO_SCAVENGE_MATCH_FINISHED) 
			&& CTerrorGameRules::HasPlayerControlledZombies() && localPlayer && localPlayer->GetTeamNumber() == TEAM_ZOMBIE )
		{
			// This will update our play time as zombies
			if ( localPlayer->IsAlive() && !localPlayer->IsGhost() )
			{
				m_SteamStats.SetCurrentZombieType();
				m_SteamStats.UpdateLastLifeZombieScore();
				m_SteamStats.IncSpecZombieSpawn( 1 );
				m_SteamStats.ZombiePlayerDeath();
			}

			// We want to send the client survivor/infected map based stats every round end. In Scavenge mode, each "round" is considered a "map".
			// This is because the old stat system used map transitions to know when to send data, but with Scavenge mode we want them per round.
			if ( TerrorGameRules()->InSecondHalfOfRound() )
			{
				SendSurvivorInfectedMapStats();
			}
		}
	}	
	else if ( FStrEq( "tongue_grab", pEventName ) )
	{
		if ( CTerrorGameRules::HasPlayerControlledZombies() )
		{
			C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
			if ( localPlayer && localPlayer->GetUserID() == event->GetInt( "userid" ) )
			{
				++m_ZVStats.m_Data[L4D_VERSUS_STATS::ZV_TONGUES];
			}
		}
	}
	else if ( FStrEq( "lunge_pounce", pEventName ) )
	{
		if ( CTerrorGameRules::HasPlayerControlledZombies() )
		{
			C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
			if ( localPlayer && localPlayer->GetUserID() == event->GetInt( "userid" ) )
			{
				++m_ZVStats.m_Data[L4D_VERSUS_STATS::ZV_POUNCES];
			}
		}
	}
	else if ( FStrEq( "player_now_it", pEventName ) )
	{
		if ( CTerrorGameRules::HasPlayerControlledZombies() && event->GetBool( "by_boomer" ) )
		{
			C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
			if ( localPlayer && localPlayer->GetUserID() == event->GetInt( "attacker" ) )
			{
				++m_ZVStats.m_Data[L4D_VERSUS_STATS::ZV_PUKES];
			}
		}

	}
	else if ( FStrEq( "choke_start", pEventName ) )
	{
		if ( CTerrorGameRules::HasPlayerControlledZombies() )
		{
			C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
			if ( localPlayer && localPlayer->GetUserID() == event->GetInt( "userid" ) )
			{
				++m_ZVStats.m_Data[L4D_VERSUS_STATS::ZV_CHOKES];
			}
		}
	}
	else if ( FStrEq( "ghost_spawn_time", pEventName ) )
	{
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( localPlayer && localPlayer->GetUserID() == event->GetInt( "userid" ) )
		{
			m_ZVStats.m_Data[L4D_VERSUS_STATS::ZV_TOTAL_SPAWN_TIME] += event->GetInt( "spawntime" );
		}
	}
	else if ( FStrEq( "player_spawn", pEventName ) )
	{
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( CTerrorGameRules::HasPlayerControlledZombies() && localPlayer )
		{
			if ( !m_SessionStats.m_bPlayesAsInfected && localPlayer->GetTeamNumber() == TEAM_ZOMBIE )
			{
				m_SessionStats.m_bPlayesAsInfected = true;
			}
			else if ( !m_SessionStats.m_bPlayesAsSurvivor && localPlayer->GetTeamNumber() == TEAM_SURVIVOR )
			{
				m_SessionStats.m_bPlayesAsSurvivor = true;
				m_SteamStats.IncGamesPlayed();
			}
		}
	}
	else if ( FStrEq( "heal_success", pEventName ) )
	{
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( localPlayer )
		{
			
			C_TerrorPlayer *healer = (C_TerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
			C_TerrorPlayer *subject = (C_TerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "subject" ) );

			// We are healing another player
			if ( localPlayer == healer && localPlayer != subject )
			{
				m_SteamStats.IncKitsShared( 1 );
			}
			// We are healing ourselves
			else if ( localPlayer == healer && localPlayer == subject )
			{
				m_SteamStats.IncKitsUsed( 1 );
			}
		}
	}
	else if ( FStrEq( "tank_spawn", pEventName ) )
	{
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( localPlayer && localPlayer->GetUserID() == event->GetInt( "userid") && !localPlayer->IsGhost() )
		{
			// Since we can switch to a tank when having an alive zombie, we handle it a bit differently.
			m_SteamStats.SwitchingToTank();
		}
		else if ( localPlayer && localPlayer->IsA( ZOMBIE_TANK ) )
		{
			// we lost control of our tank
			m_SteamStats.SetCurrentZombieType();
			m_SteamStats.UpdateLastLifeZombieScore();
			m_SteamStats.IncSpecZombieSpawn( 1 );
			m_SteamStats.ZombiePlayerDeath();
		}
	}
	else if ( FStrEq( "weapon_given", pEventName ) )
	{
		int weaponID = event->GetInt( "weapon" );

		C_TerrorPlayer *giver = (C_TerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "giver" ) );
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

		if ( giver == localPlayer )
		{
			// Need to use CSWeaponID enum values here
			if ( WEAPON_PAIN_PILLS == weaponID )
			{
				// we just gave some pills to a player
				m_SteamStats.IncPillsGiven( 1 );
			}
			// Need to use CSWeaponID enum values here
			else if ( WEAPON_ADRENALINE == weaponID )
			{
				// we just gave some pills to a player
				m_SteamStats.IncAdrenalineGiven( 1 );
			}
		}
	}
	else if ( FStrEq( "defibrillator_used", pEventName ) )
	{
		C_TerrorPlayer *user = (C_TerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		C_TerrorPlayer *subject = (C_TerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "subject" ) );
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

		if ( user == localPlayer )
		{			
			m_SteamStats.IncDefibrillatorUsed( 1 );
		}
		else if ( subject == localPlayer )
		{		
			m_SteamStats.IncDefibrillated( 1 );
		}
	}
	else if ( FStrEq( "gas_can_forced_drop", pEventName ) )
	{
		if ( CTerrorGameRules::IsScavengeMode() )
		{
			C_TerrorPlayer *user = (C_TerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
			C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
			
			// Did we force a can drop?
			if ( user == localPlayer )
			{
				// Tracking our force gascan drops
				++m_SteamStats.m_ScavengeStats[m_SteamStats.GetScavengeMapIndex()][L4D_STEAM_STATS::SCAVENGE_FORCE_DROPS];
			}
		}
	}
	else if ( FStrEq( "gascan_pour_completed", pEventName ) )
	{
		if ( CTerrorGameRules::IsScavengeMode() )
		{
			C_TerrorPlayer *user = (C_TerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
			C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

			// Did our team pour a can?
			if ( user && localPlayer && user->GetTeamNumber() == localPlayer->GetTeamNumber() )
			{
				// Tracking our team points
				++m_SteamStats.m_ScavengeStats[m_SteamStats.GetScavengeMapIndex()][L4D_STEAM_STATS::SCAVENGE_POINTS_TOTAL];
			}
		}
	}
	else if ( FStrEq( "jockey_ride", pEventName ) )
	{
		C_TerrorPlayer *user = (C_TerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

		// Did we jockey a player?
		if ( user == localPlayer )
		{
			// Tracking our number of jocky rides
			m_SteamStats.IncJockeyAttacks( 1 );
		}
	}
	else if ( FStrEq( "entered_spit", pEventName ) )
	{
		C_TerrorPlayer *user = (C_TerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

		// Did a survivor enter our spit?
		if ( user != localPlayer && localPlayer && localPlayer->IsA( ZOMBIE_SPITTER ) )
		{
			// Tracking our number of successfully spits
			m_SteamStats.IncSpitAttacks( 1 );
		}
	}
	else if ( FStrEq( "scavenge_round_start", pEventName ) )
	{
		// Inc our rounds played
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( localPlayer && localPlayer->GetTeamNumber() == TEAM_SURVIVOR )
		{
			++m_SteamStats.m_ScavengeStats[m_SteamStats.GetScavengeMapIndex()][L4D_STEAM_STATS::SCAVENGE_ROUNDS_PLAYED];
		}
	}
	else if ( FStrEq( "scavenge_round_finished", pEventName ) )
	{
		UpdateScavengeRoundStats();

		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		// If we are a survivor then we want to get the map duration and our points
		if ( localPlayer && localPlayer->GetTeamNumber() == TEAM_SURVIVOR )
		{
			// We track how long all of the rounds take as a survivor
			m_SteamStats.m_ScavengeStats[m_SteamStats.GetScavengeMapIndex()][L4D_STEAM_STATS::SCAVENGE_TOTAL_TIME] += (int)TerrorGameRules()->GetRoundDuration( TEAM_SURVIVOR );
		}
	}
	else if ( FStrEq( "scavenge_match_finished", pEventName ) )
	{
		UpdateScavengeRoundStats();

		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( !localPlayer )
			return;

		int iScavengeMapIndex = m_SteamStats.GetScavengeMapIndex();
		int iYourTeam = TerrorPlayerResource()->GetTeam( GetLocalPlayerIndex() );
		

		int iMyTotalScore = m_SteamStats.m_TempStats[L4D_STEAM_STATS::SCAVENGE_TEMP_SCORE];

		if( iMyTotalScore > m_SteamStats.m_ScavengeStats[iScavengeMapIndex][L4D_STEAM_STATS::SCAVENGE_HIGHEST_MATCH_SCORE] )
		{
			m_SteamStats.m_ScavengeStats[iScavengeMapIndex][L4D_STEAM_STATS::SCAVENGE_HIGHEST_MATCH_SCORE] = iMyTotalScore;
		}	

		// we are done with this so reset it in case the players rematch
		m_SteamStats.m_TempStats[L4D_STEAM_STATS::SCAVENGE_TEMP_SCORE] = 0;


		// let's get our team number and see if it's the "winning" team.
		int iWinners = event->GetInt("winners");
		int iYourVersusTeam = TerrorGameRules()->GetVersusTeamFor( iYourTeam );
		if ( iWinners == iYourVersusTeam )
		{
			++m_SteamStats.m_ScavengeStats[iScavengeMapIndex][L4D_STEAM_STATS::SCAVENGE_MATCH_WON];
		}
		else
		{
			++m_SteamStats.m_ScavengeStats[iScavengeMapIndex][L4D_STEAM_STATS::SCAVENGE_MATCH_LOST];
		}
	}
	else if ( FStrEq( "survival_round_start", pEventName ) )
	{
		if ( CTerrorGameRules::IsSurvivalMode() )
		{
			// survival games automatically restart, so lets ONLY count games after the start the finale
			m_SteamStats.IncGamesPlayed();
			C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
			if ( localPlayer )
			{
				m_SteamStats.IncCharacterPlayed( localPlayer->GetCharacter() );
			}
		}
	}
	else if ( FStrEq( "adrenaline_used", pEventName ) )
	{
		C_TerrorPlayer *user = (C_TerrorPlayer *)UTIL_PlayerByUserId( event->GetInt("userid") );
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

		// Did we just use adrenaline?
		if ( user == localPlayer )
		{
			m_SteamStats.IncAdrenalineUsed( 1 );
		}
	}
	else if ( FStrEq( "pills_used", pEventName ) )
	{
		C_TerrorPlayer *user = (C_TerrorPlayer *)UTIL_PlayerByUserId( event->GetInt("subject") );
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

		// Did we just use pills?
		if ( user == localPlayer )
		{
			m_SteamStats.IncPillsUsed( 1 );
		}
	}
	else if ( FStrEq( "scavenge_gas_can_destroyed", pEventName ) )
	{
		C_TerrorPlayer *user = (C_TerrorPlayer *)UTIL_PlayerByUserId( event->GetInt("userid") );
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

		// Did we just destroy a gas can?
		if ( localPlayer && user == localPlayer && CTerrorGameRules::IsScavengeMode() )
		{
			int iScavengeMapIndex = m_SteamStats.GetScavengeMapIndex();
			// Which team are we on when we destroyed the gas can?
			if ( localPlayer->GetTeamNumber() == TEAM_SURVIVOR )
			{
				++m_SteamStats.m_ScavengeStats[iScavengeMapIndex][L4D_STEAM_STATS::SCAVENGE_GASCAN_DESTROYED_SURVIVOR];
			}
			else if ( localPlayer->GetTeamNumber() == TEAM_ZOMBIE )
			{
				++m_SteamStats.m_ScavengeStats[iScavengeMapIndex][L4D_STEAM_STATS::SCAVENGE_GASCAN_DESTROYED_INFECTED];
				if ( localPlayer->IsA( ZOMBIE_SPITTER ) )
				{
					// Tracking our number of cans destroyed as a spitter
					m_SteamStats.IncSpitAttacks( 1 );
				}
			}
		}
	}	
	else if ( FStrEq( "gascan_pour_interrupted", pEventName ) )
	{
		C_TerrorPlayer *user = (C_TerrorPlayer *)UTIL_PlayerByUserId( event->GetInt("userid") );
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

		// Did we interuppt a pour
		if ( user == localPlayer )
		{
			m_SteamStats.IncPourInterruptedScore( 1 );
		}
	}	
	else if ( FStrEq( "difficulty_changed", pEventName ) )
	{
		m_SteamStats.m_RecentStats[L4D_STEAM_STATS::RECENT_DIFFICULTY] = GetDifficulty();
	}
	else if ( FStrEq( "jockey_ride", pEventName ) )
	{
		if ( CTerrorGameRules::HasPlayerControlledZombies() )
		{
			C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
			if ( localPlayer && localPlayer->GetUserID() == event->GetInt( "userid" ) )
			{
				++m_ZVStats.m_Data[L4D_VERSUS_STATS::ZV_RIDES];
			}
		}
	}
	else if ( FStrEq( "charger_charge_start", pEventName ) )
	{
		if ( CTerrorGameRules::HasPlayerControlledZombies() )
		{
			C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
			if ( localPlayer && localPlayer->GetUserID() == event->GetInt( "userid" ) )
			{
				++m_ZVStats.m_Data[L4D_VERSUS_STATS::ZV_CHARGES];
			}
		}
	}
	else if ( FStrEq( "spit_burst", pEventName ) )
	{
		if ( CTerrorGameRules::HasPlayerControlledZombies() )
		{
			C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
			if ( localPlayer && localPlayer->GetUserID() == event->GetInt( "userid" ) )
			{
				++m_ZVStats.m_Data[L4D_VERSUS_STATS::ZV_SPITS];
			}
		}
	}
	else if ( FStrEq( "player_first_spawn", pEventName ) )
	{
		C_TerrorPlayer *user = (C_TerrorPlayer *)UTIL_PlayerByUserId( event->GetInt("userid") );
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

		// This gets called for all players, so filter us out
		if ( localPlayer && user == localPlayer )
		{
			// Survival mode tracks their games differently since the maps auto restart on end. Versus/Scavenge incrememt on their first survivor spawn
			if ( !CTerrorGameRules::IsSurvivalMode() && !CTerrorGameRules::HasPlayerControlledZombies())
			{
				m_SteamStats.IncGamesPlayed();			
			}
		}
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Reviving and protecting a player do not generate game events, so we use the HUDDisplayMSG
*				to parse out the data. 
*				
*/
void C_CL4DGameStats::ParseHUDDisplayMsg( int type, C_TerrorPlayer* attacker, C_TerrorPlayer* target )
{
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

	if ( !localPlayer )
	{
		return;
	}

	if ( type == L4D_AWARD_PROTECTED ) 
	{
		if ( localPlayer == attacker )
		{
			// We just protected a team mate
			m_SteamStats.IncProtectedTeam( 1 );
		}
		else if ( localPlayer == target )
		{
			m_SteamStats.IncWasProtected( 1 );
		}
	}
	else if ( type == L4D_AWARD_SAVED )
	{
		// This block will get hit when a player "Saves" another. For example, knocking the hunter off of the player generates this type of event.
		// Unfortunately, we only want "revives" not "revives + saves", so lets check to see if we are incapacitated.
		if ( localPlayer == target && localPlayer->IsIncapacitated() == true )
		{
			m_SteamStats.IncWasRevived( 1 );
		}
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Debug utility function to reset the user's steam stat data
*/
void C_CL4DGameStats::ResetSteamStats( void )
{
	m_SteamStats.ResetSteamStats();
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Debug utility function to write out the user's current steam stat data
*/
void C_CL4DGameStats::PrintSteamStats( void )
{
	m_SteamStats.PrintSteamStats();
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Tracks the successful vote rematches
*/
void C_CL4DGameStats::IncRematchTeamPassed( void )
{
	if ( CTerrorGameRules::IsVersusMode() )
	{
		++m_SteamStats.m_VoteRematchStats[L4D_STEAM_STATS::VOTE_REMATCH_TEAM_SUCCESS_VERSUS];
	}
	else if ( CTerrorGameRules::IsScavengeMode() )
	{
		++m_SteamStats.m_VoteRematchStats[L4D_STEAM_STATS::VOTE_REMATCH_TEAM_SUCCESS_SCAVENGE];
	}
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Tracks the failed vote rematches
*/
void C_CL4DGameStats::IncRematchTeamFailed( void )
{
	if ( CTerrorGameRules::IsVersusMode() )
	{
		++m_SteamStats.m_VoteRematchStats[L4D_STEAM_STATS::VOTE_REMATCH_TEAM_FAIL_VERSUS];
	}
	else if ( CTerrorGameRules::IsScavengeMode() )
	{
		++m_SteamStats.m_VoteRematchStats[L4D_STEAM_STATS::VOTE_REMATCH_TEAM_FAIL_SCAVENGE];
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Tracks the successful vote rematches
*/
void C_CL4DGameStats::IncRematchMyVotePassed( void )
{
	if ( CTerrorGameRules::IsVersusMode() )
	{
		++m_SteamStats.m_VoteRematchStats[L4D_STEAM_STATS::VOTE_REMATCH_MY_SUCCESS_VERSUS];
	}
	else if ( CTerrorGameRules::IsScavengeMode() )
	{
		++m_SteamStats.m_VoteRematchStats[L4D_STEAM_STATS::VOTE_REMATCH_MY_SUCCESS_SCAVENGE];
	}
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Tracks the failed vote rematches
*/
void C_CL4DGameStats::IncRematchMyVoteFailed( void )
{
	if ( CTerrorGameRules::IsVersusMode() )
	{
		++m_SteamStats.m_VoteRematchStats[L4D_STEAM_STATS::VOTE_REMATCH_MY_FAIL_VERSUS];
	}
	else if ( CTerrorGameRules::IsScavengeMode() )
	{
		++m_SteamStats.m_VoteRematchStats[L4D_STEAM_STATS::VOTE_REMATCH_MY_FAIL_SCAVENGE];
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Extracts the local players weapon stats. This data is sent from the server.
*/
void C_CL4DGameStats::SteamWeaponStatData( bf_read &msg )
{
	// The weapon stats are occassionally being duplicated on the wire, so let's avoid that.
	float elapsedTime = m_WeaponStatTimer.GetElapsedTime();
	if ( elapsedTime < 5.0f && elapsedTime >= 0.f )
	{
		return;
	}

	// Reset our timer
	m_WeaponStatTimer.Reset();

	C_SteamUserStats& stats = C_CL4D_GameStats.m_SteamStats;
	
	while ( msg.GetNumBytesLeft() )
	{
		int weaponID = msg.ReadByte();
		
		// Should never NOT be within range, but just to be safe
		if  ( weaponID < L4D_WEAPON_STATS::STAT_WEAPON_STAT_CNT && weaponID >= 0 )
		{
			stats.m_WeaponCategoryStats[L4D_STEAM_STATS::WPN_TOTAL_SHOTS][weaponID] += msg.ReadByte();
			stats.m_WeaponCategoryStats[L4D_STEAM_STATS::WPN_HITS][weaponID]  += msg.ReadByte();
			stats.m_WeaponCategoryStats[L4D_STEAM_STATS::WPN_HEAD_SHOTS][weaponID] += msg.ReadByte();
			stats.m_WeaponCategoryStats[L4D_STEAM_STATS::WPN_KILLS][weaponID] += msg.ReadByte();
			stats.m_WeaponCategoryStats[L4D_STEAM_STATS::WPN_DAMAGE][weaponID] += msg.ReadByte();
		}
	}

	// Are we overriding the validity check?
	static ConVarRef l4d_stats_nogameplaycheck( "l4d_stats_nogameplaycheck" );
	
	// If cheats are enabled, we dont want the stats
	if ( ( NULL != sv_cheats && false == sv_cheats->GetBool() ) || (l4d_stats_nogameplaycheck.IsValid() && l4d_stats_nogameplaycheck.GetBool()) )
	{
		// upload the weapon stats
		stats.UploadWeaponStats();
	}
}
