//===== Copyright © 1996-2009, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
//===========================================================================//

#include "mm_title.h"
#include "mm_title_richpresence.h"
#include "left4dead2.spa.h"
#include "matchext_l4d.h"

#include "fmtstr.h"
#include "netmessages_signon.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


CMatchTitle::CMatchTitle()
{
	;
}

CMatchTitle::~CMatchTitle()
{
	;
}


//
// Init / shutdown
//

InitReturnVal_t CMatchTitle::Init()
{
	if ( IGameEventManager2 *mgr = g_pMatchExtensions->GetIGameEventManager2() )
	{
		mgr->AddListener( this, "server_pre_shutdown", false );
		mgr->AddListener( this, "game_newmap", false );
		mgr->AddListener( this, "finale_start", false );
		mgr->AddListener( this, "round_start", false );
		mgr->AddListener( this, "round_end", false );
		mgr->AddListener( this, "difficulty_changed", false );
	}

	// Initialize all the campaigns
	g_pMatchExtL4D->Initialize();

#ifdef _X360
	// Initialize Title Update version
	extern ConVar mm_tu_string;
	mm_tu_string.SetValue( "20100305" );
#endif

	return INIT_OK;
}

void CMatchTitle::Shutdown()
{
	if ( IGameEventManager2 *mgr = g_pMatchExtensions->GetIGameEventManager2() )
	{
		mgr->RemoveListener( this );
	}
}


//
// Implementation
//

uint64 CMatchTitle::GetTitleID()
{
#ifdef _X360
	#ifndef _DEMO
		return TITLEID_LEFT_4_DEAD_2;
	#else
		return TITLEID_LEFT_4_DEAD_2_DEMO;
	#endif
#elif !defined( SWDS )
	static uint64 uiAppID = 0ull;
	if ( !uiAppID && SteamUtils() )
	{
		uiAppID = SteamUtils()->GetAppID();
	}
	return uiAppID;
#else
	return 0ull;
#endif
}

uint64 CMatchTitle::GetTitleServiceID()
{
#ifdef _X360
	return 0x45410880ull; // Left 4 Dead 1 Service ID
#else
	return 0ull;
#endif
}

uint64 CMatchTitle::GetTitleSettingsFlags()
{
	// Dedicated servers, the server browser and in-game voice all apply to L4D2, and a campaign
	// keeps one session across its chapters. L4D2 fetches all Steam friends for the lobby.
	return MATCHTITLE_SETTING_MULTIPLAYER
		| MATCHTITLE_VOICE_INGAME
		| MATCHTITLE_PLAYERMGR_ALLFRIENDS
		| MATCHTITLE_SESSIONS_PERSIST_MAPS;
}

void CMatchTitle::PrepareNetStartupParams( void *pNetStartupParams )
{
#ifdef _X360
	XNetStartupParams &xnsp = *( XNetStartupParams * ) pNetStartupParams;

	xnsp.cfgQosDataLimitDiv4 = 128; // 512 bytes
	xnsp.cfgSockDefaultRecvBufsizeInK = 64; // Increase receive size for UDP to 64k
	xnsp.cfgSockDefaultSendBufsizeInK = 64; // Keep send size at 64k too

	int numGamePlayersMax = GetTotalNumPlayersSupported();

	int numConnections = 4 * ( numGamePlayersMax - 1 );
	//   - the max number of connections to members of your game party
	//   - the max number of connections to members of your social party
	//   - the max number of connections to a pending game party (if you are joining a new one ).
	//   - matchmakings client info structure also creates a connection per client for the lobby.

	//   1 - the main game session
	int numTotalConnections = 1 + numConnections;

	//   29 - total Connections (XNADDR/XNKID pairs) ,using 5 sessions (XNKID/XNKEY pairs).

	xnsp.cfgKeyRegMax = 16; //adding some extra room because of lazy dealocation of these pairs.
	xnsp.cfgSecRegMax = MAX( 64, numTotalConnections ); //adding some extra room because of lazy dealocation of these pairs.
	
	xnsp.cfgSockMaxDgramSockets = xnsp.cfgSecRegMax;
	xnsp.cfgSockMaxStreamSockets = xnsp.cfgSecRegMax;
#endif
}

int CMatchTitle::GetTotalNumPlayersSupported()
{
	static ConVarRef maxPlayers( "sv_maxplayers" );
	static ConVarRef removeLimit( "sv_removehumanlimit" );
	return ( maxPlayers.GetInt() >= 0 || removeLimit.GetBool() ) ? 32 : 8;
}

// Get a guest player name
char const * CMatchTitle::GetGuestPlayerName( int iUserIndex )
{
	if ( vgui::ILocalize *pLocalize = g_pMatchExtensions->GetILocalize() )
	{
		if ( wchar_t* wStringTableEntry = pLocalize->Find( "#L4D360UI_Character_Guest" ) )
		{
			static char szName[ MAX_PLAYER_NAME_LENGTH ] = {0};
			pLocalize->ConvertUnicodeToANSI( wStringTableEntry, szName, ARRAYSIZE( szName ) );
			return szName;
		}
	}
	
	return "";
}

// Sets up all necessary client-side convars and user info before
// connecting to server
void CMatchTitle::PrepareClientForConnect( KeyValues *pSettings )
{
#ifndef SWDS
	int numPlayers = 1;
#ifdef _X360
	numPlayers = XBX_GetNumGameUsers();
#endif

	//
	// Now we set the convars
	//

	for ( int k = 0; k < numPlayers; ++ k )
	{
		int iController = k;
#ifdef _X360
		iController = XBX_GetUserId( k );
#endif
		IPlayerLocal *pPlayerLocal = g_pPlayerManager->GetLocalPlayer( iController );
		if ( !pPlayerLocal )
			continue;

		// Set "name"
		static SplitScreenConVarRef s_cl_name( "name" );
		char const *szName = pPlayerLocal->GetName();
		s_cl_name.SetValue( k, szName );

		// Set "networkid_force"
		if ( IsX360() )
		{
			static SplitScreenConVarRef s_networkid_force( "networkid_force" );
			uint64 xid = pPlayerLocal->GetXUID();
			s_networkid_force.SetValue( k, CFmtStr( "%08X:%08X:", uint32( xid >> 32 ), uint32( xid ) ) );
		}
	}
#endif
}

bool CMatchTitle::StartServerMap( KeyValues *pSettings )
{
	int numPlayers = 1;
#ifdef _X360
	numPlayers = XBX_GetNumGameUsers();
#endif

	KeyValues *pInfoMission = NULL;
	KeyValues *pInfoChapter = g_pMatchExtL4D->GetMapInfo( pSettings, &pInfoMission );
	Assert( pInfoChapter );
	if ( !pInfoChapter || !pInfoMission )
		return false;

	// Check that we have the server interface and that the map is valid
	if ( !g_pMatchExtensions->GetIVEngineServer() )
		return false;
	if ( !g_pMatchExtensions->GetIVEngineServer()->IsMapValid( pInfoChapter->GetString( "map" ) ) )
		return false;

	//
	// Prepare game dll reservation package
	//
	KeyValues *pGameDllReserve = g_pMatchFramework->GetMatchNetworkMsgController()->PackageGameDetailsForReservation( pSettings );
	KeyValues::AutoDelete autodelete( pGameDllReserve );

	pGameDllReserve->SetString( "map/mapcommand", ( numPlayers <= 1 ) ? "map" : "ss_map" );

	if ( !Q_stricmp( "commentary", pSettings->GetString( "Options/play", "" ) ) )
		pGameDllReserve->SetString( "map/mapcommand", "map_commentary" );

	// Run map based off the faked reservation packet
	g_pMatchExtensions->GetIServerGameDLL()->ApplyGameSettings( pGameDllReserve );

	return true;
}

static KeyValues * GetCurrentMatchSessionSettings()
{
	IMatchSession *pIMatchSession = g_pMatchFramework->GetMatchSession();
	return pIMatchSession ? pIMatchSession->GetSessionSettings() : NULL;
}

#ifndef SWDS
static void SendPreConnectClientDataToServer( int nSlot )
{
	// We have just connected to the server,
	// send our avatar information

	int iController = nSlot;
#ifdef _X360
	iController = XBX_GetUserId( nSlot );
#endif

	KeyValues *pPlayerAvatar = new KeyValues( "avatarinfo" );

	//
	// Now we prep the keyvalues for server
	//
	if ( IPlayerLocal *pPlayerLocal = g_pPlayerManager->GetLocalPlayer( iController ) )
	{
		// Set session-specific user info
		XUID xuid = pPlayerLocal->GetXUID();
		pPlayerAvatar->SetUint64( "xuid", xuid );

		KeyValues *pSettings = GetCurrentMatchSessionSettings();

		KeyValues *pMachine = NULL;
		if ( KeyValues *pPlayer = SessionMembersFindPlayer( pSettings, xuid, &pMachine ) )
		{
			// Set team/survivor
			char const *szAvatar = pPlayer->GetString( "Game/avatar", "" );
			char const *szTeam = Q_stricmp( szAvatar, "Infected" ) ? "Survivor" : "Infected";
			// Special case for team-on-team games
			char const *arrServerTeams[] = { szTeam, "Survivor", "Infected" };
			if ( int nTeamIdx = pSettings->GetInt( "Server/team", 0 ) )
				szTeam = arrServerTeams[ ClampArrayBounds( nTeamIdx, ARRAYSIZE( arrServerTeams ) - 1 ) ];

			pPlayerAvatar->SetString( "team", szTeam );
			pPlayerAvatar->SetString( "avatar", szAvatar );

			// Game extras stuff
			uint64 uiDlcMask = pMachine->GetUint64( "dlcmask" );
			if ( uiDlcMask & ( 1 << L4D2_DLC_NUMBER_BAT ) )
				pPlayerAvatar->SetInt( "bat", 1 );
			if ( uiDlcMask & ( 1 << L4D2_DLC_NUMBER_CSGUNS ) )
				pPlayerAvatar->SetInt( "csguns", 1 );
		}
	}

	// Deliver the keyvalues to the server
	int nRestoreSlot = g_pMatchExtensions->GetIVEngineClient()->GetActiveSplitScreenPlayerSlot();
	g_pMatchExtensions->GetIVEngineClient()->SetActiveSplitScreenPlayerSlot( nSlot );
	g_pMatchExtensions->GetIVEngineClient()->ServerCmdKeyValues( pPlayerAvatar );
	g_pMatchExtensions->GetIVEngineClient()->SetActiveSplitScreenPlayerSlot( nRestoreSlot );
}
#endif

void CMatchTitle::OnEvent( KeyValues *pEvent )
{
	char const *szEvent = pEvent->GetName();
	
	if ( !Q_stricmp( "OnPlayerRemoved", szEvent ) ||
		 !Q_stricmp( "OnPlayerUpdated", szEvent ) )
	{
		MM_Title_RichPresence_PlayersChanged( GetCurrentMatchSessionSettings() );
	}
	else if ( !Q_stricmp( "OnPlayerMachinesConnected", szEvent ) ||
			  !Q_stricmp( "OnPlayerMachinesDisconnected", szEvent ) )
	{
		// Player counts changed on host, update aggregate fields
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
	else if ( !Q_stricmp( "OnProfileDataSaved", szEvent ) )
	{
		// Player profile data updated, recompute skills
		IMatchSession *pMatchSession = g_pMatchFramework->GetMatchSession();
		if ( !pMatchSession )
			return;
		
		IPlayerLocal *player = g_pPlayerManager->GetLocalPlayer( pEvent->GetInt( "iController" ) );
		if ( !player )
			return;

		// Initialize member settings on a temporary copy of session settings
		KeyValues *kvPlayerUpdate = pMatchSession->GetSessionSettings()->MakeCopy();
		KeyValues::AutoDelete autodelete_kvPlayerUpdate( kvPlayerUpdate );

		InitializeMemberSettings( kvPlayerUpdate );

		// Find the updated player info
		KeyValues *pPlayerData = SessionMembersFindPlayer( kvPlayerUpdate, player->GetXUID() );
		if ( !pPlayerData || !pPlayerData->FindKey( "game" ) )
			return;

		// Send the request to the host to update our player info
		KeyValues *pRequest = new KeyValues( "Game::PlayerInfo" );
		KeyValues::AutoDelete autodelete( pRequest );
		pRequest->SetString( "run", "host" );
		pRequest->SetUint64( "xuid", player->GetXUID() );
		pRequest->AddSubKey( pPlayerData->FindKey( "game" )->MakeCopy() );
		pMatchSession->Command( pRequest );
	}
	else if ( !Q_stricmp( "OnMatchSessionUpdate", szEvent ) )
	{
		if ( !Q_stricmp( pEvent->GetString( "state" ), "updated" ) )
		{
			if ( KeyValues *kvUpdate = pEvent->FindKey( "Update" ) )
			{
				MM_Title_RichPresence_Update( GetCurrentMatchSessionSettings(), kvUpdate );
			}
		}
		else if ( !Q_stricmp( pEvent->GetString( "state" ), "created" ) ||
				  !Q_stricmp( pEvent->GetString( "state" ), "ready" ) )
		{
			MM_Title_RichPresence_Update( GetCurrentMatchSessionSettings(), NULL );
		}
		else if ( !Q_stricmp( pEvent->GetString( "state" ), "closed" ) )
		{
			MM_Title_RichPresence_Update( NULL, NULL );
		}
	}
#ifndef SWDS
	else if ( !Q_stricmp( "OnEngineClientSignonStateChange", szEvent ) )
	{
		int nSlot = pEvent->GetInt( "slot" );
		int iOldState = pEvent->GetInt( "old" );
		int iNewState = pEvent->GetInt( "new" );

		if ( iOldState < SIGNONSTATE_CONNECTED &&
			 iNewState >= SIGNONSTATE_CONNECTED )
		{
			SendPreConnectClientDataToServer( nSlot );
		}
	}
	else if ( !Q_stricmp( "OnEngineSplitscreenClientAdded", szEvent ) )
	{
		int nSlot = pEvent->GetInt( "slot" );
		SendPreConnectClientDataToServer( nSlot );
	}
	else if ( !Q_stricmp( "Client::CmdKeyValues", szEvent ) )
	{
		KeyValues *pCmd = pEvent->GetFirstTrueSubKey();
		if ( !pCmd )
			return;

		char const *szCmd = pCmd->GetName();

		if ( !Q_stricmp( "avatarinfo", szCmd ) )
		{
			if ( IMatchSession *pIMatchSession = g_pMatchFramework->GetMatchSession() )
			{
				KeyValues *pRequest = new KeyValues( "Game::Avatar" );
				KeyValues::AutoDelete autodelete( pRequest );

				// If a player is on infected team, then the avatar is infected
				char const *szAvatar = pCmd->GetString( "avatar" );
				char const *szTeam = pCmd->GetString( "team" );
				if ( !Q_stricmp( "Infected", szTeam ) )
					szAvatar = szTeam;

				// Parse out the team and avatar info
				pRequest->SetString( "run", "host" );
				pRequest->SetUint64( "xuid", pCmd->GetUint64( "xuid" ) );
				pRequest->SetString( "avatar", szAvatar );

				pIMatchSession->Command( pRequest );
			}
		}
	}
#endif
}

//
//
//

int CMatchTitle::GetEventDebugID( void )
{
	return EVENT_DEBUG_ID_INIT;
}

void CMatchTitle::FireGameEvent( IGameEvent *pIGameEvent )
{
	// Check if the current match session is on an active game server
	IMatchSession *pMatchSession = g_pMatchFramework->GetMatchSession();
	if ( !pMatchSession )
		return;
	KeyValues *pSessionSettings = pMatchSession->GetSessionSettings();
	char const *szGameServer = pSessionSettings->GetString( "Server/server", "" );
	char const *szSystemLock = pSessionSettings->GetString( "System/lock", "" );
	if ( ( !szGameServer || !*szGameServer ) &&
		( !szSystemLock || !*szSystemLock ) )
		return;

	char const *szGameMode = pSessionSettings->GetString( "Game/mode", "coop" );
	char const *szBaseGameMode = g_pMatchExtL4D->GetGameModeInfo( szGameMode )->GetString( "base", szGameMode );

	// Also don't run on the client when there's a host
	char const *szSessionType = pMatchSession->GetSessionSystemData()->GetString( "type", NULL );
	if ( szSessionType && !Q_stricmp( szSessionType, "client" ) )
		return;

	// Parse the game event
	char const *szGameEvent = pIGameEvent->GetName();
	if ( !szGameEvent || !*szGameEvent )
		return;

	if ( !Q_stricmp( "round_start", szGameEvent ) )
	{
		pMatchSession->UpdateSessionSettings( KeyValues::AutoDeleteInline( KeyValues::FromString(
			"Update",
			" Update { "
				" Game { "
					" state game "
				" } "
			" } "
			) ) );
	}
	else if ( !Q_stricmp( "round_end", szGameEvent ) )
	{
		g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( new KeyValues(
			"OnProfilesWriteOpportunity", "reason", "checkpoint"
			) );
	}
	else if ( !Q_stricmp( "finale_start", szGameEvent ) )
	{
		// Survival/scavenge games are never marked as in finale
		if ( !Q_stricmp( szBaseGameMode, "survival" ) || !Q_stricmp( szBaseGameMode, "scavenge" ) )
			return;

		pMatchSession->UpdateSessionSettings( KeyValues::AutoDeleteInline( KeyValues::FromString(
			"Update",
			" Update { "
				" Game { "
					" state finale "
				" } "
			" } "
			) ) );
	}
	else if ( !Q_stricmp( "game_newmap", szGameEvent ) )
	{
		const char *szMapName = pIGameEvent->GetString( "mapname", "" );

		KeyValues *kvUpdate = KeyValues::FromString(
			"Update",
			" Update { "
				" Game { "
					" state game "
				" } "
			" } "
			);
		KeyValues::AutoDelete autodelete( kvUpdate );

		KeyValues *pInfoMission = NULL;
		KeyValues *pInfoChapter = g_pMatchExtL4D->GetMapInfoByBspName( pSessionSettings, szMapName, &pInfoMission );
		Assert( pInfoChapter && pInfoMission );
		if ( pInfoChapter && pInfoMission )
		{
			kvUpdate->SetString( "Update/Game/campaign", pInfoMission->GetString( "Name" ) );
			kvUpdate->SetInt( "Update/Game/chapter", pInfoChapter->GetInt( "chapter" ) );
		}

		pMatchSession->UpdateSessionSettings( kvUpdate );

		g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( new KeyValues(
			"OnProfilesWriteOpportunity", "reason", "checkpoint"
			) );
	}
	else if ( !Q_stricmp( "difficulty_changed", szGameEvent ) )
	{
		char const *szDifficulty = pIGameEvent->GetString( "strDifficulty", "normal" );

		KeyValues *kvUpdate = KeyValues::FromString(
			"Update",
			" Update { "
				" Game { "
					" difficulty = "
				" } "
			" } "
			);
		KeyValues::AutoDelete autodelete( kvUpdate );

		kvUpdate->SetString( "Update/Game/difficulty", szDifficulty );

		pMatchSession->UpdateSessionSettings( kvUpdate );
	}
	else if ( !Q_stricmp( "server_pre_shutdown", szGameEvent ) )
	{
		char const *szReason = pIGameEvent->GetString( "reason", "quit" );
		if ( !Q_stricmp( szReason, "quit" ) )
		{
			DevMsg( "Received server_pre_shutdown notification - server is shutting down...\n" );

			// Transform the server shutdown event into game end event
			g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( new KeyValues(
				"OnEngineDisconnectReason", "reason", "Server shutting down"
				) );
		}
	}
}

