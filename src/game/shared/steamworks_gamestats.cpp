//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: Uploads KeyValue stats to the new SteamWorks gamestats system.
//
//=============================================================================

#include "cbase.h"
#include "cdll_int.h"
#include "steamworks_gamestats.h"
#include "tier2/tier2.h"
#include "playercollector.h"


#ifdef	GAME_DLL
#include "gameinterface.h"
#elif	CLIENT_DLL
#include "c_playerresource.h"
#include "clientterrorplayer.h"
#include "fmtstr.h"
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

#ifdef	CLIENT_DLL
#define CLIENT_PERF_TABLE "ClientPerfData"
ConVar	steamworks_client_sessionid( "steamworks_client_sessionid","0", FCVAR_HIDDEN, "The client session ID for the new steam works gamestats." );
#endif

// This is used to make sure the clients get the server's session ID. Without this, we won't be able to link client data to the servers
ConVar	steamworks_server_sessionid( "steamworks_server_sessionid","0", FCVAR_REPLICATED | FCVAR_HIDDEN, "The server session ID for the new steam works gamestats." );

// This is used to show when the steam works is uploading stats
ConVar	steamworks_show_uploads( "steamworks_show_uploads","0", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY, "If set to non-zero, will show when submitting tables." );

// This is a stop gap to disable the steam works game stats from ever initializing in the event that we need it
ConVar	steamworks_stats_disable( "steamworks_stats_disable","0", FCVAR_REPLICATED | FCVAR_HIDDEN, "If set to non-zero then no steam works game stats will be used." );

// This is used to control when the stats get uploaded. If we wait until the end of the session, we miss out on all the stats if the server crashes. If we upload as we go, then we will have the data
ConVar	steamworks_immediate_upload( "steamworks_immediate_upload","1", FCVAR_REPLICATED | FCVAR_HIDDEN, "If set to zero the stats will only be uploaded at the end of the session. If set to non-zero, stats will immediately be uploaded." );

#ifdef	CLIENT_DLL
void Show_Steam_Stats_Session_ID( void )
{
	DevMsg( "Client session ID (%s).\n", steamworks_client_sessionid.GetString() );
	DevMsg( "Server session ID (%s).\n", steamworks_server_sessionid.GetString() );
}
static ConCommand ShowSteamStatsSessionID( "ShowSteamStatsSessionID", Show_Steam_Stats_Session_ID, "Prints out the client and server session ID's (developer convar must be set to non-zero).", FCVAR_DEVELOPMENTONLY );
#endif

static CSteamWorksGameStatsUploader g_SteamWorksGameStats;

#ifdef CLIENT_DLL
//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Clients store the server session ID when it changes so they can use it later. We need to do this, because
*				in some cases the server (listen servers) can reset their session ID and then the client won't have a valid one
*/
void ServerSessionIDChangeCallback( IConVar *pConVar, const char *pOldString, float flOldValue )
{
#ifndef _X360
	// Set the "developer" spew group to the value...
	ConVarRef var( pConVar );
	if ( var.IsValid() )
	{
		// Treat the variable as a string, since the sessionID is 64 bit and the convar int interface is only 32 bit.
		const char* pVarString = var.GetString();
		uint64 newServerSessionID = Q_atoi64( pVarString );
		g_SteamWorksGameStats.SetServerSessionID( newServerSessionID );
	}
#endif	
}
#endif

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Returns the time since the epoch
*/
time_t CSteamWorksGameStatsUploader::GetTimeSinceEpoch( void )
{
	time_t aclock;
	time( &aclock );
	return aclock;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Returns a reference to the global object
*/
CSteamWorksGameStatsUploader& GetSteamWorksSGameStatsUploader()
{
	return g_SteamWorksGameStats;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Constructor. Sets up the steam callbacks accordingly depending on client/server dll 
*/
CSteamWorksGameStatsUploader::CSteamWorksGameStatsUploader() : CAutoGameSystem( "CSteamWorksGameStatsUploader" )
#if !defined(NO_STEAM) && defined(GAME_DLL) && !defined(_X360)
,		m_CallbackSteamSessionInfoIssued_Server( this, &CSteamWorksGameStatsUploader::Steam_OnSteamGameStatsIssued_Server )
,		m_CallbackSteamSessionInfoClosed_Server( this, &CSteamWorksGameStatsUploader::Steam_OnSteamGameStatsClosed_Server )
#endif
{

#if !defined(NO_STEAM) && defined(CLIENT_DLL) && !defined(_X360)
	m_CallbackSteamSessionInfoIssued_Client.Register( this, &CSteamWorksGameStatsUploader::Steam_OnSteamGameStatsIssued_Client );
	m_CallbackSteamSessionInfoClosed_Client.Register( this, &CSteamWorksGameStatsUploader::Steam_OnSteamGameStatsClosed_Client );
	m_CallbackSteamOnJoinLobby.Register( this, &CSteamWorksGameStatsUploader::Steam_OnJoinLobby );
	m_CallbackSteamOnInvitedLobby.Register( this, &CSteamWorksGameStatsUploader::Steam_OnInvitedLobby );
	
	m_MatchMakingStats.Clear();
#endif

	Reset();

	// The below data is only reset once per server life since server's only generate one server spawn
#ifdef	GAME_DLL
	memset( m_pzServerIP, 0, ARRAYSIZE(m_pzServerIP) );
	memset( m_pzHostName, 0, ARRAYSIZE(m_pzHostName) );
#endif
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Init function from CAutoGameSystemPerFrame and must return true.
*/
bool CSteamWorksGameStatsUploader::Init()
{
#ifndef _X360
	ListenForGameEvent( "player_first_spawn" );
	ListenForGameEvent( "hostname_changed" );
	ListenForGameEvent( "server_spawn" );
	
#ifdef CLIENT_DLL
	steamworks_server_sessionid.InstallChangeCallback( ServerSessionIDChangeCallback );
	g_pMatchFramework->GetEventsSubscription()->Subscribe( this );

	m_MatchMakingStats.ClearInvites();

	// If we didn't have the game running and we accepted a friend invite, we need to check the launch params.
	// We only want to do this once, for if the player connects this way, then any subsequent games would have this in the launch
	// params and would be incorrect for those games.
	if ( !m_MatchMakingStats.m_bWasInvited )
	{
		if ( CommandLine()->CheckParm( "+connect_lobby" ) != NULL )
		{
			m_MatchMakingStats.m_bWasInvited = true;
		}
	}
#endif
#endif	
	return true;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Shutdown function from CAutoGameSystemPerFrame and can be used to catch when the user types "quit" in the console
*/
void CSteamWorksGameStatsUploader::Shutdown()
{
#if defined(CLIENT_DLL) && !defined(_X360)
	g_pMatchFramework->GetEventsSubscription()->Unsubscribe( this );
#endif
	Reset();
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Gets called every map transition.
*/
void CSteamWorksGameStatsUploader::LevelInitPostEntity()
{
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Sends the evetns to the appropriate dll event handler. This is so we don't have to have a bunch of #ifdef lines
*/
void CSteamWorksGameStatsUploader::FireGameEvent( IGameEvent *event )
{
	if ( !event )
	{
		return;
	}

	const char *pEventName = event->GetName();
	if ( FStrEq( "hostname_changed", pEventName ) )
	{
		const char *pzHostname = event->GetString( "hostname" );
		if ( pzHostname )
		{
			V_strncpy( m_pzHostName, pzHostname, sizeof( m_pzHostName ) );
		}
		else
		{
			V_strncpy( m_pzHostName, "No Host Name", sizeof( m_pzHostName ) );
		}
	}
	else if ( FStrEq( "server_spawn", pEventName ) )
	{
		if ( !m_pzServerIP[0] )
		{
			const char *pzAddress = event->GetString( "address" );
			if ( pzAddress )
			{
				V_snprintf( m_pzServerIP, ARRAYSIZE(m_pzServerIP), "%s:%d", pzAddress, event->GetInt( "port" ) );
			}
			else
			{
				V_strncpy( m_pzServerIP, "No Server Address", sizeof( m_pzServerIP ) );
			}
		}

		if ( !m_pzHostName[0] )
		{
			const char *pzHostname = event->GetString( "hostname" );
			if ( pzHostname )
			{
				V_strncpy( m_pzHostName, pzHostname, sizeof( m_pzHostName ) );
			}
			else
			{
				V_strncpy( m_pzHostName, "No Host Name", sizeof( m_pzHostName ) );
			}
		}

		if ( !m_pzMapStart[0] )
		{
			const char *pzMapName = event->GetString( "mapname" );
			if ( pzMapName )
			{
				V_strncpy( m_pzMapStart, pzMapName, sizeof( m_pzMapStart ) );
			}
			else
			{
				V_strncpy( m_pzMapStart, "No Map Name", sizeof( m_pzMapStart ) );
			}
		}
	}
	else if ( FStrEq( "player_first_spawn", pEventName ) )
	{
#if !defined(_X360)
		// The initialize function protects against re-entry so it's safe to call multiple times
		InitializeSystem();
#endif

#ifdef	GAME_DLL
		// This will let us know how many humans were in the game the last time a player joined
		m_HumanCntInGame = GetHumanCountInGame();
#endif
	}

#ifdef	GAME_DLL
	FireGameEventServer( event );
#endif

#ifdef	CLIENT_DLL
	FireGameEventClient( event );
#endif

}

#ifdef	CLIENT_DLL
//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	The client event handler
*/
void CSteamWorksGameStatsUploader::FireGameEventClient( IGameEvent *event )
{
#ifndef	_X360
	if ( !event )
	{
		return;
	}
#endif
}
#elif	GAME_DLL
//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	The server event handler
*/
void CSteamWorksGameStatsUploader::FireGameEventServer( IGameEvent *event )
{
#ifndef	_X360
	if ( !event )
	{
		return;
	}
#endif
}
#endif

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Sets our exit code
*/
void CSteamWorksGameStatsUploader::SetExitStatus(EGameStatsExitType status)
{
	m_ExitCode = status;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Uploads the "Session" data which all servers/clients across all games submit. It's the 
*				most basic and common table
*/
void CSteamWorksGameStatsUploader::SendSessionStats()
{
#ifndef _X360
	if ( !m_SessionID )
	{
		Reset();
		return;
	}

	// Need to refresh the interface in case the engine has already unloaded the steam api
	m_SteamWorksInterface = GetInterface();

	// Let's upload the session data if we are collecting it
	if ( IsCollectingAnyData() && m_SteamWorksInterface )
	{
		// Add the match making data
#if defined(CLIENT_DLL) && !defined(_X360) && !defined(NO_STEAM)
		AddMatchMakingStats();
#endif

		for ( int i=0; i<m_StatsToSend.Count(); ++i )
		{
			ParseKeyValuesAndSendStats( m_StatsToSend[i] );
			m_StatsToSend[i]->deleteThis();
		}

		m_StatsToSend.RemoveAll();

		// Flag that we have initiated stat uploading
		m_UploadedStats = true;

		// Get the current time stamp
		m_EndTime = GetTimeSinceEpoch();
#ifdef CLIENT_DLL
		m_SteamWorksInterface->AddSessionAttributeInt64( m_SessionID, "ServerSessionID", m_ServerSessionID );
#endif
		m_SteamWorksInterface->AddSessionAttributeInt( m_SessionID, "FriendsInGame", m_FriendCntInGame );
		m_SteamWorksInterface->AddSessionAttributeInt( m_SessionID, "StartTime", m_StartTime );		
		m_SteamWorksInterface->AddSessionAttributeInt( m_SessionID, "EndTime", m_EndTime );
		m_SteamWorksInterface->AddSessionAttributeInt( m_SessionID, "AppID", m_iAppID );
		m_SteamWorksInterface->AddSessionAttributeString( m_SessionID, "ServerIP", m_pzServerIP );
		m_SteamWorksInterface->AddSessionAttributeString( m_SessionID, "ServerName", m_pzHostName );
		m_SteamWorksInterface->AddSessionAttributeString( m_SessionID, "StartMap", m_pzMapStart);
		m_SteamWorksInterface->AddSessionAttributeInt( m_SessionID, "PlayersInGame", m_HumanCntInGame );
		m_SteamWorksInterface->EndSession( m_SessionID, m_EndTime, m_ExitCode );
	}
#endif
	Reset();

}


#ifdef	CLIENT_DLL
//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	All clients submit the "perf" data. This is a nested KeyValue object so we are cherry picking
*				the actual data out. This is common across all games.
*/
void CSteamWorksGameStatsUploader::AddClientPerfData( KeyValues *pKV )
{
#ifndef _X360
	if ( !pKV || !m_SessionID )
		return;

	// Always good to refresh the interface since steam can unload at strange times
	m_SteamWorksInterface = GetInterface();

	if ( !m_SteamWorksInterface )
		return;

	RTime32 currentTime = GetTimeSinceEpoch();
	uint64 iTableID = 0;
	m_SteamWorksInterface->AddNewRow( &iTableID, m_SessionID, CLIENT_PERF_TABLE );

	if ( !iTableID )
	{
		return;
	}

	WriteInt64ToTable( m_SessionID, iTableID, "SessionID");
	WriteIntToTable( currentTime, iTableID, "TimeSubmitted");
	WriteStringToTable( pKV->GetString( "Map/mapname" ), iTableID, "MapID");
	WriteIntToTable( pKV->GetInt( "appid" ), iTableID, "AppID");
	WriteFloatToTable( pKV->GetFloat( "Map/perfdata/AvgFPS" ), iTableID, "AvgFPS");
	WriteFloatToTable( pKV->GetFloat( "map/perfdata/MinFPS" ), iTableID, "MinFPS");
	WriteFloatToTable( pKV->GetFloat( "Map/perfdata/MaxFPS" ), iTableID, "MaxFPS");
	WriteStringToTable( pKV->GetString( "CPUID" ), iTableID, "CPUID");
	WriteFloatToTable( pKV->GetFloat( "CPUGhz" ), iTableID, "CPUGhz");
	WriteIntToTable( pKV->GetInt( "NumCores" ), iTableID, "NumCores");
	WriteStringToTable( pKV->GetString( "GPUDrv" ), iTableID, "GPUDrv");
	WriteIntToTable( pKV->GetInt( "GPUVendor" ), iTableID, "GPUVendor");
	WriteIntToTable( pKV->GetInt( "GPUDeviceID" ), iTableID, "GPUDeviceID");
	WriteIntToTable( pKV->GetInt( "GPUDriverVersion" ), iTableID, "GPUDriverVersion");
	WriteIntToTable( pKV->GetInt( "DxLvl" ), iTableID, "DXLvl");
	WriteIntToTable( pKV->GetBool( "Map/Windowed" ), iTableID, "Windowed");
	WriteIntToTable( pKV->GetBool( "Map/WindowedNoBorder" ), iTableID, "WindowedNoBorder");
	WriteIntToTable( pKV->GetInt( "width" ), iTableID, "Width");
	WriteIntToTable( pKV->GetInt( "height" ), iTableID, "Height");
	WriteIntToTable( pKV->GetInt( "Map/UsedVoice" ), iTableID, "Usedvoiced");
	WriteStringToTable( pKV->GetString( "Map/Language" ), iTableID, "Language");
	WriteFloatToTable( pKV->GetFloat( "Map/perfdata/AvgServerPing" ), iTableID, "AvgServerPing");
	WriteIntToTable( pKV->GetInt( "Map/Caption" ), iTableID, "IsCaptioned");
	WriteIntToTable( pKV->GetInt( "Map/Cheats" ), iTableID, "Cheats");
	WriteIntToTable( pKV->GetInt( "Map/MapTime" ), iTableID, "MapTime");
	

	m_SteamWorksInterface->CommitRow( iTableID );
#endif
}
#endif

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Creates a table from the KeyValue file. Do NOT send nested KeyValue objects into this function!
*/
EResult CSteamWorksGameStatsUploader::AddStatsForUpload( KeyValues *pKV )
{
#ifndef	_X360
	// If the stat system is disabled, then don't accept the keyvalue
	if ( steamworks_stats_disable.GetInt() )
	{
		if ( pKV )
		{
			pKV->deleteThis();
		}
		
		return k_EResultNoConnection;
	}

	if ( pKV )
	{
		// Do we want to immediately upload the stats?
		if ( steamworks_immediate_upload.GetInt() )
		{
			ParseKeyValuesAndSendStats( pKV );
			pKV->deleteThis();
		}
		else
		{
			m_StatsToSend.AddToTail( pKV );
		}
		return k_EResultOK;
	}
#else	
	if ( pKV )
	{
		pKV->deleteThis();
	}
#endif
	return k_EResultFail;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Verifies that we have a valid interface and will attempt to obtain a new one if we don't.
*/
bool CSteamWorksGameStatsUploader::VerifyInterface( void )
{
#ifndef _X360
	if ( !m_SteamWorksInterface )
	{
		m_SteamWorksInterface = GetInterface();
		if ( !m_SteamWorksInterface )
		{
			return false; 
		}
	}
#endif
	return true;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Clears out the data
*/
void CSteamWorksGameStatsUploader::Reset()
{
	steamworks_server_sessionid.SetValue( 0 );
#ifdef	CLIENT_DLL
	steamworks_client_sessionid.SetValue( 0 );
	m_ServerSessionID = 0;
#endif
#ifndef _X360
	m_SteamWorksInterface = NULL;
#endif
	m_ExitCode = k_EGameStatsExitDefaultValue;

	m_RequestingInterface = false;
	m_UploadedStats = false;
	m_UserID = 0;
	m_iAppID = 0;

	// Server's only generate a server_spawn message once so we don't want to clear this info out everytime
#ifdef	CLIENT_DLL
	memset( m_pzServerIP, 0, ARRAYSIZE(m_pzServerIP) );
	memset( m_pzHostName, 0, ARRAYSIZE(m_pzHostName) );
#endif
	memset( m_pzMapStart, 0, ARRAYSIZE(m_pzMapStart) );

	m_SessionID = 0;
	m_bCollectingAny = false;
	m_bCollectingDetails = false;
	m_StartTime = 0;
	m_EndTime = 0;
	m_HumanCntInGame = 0;
	m_FriendCntInGame = 0;
	
	for ( int i=0; i<m_StatsToSend.Count(); ++i )
	{
		m_StatsToSend[i]->deleteThis();
	}
	m_StatsToSend.RemoveAll();
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Calculates the number of humans in the game
*/
int CSteamWorksGameStatsUploader::GetHumanCountInGame()
{
	// Now lets check to see if the game is about to end because of no more Human players
	PlayerCollector connectedPlayers( TEAM_ANY, PlayerCollector::DEAD | PlayerCollector::ALIVE | PlayerCollector::GHOST, NUM_ZOMBIE_CLASSES, PlayerCollector::HUMAN );
	ForEachTerrorPlayer( connectedPlayers );

	return connectedPlayers.m_playerVector.Count();
}

#ifdef	CLIENT_DLL
//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Calculates the number of friends in the game
*/
#ifndef	_X360
int CSteamWorksGameStatsUploader::GetFriendCountInGame()
{
	// Get the number of steam friends in game
	int friendsInOurGame = 0;


	// Do we have access to the steam API?
	if ( AccessToSteamAPI() )
	{
		CSteamID m_SteamID = steamapicontext->SteamUser()->GetSteamID();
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
						
						uint64 uiFriendID = friendID.ConvertToUint64();
						// Did any of our friends invite us?
						if ( !m_MatchMakingStats.m_bWasInvited && m_MatchMakingStats.m_InvitedLobbyID.Find(uiFriendID) != -1 )
						{
							m_MatchMakingStats.m_bWasInvited = true;
						}
					}
				}
			}
		}
	}

	return friendsInOurGame;
}
#endif	
//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Sets the server session ID but ONLY if it's 0. We are using this to avoid a race 
*				condition where a server sends their session stats before a client does, thereby,
*				resetting the client's server session ID to 0.
*/
void CSteamWorksGameStatsUploader::SetServerSessionID( uint64 serverID )
{
	if ( serverID )
	{
		m_ServerSessionID = serverID;
	}
}

#endif

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Gets the interface, sets up our callback and determines the server type
*/
#ifndef _X360
EResult CSteamWorksGameStatsUploader::InitializeSystem()
{
	// If we have disabled steam works game stats, don't initialize
	if ( steamworks_stats_disable.GetInt() )
	{
		return k_EResultAccessDenied;
	}

#ifdef	GAME_DLL
	// If our server convar isn't set with our session ID and we have a valid session ID, set it
	if ( m_SessionID && m_SessionID != steamworks_server_sessionid.GetInt() )
	{
		steamworks_server_sessionid.SetValue( (int)m_SessionID );
	}
#endif
	// Have we already initialized the system and got the server's session id?
	if ( m_SessionID )
	{
		return k_EResultOK;
	}

	// We are already waiting for a callback so don't nothing to do here
	if ( m_RequestingInterface )
	{
		return k_EResultPending;
	}

	// There's nothing we can do right now. Need to wait until the engine sets up the steam connection
	if ( !AccessToSteamAPI() )
	{
		return k_EResultNoConnection;
	}

	m_StartTime = GetTimeSinceEpoch();
	m_SteamWorksInterface = GetInterface();
	if ( m_SteamWorksInterface )
	{
		int accountType = k_EGameStatsAccountType_Steam;

		// On listen servers, both DLL's will get callbacks when one DLL requests the interface so we need a flag to know when it's our callback
		m_RequestingInterface = true;
#ifdef	GAME_DLL
		if ( engine->IsDedicatedServerForXbox() )
		{
			accountType = k_EGameStatsAccountType_Xbox;
		}
		else if ( engine->IsDedicatedServer() )
		{
			accountType = k_EGameStatsAccountType_SteamGameServer;
		}
#endif

		// This initiates a callback that will get us our "session ID". Without the ID, we do not have a valid connection
		m_SteamWorksInterface->GetNewSession( accountType, m_UserID, m_iAppID, m_StartTime );
		return k_EResultOK;
	}
	return k_EResultFail;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Determines if the system can connect to steam
*/
bool CSteamWorksGameStatsUploader::AccessToSteamAPI( void )
{

#if defined( GAME_DLL ) && !defined( NO_STEAM )
	return ( Steam3Server().SteamGameServer() && g_pSteamClientGameServer && Steam3Server().SteamGameServerUtils() );
#elif	CLIENT_DLL
	return ( steamapicontext && steamapicontext->SteamUser() && steamapicontext->SteamUser()->BLoggedOn() && steamapicontext->SteamFriends() && steamapicontext->SteamMatchmaking() );
#endif
	return false;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Wrapper function to write an int32 to a table given the row name
*/
EResult CSteamWorksGameStatsUploader::WriteIntToTable( const int value, uint64 iTableID, const char *pzRow )
{
	if ( !VerifyInterface() )
		return k_EResultNoConnection;

	return m_SteamWorksInterface->AddRowAttributeInt( iTableID, pzRow, value );	
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Wrapper function to write an int64 to a table given the row name
*/
EResult CSteamWorksGameStatsUploader::WriteInt64ToTable( const uint64 value, uint64 iTableID, const char *pzRow )
{
	if ( !VerifyInterface() )
		return k_EResultNoConnection;

	return m_SteamWorksInterface->AddRowAttributeInt64( iTableID, pzRow, value );
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Wrapper function to write an float to a table given the row name
*/
EResult CSteamWorksGameStatsUploader::WriteFloatToTable( const float value, uint64 iTableID, const char *pzRow )
{
	if ( !VerifyInterface() )
		return k_EResultNoConnection;

	return m_SteamWorksInterface->AddRowAttributeFloat( iTableID, pzRow, value );
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Wrapper function to write an string to a table given the row name
*/
EResult CSteamWorksGameStatsUploader::WriteStringToTable( const char *value, uint64 iTableID, const char *pzRow )
{
	if ( !VerifyInterface() )
		return k_EResultNoConnection;

	return m_SteamWorksInterface->AddRowAtributeString( iTableID, pzRow, value );
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	There's no guarantee that your interface pointer will persist across level transitions,
*				so this function will update your interface.
*/
ISteamGameStats* CSteamWorksGameStatsUploader::GetInterface( void )
{
	HSteamUser hSteamUser = 0;
	HSteamPipe hSteamPipe = 0;

#if defined( GAME_DLL ) && !defined( NO_STEAM )
	if ( Steam3Server().SteamGameServer() && Steam3Server().SteamGameServerUtils() )
	{
		m_UserID = Steam3Server().SteamGameServer()->GetSteamID().ConvertToUint64();
		m_iAppID = Steam3Server().SteamGameServerUtils()->GetAppID();
		hSteamUser = SteamGameServer_GetHSteamUser();
		hSteamPipe = SteamGameServer_GetHSteamPipe();
	}

	// Now let's get the interface for dedicated servers
	if ( g_pSteamClientGameServer && engine && (engine->IsDedicatedServerForXbox() || engine->IsDedicatedServer()) )
	{
		return (ISteamGameStats*)g_pSteamClientGameServer->GetISteamGenericInterface( hSteamUser, hSteamPipe, STEAMGAMESTATS_INTERFACE_VERSION );
	}	
#elif	CLIENT_DLL
	if ( steamapicontext && steamapicontext->SteamUser() && steamapicontext->SteamUtils() )
	{
		m_UserID = steamapicontext->SteamUser()->GetSteamID().ConvertToUint64();
		m_iAppID = steamapicontext->SteamUtils()->GetAppID();
		hSteamUser = steamapicontext->SteamUser()->GetHSteamUser();
		hSteamPipe = GetHSteamPipe();
	}
#endif

	// Listen server have access to SteamClient
	if ( SteamClient() )
	{
		return (ISteamGameStats*)SteamClient()->GetISteamGenericInterface( hSteamUser, hSteamPipe, STEAMGAMESTATS_INTERFACE_VERSION );
	}
	// If we haven't returned already, then we can't get access to the interface
	return NULL;
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Parses all the keyvalue files we've been sent and creates tables from them and uploads them
*				
*/
EResult CSteamWorksGameStatsUploader::ParseKeyValuesAndSendStats( KeyValues *pKV )
{

	if ( !pKV )
	{
		return k_EResultFail;
	}

	if ( !IsCollectingAnyData() )
	{
		return k_EResultFail;
	}

	// Refresh the interface in case steam has unloaded
	m_SteamWorksInterface = GetInterface();
	
	if ( !m_SteamWorksInterface )
	{
		return k_EResultNoConnection;
	}

	const char *pzTable = pKV->GetName();

	if ( steamworks_show_uploads.GetInt() )
	{
#ifdef	CLIENT_DLL
		DevMsg( "Client submitting table (%s).\n", pzTable );
#elif	GAME_DLL
		DevMsg( "Server submitting table (%s).\n", pzTable );
#endif
	}

	uint64 iTableID = 0;
	m_SteamWorksInterface->AddNewRow( &iTableID, m_SessionID, pzTable );

	if ( !iTableID )
	{
		return k_EResultFail;
	}

	WriteInt64ToTable( m_SessionID, iTableID, "SessionID" );
#ifdef	CLIENT_DLL
	WriteInt64ToTable( m_ServerSessionID, iTableID, "ServerSessionID" );
#endif

	// Now we need to loop over all the keys in pKV and add the name and value
	for ( KeyValues *pData = pKV->GetFirstSubKey() ; pData != NULL ; pData = pData->GetNextKey() )
	{
		const char *name = pData->GetName();
		switch ( pData->GetDataType() )
		{
		case KeyValues::TYPE_STRING:	WriteStringToTable( pKV->GetString( name ), iTableID, name );
			break;
		case KeyValues::TYPE_INT:		WriteIntToTable( pKV->GetInt( name ), iTableID, name );
			break;
		case KeyValues::TYPE_FLOAT:		WriteFloatToTable( pKV->GetFloat( name ), iTableID, name );
			break;
		case KeyValues::TYPE_UINT64:	WriteInt64ToTable( pKV->GetUint64( name ), iTableID, name );
			break;
		};
	}

	EResult res = m_SteamWorksInterface->CommitRow( iTableID );
	if ( res != k_EResultOK )
	{
		char pzMessage[MAX_PATH] = {0};
		V_snprintf( pzMessage, ARRAYSIZE(pzMessage), "Failed To Submit table %s", pzTable );
		Assert( pzMessage );
	}
	return res;
}

#ifndef	NO_STEAM
#ifdef	CLIENT_DLL
//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	The steam client callback. Used to get our session ID
*/
void CSteamWorksGameStatsUploader::Steam_OnSteamGameStatsIssued_Client( GameStatsSessionIssued_t *pGameStatsSessionInfo )
{
	if ( !m_RequestingInterface )
	{
		return;
	}

	m_RequestingInterface = false;

	if ( !pGameStatsSessionInfo )
	{
		return;
	}

	if ( pGameStatsSessionInfo->m_eResult != k_EResultOK )
	{
		return;
	}

	// Store our data from the callback. This will be used to know how much data we need to upload
	m_SessionID = pGameStatsSessionInfo->m_ulSessionID;
	steamworks_client_sessionid.SetValue( int(m_SessionID) );
	m_bCollectingAny = pGameStatsSessionInfo->m_bCollectingAny;
	m_bCollectingDetails = pGameStatsSessionInfo->m_bCollectingDetails;


	m_FriendCntInGame = GetFriendCountInGame();
	m_HumanCntInGame = GetHumanCountInGame();

	// We can clear the invites here.
	m_MatchMakingStats.ClearInvites();
}
//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	The steam client callback to notify us that we've submitted stats.
*/
void CSteamWorksGameStatsUploader::Steam_OnSteamGameStatsClosed_Client( GameStatsSessionClosed_t *pGameStatsSessionInfo )
{
	if ( !m_UploadedStats )
		return;

	m_UploadedStats = false;
}
#elif	GAME_DLL
//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	The steam server callback. Used to get our session ID which the server sends to the clients
*/
void CSteamWorksGameStatsUploader::Steam_OnSteamGameStatsIssued_Server( GameStatsSessionIssued_t *pGameStatsSessionInfo )
{
	if ( !m_RequestingInterface )
	{
		return;
	}

	m_RequestingInterface = false;

	if ( !pGameStatsSessionInfo )
	{
		return;
	}

	if ( pGameStatsSessionInfo->m_eResult != k_EResultOK )
	{
		return;
	}

	// Store our data from the callback. This will be used to know how much data we need to upload
	m_SessionID = pGameStatsSessionInfo->m_ulSessionID;
	m_bCollectingAny = pGameStatsSessionInfo->m_bCollectingAny;
	m_bCollectingDetails = pGameStatsSessionInfo->m_bCollectingDetails;

	// set the server session ID so that clients can use it in their tables. This allows us to link the client and server data

	steamworks_server_sessionid.SetValue( int(m_SessionID) );
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	The steam server callback to notify us that we've submitted stats.
*/
void CSteamWorksGameStatsUploader::Steam_OnSteamGameStatsClosed_Server( GameStatsSessionClosed_t *pGameStatsSessionInfo )
{
	if ( !m_UploadedStats )
		return;

	m_UploadedStats = false;
}
#endif

#endif // #ifndef _X360
#endif

#if defined(CLIENT_DLL) && !defined(_X360)
void CSteamWorksGameStatsUploader::OnEvent( KeyValues *pEvent )
{
	if ( !pEvent )
		return;

	//Msg( "GS Event:\n" );
	//KeyValuesDumpAsDevMsg( pEvent, 1, 0 );
	//Msg( "\tSession:\n" );
	//IMatchSession *pSession = g_pMatchFramework->GetMatchSession();
	//KeyValuesDumpAsDevMsg( pSession ? pSession->GetSessionSettings() : NULL, 1, 0 );

	if ( !Q_stricmp( "OnMatchSessionUpdate", pEvent->GetName() ) )
	{

		if ( !Q_stricmp( "progress", pEvent->GetString( "state" ) ) ) 
		{
			// Need to reset the match making stats here in case the user backs out of a lobby before entering a game
			m_MatchMakingStats.Clear();

			IMatchSession *pSession = g_pMatchFramework->GetMatchSession();
			KeyValues *pSettings = pSession ? pSession->GetSessionSettings() : NULL;

			if ( !pSettings )
				return;

			extern ConVar mp_gamemode;
			const char *mode = mp_gamemode.GetString();
			m_MatchMakingStats.m_bTeamGame = Q_strncmp( mode, "team", 4 ) == 0;
			const char *szPermissionType = pSettings->GetString( "system/access", "" );
			if ( !Q_stricmp( szPermissionType, "friends") )
			{
				m_MatchMakingStats.m_bPrivateGame = true;
			}

			// Store off the server name (if there's one) and the server type (listen, dedicated).
			const char *szServerType = pSettings->GetString( "Options/server", "" );
			if ( szServerType[0] )
			{
				Q_strncpy( m_MatchMakingStats.m_szServerType, szServerType, ARRAYSIZE(m_MatchMakingStats.m_szServerType) );
			}

			const char *szServerName = pSettings->GetString( "Server/name", "" );

			if ( szServerName[0] )
			{
				Q_strncpy( m_MatchMakingStats.m_szServerName, szServerName, ARRAYSIZE(m_MatchMakingStats.m_szServerName) );
			}


			const char *szSearchType = pSettings->GetString( "Options/action", "" );
			if ( !Q_stricmp( "joinsession", szSearchType ) )
			{
				// joining a friends/lan game
				Q_strncpy( m_MatchMakingStats.m_szSearchType, szSearchType, ARRAYSIZE(m_MatchMakingStats.m_szSearchType) );
			}
			else if ( !Q_stricmp( "quickmatch", szSearchType ) )
			{
				// searching for a quick match game
				Q_strncpy( m_MatchMakingStats.m_szSearchType, szSearchType, ARRAYSIZE(m_MatchMakingStats.m_szSearchType) );
			}
			else if ( !Q_stricmp( "custommatch", szSearchType ) )
			{
				// Used the more search options in the "Play Online"
				Q_strncpy( m_MatchMakingStats.m_szSearchType, szSearchType, ARRAYSIZE(m_MatchMakingStats.m_szSearchType) );
			}
			else if ( !Q_stricmp( "", szSearchType ) )
			{
				const char *szProgress = pEvent->GetString( "progress" );
				const char *szName = pSettings->GetName();
				if ( szProgress && !Q_stricmp( "creating", szProgress ) )
				{
					// creating my own lobby
					Q_strncpy( m_MatchMakingStats.m_szSearchType, szProgress, ARRAYSIZE(m_MatchMakingStats.m_szSearchType) );
				}				
				else if ( szName && !Q_stricmp( "Rollup", szName ) )
				{
					// Picked a "Play Online" item
					Q_strncpy( m_MatchMakingStats.m_szSearchType, "Play Online", ARRAYSIZE(m_MatchMakingStats.m_szSearchType) );
				}
			}

			// Now lets check to see if we're playing on a steam group server
			IServerManager *mgr = g_pMatchFramework->GetMatchSystem()->GetUserGroupsServerManager();

			if ( !mgr )
				return;

			int iNumServers = mgr->GetNumServers();

			// steam groups games
			for( int i = 0; i < iNumServers; ++i )
			{
				IMatchServer *pServer = mgr->GetServerByIndex( i );
				if ( !pServer )
					continue;

				KeyValues *pServerDetails = pServer->GetGameDetails();
				if ( !pServerDetails )
					continue;

				char const *szName = pServerDetails->GetString( "Server/name", NULL );
				if ( !szName || !*szName )
					continue;

				// Is our server name one of our Group Servers?
				if ( !Q_strcmp( szName, m_MatchMakingStats.m_szServerName ) )
				{
					m_MatchMakingStats.m_bGroupServer = true;
					break;
				}
			}
		}
		else if ( !Q_stricmp( "updated", pEvent->GetString( "state" ) ) ) 
		{
			IMatchSession *pSession = g_pMatchFramework->GetMatchSession();
			KeyValues *pSettings = pSession ? pSession->GetSessionSettings() : NULL;

			if ( !pSettings )
				return;

			const char *szLocking = pSettings->GetString( "system/lock", NULL );

			// we get lots of "updated" events, but if there's the lock keyword, then we are not changing lobby data.
			if ( szLocking )
			{
				if ( !Q_stricmp( "starting", szLocking ) ) 
				{
					m_MatchMakingStats.m_LobbyExitTime = GetTimeSinceEpoch();

					// Found out how many machines are in the lobby:
					int iNumMachines = pSettings->GetInt( "members/numMachines", 0 );
					uint64 uiLocalPlayerXuid = steamapicontext->SteamUser()->GetSteamID().ConvertToUint64();
					for ( int k=0; k < iNumMachines ; ++k )
					{
						CFmtStr machineX("members/machine%d/player0/xuid", k );
						uint64 uiPlayerXuid = pSettings->GetUint64( machineX.Access(), 0 );
						if ( uiPlayerXuid == uiLocalPlayerXuid )
						{
							// Get our skill
							CFmtStr machineX("members/machine%d/player0/game/sk_versus", k );
							m_MatchMakingStats.m_iSkill = pSettings->GetInt( machineX.Access(), -1 );
							break;
						}
					}
				}
				// In the case where the player votes to return to lobby, we need to spoof their lobby enter time
				else if ( !Q_stricmp( "endgame", szLocking ) ) 
				{
					m_MatchMakingStats.m_LobbyEnterTime = GetTimeSinceEpoch();
				}
				return;
			}

			if ( !Q_stricmp( pSettings->GetString( "system/access", "" ), "friends") )
			{
				m_MatchMakingStats.m_bPrivateGame = true;
			}
			else if ( !Q_stricmp( pSettings->GetString( "system/access", "" ), "public") )
			{
				m_MatchMakingStats.m_bPrivateGame = false;
			}

			const char *szServerType = pSettings->GetString( "Options/server", "" );
			if ( szServerType[0] )
			{
				Q_strncpy( m_MatchMakingStats.m_szServerType, szServerType, ARRAYSIZE(m_MatchMakingStats.m_szServerType) );
			}
		} 
	}
	else if ( !Q_stricmp( "OnEngineLevelLoadingFinished", pEvent->GetName() ) )
	{
		UpdateIsLobbyLeader();

		IMatchSession *pSession = g_pMatchFramework->GetMatchSession();
		KeyValues *pSettings = pSession ? pSession->GetSessionSettings() : NULL;

		if ( !pSettings )
			return;

		// When accepting an invite, it's possible to not have obtained this info so we double check for it
		if ( !m_MatchMakingStats.m_szServerType[0] )
		{
			const char *szServerType = pSettings->GetString( "Options/server", "" );
			if ( szServerType[0] )
			{
				Q_strncpy( m_MatchMakingStats.m_szServerType, szServerType, ARRAYSIZE(m_MatchMakingStats.m_szServerType) );
			}
		}
	}
}


//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Determines if the local player is the lobby leader for the current game
*/
void CSteamWorksGameStatsUploader::UpdateIsLobbyLeader( void )
{
	if ( g_pMatchFramework )
	{
		IMatchSession *pMatchSession = g_pMatchFramework->GetMatchSession();
		XUID xuidLeader = pMatchSession ? pMatchSession->GetSessionSystemData()->GetUint64( "xuidHost" ) : 0ull;
		if ( xuidLeader )
		{
			player_info_t pi;

			C_TerrorPlayer *pPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
			if ( pPlayer && engine && engine->GetPlayerInfo( pPlayer->entindex(), &pi ) )
			{
				m_MatchMakingStats.m_ulMyXuid = pi.xuid;
				m_MatchMakingStats.m_bIsLobbyLeader = ( xuidLeader == pi.xuid );
			}
		}
	}
}
void CSteamWorksGameStatsUploader::AddMatchMakingStats( void )
{
	int iLobbyTime = (int)difftime(m_MatchMakingStats.m_LobbyExitTime, m_MatchMakingStats.m_LobbyEnterTime );
	iLobbyTime = iLobbyTime < 0 ? 0 : iLobbyTime;

	// Create the table and add the stats
	KeyValues *matchData = new KeyValues( "MatchMaking" );
	extern ConVar mp_gamemode;

	matchData->SetInt( "LobbyLeader", m_MatchMakingStats.m_bIsLobbyLeader );
	matchData->SetInt( "FriendCount", m_FriendCntInGame );
	matchData->SetString( "GameModeID", mp_gamemode.GetString() );
	matchData->SetInt( "LobbyTime", iLobbyTime );
	matchData->SetBool( "PrivateGame", m_MatchMakingStats.m_bPrivateGame );
	matchData->SetBool( "TeamGame", m_MatchMakingStats.m_bTeamGame );
	matchData->SetBool( "WasInvited", m_MatchMakingStats.m_bWasInvited );
	matchData->SetBool( "GroupServer", m_MatchMakingStats.m_bGroupServer );
	matchData->SetString( "SearchType", m_MatchMakingStats.m_szSearchType );
	matchData->SetString( "ServerType", m_MatchMakingStats.m_szServerType );
	matchData->SetUint64( "XUID", m_MatchMakingStats.m_ulMyXuid );
	matchData->SetInt( "MMSkill", m_MatchMakingStats.m_iSkill );

	matchData->SetUint64( "TimeSubmitted", GetTimeSinceEpoch() );	
	ParseKeyValuesAndSendStats( matchData );
}

#if !defined(NO_STEAM)
//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Called when the player first enters a lobby. This is NOT called when voting to return to lobby though.
*/
void CSteamWorksGameStatsUploader::Steam_OnJoinLobby( LobbyEnter_t *pLobbyData )
{
	if ( pLobbyData && pLobbyData->m_EChatRoomEnterResponse == k_EChatMemberStateChangeEntered )
	{
		m_MatchMakingStats.m_LobbyEnterTime = GetTimeSinceEpoch();
	}
}

//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Called when the player is invited to a lobby.
*/
void CSteamWorksGameStatsUploader::Steam_OnInvitedLobby( GameLobbyJoinRequested_t *pLobbyData )
{
	if ( pLobbyData && pLobbyData->m_steamIDFriend.IsValid() )
	{
		uint64 uiFriendID = pLobbyData->m_steamIDFriend.ConvertToUint64();

		if ( m_MatchMakingStats.m_InvitedLobbyID.InvalidIndex() == m_MatchMakingStats.m_InvitedLobbyID.Find( uiFriendID ) )
		{
			m_MatchMakingStats.m_InvitedLobbyID.AddToTail( uiFriendID );	
		}
	}
}
#endif
#endif