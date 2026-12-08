//===== Copyright © 1996-2009, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
//===========================================================================//

#include "matchext_l4d.h"
#include "left4dead2.spa.h"

#include "utlvector.h"
#include "utlstringmap.h"
#include "fmtstr.h"
#include "vstdlib/random.h"
#include "filesystem.h"

#define g_pFileSystem g_pFullFileSystem

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
CMatchExtL4D::CMatchExtL4D()
{
	m_pKeyValues = NULL;
}

//--------------------------------------------------------------------------------------------------------
CMatchExtL4D::~CMatchExtL4D()
{
	if ( m_pKeyValues )
	{
		m_pKeyValues->deleteThis();
		m_pKeyValues = NULL;
	}
}

//--------------------------------------------------------------------------------------------------------
static CMatchExtL4D g_MatchExtL4D;
CMatchExtL4D *g_pMatchExtL4D = &g_MatchExtL4D;

// L4D2's DLC is enumerated from the file system; the bit of a DLC is its licence id. The two
// convars keep the original's testing and extra-content masks.
static ConVar mm_dlcs_mask_fake( "mm_dlcs_mask_fake", "" );
static ConVar mm_dlcs_mask_extras( "mm_dlcs_mask_extras", "" );

uint64 MatchSession_GetDlcInstalledMask()
{
	char const *szFakeDlcsString = mm_dlcs_mask_fake.GetString();
	if ( *szFakeDlcsString )
		return atoi( szFakeDlcsString );

	uint64 uiDLCmask = ( unsigned ) mm_dlcs_mask_extras.GetInt();

	bool bSearchPath = false;
	int numDLCs = g_pFullFileSystem->IsAnyDLCPresent( &bSearchPath );

	for ( int j = 0; j < numDLCs; ++ j )
	{
		unsigned int uiDlcHeader = 0;
		if ( !g_pFullFileSystem->GetAnyDLCInfo( j, &uiDlcHeader, NULL, 0 ) )
			continue;

		int idDLC = DLC_LICENSE_ID( uiDlcHeader );
		if ( idDLC < 1 || idDLC >= 31 )
			continue;	// unsupported DLC id

		uiDLCmask |= ( 1ull << idDLC );
	}

	return uiDLCmask;
}
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CMatchExtL4D, IMatchExtL4D,
								   IMATCHEXT_L4D_INTERFACE, g_MatchExtL4D );


//
// Implementation
//

//--------------------------------------------------------------------------------------------------------
void CMatchExtL4D::ParseMissionFromFile( char const *szFile, bool bBuiltIn, PublishedFileId_t fileID )
{
	KeyValues *pMissionModes = m_pKeyValues->FindKey( "GameModes" );
	KeyValues *pMissionsRoot = m_pKeyValues->FindKey( "Missions" );
	if ( !pMissionsRoot || !pMissionModes )
		return;

	// See if we already have this mission
	if ( m_mapFilesLoaded.Find( szFile ) != m_mapFilesLoaded.InvalidIndex() )
		return;
	m_mapFilesLoaded[ szFile ] = NULL;

	KeyValues *missionKeys = new KeyValues( "mission" );
	KeyValues::AutoDelete autodelete_missionKeys( missionKeys );	// allows for early error-return

	bool bLoadResult = missionKeys->LoadFromFile( g_pFileSystem, szFile );
	if ( !bLoadResult )
	{
		Warning( "MissionManager:  Mission file \"%s\" is malformed, failed to parse.\n", szFile );
		return;
	}

	const char *name = missionKeys->GetString( "name", NULL );
	const char *campaignVersion = missionKeys->GetString( "version", NULL );

	if ( !name || !campaignVersion )
	{
		Warning( "MissionManager:  Mission file \"%s\" is missing name and version\n", szFile );
		return;
	}

	// Check invalid characters
	for ( char const *pCharCheck = name; *pCharCheck; ++ pCharCheck )
	{
		char const c = *pCharCheck;
		if ( !( ( c >= 'a' && c <= 'z' ) ||
				( c >= 'A' && c <= 'Z' ) ||
				( c >= '0' && c <= '9' ) ) )
		{
			Warning( "MissionManager:  Only alphanumeric characters allowed in mission name: \"%s\" in \"%s\"\n", name, szFile );
			return;
		}
	}
	for ( char const *pCharCheck = campaignVersion; *pCharCheck; ++ pCharCheck )
	{
		char const c = *pCharCheck;
		if ( !( c >= '0' && c <= '9' ) )
		{
			Warning( "MissionManager:  Only numeric characters allowed in mission version: \"%s\" in \"%s\"\n", campaignVersion, szFile );
			return;
		}
	}

	// Now go through the game modes
	KeyValues *modes = missionKeys->FindKey( "modes" );
	if ( !modes )
	{
		Warning( "MissionManager:  Mission file \"%s\" is missing data for any game modes\n", szFile );
		return;
	}

	CFmtStr sNameVersion( "%s_%s", name, campaignVersion );

	// Don't allow duplicates
	if ( m_mapMissionsLoaded.Find( name ) != m_mapMissionsLoaded.InvalidIndex() )
	{
		Warning( "MissionManager:  Duplicate mission \"%s\" in file \"%s\", already loaded from \"%s\".\n",
			name, szFile, m_mapMissionsLoaded[ name ]->GetString( "CfgFile" ) );
		return;
	}

	DevMsg( "\tMission %s ver %s loading...\n", name, campaignVersion );

	// Validate DisplayTitle and Description
	char const *szDisplayTitle = missionKeys->GetString( "DisplayTitle" );
	if ( !szDisplayTitle || !*szDisplayTitle )
		missionKeys->SetString( "DisplayTitle", name );

	// Set auto-generated fields
	missionKeys->SetName( name );
	missionKeys->SetInt( "BuiltIn", bBuiltIn ? 1 : 0 );
	missionKeys->SetBool( "addon", !bBuiltIn );
	missionKeys->SetString( "CfgFile", szFile );
	missionKeys->SetString( "CfgTag", sNameVersion );
	missionKeys->SetUint64( "workshopid", fileID );

	// Determine required DLC
	uint64 uDlcMask = missionKeys->GetUint64( "dlcmask" );
	if ( !IsX360() )	// Only x360 has DLCs
	{
		uDlcMask = 0ull;
		missionKeys->SetUint64( "dlcmask", uDlcMask );
	}
	int nDlcRequired = 0;
	if ( uDlcMask )
	{
#ifndef SWDS
		uDlcMask &=~ MatchSession_GetDlcInstalledMask();
#endif
		if ( uDlcMask )
		{
			for ( int j = 1; j < sizeof( uDlcMask ) - 1; ++ j )
			{
				if ( uDlcMask & ( 1ull << j ) )
				{
					nDlcRequired = j;
					break;
				}
			}
		}
	}
	missionKeys->SetInt( "dlcrequired", nDlcRequired );

	// Load game modes
	int numGameModes = 0;
	for ( KeyValues *modeName = pMissionModes->GetFirstTrueSubKey(); modeName; modeName = modeName->GetNextTrueSubKey() )
	{
		KeyValues *mode = modes->FindKey( modeName->GetName() );
		if ( !mode )
			continue;

		int numChapters = 0;
		while ( KeyValues *pChapterKey = mode->FindKey( CFmtStr( "%d", numChapters + 1 ) ) )
		{
			// Check required fields
			char const *szMap = pChapterKey->GetString( "map" );
			if ( !szMap || !*szMap )
			{
				Warning( "MissionManager:  Mission file \"%s\" has invalid map specified for modes/%s/%s\n",
					szFile, modeName->GetName(), pChapterKey->GetName() );
				numChapters = 0;
				break;
			}

			// DisplayName
			char const *szDisplayName = pChapterKey->GetString( "DisplayName" );
			if ( !szDisplayName || !*szDisplayName )
			{
				pChapterKey->SetString( "DisplayName", CFmtStr( "%s-%s", name, pChapterKey->GetName() ) );
			}

			// Image
			char const *szImage = pChapterKey->GetString( "image" );
			if ( !szImage || !*szImage )
			{
				pChapterKey->SetString( "image", "maps/unknown" );
			}

			// Set the automatic fields
			pChapterKey->SetInt( "chapter", numChapters + 1 );
			
			// This chapter was valid
			++ numChapters;
		}

		if ( !numChapters )
		{
			modes->RemoveSubKey( mode );
			mode->deleteThis();
			mode = NULL;

			Warning( "MissionManager:  Mission file \"%s\" has invalid settings for game mode %s\n",
				szFile, modeName->GetName() );
			continue;
		}

		// Don't count the credits mission towards the mission count
		if ( Q_stricmp( name, "credits" ) )
		{
			bool bSingleChapter = modeName->GetBool( "singlechapter" );
			int increment = bSingleChapter ? numChapters : 1;

			modeName->SetInt( "missions", modeName->GetInt( "missions", 0 ) + increment );
		}

		mode->SetInt( "chapters", numChapters );
		DevMsg( "\t\tloaded %d %s chapters.\n", numChapters, modeName->GetName() );

		++ numGameModes;
	}

	if ( !numGameModes )
	{
		Warning( "MissionManager:  Mission file \"%s\" does not have valid data for any supported game mode\n", szFile );
		return;
	}

	//
	// Bind the loaded mission keys into the system
	//
	m_mapFilesLoaded[ szFile ] = missionKeys;
	m_mapMissionsLoaded[ name ] = missionKeys;

	pMissionsRoot->AddSubKey( missionKeys );
	autodelete_missionKeys.Assign( NULL ); // prevent automatic deletion

	// Register all the loaded game modes
	CFmtStr sMissionsPtrFmt( "missions/%s", name );
	for ( KeyValues *modeName = pMissionModes->GetFirstTrueSubKey(); modeName; modeName = modeName->GetNextTrueSubKey() )
	{
		KeyValues *mode = modes->FindKey( modeName->GetName() );
		if ( !mode )
			continue;

		modeName->SetPtr( sMissionsPtrFmt, missionKeys );
	}

	DevMsg( "\tMission %s ver %s loaded %d game modes.\n", name, campaignVersion, numGameModes );
}

//--------------------------------------------------------------------------------------------------------
void CMatchExtL4D::MakeGameModeCopy( char const *szGameMode, char const *szCopyName )
{
	// Fix the GameModes key
	KeyValues *pOldMode = m_pKeyValues->FindKey( CFmtStr( "GameModes/%s", szGameMode ) );
	KeyValues *pNewMode = m_pKeyValues->FindKey( CFmtStr( "GameModes/%s", szCopyName ) );
	if ( !pNewMode && pOldMode )
	{
		pNewMode = pOldMode->MakeCopy();
		pNewMode->SetName( szCopyName );
		m_pKeyValues->FindKey( "GameModes" )->AddSubKey( pNewMode );
	}

	// Copy the missions of the game mode
	if ( pNewMode && pOldMode )
	{
		pNewMode->FindKey( "missions", true )->MergeFrom( pOldMode->FindKey( "missions" ), KeyValues::MERGE_KV_UPDATE );
		pNewMode->SetInt( "missions", pOldMode->GetInt( "missions" ) );
	}

	pNewMode->SetBool( "team", StringHasPrefix( szCopyName, "team" ) );

	// Fix all missions
	KeyValues *pMission = GetAllMissions();
	for ( pMission = pMission ? pMission->GetFirstTrueSubKey() : NULL;
		  pMission; pMission = pMission->GetNextTrueSubKey() )
	{
		if ( pMission->FindKey( "Modes" )->FindKey( szCopyName ) )
			// Mission explicitly defines game mode, no need to make a copy
			continue;

		if ( KeyValues *pKeyMode = pMission->FindKey( CFmtStr( "Modes/%s", szGameMode ) ) )
		{
			pKeyMode = pKeyMode->MakeCopy();
			pKeyMode->SetName( szCopyName );
			pMission->FindKey( "Modes" )->AddSubKey( pKeyMode );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CMatchExtL4D::LoadGameModesFromFile( char const *szFile )
{
	KeyValues *pGameModes = m_pKeyValues->FindKey( "GameModes", true );
	if ( !pGameModes )
		return;

	bool bLoadResult = pGameModes->LoadFromFile( g_pFileSystem, szFile );
	if ( !bLoadResult )
	{
		Warning( "CMatchExtL4D:  Unabled to load game modes from \"%s\".\n", szFile );
		return;
	}

	// Load game modes
	int numGameModes = 0;
	KeyValues *modeName = pGameModes->GetFirstTrueSubKey(); 
	while ( modeName ) 
	{
		KeyValues *nextModeName = modeName->GetNextTrueSubKey();

#ifdef _DEMO // demo only allows coop, nuke everything else
		if ( Q_stricmp( modeName->GetName(), "coop") != 0 )
		{
			pGameModes->RemoveSubKey( modeName );
			modeName->deleteThis();
			modeName = nextModeName;
			continue;
		}
#endif
		
		if ( !IsX360() && modeName->GetUint64( "dlcmask" ) )
		{
			modeName->SetUint64( "dlcmask", 0ull );
		}

		// if mode is different from base mode, assume this is a mutation. This is true for all built-in mutations. Addon mutations are handled separately.
		bool bMutation = false;
		const char *szGameMode = modeName->GetName();
		CFmtStr sBaseGameMode( "%s%s", StringHasPrefix( szGameMode, "team" ) ? "team" : "", modeName->GetString( "base", szGameMode ) );
		if ( Q_stricmp( sBaseGameMode, szGameMode ) != 0 )
		{
			bMutation = true;
			modeName->SetBool( "mutation", true );
		}

		bool bAddon = false;

		if ( bMutation )
		{
			// Before we implemented a system to define modes outside gamemodes.txt (see LoadCustomGameModes() below), 
			// modders would override the file and add their own custom modes. Those need to be correctly tagged as addons
			// so we manage the vpks correctly at load time.
			bAddon = true;
			if ( const char *pMutationIdx = StringAfterPrefix( szGameMode, L4D2_OFFICIAL_MODE_SUBSTR ) )
			{
				const int idx = atoi( pMutationIdx );
				if ( idx >= L4D2_FIRST_OFFICIAL_MODE_IDX && idx <= L4D2_LAST_OFFICIAL_MODE_IDX )
				{
					bAddon = false;
				}
			}
			else if ( const char *pCommunityIdx = StringAfterPrefix( szGameMode, L4D2_COMMUNITY_MODE_SUBSTR ) )
			{
				const int idx = atoi( pCommunityIdx );
				if ( idx >= L4D2_FIRST_COMMUNITY_MODE_IDX && idx <= L4D2_LAST_COMMUNITY_MODE_IDX )
				{
					bAddon = false;
				}
			}
		}
		
		modeName->SetBool( "addon", bAddon );

		modeName = nextModeName;
		++numGameModes;
	}

	DevMsg( "\tLoaded %d game modes.\n", numGameModes );
}

//--------------------------------------------------------------------------------------------------------
void CMatchExtL4D::LoadCustomGameModes( void )
{
	KeyValues *pGameModes = m_pKeyValues->FindKey( "GameModes", true );
	if ( !pGameModes )
		return;

	int numGameModes = 0;

	// Search game modes using the wildcards
	char szModePath[_MAX_PATH];
	Q_snprintf( szModePath, sizeof( szModePath ), "modes/*.txt" );
	Q_FixSlashes( szModePath );

	CUtlVector< CUtlString >  vpkModeScripts;
	g_pFileSystem->FindFileAbsoluteList( vpkModeScripts, szModePath, "GAME" );

	FOR_EACH_VEC( vpkModeScripts, hh )
	{
		KeyValues *pMode = new KeyValues( "Mode" );
		bool bLoadResult = pMode->LoadFromFile( g_pFileSystem, vpkModeScripts[hh] );
		if ( !bLoadResult )
		{
			Warning( "CMatchExtL4D:  Unable to load game mode from \"%s\".\n", vpkModeScripts[hh].Get() );
			continue;
		}

		if ( V_stristr( vpkModeScripts[hh], "workshop" ) )
		{	
			// We want the file path to end with .vpk so we'll strip the last dir and trailing slash
			char szAddonPath[MAX_PATH];
			V_strncpy( szAddonPath, vpkModeScripts[hh], ARRAYSIZE(szAddonPath) );
			V_StripLastDir( szAddonPath, ARRAYSIZE(szAddonPath) ); // rip off *.txt
			V_StripLastDir( szAddonPath, ARRAYSIZE(szAddonPath) ); // rip off missions
			V_StripTrailingSlash( szAddonPath );

			char szMissionName[MAX_PATH];
			V_FileBase( szAddonPath, szMissionName, sizeof(szMissionName) );

			PublishedFileId_t nFileID = 0;
			sscanf( szMissionName, "%llu", &nFileID );

			pMode->SetUint64( "workshopid", nFileID );
		}

		char szModeConfig[MAX_PATH];
		V_FileBase( vpkModeScripts[hh], szModeConfig, sizeof(szModeConfig) );
		pMode->SetString( "CfgFile", szModeConfig );

		pMode->SetBool( "mutation", true );
		pMode->SetBool( "addon", true );

		if ( !IsX360() && pMode->GetUint64( "dlcmask" ) )
		{
			pMode->SetUint64( "dlcmask", 0ull );
		}

		pGameModes->AddSubKey( pMode );
		++numGameModes;
	}

	DevMsg( "\tLoaded %d custom game modes.\n", numGameModes );
}

//--------------------------------------------------------------------------------------------------------
void CMatchExtL4D::Initialize()
{
	DevMsg( "Loading Mission Data\n" );
	MEM_ALLOC_CREDIT();

	if ( m_pKeyValues )
	{
		m_pKeyValues->deleteThis();
		m_pKeyValues = NULL;
	}

	m_mapFilesLoaded.Purge();
	m_mapMissionsLoaded.Purge();

	m_pKeyValues = KeyValues::FromString(
		"Left4Dead2",
		" GameModes { } "
		" Missions { "
			// read from mission files
		" } "
		);

	//
	// Load Game Modes
	//
	LoadGameModesFromFile( "scripts/gamemodes.txt" );
	LoadCustomGameModes();

	//
	// Parse built-in missions
	//
#ifndef _DEMO
	ParseMissionFromFile( "missions/campaign1.txt", true );
	ParseMissionFromFile( "missions/campaign2.txt", true );
	ParseMissionFromFile( "missions/campaign3.txt", true );
	ParseMissionFromFile( "missions/campaign4.txt", true );
	ParseMissionFromFile( "missions/campaign5.txt", true );
	ParseMissionFromFile( "missions/campaign6.txt", true );
	ParseMissionFromFile( "missions/campaign7.txt", true );
	ParseMissionFromFile( "missions/campaign8.txt", true );
	ParseMissionFromFile( "missions/campaign9.txt", true );
	ParseMissionFromFile( "missions/campaign10.txt", true );
	ParseMissionFromFile( "missions/campaign11.txt", true );
	ParseMissionFromFile( "missions/campaign12.txt", true );
	ParseMissionFromFile( "missions/campaign13.txt", true );
	ParseMissionFromFile( "missions/credits.txt", true );

	//
	// Search missions using the wildcards
	//
	char szMissionPath[_MAX_PATH];
	Q_snprintf( szMissionPath, sizeof( szMissionPath ), "missions/*.txt" );
	Q_FixSlashes( szMissionPath );

	CUtlVector< CUtlString >  vpkMapFiles;
	g_pFileSystem->FindFileAbsoluteList( vpkMapFiles, szMissionPath, "GAME" );

	char szWorkshopDir[MAX_PATH];
	V_snprintf( szWorkshopDir, sizeof(szWorkshopDir), "addons%cworkshop%c", CORRECT_PATH_SEPARATOR, CORRECT_PATH_SEPARATOR );
	int nDirectoryLength = strlen( szWorkshopDir );

	FOR_EACH_VEC( vpkMapFiles, hh )
	{
		PublishedFileId_t nFileID = 0;
		const char *szAddonName = vpkMapFiles[hh];
		const char *lpszNameStart = V_stristr( szAddonName, szWorkshopDir );
		if ( lpszNameStart != NULL )
		{			
			const char *lpszIDStart = lpszNameStart + nDirectoryLength;
			sscanf( lpszIDStart, "%llu.vpk", &nFileID );
		}

		char szFileBase[MAX_PATH];
		char szRelativePath[MAX_PATH];
		V_FileBase( vpkMapFiles[hh], szFileBase, sizeof(szFileBase) );
		V_snprintf( szRelativePath, ARRAYSIZE( szRelativePath ), "missions/%s.txt", szFileBase );
	
		ParseMissionFromFile( szRelativePath, false, nFileID );
	}

#else
	ParseMissionFromFile( "missions/demo.txt", true );
#endif
	

	// Make game mode copies
	MakeGameModeCopy( "coop", "realism" );
	for ( KeyValues *pMode = m_pKeyValues->FindKey( "GameModes" )->GetFirstTrueSubKey(); pMode; pMode = pMode->GetNextTrueSubKey() )
	{
		// If the game mode has a different base, then we need to make a copy
		char const *szMode = pMode->GetName();
		char const *szBaseMode = pMode->GetString( "base", szMode );
		if ( Q_stricmp( szMode, szBaseMode ) )
		{
			MakeGameModeCopy( szBaseMode, szMode );
		}

		// Create "teamversus", "teamscavenge", "team..." game modes for all 8-player modes
		if ( pMode->GetInt( "maxplayers" ) > 4 && !StringHasPrefix( szMode, "team" ) )
		{
			CFmtStr sTeamModeName( "team%s", szMode );
			MakeGameModeCopy( szMode, sTeamModeName );
			m_pKeyValues->FindKey( "GameModes" )->FindKey( sTeamModeName )->SetInt( "x360ctx", pMode->GetInt( "x360ctx" ) + 1 );
		}
	}


	// Set the 'vanilla' flag for each mode
	KeyValues *pGameModes = m_pKeyValues->FindKey( "GameModes", true );
	if ( pGameModes )
	{
		// Load the addon config file
		KeyValues::AutoDelete autodelete_AddonConfig( "AddonConfig" );
		if ( autodelete_AddonConfig->LoadFromFile( g_pFileSystem, "cfg/addonconfig.cfg" ) )
		{
			KeyValues *modeName = pGameModes->GetFirstTrueSubKey(); 
			while ( modeName ) 
			{
				const char *szGameMode = modeName->GetName();
				CFmtStr sBaseGameMode( "%s%s", StringHasPrefix( szGameMode, "team" ) ? "team" : "", modeName->GetString( "base", szGameMode ) );

				// check if this mode should allow custom content - check the mode, else the base mode, else the defaut.
				const char *szBaseGameMode = modeName->GetString( "base", szGameMode );
				bool bVanilla = autodelete_AddonConfig->GetBool( szGameMode, autodelete_AddonConfig->GetBool( szBaseGameMode, autodelete_AddonConfig->GetBool( "default" ) ) );
				modeName->SetBool( "vanilla",  bVanilla );

				modeName = modeName->GetNextTrueSubKey();
			}
		}
	}


	DevMsg( "Loading Mission Data Finished\n" );
}

//--------------------------------------------------------------------------------------------------------
void CMatchExtL4D::DebugPrint()
{
	DevMsg( "Left 4 Dead 2 metadata:\n" );
	KeyValuesDumpAsDevMsg( m_pKeyValues, 1, 0 );
	DevMsg( "Left 4 Dead 2 metadata end.\n" );
}

//--------------------------------------------------------------------------------------------------------
CON_COMMAND( mission_reload, "Reload mission metadata" )
{
	g_MatchExtL4D.Initialize();
}

//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( mission_debug_print, "Print all mission metadata", FCVAR_DEVELOPMENTONLY )
{
	g_MatchExtL4D.DebugPrint();
}

//--------------------------------------------------------------------------------------------------------
KeyValues * CMatchExtL4D::GetAllMissions()
{
	if ( !m_pKeyValues )
		return NULL;

	return m_pKeyValues->FindKey( "Missions" );
}

//--------------------------------------------------------------------------------------------------------
KeyValues * CMatchExtL4D::GetAllModes( void )
{
	if ( !m_pKeyValues )
		return NULL;

	return m_pKeyValues->FindKey( "GameModes" );
}

//--------------------------------------------------------------------------------------------------------
// Get server map information for the session settings
KeyValues * CMatchExtL4D::GetMapInfo( KeyValues *pSettings, KeyValues **ppMissionInfo )
{
	if ( !m_pKeyValues )
		return NULL;

	char const *szGameMode = pSettings->GetString( "Game/mode", NULL );
	if ( !szGameMode || !*szGameMode )
		return NULL;

	char const *szCampaign = pSettings->GetString( "Game/campaign", NULL );
	if ( !szCampaign || !*szCampaign )
		return NULL;

	int nMapNumber = pSettings->GetInt( "Game/chapter", 0 );
	if ( nMapNumber <= 0 )
		return NULL;

	// Find the campaign key
	KeyValues *pMissionKey = ( KeyValues * ) m_pKeyValues->GetPtr( CFmtStr( "GameModes/%s/missions/%s", szGameMode, szCampaign ), NULL );
	if ( !pMissionKey )
		return NULL;

	// Find the total number of chapters in that mission's game mode
	int numChapters = pMissionKey->GetInt( CFmtStr( "Modes/%s/chapters", szGameMode ), 0 );
	if ( nMapNumber > numChapters )
		return NULL;

	KeyValues *pChapterKey = pMissionKey->FindKey( CFmtStr( "Modes/%s/%d", szGameMode, nMapNumber ) );
	if ( !pChapterKey )
		return NULL;

	if ( ppMissionInfo )
		*ppMissionInfo = pMissionKey;

	return pChapterKey;
}

//--------------------------------------------------------------------------------------------------------
KeyValues * CMatchExtL4D::GetMapInfoByBspName( KeyValues *pSettings, char const *szBspMapName, KeyValues **ppMissionInfo )
{
	if ( !m_pKeyValues )
		return NULL;

	Assert( szBspMapName );
	if ( !szBspMapName || !*szBspMapName )
		return NULL;

	char const *szGameMode = pSettings->GetString( "Game/mode", NULL );
	if ( !szGameMode || !*szGameMode )
		return NULL;

	// Walk all the missions in that game mode
	KeyValues *pModeMissions = m_pKeyValues->FindKey( CFmtStr( "GameModes/%s/missions", szGameMode ) );
	if ( !pModeMissions )
		return NULL;

	for ( KeyValues *pMissionName = pModeMissions->GetFirstValue(); pMissionName; pMissionName = pMissionName->GetNextValue() )
	{
		KeyValues *pMission = ( KeyValues * ) pMissionName->GetPtr();
		if ( !pMission )
			continue;

		KeyValues *pChapters = pMission->FindKey( CFmtStr( "Modes/%s", szGameMode ) );
		if ( !pChapters )
			continue;

		int numChapters = pChapters->GetInt( "chapters" );
		for ( int k = 1; k <= numChapters; ++ k )
		{
			KeyValues *pMap = pChapters->FindKey( CFmtStr( "%d", k ) );
			if ( !pMap )
				break;

			char const *szBspName = pMap->GetString( "map" );
			if ( !Q_stricmp( szBspName, szBspMapName ) )
			{
				if ( ppMissionInfo )
					*ppMissionInfo = pMission;

				return pMap;
			}
		}
	}

	return NULL;
}

//--------------------------------------------------------------------------------------------------------
KeyValues * CMatchExtL4D::GetGameModeInfo( const char *gameMode )
{
	KeyValues *pGameModes = m_pKeyValues->FindKey( "GameModes" );
	if ( !pGameModes )
		return NULL;

	if ( gameMode )
	{
		return pGameModes->FindKey( gameMode );
	}

	return pGameModes;
}

KeyValues * CMatchExtL4D::GetRandomMission( KeyValues *pSettings, uint64 uiDlcMask )
{
	CUtlVector< KeyValues * > arrMissions;
	FindMissionsForDlcMask( uiDlcMask, pSettings, arrMissions );
	if ( !arrMissions.Count() )
		return NULL;

	return arrMissions[ RandomInt( 0, arrMissions.Count() - 1 ) ];
}


void FindMissionsForDlcMask( uint64 uiDlcMask, KeyValues *pGameSettings, CUtlVector< KeyValues * > &arrMissions )
{
	char const *szGameMode = pGameSettings->GetString( "Game/mode" );
	if ( char const *szNoTeamGameMode = StringAfterPrefix( szGameMode, "team" ) )
		szGameMode = szNoTeamGameMode;

	KeyValues *gameMode = g_pMatchExtL4D->GetGameModeInfo( szGameMode );
	KeyValues *baseGameMode = g_pMatchExtL4D->GetGameModeInfo( gameMode->GetString( "base", szGameMode ) );
	bool bSingleChapterGameMode = gameMode->GetBool( "singlechapter", baseGameMode->GetBool( "singlechapter" ) );
	bool bAddonMode = gameMode->GetBool( "addon" );
	CFmtStr sModeChapters( "modes/%s/chapters", szGameMode );

	for ( KeyValues *pMission = g_pMatchExtL4D->GetAllMissions()->GetFirstTrueSubKey(); pMission; pMission = pMission->GetNextTrueSubKey() )
	{
		if ( !bAddonMode && !pMission->GetInt( "builtin" ) )
			continue;

		if ( !Q_stricmp( "credits", pMission->GetString( "name" ) ) )
			continue;

		int numChapters = pMission->GetInt( sModeChapters );
		if ( !numChapters )
			continue;

		// If the mission requires a DLC, then skip it
		if ( pMission->GetInt( "dlcrequired" ) )
			continue;

		uint64 uiMissionMask = pMission->GetUint64( "dlcmask" );
		if ( ( uiDlcMask & uiMissionMask ) != uiMissionMask )
			continue;

		// Compute weight
		int numRecords = 1;

		// Weigh missions proportionally to the number of chapters
		// if the game mode is a single chapter
		if ( bSingleChapterGameMode )
			numRecords *= numChapters;

		// Weigh DLC-purchased missions higher than standard
		if ( uiMissionMask )
			numRecords *= 2;

		for ( int k = 0; k < numRecords; ++ k )
			arrMissions.AddToTail( pMission );
	}
}

int AverageMembersSkills( KeyValues *pGameSettings, char const *szField, int iDefault )
{
	int iCount = 0;
	int iAvg = 0;

	for ( int iMachine = 0, numMachines = pGameSettings->GetInt( "members/numMachines" ); iMachine < numMachines; ++ iMachine )
	{
		KeyValues *pMachine = pGameSettings->FindKey( CFmtStr( "members/machine%d", iMachine ) );
		for ( int iPlayer = 0, numPlayers = pMachine->GetInt( "numPlayers" ); iPlayer < numPlayers; ++ iPlayer )
		{
			KeyValues *pPlayer = pMachine->FindKey( CFmtStr( "player%d", iPlayer ) );
			if ( !pPlayer )
				continue;

			int iField = pPlayer->GetInt( CFmtStr( "game/%s", szField ), iDefault );
			iAvg += iField;
			++ iCount;
		}
	}

	int iResult = ( iCount > 0 ) ? ( iAvg / iCount ) : iDefault;
#ifdef _DEBUG
	DevMsg( "Average sk_versus of %d players = %d\n", iCount, iResult );
#endif
	return iResult;
}

void UpdateAggregateMembersSettings( KeyValues *pFullGameSettings, KeyValues *pUpdate )
{
	pUpdate->SetInt( "game/sk_versus", AverageMembersSkills( pFullGameSettings, "sk_versus", 0 ) );
}


#ifdef _DEBUG
ConVar mm_test_skill( "mm_test_skill", "0", FCVAR_DEVELOPMENTONLY, "Force the player skill to a specific value.\n" );
#endif

void InitializeMemberSettings( KeyValues *pSettings )
{
	//
	// Set the player skills
	//
#ifdef _X360
	for ( int jj = 0; jj < XBX_GetNumGameUsers(); ++ jj )
	{
		int iController = XBX_GetUserId( jj );
#else
	for ( int jj = 0; jj < 1; ++ jj )
	{
		int iController = jj;
#endif
		IPlayerLocal *player = g_pPlayerManager->GetLocalPlayer( iController );
		if ( !player )
			continue;
		TitleData1 const td = * ( TitleData1 const * ) player->GetPlayerTitleData( 0 );

		KeyValues *pMachine = NULL;
		KeyValues *pPlayer = SessionMembersFindPlayer( pSettings, player->GetXUID(), &pMachine );
		if ( !pPlayer || !pMachine )
			continue;

		int iSkVersus = 0;
		if ( td.vsRoundsPlayed > 10 )
		{
			int iNumBits = MIN( td.vsRoundsPlayed, sizeof( td.vsRoundsStreak01 ) * 8 ), iWins = 0;
			for ( int iBit = 0; iBit < iNumBits; ++ iBit )
			{
				iWins += !!( td.vsRoundsStreak01 & ( 1ull << iBit ) );
			}
			iSkVersus = iWins;
		}

#ifdef _DEBUG
		if ( int nForceDebugSkill = mm_test_skill.GetInt() )
			iSkVersus = nForceDebugSkill;
		DevMsg( "Player [%s] sk_versus = %d\n", player->GetName(), iSkVersus );
#endif
		pPlayer->SetInt( "game/sk_versus", iSkVersus );
	}
}


