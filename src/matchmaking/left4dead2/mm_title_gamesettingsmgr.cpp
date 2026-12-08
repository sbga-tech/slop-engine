//===== Copyright © 1996-2009, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
//===========================================================================//

#include "mm_title.h"
#include "mm_title_richpresence.h"
#include "left4dead2.spa.h"
#include "matchext_l4d.h"

#include "vstdlib/random.h"
#include "checksum_crc.h"
#include "fmtstr.h"

#include <locale>
#include <cctype>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


ConVar mm_matchmaking_version( "mm_matchmaking_version", "10" );
ConVar mm_matchmaking_dlcsquery( "mm_matchmaking_dlcsquery", "2" );

class CMatchTitleGameSettingsMgr : public IMatchTitleGameSettingsMgr
{
public:
	// Extends server game details
	virtual void ExtendServerDetails( KeyValues *pDetails, KeyValues *pRequest );

	// Adds the essential part of game details to be broadcast
	virtual void ExtendLobbyDetailsTemplate( KeyValues *pDetails, char const *szReason, KeyValues *pFullSettings );

	// Extends game settings update packet for lobby transition,
	// either due to a migration or due to an endgame condition
	virtual void ExtendGameSettingsForLobbyTransition( KeyValues *pSettings, KeyValues *pSettingsUpdate, bool bEndGame );

	// Adds data for datacenter reporting
	virtual void ExtendDatacenterReport( KeyValues *pReportMsg, char const *szReason );

	// Rolls up game details for matches grouping
	virtual KeyValues * RollupGameDetails( KeyValues *pDetails, KeyValues *pRollup, KeyValues *pQuery );


	// Defines session search keys for matchmaking
	virtual KeyValues * DefineSessionSearchKeys( KeyValues *pSettings );

	// Defines dedicated server search key
	virtual KeyValues * DefineDedicatedSearchKeys( KeyValues *pSettings, bool bNeedOfficialServer, int nSearchPass );


	// Initializes full game settings from potentially abbreviated game settings
	virtual void InitializeGameSettings( KeyValues *pSettings, char const *szReason );

	// Sets the bspname key given a mapgroup
	virtual void SetBspnameFromMapgroup( KeyValues *pSettings );

	// Extends game settings update packet before it gets merged with
	// session settings and networked to remote clients
	virtual void ExtendGameSettingsUpdateKeys( KeyValues *pSettings, KeyValues *pUpdateDeleteKeys );

	// Update a team session to be a game session by filling in map name, updating number of slots etc
	virtual KeyValues * ExtendTeamLobbyToGame( KeyValues *pSettings );

	// Prepares system for session creation
	virtual KeyValues * PrepareForSessionCreate( KeyValues *pSettings );


	// Executes the command on the session settings, this function on host
	// is allowed to modify Members/Game subkeys and has to fill in modified players KeyValues
	// When running on a remote client "ppPlayersUpdated" is NULL and players cannot
	// be modified
	virtual void ExecuteCommand( KeyValues *pCommand, KeyValues *pSessionSystemData, KeyValues *pSettings, KeyValues **ppPlayersUpdated );

	// Prepares the lobby for game or adjust settings of new players who
	// join a game in progress, this function is allowed to modify
	// Members/Game subkeys and has to fill in modified players KeyValues
	virtual void PrepareLobbyForGame( KeyValues *pSettings, KeyValues **ppPlayersUpdated );

	// Prepares the host team lobby for game adjusting the game settings
	// this function is allowed to prepare modification package to update
	// Game subkeys.
	// Returns the update/delete package to be applied to session settings
	// and pushed to dependent two sesssion of the two teams.
	virtual KeyValues * PrepareTeamLinkForGame( KeyValues *pSettingsLocal, KeyValues *pSettingsRemote );

	// Prepares the client lobby for migration
	// Returns NULL if migration should proceed normally
	virtual KeyValues * PrepareClientLobbyForMigration( KeyValues *pSettingsLocal, KeyValues *pMigrationInfo );

	// Prepares the session for server disconnect
	// Returns NULL to allow default flow
	virtual KeyValues * PrepareClientLobbyForGameDisconnect( KeyValues *pSettingsLocal, KeyValues *pDisconnectInfo );

	// Validates if client profile can set a stat or get awarded an achievement
	virtual bool AllowClientProfileUpdate( KeyValues *kvUpdate );

	// Retrieves the indexed formula from the match system settings file
	virtual char const * GetFormulaAverage( int index );

	// Called by the client to notify matchmaking that it should update matchmaking properties based
	// on player distribution among the teams.
	virtual void UpdateTeamProperties( KeyValues *pCurrentSettings, KeyValues *pTeamProperties );
};

CMatchTitleGameSettingsMgr g_MatchTitleGameSettingsMgr;
IMatchTitleGameSettingsMgr *g_pIMatchTitleGameSettingsMgr = &g_MatchTitleGameSettingsMgr;


//
// Mission information block
//

// Transfer mission info keys from mission manifest into key values
static void TransferMissionInformationToInfo( char const *szMissionName, KeyValues *pInfo, KeyValues *pCurrentSettings )
{
	KeyValues *pNewMission = NULL;
	if ( !pInfo )
		return;

	if ( !szMissionName || !*szMissionName )
	{
		pInfo->SetString( "Version",		pNewMission->GetString( "Version", "1" ) );
#ifndef _X360
		pInfo->SetString( "BuiltIn",		pNewMission->GetString( "BuiltIn", "1" ) );
		pInfo->SetBool( "addon",			pNewMission->GetBool( "addon", "0" ) );
		pInfo->SetString( "DisplayTitle",	pNewMission->GetString( "DisplayTitle", "#L4D360UI_Campaign_Any" ) );
		pInfo->SetString( "Author",			pNewMission->GetString( "Author", "" ) );
		pInfo->SetString( "Website",		pNewMission->GetString( "Website", "" ) );
		pInfo->SetString( "MissionFile",	pNewMission->GetString( "CfgFile", "" ) );
		pInfo->SetUint64( "workshopid",		pNewMission->GetUint64( "workshopid", 0 ) );
#endif
		pInfo->SetBool( "InfectedOnly",		pNewMission->GetBool( "infectedonly", false ) );
		pInfo->SetInt( "SurvivorSet",		pNewMission->GetInt( "survivor_set", 2 ) );
		return;
	}

	// Determine the new MissionInfo
	if ( KeyValues *pAllMissions = g_pMatchExtL4D->GetAllMissions() )
	{
		pNewMission = pAllMissions->FindKey( szMissionName );
	}

	pInfo->SetString( "Version",		pNewMission->GetString( "Version", "" ) );
#ifndef _X360
	pInfo->SetString( "BuiltIn",		pNewMission->GetString( "BuiltIn", "1" ) );
	pInfo->SetBool( "addon",			pNewMission->GetBool( "addon", "0" ) );
	pInfo->SetString( "DisplayTitle",	pNewMission->GetString( "DisplayTitle", "" ) );
	pInfo->SetString( "Author",			pNewMission->GetString( "Author", "" ) );
	pInfo->SetString( "Website",		pNewMission->GetString( "Website", "" ) );
	pInfo->SetString( "MissionFile",	pNewMission->GetString( "CfgFile", "" ) );
	pInfo->SetUint64( "workshopid",		pNewMission->GetUint64( "workshopid", 0 ) );
#endif
	pInfo->SetBool( "InfectedOnly",		pNewMission->GetBool( "infectedonly", false ) );
	// Only add the survivor set if it has changed
	int iNewSurvivorSet = pNewMission->GetInt( "survivor_set", 2 );
	if ( iNewSurvivorSet != pCurrentSettings->GetInt( "Game/MissionInfo/SurvivorSet" ) )
	{
		pInfo->SetInt( "SurvivorSet", iNewSurvivorSet );
	}
}

// Transfer mode info keys into key values
static void TransferModeInformationToInfo( char const *szModeName, KeyValues *pInfo, KeyValues *pCurrentSettings )
{
	if ( !pInfo )
		return;

	// Determine the new MissionInfo
	KeyValues *pNewMode = g_pMatchExtL4D->GetGameModeInfo( szModeName );
	pInfo->SetString( "DisplayTitle",	pNewMode->GetString( "DisplayTitle", "" ) );
	pInfo->SetUint64( "workshopid",		pNewMode->GetUint64( "workshopid", 0 ) );
	pInfo->SetBool( "addon",			pNewMode->GetBool( "addon",  false ) );
}

// Determine the DLC mask for the current settings
static uint64 DetermineDlcRequiredMask( KeyValues *pAggregateSettings )
{
	uint64 uiDlcRequired = 0ull;

	// Use the game mode
	uiDlcRequired |= g_pMatchExtL4D->GetGameModeInfo( pAggregateSettings->GetString( "game/mode" ) )->GetUint64( "dlcmask" );

	KeyValues *pMissionInfo = NULL;
	if ( KeyValues *pChapterInfo = g_pMatchExtL4D->GetMapInfo( pAggregateSettings, &pMissionInfo ) )
	{
		uiDlcRequired |= 
			pMissionInfo->GetUint64( "dlcmask" ) |
			pChapterInfo->GetUint64( "dlcmask" );
	}

	// If game settings specify a mission and "any chapter", then use the DLC mask of just the mission
	char const *szMission = pAggregateSettings->GetString( "game/campaign" );
	if ( *szMission )
	{
		uiDlcRequired |= g_pMatchExtL4D->GetAllMissions()->FindKey( szMission )->GetUint64( "dlcmask" );
	}

	return uiDlcRequired;
}

uint64 ComputeMembersDlcMaskFromSettings( KeyValues *pSettings )
{
	uint64 uiDlcMask = pSettings->GetUint64( "members/machine0/dlcmask" );

	for ( int k = 1, numMachines = pSettings->GetInt( "members/numMachines" );
		uiDlcMask && ( k < numMachines ); ++ k )
	{
		uiDlcMask &= pSettings->GetUint64( CFmtStr( "members/machine%d/dlcmask", k ) );
	}

	return uiDlcMask;
}



//
// Implementation of CMatchTitleGameSettingsMgr
//

// Adds the essential part of game details to be broadcast
void CMatchTitleGameSettingsMgr::ExtendLobbyDetailsTemplate( KeyValues *pDetails, char const *szReason, KeyValues *pFullSettings )
{
	static KeyValues *pkvExt = KeyValues::FromString(
		"Settings",
		" Game { "
			" mode #empty# "
			" difficulty #empty# "
			" vanilla #int#1 "
			" maxrounds #int#3 "
			" campaign #empty# "
			" chapter #int#1 "
			" state #empty# "
			" sk_versus #empty# "
			" ModeInfo { "
				" DisplayTitle #empty# "
				" workshopid #uint64#0 "
				" addon #int#0 "
			" } "
			" MissionInfo { "
				" Version #empty# "
#ifndef _X360
				" BuiltIn #empty# "
				" DisplayTitle #empty# "
				" Author #empty# "
				" Website #empty# "
				" workshopid #uint64#0 "
				" addon #int#0 "
#endif
			" } "
		" } "
		);

	pDetails->MergeFrom( pkvExt, KeyValues::MERGE_KV_UPDATE );

	if ( szReason && !Q_stricmp( szReason, "reserve" ) )
	{
		// For the reservation we have to analyze all DLCs of the session machines
		// and set special keys for the server reservation
		//pDetails->SetInt( "GameExtras/bat", -1 );
		pDetails->SetInt( "GameExtras/csguns", -1 );
		
		int numMachines = pFullSettings->GetInt( "Members/numMachines" );
		for ( int k = 0; k < numMachines; ++ k )
		{
			uint64 uiDlcMask = pFullSettings->GetUint64( CFmtStr( "Members/machine%d/dlcmask", k ) );
			//if ( uiDlcMask & ( 1 << L4D2_DLC_NUMBER_BAT ) )
			//	pDetails->SetInt( "GameExtras/bat", 1 );
			if ( uiDlcMask & ( 1 << L4D2_DLC_NUMBER_CSGUNS ) )
				pDetails->SetInt( "GameExtras/csguns", 1 );
		}
	}
}

// Extends server game details
void CMatchTitleGameSettingsMgr::ExtendServerDetails( KeyValues *pDetails, KeyValues *pRequest )
{
	MEM_ALLOC_CREDIT();
	// Query server info
	INetSupport::ServerInfo_t si;
	g_pMatchExtensions->GetINetSupport()->GetServerInfo( &si );

	// Determine map name
	char const *szMapName = si.m_szMapName;
	if ( !si.m_bActive )
	{
		if ( IVEngineClient *pIVEngineClient = g_pMatchExtensions->GetIVEngineClient() )
		{
			szMapName = pIVEngineClient->GetLevelNameShort();
		}
	}
	if ( !szMapName )
		szMapName = "";

	// Server is always in game
	pDetails->SetString( "Game/state", "game" );

	//
	// Set game mode based on convars
	//
	static ConVarRef mp_gamemode( "mp_gamemode", true );
	if ( mp_gamemode.IsValid() )
	{
		const char *pGameMode = mp_gamemode.GetString();
		pDetails->SetString( "Game/mode", pGameMode );

		KeyValues *kvGameMode = g_pMatchExtL4D->GetGameModeInfo( pGameMode );
		if ( kvGameMode )
		{
			pDetails->SetBool( "Game/vanilla", kvGameMode->GetBool( "vanilla" ) );
		}
	}

	//
	// Determine game campaign and map info
	//
	KeyValues *pMissionInfo = NULL;
	if ( KeyValues *pMapInfo = g_pMatchExtL4D->GetMapInfoByBspName( pDetails, szMapName, &pMissionInfo ) )
	{
		pDetails->SetString( "Game/campaign", pMissionInfo->GetString( "Name" ) );
		pDetails->SetInt( "Game/chapter", pMapInfo->GetInt( "chapter" ) );

		// Setup the mission info keys
		TransferMissionInformationToInfo(
			pDetails->GetString( "Game/campaign" ),
			pDetails->FindKey( "Game/MissionInfo", true ),
			pRequest );

		// Setup the mode info keys
		TransferModeInformationToInfo(
			pDetails->GetString( "Game/mode" ),
			pDetails->FindKey( "Game/ModeInfo", true ),
			pRequest );
	}

	//
	// Determine game difficulty
	//
	static ConVarRef ZombieDifficulty( "z_difficulty", true );
	if ( ZombieDifficulty.IsValid() )
	{
		pDetails->SetString( "Game/difficulty", ZombieDifficulty.GetString() );
	}

	//
	// Determine max rounds
	//
	static ConVarRef r_mp_roundlimit( "mp_roundlimit", true );
	if ( r_mp_roundlimit.IsValid() )
	{
		pDetails->SetInt( "Game/maxrounds", r_mp_roundlimit.GetInt() );
	}

	//
	// Determine required dlc mask
	//
	pDetails->SetUint64( "Game/dlcrequired", DetermineDlcRequiredMask( pDetails ) );
}

// Extends game settings update packet for lobby transition,
// either due to a migration or due to an endgame condition
void CMatchTitleGameSettingsMgr::ExtendGameSettingsForLobbyTransition( KeyValues *pSettings, KeyValues *pSettingsUpdate, bool bEndGame )
{
	MEM_ALLOC_CREDIT();
	pSettingsUpdate->SetString( "Game/state", "lobby" );

	char const *szGameMode = pSettings->GetString( "Game/mode", "coop" );
	KeyValues *pkvGameModeInfo = g_pMatchExtL4D->GetGameModeInfo( szGameMode );

	if ( bEndGame )
	{		
		if ( !pkvGameModeInfo->GetBool( "singlechapter" ) )
		{
			pSettingsUpdate->SetInt( "Game/chapter", 1 );
		}

		// The framework has no EndGameToLobbyUpdate any more, so clear every player's ready state
		// here when the session returns to the lobby.
		int numMachines = pSettings->GetInt( "Members/numMachines", 0 );
		for ( int k = 0; k < numMachines; ++ k )
		{
			KeyValues *pMachine = pSettings->FindKey( CFmtStr( "Members/machine%d", k ) );
			if ( !pMachine )
				continue;

			int numPlayers = pMachine->GetInt( "numPlayers" );
			for ( int j = 0; j < numPlayers; ++ j )
			{
				pSettingsUpdate->SetString( CFmtStr( "Update/Members/machine%d/player%d/game/ready", k, j ), "no" );
			}
		}
	}
}

// Adds a lowercased string into crc
void AppendToRollup( char const *sz, CRC32_t &u )
{
	if ( !sz )
		return;
	
	char const *p1 = sz;
	char const *p2 = p1;
	while ( *p2 )
	{
		while ( *p2 && !V_isupper( *p2 ) )
		{
			++ p2;
		}
		
		if ( p2 > p1 )
		{
			CRC32_ProcessBuffer( &u, p1, p2 - p1 );
		}
		
		if ( *p2 )
		{
			char ch = tolower( *p2 );
			++ p2;
			CRC32_ProcessBuffer( &u, &ch, sizeof( ch ) );
		}

		p1 = p2;
	}
}

// Rolls up game details for matches grouping
KeyValues * CMatchTitleGameSettingsMgr::RollupGameDetails( KeyValues *pDetails, KeyValues *pRollup, KeyValues *pQuery )
{
	if ( !pDetails && !pRollup )
		return NULL;

	MEM_ALLOC_CREDIT();
	if ( !pDetails )
	{
		// Check if the rollup is for a not installed addon with website
		if ( pRollup->GetInt( "Game/MissionInfo/BuiltIn", 0 ) )
			return NULL;	// builtin, not interested

		char const *szWebsite = pRollup->GetString( "Game/MissionInfo/Website", NULL );
		if ( !szWebsite || !*szWebsite )
			return NULL;	// no website, not interested

		int const nInstalledVersion = g_pMatchExtL4D->GetAllMissions()->GetInt(
			CFmtStr( "%s/Version", pRollup->GetString( "Game/campaign" ) ), -1 );
		if ( pRollup->GetInt( "Game/MissionInfo/Version", 0 ) <= nInstalledVersion )
			return NULL;	// addon installed with same or newer version, not interested

		// Zero out games information
		if ( KeyValues *pAgg = pRollup->FindKey( "Rollup" ) )
		{
			pRollup->RemoveSubKey( pAgg );
			pAgg->deleteThis();
		}

		return pRollup;
	}

	if ( !pRollup )
	{
		// Determine the game mode
		char const *szGameMode = pDetails->GetString( "Game/mode" );
		if ( !szGameMode || !*szGameMode )
			return NULL;
		KeyValues *kvGameMode = g_pMatchExtL4D->GetGameModeInfo( szGameMode );
		char const *szBaseGameMode = kvGameMode->GetString( "base", szGameMode );
		KeyValues *kvBaseMode = g_pMatchExtL4D->GetGameModeInfo( szBaseGameMode );

		// For chapter-based rollups
		bool bChapterBased = kvGameMode->GetBool( "singlechapter", kvBaseMode->GetBool( "singlechapter" ) );
		bool bDifficulty = kvGameMode->GetBool( "hasdifficulty", kvBaseMode->GetBool( "hasdifficulty" ) );

		// Determine campaign name
		char const *szCampaign = pDetails->GetString( "Game/campaign" );
		if ( !szCampaign || !*szCampaign )
			return NULL;

		// Prepare the rollup
		pRollup = new KeyValues( "Rollup" );
		CRC32_t uRollupKey = 0;
		CRC32_Init( &uRollupKey );

		// Game/mode
		pRollup->SetString( "Game/mode", szGameMode );
		AppendToRollup( szGameMode, uRollupKey );

		// Game/campaign
		pRollup->SetString( "Game/campaign", szCampaign );
		AppendToRollup( szCampaign, uRollupKey );

		// Game/chapter
		if ( bChapterBased )
		{
			int iChapter = pDetails->GetInt( "Game/chapter", -1 );
			if ( iChapter > 0 )
			{
				pRollup->SetInt( "Game/chapter", iChapter );
				CRC32_ProcessBuffer( &uRollupKey, &iChapter, sizeof( iChapter ) );
			}
		}

		// Game/difficulty
		if ( bDifficulty )
		{
			char const *szDifficulty = pDetails->GetString( "Game/difficulty", NULL );
			if ( szDifficulty && *szDifficulty )
			{
				pRollup->SetString( "Game/difficulty", szDifficulty );
				AppendToRollup( szDifficulty, uRollupKey );
			}
		}

		// Game/state, only if queried for specific game state
		if ( char const *szGameState = pQuery->GetString( "Game/state", NULL ) )
		{
			char const *szState = pDetails->GetString( "Game/state", NULL );
			if ( szState && *szState )
			{
				pRollup->SetString( "Game/state", szState );
				// AppendToRollup( szState, uRollupKey ); <- state doesn't affect the rollup
			}
		}

		// Let the aggregation system know the key
		pRollup->SetUint64( "rollupkey", uRollupKey );
		return pRollup;
	}

	// We need to rollup the formula
	if ( pDetails && pRollup )
	{
		// Add the rollup mission info
		int iVersion = pRollup->GetInt( "Game/MissionInfo/Version", -1 ), iVersionD = pDetails->GetInt( "Game/MissionInfo/Version" );
		if ( iVersionD > iVersion )
		{
			pRollup->FindKey( "Game/MissionInfo", true )->MergeFrom( pDetails->FindKey( "Game/MissionInfo" ), KeyValues::MERGE_KV_UPDATE );
		}

		// Add the rollup formula
		char const *szGameState = pDetails->GetString( "Game/state", "game" );
		if ( Q_stricmp( szGameState, "lobby" ) && Q_stricmp( szGameState, "game" ) )
			szGameState = "game"; // force all other states like "finale" to be game
		CFmtStr strRollupKey( "Rollup/%s", szGameState );
		pRollup->SetInt( strRollupKey, 1 + pRollup->GetInt( strRollupKey ) );

		// Rolled up
		return pRollup;
	}

	return NULL;
}

// Defines dedicated server search key
// L4D2's gamedata string is the same for official and community servers - the base adds the
// white filter for official searches - and it does not vary between search passes.
KeyValues * CMatchTitleGameSettingsMgr::DefineDedicatedSearchKeys( KeyValues *pSettings, bool, int )
{
	if ( IsPC() )
	{
		MEM_ALLOC_CREDIT();
		char const *szGameMode = pSettings->GetString( "Game/mode", "coop" );
		KeyValues *kvGameMode = g_pMatchExtL4D->GetGameModeInfo( szGameMode );

		// Make sure we match servers based on base game modes
		char const *szBaseGameMode = kvGameMode->GetString( "base", szGameMode );

		char const *szMissionTag = NULL;
		KeyValues *pMissionInfo = NULL;
		if ( g_pMatchExtL4D->GetMapInfo( pSettings, &pMissionInfo ) )
		{
			if ( !pMissionInfo->GetInt( "BuiltIn" ) )
			{
				szMissionTag = pMissionInfo->GetString( "CfgTag" );
			}
		}
		
		static ConVarRef sv_search_key( "sv_search_key" );

		KeyValues *pKeys = new KeyValues( "SearchKeys" );
		pKeys->SetString( "gamedata", CFmtStr( szMissionTag ? "%s,key:%s%d,%s" : "%s,key:%s%d",
			szBaseGameMode,
			sv_search_key.GetString(),
			g_pMatchExtensions->GetINetSupport()->GetEngineBuildNumber(),
			szMissionTag ) );
		return pKeys;
	}
	else
	{
		return NULL;
	}
}

// Helper function to set filter for BuiltIn criteria on PC
static void DefineSessionSearchKeys_BuiltIn( KeyValues *pSettings, KeyValues *pSearchKeys )
{
	MEM_ALLOC_CREDIT();
	char const *szValue = pSettings->GetString( "Game/MissionInfo/BuiltIn", NULL );

	// Check if we need to force "official" setting
	char const *szCampaign = pSettings->GetString( "Game/campaign" );
	if ( !*szCampaign && IsPC() )
	{
		// Any campaign - candidate for "official" restriction
		char const *szAction = pSettings->GetString( "Options/action" );
		if ( !Q_stricmp( szAction, "quickmatch" ) ||
			 !Q_stricmp( szAction, "custommatch" ) )
		{
			szValue = "official";	// matchmaking on "ANY" = "official"
		}

		// Team matchmaking also means "official"
		if ( StringHasPrefix( pSettings->GetString( "Game/mode" ), "team" ) )
		{
			szValue = "official";
		}
	}

	if ( szValue )
	{
		// Different values mean different search criteria:
		if ( !Q_stricmp( szValue, "addon" ) )
			pSearchKeys->SetInt( "Filter=/Game:MissionInfo:BuiltIn", 0 );
		else if ( !Q_stricmp( szValue, "official" ) )
			pSearchKeys->SetInt( "Filter=/Game:MissionInfo:BuiltIn", 1 );
		else if ( !Q_stricmp( szValue, "installedaddon" ) )
			pSearchKeys->SetInt( "Filter=/Game:MissionInfo:BuiltIn", 0 );
		else if ( !Q_stricmp( szValue, "notinstalledaddon" ) )
		{
			pSearchKeys->SetInt( "Filter=/Game:MissionInfo:BuiltIn", 0 );
			KeyValues *pAllMissions = g_pMatchExtL4D->GetAllMissions();
			for ( KeyValues *pMission = pAllMissions ? pAllMissions->GetFirstTrueSubKey() : NULL; pMission; pMission = pMission->GetNextTrueSubKey() )
			{
				if ( !pMission->GetBool( "BuiltIn" ) )
					pSearchKeys->FindKey( "Filter<>", true )->AddSubKey(
					new KeyValues( "Game:campaign", NULL, pMission->GetString( "Name" ) ) );
			}
			pSearchKeys->SetString( "Filter<>/Game:MissionInfo:Website", "" );
		}
	}
}

// Defines session search keys for matchmaking
KeyValues * CMatchTitleGameSettingsMgr::DefineSessionSearchKeys( KeyValues *pSettings )
{
	MEM_ALLOC_CREDIT();
	KeyValues *pResult = new KeyValues( "SessionSearch" );

	pResult->SetInt( "numPlayers", pSettings->GetInt( "Members/numPlayers", XBX_GetNumGameUsers() ) );
	
	char const *szGameMode = pSettings->GetString( "Game/mode", "" );
	KeyValues *kvGameMode = g_pMatchExtL4D->GetGameModeInfo( szGameMode );

	char const *szBaseGameMode = kvGameMode->GetString( "base", szGameMode );
	KeyValues *kvBaseMode = g_pMatchExtL4D->GetGameModeInfo( szBaseGameMode );

	if ( IsX360() )
	{
		// Rule is determined by base game mode
		if ( char const *szValue = pSettings->GetString( "Game/mode", NULL ) )
		{
			CFmtStr sSearchRuleValue( "x360matchrule%s", StringHasPrefix( szValue, "team" ) ? "team" : "" );

			int iRule = kvGameMode->GetInt( sSearchRuleValue, kvBaseMode->GetInt( sSearchRuleValue, 0xFFFF ) );
			pResult->SetInt( "rule", iRule );
		}

		// Set the matchmaking version
		pResult->SetInt( CFmtStr( "Properties/%d", PROPERTY_MMVERSION ), mm_matchmaking_version.GetInt() );

		// Set the installed DLCs masks
		if ( IsX360() )
		{
#ifndef SWDS
			uint64 uiDlcsMask = MatchSession_GetDlcInstalledMask();
#else
			uint64 uiDlcsMask = ~uint64( 0 );
#endif
			if ( StringHasPrefix( szGameMode, "team" ) )
			{
				// For team-vs-team match we need the aggregate DLC mask of the entire team
				uiDlcsMask &= ComputeMembersDlcMaskFromSettings( pSettings );
			}
			if ( !Q_stricmp( "all", pSettings->GetString( "game/dlc" ) ) )
			{
				uiDlcsMask = ~uint64( 0 );
			}
			for ( int k = 1; k <= mm_matchmaking_dlcsquery.GetInt(); ++ k )
			{
				pResult->SetInt( CFmtStr( "Properties/%d", PROPERTY_INSTALLED_DLC1 - 1 + k ), !!( uiDlcsMask & ( 1ull << k ) ) );
			}
		}

		// X_CONTEXT_GAME_TYPE 
		pResult->SetInt( CFmtStr( "Contexts/%d", X_CONTEXT_GAME_TYPE ), X_CONTEXT_GAME_TYPE_STANDARD );

		// X_CONTEXT_GAME_MODE 
		if ( char const *szValue = pSettings->GetString( "Game/mode", NULL ) )
		{
			pResult->SetInt( CFmtStr( "Contexts/%d", X_CONTEXT_GAME_MODE ), GetGameModeContext( szValue ) );
		}

		if ( char const *szValue = pSettings->GetString( "Game/state", NULL ) )
		{
			pResult->SetInt( CFmtStr( "Contexts/%d", CONTEXT_STATE ), g_pcv_CONTEXT_STATE->ScanValues( szValue ) );
		}

		if ( char const *szValue = pSettings->GetString( "Game/difficulty", NULL ) )
		{
			if ( kvGameMode->GetBool( "hasdifficulty", kvBaseMode->GetBool( "hasdifficulty" ) ) )
			{
				pResult->SetInt( CFmtStr( "Contexts/%d", CONTEXT_DIFFICULTY ), g_pcv_CONTEXT_DIFFICULTY->ScanValues( szValue ) );
			}
		}

		if ( int val = pSettings->GetInt( "Game/maxrounds" ) )
		{
			if ( kvGameMode->GetBool( "hasroundlimit", kvBaseMode->GetBool( "hasroundlimit" ) ) )
			{
				pResult->SetInt( CFmtStr( "Properties/%d", PROPERTY_MAXROUNDS ), val );
			}
		}

		char const *szCampaign = pSettings->GetString( "Game/campaign" );
		if ( *szCampaign )
		{
			DWORD dwContext = CONTEXT_CAMPAIGN_UNKNOWN;
			if ( KeyValues *pAllMissions = g_pMatchExtL4D->GetAllMissions() )
			{
				if ( KeyValues *pMission = pAllMissions->FindKey( szCampaign ) )
				{
					dwContext = pMission->GetInt( "x360ctx", dwContext );
				}
			}
			if ( dwContext != CONTEXT_CAMPAIGN_UNKNOWN )
			{
				pResult->SetInt( CFmtStr( "Contexts/%d", CONTEXT_CAMPAIGN ), dwContext );
			}
		}

		if ( int val = pSettings->GetInt( "Game/chapter" ) )
		{
			pResult->SetInt( CFmtStr( "Properties/%d", PROPERTY_CHAPTER ), val );
		}

	}
	else
	{

		if ( uint64 uiDependentLobby = pSettings->GetUint64( "System/dependentlobby", 0ull ) )
		{
			pResult->SetUint64( "DependentLobby", uiDependentLobby );
		}

		if ( char const *szValue = pSettings->GetString( "Game/state", NULL ) )
		{
			pResult->SetString( "Filter=/Game:state", szValue );
		}

		if ( char const *szValue = pSettings->GetString( "Game/mode", NULL ) )
		{
			pResult->SetString( "Filter=/Game:mode", szValue );
		}

		if ( char const *szValue = pSettings->GetString( "Game/difficulty", NULL ) )
		{
			pResult->SetString( "Filter=/Game:difficulty", szValue );
		}

		if ( int val = pSettings->GetInt( "Game/maxrounds" ) )
		{
			char const *szFilterType = NULL;
			if ( kvGameMode->GetBool( "hasroundlimit", kvBaseMode->GetBool( "hasroundlimit" ) ) )
			{
				szFilterType = "Near";
				if ( StringHasPrefix( szGameMode, "team" ) )
					szFilterType = "Filter=";
			}
				
			if ( szFilterType )
				pResult->SetInt( CFmtStr( "%s/Game:maxrounds", szFilterType ), val );
		}

		char const *szCampaign = pSettings->GetString( "Game/campaign" );
		if ( *szCampaign )
		{
			pResult->SetString( "Filter=/Game:campaign", szCampaign );
		}

		// Set the skill search criteria if requested
		if ( KeyValues *kvSkill = pSettings->FindKey( CFmtStr( "game/sk_%s", szBaseGameMode ) ) )
		{
			pResult->SetInt( CFmtStr( "Near/Game:sk_%s", szBaseGameMode ), kvSkill->GetInt() );
		}

		// Chapter criteria
		if ( int val = pSettings->GetInt( "Game/chapter" ) )
		{
			char const *szFilterType = "Near";
			if ( kvGameMode->GetBool( "singlechapter", kvBaseMode->GetBool( "singlechapter" ) ) ||
				 StringHasPrefix( szGameMode, "team" ) )
				szFilterType = "Filter=";

			pResult->SetInt( CFmtStr( "%s/Game:chapter", szFilterType ), val );
		}

		// For all game modes (except team-on-team) prefer games with more players (e.g. prefer 7/8 game over 2/8 game)
		if ( !StringHasPrefix( szGameMode, "team" ) )
		{
			pResult->SetInt( "Near/Members:numPlayers", 99 );	// passing in a random big number to cause descending sort order
		}

		// BuiltIn search keys
		DefineSessionSearchKeys_BuiltIn( pSettings, pResult );

		// For team-on-team game modes require dedicated/local servers preference to match
		if ( StringHasPrefix( szGameMode, "team" ) )
		{
			char const *szLocal = pSettings->GetString( "Options/server" );
			char const *szFilter = Q_stricmp( szLocal, "listen" ) ? "Filter<>" : "Filter=";
			pResult->SetString( CFmtStr( "%s/Options:server", szFilter ), "listen" );
		}

	}

	//
	// In case the search is quickmatch or custom match for
	// a game in progress, add a second search pass for games
	// in lobby. This way if the search doesn't find any games
	// in progress then it will at least find a lobby.
	//
	char const *szAction = pSettings->GetString( "Options/action" );
	if ( ( !Q_stricmp( szAction, "quickmatch" ) ||
		   !Q_stricmp( szAction, "custommatch" ) ) &&
		   !Q_stricmp( "game", pSettings->GetString( "Game/state", "" ) ) )
	{
		KeyValues *pNextSearchPass = pResult->MakeCopy();
		pNextSearchPass->SetName( "nextpass" );
		pResult->AddSubKey( pNextSearchPass );

		// When matchmaking for a game in progress allow lobbies to also be considered if no games in progress found
		if ( IsX360() )
			pNextSearchPass->SetInt( CFmtStr( "Contexts/%d", CONTEXT_STATE ), CONTEXT_STATE_LOBBY );
		else
			pNextSearchPass->SetString( "Filter=/Game:state", "lobby" );
	}

	//
	// For team based game modes there are chances that a team link session
	// is not specifying a campaign/chapter, so we need to perform fallback
	// searches to ANY
	//
	if ( StringHasPrefix( szGameMode, "team" ) )
	{
		KeyValues *pLastPass = pResult;

		// If we specify a chapter, then try linking on ANY chapter
		if ( pSettings->GetInt( "Game/chapter" ) )
		{
			KeyValues *pNextSearchPass = pLastPass->MakeCopy();
			pNextSearchPass->SetName( "nextpass" );
			pLastPass->AddSubKey( pNextSearchPass );

			pLastPass = pNextSearchPass;

			// Search for chapter = 0
			if ( IsX360() )
				pNextSearchPass->SetInt( CFmtStr( "Properties/%d", PROPERTY_CHAPTER ), 0 );
			else
				pNextSearchPass->SetInt( "Filter=/Game:chapter", 0 );
		}

		// If we specify a campaign and that's a built-in campaign, then try linking on ANY campaign
		bool bLinkOnAnyCampaign = !!*pSettings->GetString( "game/campaign" );
		if ( bLinkOnAnyCampaign && IsPC() )
		{
			bLinkOnAnyCampaign = pSettings->GetBool( "game/missioninfo/BuiltIn" );
		}
		if ( bLinkOnAnyCampaign )
		{
			KeyValues *pNextSearchPass = pLastPass->MakeCopy();
			pNextSearchPass->SetName( "nextpass" );
			pLastPass->AddSubKey( pNextSearchPass );

			pLastPass = pNextSearchPass;

			// Search for campaign = ANY
			if ( IsX360() )
			{
				pNextSearchPass->SetInt( CFmtStr( "Contexts/%d", CONTEXT_CAMPAIGN ), CONTEXT_CAMPAIGN_ANY );

				// Also, since we have a campaign that we need explicitly, we set DLC required fields
				uint64 uiLocalDlcRequired = pSettings->GetUint64( "game/dlcrequired" );
				for ( int k = 1; k <= mm_matchmaking_dlcsquery.GetInt(); ++ k )
				{
					pNextSearchPass->SetInt( CFmtStr( "Properties/%d", PROPERTY_REQUIRED_DLC1 - 1 + k ), !!( uiLocalDlcRequired & ( 1ull << k ) ) );
				}
			}
			else
			{
				pNextSearchPass->SetString( "Filter=/Game:campaign", "" );
			}
		}
	}


	return pResult;
}

#ifdef _DEBUG
ConVar mm_test_slots( "mm_test_slots", "0", FCVAR_DEVELOPMENTONLY, "Force the game to support a different number of max slots.\n" );
#endif

// Initializes full game settings from potentially abbreviated game settings
void CMatchTitleGameSettingsMgr::InitializeGameSettings( KeyValues *pSettings, char const *szReason )
{
	if ( !Q_stricmp( pSettings->GetString( "system/netflag" ), "teamlink" ) )
		// No configuration on teamlinks
		return;

	InitializeMemberSettings( pSettings );

	if ( !Q_stricmp( szReason, "client" ) )
		// For client session it is sufficient to just initialize member settings
		return;

	// For hosts and searches we need to set member aggregates
	UpdateAggregateMembersSettings( pSettings, pSettings );

	if ( StringHasPrefix( szReason, "search" ) )
		// No additional configuration on search queries required
		return;

	MEM_ALLOC_CREDIT();
	char const *szNetwork = pSettings->GetString( "System/network", "LIVE" );
	char const *szPlayOptions = pSettings->GetString( "Options/play", "" );

	if ( KeyValues *kv = pSettings->FindKey( "Game", true ) )
	{
		kv->SetString( "state", "lobby" );

		KeyValuesAddDefaultString( kv, "mode", "coop" );
		char const *szGameMode = kv->GetString( "mode" );
		KeyValues *kvGameMode = g_pMatchExtL4D->GetGameModeInfo( szGameMode );
		char const *szBaseGameMode = kvGameMode->GetString( "base", szGameMode );
		KeyValues *kvBaseMode = g_pMatchExtL4D->GetGameModeInfo( szBaseGameMode );

		// Allowing ANY campaign/chapter
		bool bAllowAnyChapter = false;
		if ( StringHasPrefix( szGameMode, "team" ) )
			bAllowAnyChapter = true;

		// Random campaign generation if player was searching for "Any" campaign
		if ( !bAllowAnyChapter && !*kv->GetString( "campaign" ) )
		{
#ifndef SWDS
			uint64 uiDlcsMask = MatchSession_GetDlcInstalledMask();
#else
			uint64 uiDlcsMask = ~uint64( 0 );
#endif
			kv->SetString( "campaign", g_pMatchExtL4D->GetRandomMission( pSettings, uiDlcsMask )->GetString( "Name" ) );
		}
		
		// In survival/scavenge mode we also randomly generate the chapter if "Any" was searched
		bool bSingleChapterGameMode = kvGameMode->GetBool( "singlechapter", kvBaseMode->GetBool( "singlechapter" ) );
		if ( !bAllowAnyChapter && !kv->GetInt( "chapter" ) )
		{
			if ( bSingleChapterGameMode )
			{
				int nChapters = g_pMatchExtL4D->GetAllMissions()->GetInt( CFmtStr( "%s/modes/%s/chapters", kv->GetString( "campaign" ), szGameMode ), 1 );
				int nRandomChapter = RandomInt( 1, nChapters );
				kv->SetInt( "chapter", nRandomChapter );
			}
			else
			{
				kv->SetInt( "chapter", 1 );
			}
		}
		Assert( bAllowAnyChapter || g_pMatchExtL4D->GetMapInfo( pSettings ) );

		KeyValuesAddDefaultString( kv, "difficulty", "normal" );
		KeyValuesAddDefaultValue( kv, "maxrounds", 3, SetInt );

		if ( !kvGameMode->GetBool( "addon" ) && !Q_stricmp( "offline", szNetwork ) )
		{
			kv->SetString( "campaign", g_pMatchExtL4D->GetAllMissions()->GetFirstTrueSubKey()->GetString( "Name" ) );	// Single-player starts from C1
			kv->SetInt( "chapter", 1 );
		}

		if ( !Q_stricmp( "commentary", szPlayOptions ) )
		{
			kv->SetString( "campaign", "L4D2C5" );	// Commentary is on C5
			kv->SetInt( "chapter", 1 );
			kv->SetString( "difficulty", "easy" );
		}

		// Credits are played on a dedicated map
		if ( !Q_stricmp( "credits", szPlayOptions ) )
		{
			kv->SetString( "campaign", "credits" );
			kv->SetInt( "chapter", 1 );
			kv->SetString( "difficulty", "easy" );
		}
	}

	// Setup the mission info keys
	TransferMissionInformationToInfo(
		pSettings->GetString( "Game/campaign" ),
		pSettings->FindKey( "Game/MissionInfo", true ),
		pSettings );

	// Setup the mission info keys
	TransferModeInformationToInfo(
		pSettings->GetString( "Game/mode" ),
		pSettings->FindKey( "Game/ModeInfo", true ),
		pSettings );

	pSettings->SetUint64( "Game/dlcrequired", DetermineDlcRequiredMask( pSettings ) );

	// Offline games don't need slots and player setup
	if ( !Q_stricmp( "offline", szNetwork ) )
		return;

	//
	// Set the number of slots
	//
	const char *pszGameMode = pSettings->GetString( "Game/mode", "" );
	int numSlots = g_pMatchExtL4D->GetGameModeInfo( pszGameMode )->GetInt( "maxplayers" );
	numSlots = MAX( 4, numSlots );
	numSlots = MIN( 8, numSlots );
	if ( StringHasPrefix( pszGameMode, "team" ) )
		numSlots /= 2;

#ifdef _DEBUG
	if ( int nForceDebugSlots = mm_test_slots.GetInt() )
		numSlots = nForceDebugSlots;
#endif

	pSettings->SetInt( "Members/numSlots", numSlots );
}

// Extends game settings update packet before it gets merged with
// session settings and networked to remote clients
void CMatchTitleGameSettingsMgr::ExtendGameSettingsUpdateKeys( KeyValues *pSettings, KeyValues *pUpdateDeleteKeys )
{
	MEM_ALLOC_CREDIT();
	// Check if the campaign key is deleted
	if ( pUpdateDeleteKeys->FindKey( "Delete/Game/campaign" ) )
	{
		pUpdateDeleteKeys->SetString( "Delete/Game/MissionInfo", "delete" );
	}

	// Check if the campaign key is modified
	if ( char const *szNewMission = pUpdateDeleteKeys->GetString( "Update/Game/campaign", NULL ) )
	{
		TransferMissionInformationToInfo( szNewMission,
			pUpdateDeleteKeys->FindKey( "Update/Game/MissionInfo", true ),
			pSettings );
	}

	// Check if the campaign or chapter key is modified
	if ( pUpdateDeleteKeys->GetString( "Update/Game/campaign" ) ||
		 pUpdateDeleteKeys->GetString( "Update/Game/chapter" ) )
	{
		KeyValues *pAggregateSettings = pSettings->MakeCopy();
		KeyValues::AutoDelete autodelete( pAggregateSettings );
		pAggregateSettings->MergeFrom( pUpdateDeleteKeys );
		uint64 uiDlcMaskRequired = DetermineDlcRequiredMask( pAggregateSettings );
		if ( uiDlcMaskRequired != pAggregateSettings->GetUint64( "Game/dlcrequired" ) )
			pUpdateDeleteKeys->SetUint64( "Update/Game/dlcrequired", uiDlcMaskRequired );
	}
}

// Prepares system for session creation
KeyValues * CMatchTitleGameSettingsMgr::PrepareForSessionCreate( KeyValues *pSettings )
{
	return MM_Title_RichPresence_PrepareForSessionCreate( pSettings );
}

// Prepares the lobby for game or adjust settings of new players who
// join a game in progress, this function is allowed to modify
// Members/Game subkeys and has to write modified players XUIDs
void CMatchTitleGameSettingsMgr::PrepareLobbyForGame( KeyValues *pSettings, KeyValues **ppPlayersUpdated )
{
	MEM_ALLOC_CREDIT();
	KeyValues **ppPlayersUpdatedBegin = ppPlayersUpdated;
	
	char const * arrAvatars[5] = { "gambler", "producer", "coach", "mechanic", "infected" };
	const int nTeamSize = 4;
	int numFree[ ARRAYSIZE( arrAvatars ) ] = { 1, 1, 1, 1, nTeamSize };

	int numSlots = pSettings->GetInt( "Members/numSlots", nTeamSize );
	int numPickAvatars = MIN( ARRAYSIZE( arrAvatars ), MAX( numSlots, 4 ) );

	KeyValues *pMembers = pSettings->FindKey( "Members" );
	if ( !pMembers )
		return;

	//
	// Determine which characters are taken before others randomize
	//
	int numMachines = pMembers->GetInt( "numMachines" );
	int numPlayersTotal = pMembers->GetInt( "numPlayers" );
	for ( int m = 0; m < numMachines; ++ m )
	{
		KeyValues *kvMachine = pMembers->FindKey( CFmtStr( "machine%d", m ) );
		if ( !kvMachine )
			continue;

		int numPlayers = kvMachine->GetInt( "numPlayers" );
		for ( int k = 0; k < numPlayers; ++ k )
		{
			char const *szAvatar = kvMachine->GetString( CFmtStr( "player%d/Game/avatar", k ), "" );
			if ( !szAvatar || !*szAvatar )
				continue;
			for ( int j = 0; j < numPickAvatars; ++ j )
			{
				if ( !Q_stricmp( arrAvatars[j], szAvatar ) )
				{
					-- numFree[j];
					break;
				}
			}
		}
	}

	//
	// Walk splitscreen clients first trying to assign them avatars
	//
	for ( int m = 0; m < numMachines; ++ m )
	{
		KeyValues *kvMachine = pMembers->FindKey( CFmtStr( "machine%d", m ) );
		if ( !kvMachine )
			continue;

		int numPlayers = kvMachine->GetInt( "numPlayers" );
		if ( numPlayers <= 1 )
			continue;

		int idxAvatarPrefer = 0;

		for ( int k = 0; k < numPlayers; ++ k )
		{
			char const *szAvatar = kvMachine->GetString( CFmtStr( "player%d/Game/avatar", k ), "" );
			if ( !szAvatar || !*szAvatar )
				continue;

			if ( !Q_stricmp( arrAvatars[ ARRAYSIZE( arrAvatars ) - 1 ], szAvatar ) )
				idxAvatarPrefer = ARRAYSIZE( arrAvatars ) - 1;
			else
				idxAvatarPrefer = 1;
		}

		for ( int k = 0; k < numPlayers; ++ k )
		{
			KeyValues *kvPlayer = kvMachine->FindKey( CFmtStr( "player%d", k ) );
			if ( !kvPlayer )
				continue;

			char const *szAvatar = kvPlayer->GetString( "Game/avatar", "" );
			if ( szAvatar && *szAvatar )
				continue;

			{
				// Neither player on the machine picked a side, help them pick a side
				int numInfected = ( ( numPickAvatars == ARRAYSIZE( arrAvatars ) ) ? numFree[ ARRAYSIZE( arrAvatars ) - 1 ] : 0 );
				int numSurvivors = 0;
				for ( int x = 0; x < ARRAYSIZE( arrAvatars ) - 1; ++ x )
					numSurvivors += numFree[ x ];

				if ( idxAvatarPrefer == ( ARRAYSIZE( arrAvatars ) - 1 ) && !numInfected )
					idxAvatarPrefer = 1;
				if ( idxAvatarPrefer == 1 && !numSurvivors )
					idxAvatarPrefer = ( ARRAYSIZE( arrAvatars ) - 1 );

				if ( numInfected > 0 && numSurvivors > 0 )
				{
					if ( numInfected == numSurvivors )
						numInfected = RandomInt( 0, 1 );	// teams are equal so far, randomly pick infected or survivors
					else if ( numInfected < numSurvivors )
						numInfected = 0;					// there are fewer infected available, force a survivor
				}

				if ( idxAvatarPrefer == 0 )
				{
					if ( numInfected > 0 )
						idxAvatarPrefer = ( ARRAYSIZE( arrAvatars ) - 1 );
					else
						idxAvatarPrefer = 1;
				}
			}

			if ( idxAvatarPrefer == ARRAYSIZE( arrAvatars ) - 1 &&
				numFree[ idxAvatarPrefer ] > 0 )
			{
				// The dude's partner picked infected and there are free infected
				kvPlayer->SetString( "Game/avatar", arrAvatars[ idxAvatarPrefer ] );
				-- numFree[ idxAvatarPrefer ];

				* ( ppPlayersUpdated ++ ) = kvPlayer;
				continue;
			}

			if ( idxAvatarPrefer == 1 )
			{
				// The dude's partner picked survivor
				idxAvatarPrefer = RandomInt( 0, ARRAYSIZE( arrAvatars ) - 2 );
				int iAvatar = idxAvatarPrefer;
				do
				{
					if ( numFree[iAvatar] )
						break;
					iAvatar = ( iAvatar + 1 ) % (ARRAYSIZE( arrAvatars ) - 1);
				}
				while( iAvatar != idxAvatarPrefer );
				idxAvatarPrefer = 1;

				if ( numFree[iAvatar] )
				{
					kvPlayer->SetString( "Game/avatar", arrAvatars[ iAvatar ] );
					-- numFree[ iAvatar ];

					* ( ppPlayersUpdated ++ ) = kvPlayer;
					continue;
				}
			}

			if ( true )
			{
				// We are here when the partner's team is full or can't pick a side to play with together
				int iAvatar = RandomInt( 0, numPickAvatars - 1 );
				while( numFree[ iAvatar ] <= 0 )
				{
					iAvatar = ( iAvatar + 1 ) % numPickAvatars;
				}

				kvPlayer->SetString( "Game/avatar", arrAvatars[ iAvatar ] );
				-- numFree[ iAvatar ];

				* ( ppPlayersUpdated ++ ) = kvPlayer;
				continue;
			}
		}
	}

	//
	// Now single players get their avatars
	//
	for ( int m = 0; m < numMachines; ++ m )
	{
		KeyValues *kvMachine = pMembers->FindKey( CFmtStr( "machine%d", m ) );
		if ( !kvMachine )
			continue;

		int numPlayers = kvMachine->GetInt( "numPlayers" );
		for ( int k = 0; k < numPlayers; ++ k )
		{
			KeyValues *kvPlayer = kvMachine->FindKey( CFmtStr( "player%d", k ) );
			if ( !kvPlayer )
				continue;

			char const *szAvatar = kvPlayer->GetString( "Game/avatar", "" );
			if ( szAvatar && *szAvatar )
				continue;

			// We are here when the partner's team is full or can't pick a side to play with together
			int idxAvatarPrefer = 0;
			{
				// Help this player pick a side
				int numInfected = ( ( numPickAvatars == ARRAYSIZE( arrAvatars ) ) ? numFree[ ARRAYSIZE( arrAvatars ) - 1 ] : 0 );
				int numSurvivors = 0;
				for ( int x = 0; x < ARRAYSIZE( arrAvatars ) - 1; ++ x )
					numSurvivors += numFree[ x ];

				if ( numInfected > 0 && numSurvivors > 0 )
				{
					if ( numInfected == numSurvivors )
						numInfected = RandomInt( 0, 1 );	// teams are equal so far, randomly pick infected or survivors
					else if ( numInfected < numSurvivors )
						numInfected = 0;					// there are fewer infected available, force a survivor
				}

				if ( numInfected > 0 )
					idxAvatarPrefer = ( ARRAYSIZE( arrAvatars ) - 1 );
				else
					idxAvatarPrefer = 1;
			}

			int iAvatar = ( ( idxAvatarPrefer == (ARRAYSIZE( arrAvatars ) - 1) )
				? (ARRAYSIZE( arrAvatars ) - 1)
				: RandomInt( 0, ARRAYSIZE( arrAvatars ) - 2 ) );
			while( numFree[ iAvatar ] <= 0 )
			{
				iAvatar = ( iAvatar + 1 ) % ( ARRAYSIZE( arrAvatars ) - 1 );
			}

			kvPlayer->SetString( "Game/avatar", arrAvatars[ iAvatar ] );
			-- numFree[ iAvatar ];

			* ( ppPlayersUpdated ++ ) = kvPlayer;
			continue;
		}
	}

	//
	// Now for the versus game at least one person should be on
	// both teams
	//
	if ( ( numPickAvatars == ARRAYSIZE( arrAvatars ) ) && ( numPlayersTotal > 1 ) )
	{
		// Determine free slots on the teams
		int numInfected = numFree[ ARRAYSIZE( arrAvatars ) - 1 ];
		int numSurvivors = 0;
		for ( int x = 0; x < ARRAYSIZE( arrAvatars ) - 1; ++ x )
			numSurvivors += numFree[ x ];

		int idxAvatarPrefer = 0;
		if ( numInfected == nTeamSize )
			idxAvatarPrefer = ARRAYSIZE( arrAvatars ) - 1;
		else if ( numSurvivors == nTeamSize )
			idxAvatarPrefer = 1;

		if ( idxAvatarPrefer > 0 )
		{
			// Determine the player who will flip the team
			KeyValues *pFlipPlayer = NULL;

			// Go for single players first
			for ( KeyValues **ppAutoAssignedPlayer = ppPlayersUpdatedBegin;
				ppAutoAssignedPlayer < ppPlayersUpdated && !pFlipPlayer;
				++ ppAutoAssignedPlayer )
			{
				XUID xuid = ppAutoAssignedPlayer[0]->GetUint64( "xuid" );
				KeyValues *pMachine = NULL;
				SessionMembersFindPlayer( pSettings, xuid, &pMachine );
				if ( 1 == pMachine->GetInt( "numPlayers" ) )
					pFlipPlayer = ppAutoAssignedPlayer[0];
			}

			// Otherwise take any autoassigned player
			if ( !pFlipPlayer && ppPlayersUpdatedBegin < ppPlayersUpdated )
				pFlipPlayer = ppPlayersUpdated[-1];

			if ( pFlipPlayer )
			{
				if ( idxAvatarPrefer == ARRAYSIZE( arrAvatars ) - 1 )
				{
					pFlipPlayer->SetString( "Game/avatar", arrAvatars[ idxAvatarPrefer ] );
					-- numFree[ idxAvatarPrefer ];
				}

				if ( idxAvatarPrefer == 1 )
				{
					idxAvatarPrefer = RandomInt( 0, ARRAYSIZE( arrAvatars ) - 2 );
					int iAvatar = idxAvatarPrefer;
					do
					{
						if ( numFree[iAvatar] )
							break;
						iAvatar = ( iAvatar + 1 ) % (ARRAYSIZE( arrAvatars ) - 1);
					}
					while( iAvatar != idxAvatarPrefer );
					idxAvatarPrefer = 1;

					if ( numFree[iAvatar] )
					{
						pFlipPlayer->SetString( "Game/avatar", arrAvatars[ iAvatar ] );
						-- numFree[ iAvatar ];
					}
				}
			}
		}
	}
}

// Allows the game to clean up any lobby state when the game ends and is returning to the lobby
#ifdef _DEBUG
//
// This is a testing function to test and debug avatar assignment
// routine for various scenarios
// Just run it to run all tests or run it with test number to run just that
//
CON_COMMAND( test_prepare_lobby, "test_prepare_lobby" )
{
	KeyValues * arrSettings[] =
	{
	// 0: versus ( ss biker&infected ) + ss ( ? & ? )
	KeyValues::FromString( "Settings",
		"Members { "
			" numSlots #int#8 "
			" numMachines #int#2 "
			" numPlayers #int#4 "
			
			" machine0 { "
				" numPlayers #int#2 "
				" xuid #int#1000 "
				" player0 { "
					" name p00 "
					" xuid #int#1000 "
					" Game { "
						" avatar Biker "
					" } "
				" } "
				" player1 { "
					" name p01 "
					" xuid #int#1001 "
					" Game { "
						" avatar Infected "
					" } "
				" } "
			" } "

			" machine1 { "
				" numPlayers #int#2 "
				" xuid #int#1100 "
				" player0 { "
					" name p10 "
					" xuid #int#1100 "
					" Game { "
						" avatar #empty# "
					" } "
				" } "
				" player1 { "
					" name p11 "
					" xuid #int#1101 "
					" Game { "
						" avatar #empty# "
					" } "
				" } "
			" } "

		" } "
		),
	
	// 1: versus - 2 machines ? and ?
	KeyValues::FromString( "Settings",
		"Members { "
			" numSlots #int#8 "
			" numMachines #int#2 "
			" numPlayers #int#2 "
			
			" machine0 { "
				" numPlayers #int#1 "
				" xuid #int#1000 "
				" player0 { "
					" name p00 "
					" xuid #int#1000 "
					" Game { "
						" avatar #empty# "
					" } "
				" } "
			" } "

			" machine1 { "
				" numPlayers #int#1 "
				" xuid #int#1100 "
				" player0 { "
					" name p10 "
					" xuid #int#1100 "
					" Game { "
						" avatar #empty# "
					" } "
				" } "
			" } "

		" } "
		),

	// 2: coop - 4 machines all random
	KeyValues::FromString( "Settings",
		"Members { "
			" numSlots #int#4 "
			" numMachines #int#4 "
			" numPlayers #int#4 "
			
			" machine0 { "
				" numPlayers #int#1 "
				" xuid #int#1000 "
				" player0 { "
					" name p00 "
					" xuid #int#1000 "
					" Game { "
						" avatar #empty# "
					" } "
				" } "
			" } "

			" machine1 { "
				" numPlayers #int#1 "
				" xuid #int#1100 "
				" player0 { "
					" name p10 "
					" xuid #int#1100 "
					" Game { "
						" avatar #empty# "
					" } "
				" } "
			" } "

			" machine2 { "
				" numPlayers #int#1 "
				" xuid #int#1200 "
				" player0 { "
					" name p20 "
					" xuid #int#1200 "
					" Game { "
						" avatar #empty# "
					" } "
				" } "
			" } "

			" machine3 { "
				" numPlayers #int#1 "
				" xuid #int#1300 "
				" player0 { "
					" name p30 "
					" xuid #int#1300 "
					" Game { "
						" avatar #empty# "
					" } "
				" } "
			" } "

		" } "
		),
	
	// 3: 1 versus
	KeyValues::FromString( "Settings",
		"Members { "
			" numSlots #int#8 "
			" numMachines #int#1 "
			" numPlayers #int#1 "
			
			" machine0 { "
				" numPlayers #int#1 "
				" xuid #int#1000 "
				" player0 { "
					" name p00 "
					" xuid #int#1000 "
					" Game { "
						" avatar #empty# "
					" } "
				" } "
			" } "

		" } "
		),

	// 4: versus - 8 machines all random
	KeyValues::FromString( "Settings",
		"Members { "
			" numSlots #int#8 "
			" numMachines #int#8 "
			" numPlayers #int#8 "
			
			" machine0 { "
				" numPlayers #int#1 "
				" xuid #int#1000 "
				" player0 { "
					" name p00 "
					" xuid #int#1000 "
					" Game { "
						" avatar #empty# "
					" } "
				" } "
			" } "

			" machine1 { "
				" numPlayers #int#1 "
				" xuid #int#1100 "
				" player0 { "
					" name p10 "
					" xuid #int#1100 "
					" Game { "
						" avatar #empty# "
					" } "
				" } "
			" } "

			" machine2 { "
				" numPlayers #int#1 "
				" xuid #int#1200 "
				" player0 { "
					" name p20 "
					" xuid #int#1200 "
					" Game { "
						" avatar #empty# "
					" } "
				" } "
			" } "

			" machine3 { "
				" numPlayers #int#1 "
				" xuid #int#1300 "
				" player0 { "
					" name p30 "
					" xuid #int#1300 "
					" Game { "
						" avatar #empty# "
					" } "
				" } "
			" } "

			" machine4 { "
				" numPlayers #int#1 "
				" xuid #int#1400 "
				" player0 { "
					" name p40 "
					" xuid #int#1400 "
					" Game { "
						" avatar #empty# "
					" } "
				" } "
			" } "

			" machine5 { "
				" numPlayers #int#1 "
				" xuid #int#1500 "
				" player0 { "
					" name p50 "
					" xuid #int#1500 "
					" Game { "
						" avatar #empty# "
					" } "
				" } "
			" } "

			" machine6 { "
				" numPlayers #int#1 "
				" xuid #int#1600 "
				" player0 { "
					" name p60 "
					" xuid #int#1600 "
					" Game { "
						" avatar #empty# "
					" } "
				" } "
			" } "

			" machine7 { "
				" numPlayers #int#1 "
				" xuid #int#1700 "
				" player0 { "
					" name p70 "
					" xuid #int#1700 "
					" Game { "
						" avatar #empty# "
					" } "
				" } "
			" } "

		" } "
		),

	// 5: versus - 7 machines, 6 pickied 3v3, one splitscreen picked and one random
	KeyValues::FromString( "Settings",
		"Members { "
			" numSlots #int#8 "
			" numMachines #int#7 "
			" numPlayers #int#8 "
			
			" machine0 { "
				" numPlayers #int#1 "
				" xuid #int#1000 "
				" player0 { "
					" name p00 "
					" xuid #int#1000 "
					" Game { "
						" avatar gambler "
					" } "
				" } "
			" } "

			" machine1 { "
				" numPlayers #int#1 "
				" xuid #int#1100 "
				" player0 { "
					" name p10 "
					" xuid #int#1100 "
					" Game { "
						" avatar producer "
					" } "
				" } "
			" } "

			" machine2 { "
				" numPlayers #int#1 "
				" xuid #int#1200 "
				" player0 { "
					" name p20 "
					" xuid #int#1200 "
					" Game { "
						" avatar coach "
					" } "
				" } "
			" } "

			" machine3 { "
				" numPlayers #int#1 "
				" xuid #int#1300 "
				" player0 { "
					" name p30 "
					" xuid #int#1300 "
					" Game { "
						" avatar infected "
					" } "
				" } "
			" } "

			" machine4 { "
				" numPlayers #int#1 "
				" xuid #int#1400 "
				" player0 { "
					" name p40 "
					" xuid #int#1400 "
					" Game { "
						" avatar infected "
					" } "
				" } "
			" } "

			" machine5 { "
				" numPlayers #int#1 "
				" xuid #int#1500 "
				" player0 { "
					" name p50 "
					" xuid #int#1500 "
					" Game { "
						" avatar infected "
					" } "
				" } "
			" } "

			" machine6 { "
				" numPlayers #int#2 "
				" xuid #int#1600 "
				" player0 { "
					" name p60 "
					" xuid #int#1600 "
					" Game { "
						" avatar #empty# "
					" } "
				" } "
				" player1 { "
					" name p61 "
					" xuid #int#1601 "
					" Game { "
						" avatar infected "
					" } "
				" } "
			" } "

		" } "
		),

	// 6
	NULL
	};

	KeyValues * arrUpdated[8] = { NULL };

	for ( int k = 0; k < ARRAYSIZE( arrSettings ); ++ k )
	{
		KeyValues *pSettings = arrSettings[k];
		KeyValues::AutoDelete autodelete_pSettings( pSettings );

		if ( args.ArgC() > 1 && atoi( args.Arg( 1 ) ) != k )
			continue;

		DevMsg( "test_prepare_lobby ( %d )\n", k );
		KeyValuesDumpAsDevMsg( pSettings, 1 );
		g_pIMatchTitleGameSettingsMgr->PrepareLobbyForGame( pSettings, arrUpdated );
		DevMsg( "prepared:\n" );
		KeyValuesDumpAsDevMsg( pSettings, 1 );
		DevMsg( "end\n" );

		// Avatars summary
		DevMsg( "Avatars: " );
		int numInfected = 0;
		for ( int k = 0; k < pSettings->GetInt( "Members/numSlots", 0 ); ++ k )
		{
			for ( int j = 0; j < 2; ++ j )
			{
				char const *szAvatar = pSettings->GetString( CFmtStr( "Members/machine%d/player%d/Game/avatar", k, j ), NULL );
				if ( szAvatar && !Q_stricmp( szAvatar, "infected" ) )
					++ numInfected;
				else if ( szAvatar )
					DevMsg( "%s ", szAvatar );
			}
		}
		if ( numInfected > 0 )
			DevMsg( "infected%d", numInfected );
		DevMsg( "\n" );
	}
}
#endif

// Prepares the host team lobby for game adjusting the game settings
// this function is allowed to prepare modification package to update
// Game subkeys.
// Returns the update/delete package to be applied to session settings
// and pushed to dependent two sesssion of the two teams.
KeyValues * CMatchTitleGameSettingsMgr::PrepareTeamLinkForGame( KeyValues *pSettingsLocal, KeyValues *pSettingsRemote )
{
	MEM_ALLOC_CREDIT();
	KeyValues *pUpdate = NULL;

	// Figure out game mode (game modes are assumed to match)
	char const *szGameMode = pSettingsLocal->GetString( "Game/mode", "coop" );
	Assert( !Q_stricmp( szGameMode, pSettingsRemote->GetString( "Game/mode", "coop" ) ) );

	// Figure out the allowed DLCs
	uint64 uiDlcMask = ComputeMembersDlcMaskFromSettings( pSettingsLocal ) & ComputeMembersDlcMaskFromSettings( pSettingsRemote );

	// Check if either campaign is ANY
	char const *szCampaignLocal = pSettingsLocal->GetString( "Game/campaign", "" );
	char const *szCampaignRemote = pSettingsRemote->GetString( "Game/campaign", "" );
	// Campaigns should either designate ANY or should match
	Assert( !*szCampaignLocal || !*szCampaignRemote || !Q_stricmp( szCampaignLocal, szCampaignRemote ) );
	if ( !*szCampaignLocal || !*szCampaignRemote )
	{
		if ( !pUpdate )
			pUpdate = new KeyValues( "PrepareTeamLinkForGame" );

		char const *szCampaign = NULL;
		
		// If either session wants a specific campaign, honor them
		if ( *szCampaignLocal )
			szCampaign = szCampaignLocal;
		if ( *szCampaignRemote )
			szCampaign = szCampaignRemote;

		if ( !szCampaign )
			// Assign a random campaign, honors DLC masks
			szCampaign = g_pMatchExtL4D->GetRandomMission( pSettingsLocal, uiDlcMask )->GetString( "name" );

		// Set the update key
		pUpdate->SetString( "Update/Game/campaign", szCampaign );
		szCampaignLocal = pUpdate->GetString( "Update/Game/campaign" );
	}

	// Check if the chapter is ANY
	int nChapterLocal = pSettingsLocal->GetInt( "Game/chapter", 0 );
	int nChapterRemote = pSettingsRemote->GetInt( "Game/chapter", 0 );
	// Chapters either designate ANY or should match
	Assert( !nChapterLocal || !nChapterRemote || nChapterRemote == nChapterLocal );
	if ( !nChapterLocal || !nChapterRemote )
	{
		if ( !pUpdate )
			pUpdate = new KeyValues( "PrepareTeamLinkForGame" );
		
		// Generate a random chapter if both are ANY
		int nChapter = 1;
		KeyValues *kvGameMode = g_pMatchExtL4D->GetGameModeInfo( szGameMode );
		char const *szBaseGameMode = kvGameMode->GetString( "base", szGameMode );
		KeyValues *kvBaseMode = g_pMatchExtL4D->GetGameModeInfo( szBaseGameMode );
		if ( kvGameMode->GetBool( "singlechapter", kvBaseMode->GetBool( "singlechapter" ) ) )
		{
			int nChapters = g_pMatchExtL4D->GetAllMissions()->GetInt( CFmtStr( "%s/modes/%s/chapters", szCampaignLocal, szGameMode ), 1 );
			nChapter = RandomInt( 1, nChapters );
		}

		// If any session wants a specific chapter, honor them
		if ( nChapterLocal )
			nChapter = nChapterLocal;
		if ( nChapterRemote )
			nChapter = nChapterRemote;

		// Set the update key
		pUpdate->SetInt( "Update/Game/chapter", nChapter );
		nChapterLocal = nChapter;
	}

	return pUpdate;
}

static void OnRunCommand_PlayerInfo( KeyValues *pCommand, KeyValues *pSettings, KeyValues **ppPlayersUpdated )
{
	MEM_ALLOC_CREDIT();
	XUID xuid = pCommand->GetUint64( "xuid" );
	KeyValues *kvGameNew = pCommand->FindKey( "game" );
	if ( !kvGameNew )
		return;

	KeyValues *pPlayer = SessionMembersFindPlayer( pSettings, xuid );
	if ( !pPlayer )
		return;

	KeyValues *kvGame = pPlayer->FindKey( "game", true );
	if ( !kvGame )
		return;

	// Merge in the skill fields
	bool bModified = false;
	for ( KeyValues *val = kvGameNew->GetFirstValue(); val; val = val->GetNextValue() )
	{
		char const *szVal = val->GetName();
		if ( !StringHasPrefix( szVal, "sk_" ) )
			continue;

		int iValNew = val->GetInt();
		int iVal = kvGame->GetInt( szVal );

		if ( iValNew != iVal )
		{
			kvGame->SetInt( szVal, iValNew );
			bModified = true;
		}
	}

	if ( bModified )
	{
		* ( ppPlayersUpdated ++ ) = pPlayer;

		// Also recompute aggregate session fields
		IMatchSession *pMatchSession = g_pMatchFramework->GetMatchSession();
		if ( !pMatchSession )
			return;
		KeyValues *kvPackage = new KeyValues( "Update" );
		if ( KeyValues *kvUpdate = kvPackage->FindKey( "update", true ) )
		{
			UpdateAggregateMembersSettings( pMatchSession->GetSessionSettings(), kvUpdate );
		}
		pMatchSession->UpdateSessionSettings( KeyValues::AutoDeleteInline( kvPackage ) );
	}
}

static void OnRunCommand_Avatar( KeyValues *pCommand, KeyValues *pSettings, KeyValues **ppPlayersUpdated )
{
	MEM_ALLOC_CREDIT();
	XUID xuid = pCommand->GetUint64( "xuid" );
	char const *szAvatar = pCommand->GetString( "avatar", "" );

	KeyValues *pMembers = pSettings->FindKey( "Members" );
	if ( !pMembers )
		return;

	// Find the avatar that is going to be updated
	KeyValues *pPlayer = SessionMembersFindPlayer( pSettings, xuid );
	if ( !pPlayer )
		return;

	// Check if the avatar is the same
	if ( !Q_stricmp( szAvatar, pPlayer->GetString( "Game/avatar", "" ) ) )
		return;

	KeyValues *kvGame = pPlayer->FindKey( "Game", true );
	if ( !kvGame )
		return;

	// If desired avatar is blank, then no validation required
	if ( !*szAvatar )
	{
		kvGame->SetString( "avatar", "" );
	}
	else
	{
		// Count how many times the avatar is currently in use
		int numCurrentlyUsed = 0;

		int numMachines = pMembers->GetInt( "numMachines" );
		for ( int k = 0; k < numMachines; ++ k )
		{
			KeyValues *pMachine = pMembers->FindKey( CFmtStr( "machine%d", k ) );
			if ( !pMachine )
				continue;

			int numPlayers = pMachine->GetInt( "numPlayers" );
			for ( int j = 0; j < numPlayers; ++ j )
			{
				char const *szUsedAvatar = pMachine->GetString( CFmtStr( "player%d/Game/avatar", j ), "" );
				if ( !Q_stricmp( szUsedAvatar, szAvatar ) )
					++ numCurrentlyUsed;
			}
		}

		// Validate that the avatar is not taken yet
		if ( !Q_stricmp( szAvatar, "Infected" ) )
		{
			if ( numCurrentlyUsed >= 4 )
				return;
		}
		else
		{
			if ( numCurrentlyUsed >= 1 )
				return;
		}

		kvGame->SetString( "avatar", szAvatar );
	}

	// Notify the sessions of a player update
	* ( ppPlayersUpdated ++ ) = pPlayer;
}

static void OnRunCommand_Ready( KeyValues *pCommand, KeyValues *pSettings, KeyValues **ppPlayersUpdated, bool isReady )
{
	MEM_ALLOC_CREDIT();
	XUID xuid = pCommand->GetUint64( "xuid" );

	KeyValues *pMembers = pSettings->FindKey( "Members" );
	if ( !pMembers )
		return;

	// Find the layer that is going to be updated
	KeyValues *pPlayer = SessionMembersFindPlayer( pSettings, xuid );
	if ( !pPlayer )
		return;

	KeyValues *kvGame = pPlayer->FindKey( "Game", true );
	if ( !kvGame )
		return;

	// Check if the ready is the same
	bool wasReady = Q_stricmp( "yes", kvGame->GetString( "ready", "" ) ) == 0;

	if ( wasReady == isReady )
	{
		return;
	}

	kvGame->SetString( "ready", isReady ? "yes" : "no" );

	// Notify the sessions of a player update
	* ( ppPlayersUpdated ++ ) = pPlayer;
}

// Executes the command on the session settings, this function on host
// is allowed to modify Members/Game subkeys and has to fill in modified players KeyValues
// When running on a remote client "ppPlayersUpdated" is NULL and players cannot
// be modified
void CMatchTitleGameSettingsMgr::ExecuteCommand( KeyValues *pCommand, KeyValues *pSessionSystemData, KeyValues *pSettings, KeyValues **ppPlayersUpdated )
{
	char const *szCommand = pCommand->GetName();

	if ( !Q_stricmp( "Game::Avatar", szCommand ) )
	{
		if ( !Q_stricmp( "host", pSessionSystemData->GetString( "type", "host" ) ) &&
			 // !Q_stricmp( "lobby", pSessionSystemData->GetString( "state", "lobby" ) ) && - avatars also update when players change team ingame
			 ppPlayersUpdated )
		{
			char const *szAvatar = pCommand->GetString( "avatar" );
			if ( !*szAvatar )
			{
				// Requesting random is only allowed in unlocked lobby
				if ( Q_stricmp( "lobby", pSessionSystemData->GetString( "state", "lobby" ) ) )
					return;
				if ( *pSettings->GetString( "System/lock" ) )
					return;
			}
			OnRunCommand_Avatar( pCommand, pSettings, ppPlayersUpdated );
			return;
		}
	}
	else if ( !Q_stricmp( "Game::PlayerInfo", szCommand ) )
	{
		if ( !Q_stricmp( "host", pSessionSystemData->GetString( "type", "host" ) ) &&
			 ppPlayersUpdated )
		{
			OnRunCommand_PlayerInfo( pCommand, pSettings, ppPlayersUpdated );
			return;
		}
	}
	else if ( !Q_stricmp( "Game::Ready", szCommand ) )
	{
		if ( !Q_stricmp( "host", pSessionSystemData->GetString( "type", "host" ) ) &&
			 ppPlayersUpdated )
		{
			OnRunCommand_Ready( pCommand, pSettings, ppPlayersUpdated, Q_stricmp( "yes", pCommand->GetString( "ready" ) ) == 0 );
			return;
		}
	}
}

// Adds data for datacenter reporting
void CMatchTitleGameSettingsMgr::ExtendDatacenterReport( KeyValues *, char const * )
{
	// L4D2's datacenter report carries only the fields the base fills in; the original's
	// additions were console-only.
}

// Sets the bsp name key given a mapgroup
void CMatchTitleGameSettingsMgr::SetBspnameFromMapgroup( KeyValues *pSettings )
{
	// L4D2 settings carry a campaign and a chapter instead of a map group: the bsp name is the
	// map of the selected chapter.
	if ( pSettings->GetString( "game/map", NULL ) )
		return;

	KeyValues *pMapInfo = g_pMatchExtL4D->GetMapInfo( pSettings );
	if ( pMapInfo )
	{
		if ( char const *szMap = pMapInfo->GetString( "map", NULL ) )
			pSettings->SetString( "game/map", szMap );
	}
}

// Update a team session to be a game session by filling in map name, updating number of slots etc
KeyValues * CMatchTitleGameSettingsMgr::ExtendTeamLobbyToGame( KeyValues *pSettings )
{
	KeyValues *pUpdate = KeyValues::FromString(
		"update",
		" update { "
			" system { "
				" network LIVE "
				" netFlag #empty#"
			" } "
			" options { "
				" bypasslobby 1"
			" } "
			" game {"
			" } "
			" members {"
			" } "
		" } "
	);

	// L4D2 keeps its map in Game/campaign and Game/chapter; copy it out when it is already resolved.
	char const *szMap = pSettings->GetString( "game/map", "" );
	if ( *szMap )
		pUpdate->SetString( "update/game/map", szMap );

	DevMsg( "CMatchTitleGameSettingsMgr::ExtendTeamLobbyToGame\n" );
	KeyValuesDumpAsDevMsg( pUpdate );

	return pUpdate;
}

// Prepares the client lobby for migration
KeyValues * CMatchTitleGameSettingsMgr::PrepareClientLobbyForMigration( KeyValues *, KeyValues * )
{
	// The campaign travels in the session settings, so migration needs no title fixup.
	return NULL;
}

// Prepares the session for server disconnect
KeyValues * CMatchTitleGameSettingsMgr::PrepareClientLobbyForGameDisconnect( KeyValues *, KeyValues * )
{
	// NULL leaves the decision to the base, which keeps the lobby when the game server shuts down:
	// a L4D2 campaign returns its players to the lobby between chapters.
	return NULL;
}

// Validates if client profile can set a stat or get awarded an achievement
bool CMatchTitleGameSettingsMgr::AllowClientProfileUpdate( KeyValues * )
{
	return true;
}

// Retrieves the indexed formula from the match system settings file
char const * CMatchTitleGameSettingsMgr::GetFormulaAverage( int )
{
	// L4D2 has no MatchSystem.360.res; the formula is only asked for by console stat averaging.
	return "";
}

// Called by the client to notify matchmaking that it should update matchmaking properties based
// on player distribution among the teams.
void CMatchTitleGameSettingsMgr::UpdateTeamProperties( KeyValues *, KeyValues * )
{
	// L4D2 lobbies have no matchmaking properties derived from the team distribution.
}
