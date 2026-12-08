//===== Copyright © 1996-2009, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
//===========================================================================//

#include "mm_title_richpresence.h"
#include "left4dead2.spa.h"

#include "matchext_l4d.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//
// Mapping of context values
//

ContextValue_t g_pcv_CONTEXT_STATE[] = {
	{ "game",			CONTEXT_STATE_GAME },
	{ "finale",			CONTEXT_STATE_FINALE },
	{ NULL,				CONTEXT_STATE_LOBBY },
};

ContextValue_t g_pcv_CONTEXT_DIFFICULTY[] = {
	{ "easy",			CONTEXT_DIFFICULTY_EASY },
	{ "hard",			CONTEXT_DIFFICULTY_HARD },
	{ "impossible",		CONTEXT_DIFFICULTY_IMPOSSIBLE },
	{ NULL,				CONTEXT_DIFFICULTY_NORMAL },
};

ContextValue_t g_pcv_CONTEXT_ACCESS[] = {
	{ "public",		CONTEXT_ACCESS_PUBLIC },
	{ "friends",	CONTEXT_ACCESS_FRIENDS },
	{ NULL,			CONTEXT_ACCESS_PRIVATE },
};


//
// User context and property setting
//

static void SetAllUsersContext( DWORD dwContextId, DWORD dwValue, bool bAsync = true )
{
#ifdef _X360
	for ( int k = 0; k < ( int ) XBX_GetNumGameUsers(); ++ k )
	{
		if ( XBX_GetUserIsGuest( k ) )
			continue;
		int iCtrlr = XBX_GetUserId( k );
		if ( bAsync )
			XUserSetContextEx( iCtrlr, dwContextId, dwValue, MMX360_NewOverlappedDormant() );
		else
			XUserSetContext( iCtrlr, dwContextId, dwValue );
	}
#endif
}

static void SetAllUsersProperty( DWORD dwPropertyId, DWORD cbValue, void const *pvValue )
{
#ifdef _X360
	for ( int k = 0; k < ( int ) XBX_GetNumGameUsers(); ++ k )
	{
		if ( XBX_GetUserIsGuest( k ) )
			continue;
		int iCtrlr = XBX_GetUserId( k );
		XUserSetPropertyEx( iCtrlr, dwPropertyId, cbValue, pvValue, MMX360_NewOverlappedDormant() );
	}
#endif
}

DWORD GetGameModeContext( char const *szValue )
{
	DWORD dwContext = CONTEXT_GAME_MODE_COOP; // default to coop
	KeyValues *pGameModeKV = g_pMatchExtL4D->GetGameModeInfo( szValue );
	if ( pGameModeKV )
	{
		dwContext = (DWORD)pGameModeKV->GetInt( "x360ctx", -1 );
		if ( dwContext == (DWORD)-1 )
		{
			// try the base game mode
			pGameModeKV = g_pMatchExtL4D->GetGameModeInfo( pGameModeKV->GetString( "base", NULL ) );
			dwContext = (DWORD)pGameModeKV->GetInt( "x360ctx", CONTEXT_GAME_MODE_COOP ); // default to coop
		}
	}
	return dwContext;
}

KeyValues * MM_Title_RichPresence_PrepareForSessionCreate( KeyValues *pSettings )
{
	if ( char const *szValue = pSettings->GetString( "Game/mode", NULL ) )
	{
		SetAllUsersContext( X_CONTEXT_GAME_MODE, GetGameModeContext( szValue ), false );
	}

	// matchmaking version
	{
		static int val; // must be valid for the async call
		extern ConVar mm_matchmaking_version;
		val = mm_matchmaking_version.GetInt();
		SetAllUsersProperty( PROPERTY_MMVERSION, sizeof( val ), &val );
		DevMsg( "PrepareForSessionCreate: matchmaking version %d\n", val );
	}

	return NULL;
}

void MM_Title_RichPresence_Update( KeyValues *pFullSettings, KeyValues *pUpdatedSettings )
{
	if ( !pFullSettings )
	{
		SetAllUsersContext( X_CONTEXT_PRESENCE, 1 ); // main menu
		return;
	}

	// Also set players information during initial rich presence update
	if ( !pUpdatedSettings && pFullSettings )
	{
		MM_Title_RichPresence_PlayersChanged( pFullSettings );
	}

	// pUpdatedSettings = NULL when the session is created and all contexts need to be set
	KeyValues *pNewSettings = pUpdatedSettings ? pUpdatedSettings : pFullSettings;

	// Current mission/map (can be NULL!)
	char const *szCampaign = pFullSettings->GetString( "Game/campaign", "" );
	KeyValues *pInfoMission = szCampaign[0] ? g_pMatchExtL4D->GetAllMissions()->FindKey( szCampaign ) : NULL;
	KeyValues *pInfoChapter = g_pMatchExtL4D->GetMapInfo( pFullSettings );

	if ( char const *szValue = pNewSettings->GetString( "System/access", NULL ) )
	{
		SetAllUsersContext( CONTEXT_ACCESS, g_pcv_CONTEXT_ACCESS->ScanValues( szValue ) );
	}

	if ( char const *szValue = pNewSettings->GetString( "Game/state", NULL ) )
	{
		SetAllUsersContext( CONTEXT_STATE, g_pcv_CONTEXT_STATE->ScanValues( szValue ) );
	}

	if ( char const *szValue = pNewSettings->GetString( "Game/mode", NULL ) )
	{
		SetAllUsersContext( X_CONTEXT_GAME_MODE, GetGameModeContext( szValue ) );
	}

	if ( char const *szValue = pNewSettings->GetString( "Game/difficulty", NULL ) )
	{
		SetAllUsersContext( CONTEXT_DIFFICULTY, g_pcv_CONTEXT_DIFFICULTY->ScanValues( szValue ) );
	}

	if ( KeyValues *kvVal = pNewSettings->FindKey( "Game/maxrounds" ) )
	{
		static int val; // must be valid for the async call
		val = kvVal->GetInt();
		SetAllUsersProperty( PROPERTY_MAXROUNDS, sizeof( val ), &val );
	}

	bool bSetLevelDescription = false;

	if ( char const *szValue = pNewSettings->GetString( "Game/campaign", NULL ) )
	{
		int iCampaign = pInfoMission->GetInt( "x360ctx", CONTEXT_CAMPAIGN_ANY );

		SetAllUsersContext( CONTEXT_CAMPAIGN, iCampaign );
		bSetLevelDescription = true;
	}

	if ( KeyValues *kvVal = pNewSettings->FindKey( "Game/chapter" ) )
	{
		static int val; // must be valid for the async call
		val = kvVal->GetInt();
		SetAllUsersProperty( PROPERTY_CHAPTER, sizeof( val ), &val );
		bSetLevelDescription = true;
	}

	if ( bSetLevelDescription )
	{
		int iContext = CONTEXT_LEVELDESCRIPTION_ANY;
		if ( pInfoChapter )
			iContext = pInfoChapter->GetInt( "x360ctx", iContext );
		else if ( pInfoMission )
			iContext = pInfoMission->GetInt( "x360ctx", iContext );	// mission contexts correspond to chapters too
		SetAllUsersContext( CONTEXT_LEVELDESCRIPTION, iContext );
	}

	if ( KeyValues *kvVal = pNewSettings->FindKey( "Game/dlcrequired" ) )
	{
		static int val[10]; // must be valid for the async call
		uint64 uiDlcRequired = kvVal->GetUint64();
		extern ConVar mm_matchmaking_dlcsquery;
		for ( int k = 1; k <= mm_matchmaking_dlcsquery.GetInt(); ++ k )
		{
			val[k] = !!( uiDlcRequired & ( 1ull << k ) );
			DevMsg( "DLC%d required: %d\n", k, val[k] );
			SetAllUsersProperty( PROPERTY_REQUIRED_DLC1 - 1 + k, sizeof( val[k] ), &val[k] );
		}
	}

	//
	// Determine Rich Presence Display
	//
	if ( char const *szGameModeForRichPresence = pFullSettings->GetString( "Game/mode", NULL ) )
	{
		unsigned int dwLevelPresence = CONTEXT_PRESENCE_MAINMENU;

		KeyValues *kvGameMode = g_pMatchExtL4D->GetGameModeInfo( szGameModeForRichPresence );
		KeyValues *kvBaseMode = g_pMatchExtL4D->GetGameModeInfo( kvGameMode->GetString( "base", szGameModeForRichPresence ) );

		dwLevelPresence = kvGameMode->GetInt( "x360presence", dwLevelPresence );
		if ( dwLevelPresence == CONTEXT_PRESENCE_MAINMENU )
			// Game mode is not setting up any special presence,
			// fall back to base mode
		{
			kvGameMode = kvBaseMode;
			dwLevelPresence = kvGameMode->GetInt( "x360presence", dwLevelPresence );
		}

		//
		// Check overrides
		//

		// Hook for offline game
		if ( !Q_stricmp( "offline", pFullSettings->GetString( "System/network" ) ) )
			dwLevelPresence = kvGameMode->GetInt( "x360presence:/network:offline", dwLevelPresence );

		// Special hook for developers commentary
		if ( !Q_stricmp( "commentary", pFullSettings->GetString( "Options/play" ) ) )
			dwLevelPresence = kvGameMode->GetInt( "x360presence:/play:commentary", dwLevelPresence );

		// Let the mission/chapter override
		dwLevelPresence = pInfoMission->GetInt( "x360presence", dwLevelPresence );	// let the mission override
		dwLevelPresence = pInfoChapter->GetInt( "x360presence", dwLevelPresence );	// let the chapter override

		// If the game is active, then use the +1 presence
		if ( Q_stricmp( "lobby", pFullSettings->GetString( "Game/state", "lobby" ) ) )
			dwLevelPresence = dwLevelPresence + kvGameMode->GetInt( "x360presence:/state:game", 1 );

		// Special hook for credits - trumps all logic - single map
		if ( !Q_stricmp( "credits", pFullSettings->GetString( "Options/play" ) ) )
			dwLevelPresence = kvGameMode->GetInt( "x360presence:/play:credits", dwLevelPresence );

		SetAllUsersContext( X_CONTEXT_PRESENCE, dwLevelPresence );
	}
}

void MM_Title_RichPresence_PlayersChanged( KeyValues *pFullSettings )
{
	if ( int numPlayers = pFullSettings->GetInt( "Members/numPlayers" ) )
	{
		static int val; // must be valid for the async call
		val = numPlayers;
		SetAllUsersProperty( PROPERTY_NUMPLAYERS, sizeof( val ), &val );
	}

	extern uint64 ComputeMembersDlcMaskFromSettings( KeyValues * );
	uint64 uiDlcInstalled = ComputeMembersDlcMaskFromSettings( pFullSettings );
	{
		static int val[10]; // must be valid for the async call
		extern ConVar mm_matchmaking_dlcsquery;
		for ( int k = 1; k <= mm_matchmaking_dlcsquery.GetInt(); ++ k )
		{
			val[k] = !!( uiDlcInstalled & ( 1ull << k ) );
			DevMsg( "DLC%d installed: %d\n", k, val[k] );
			SetAllUsersProperty( PROPERTY_INSTALLED_DLC1 - 1 + k, sizeof( val[k] ), &val[k] );
		}
	}
}
