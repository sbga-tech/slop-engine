//===== Copyright (c) Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
// $NoKeywords: $
//==================================================================//

#if defined( _WIN32 ) && !defined( _X360 )
#undef PROTECTED_THINGS_ENABLE
#include <windows.h>
#endif
#include "quakedef.h" // for max_ospath
#include <stdlib.h>
#include <assert.h>
#include "filesystem.h"
#include "bitmap/tgawriter.h"
#include <tier2/tier2.h>
#include "filesystem_init.h"
#include "keyvalues.h"
#include "host.h"
#include "cdll_engine_int.h"
#include "filesystem_engine.h"
#include "client.h"
#include "cmd.h"
#include "server.h"
#include "snd_audio_source.h"
#include "sound.h"
#include "fmtstr.h"
#include "matchmaking/imatchframework.h"
#include "matchmaking/left4dead/imatchext_l4d.h"
#include "workshop.h"
#include <initializer_list>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define ADDONLIST_FILENAME			"addonlist.txt"
#define ADDONS_DIRNAME				"addons"

IFileSystem *g_pFileSystem = NULL;

// This comes is in filesystem_init.cpp
extern KeyValues* ReadKeyValuesFile( const char *pFilename );

void fs_whitelist_spew_flags_changefn( IConVar *pConVar, const char *pOldValue, float flOldValue )
{
	if ( g_pFileSystem )
	{
		ConVarRef var( pConVar );
		g_pFileSystem->SetWhitelistSpewFlags( var.GetInt() );
	}
}

#if defined( _DEBUG )
ConVar fs_whitelist_spew_flags( "fs_whitelist_spew_flags", "0", 0,
	"Set whitelist spew flags to a combination of these values:\n"
	"   0x0001 - list files as they are added to the CRC tracker\n"
	"   0x0002 - show files the filesystem is telling the engine to reload\n"
	"   0x0004 - show files the filesystem is NOT telling the engine to reload",
	fs_whitelist_spew_flags_changefn );
#endif

CON_COMMAND( path, "Show the engine filesystem path." )
{
	if( g_pFileSystem )
	{
		g_pFileSystem->PrintSearchPaths();
	}
}

CON_COMMAND( fs_printopenfiles, "Show all files currently opened by the engine." )
{
	if( g_pFileSystem )
	{
		g_pFileSystem->PrintOpenedFiles();
	}
}

CON_COMMAND( fs_warning_level, "Set the filesystem warning level." )
{
	if( args.ArgC() != 2 )
	{
		Warning( "\"fs_warning_level n\" where n is one of:\n" );
		Warning( "\t0:\tFILESYSTEM_WARNING_QUIET\n" );
		Warning( "\t1:\tFILESYSTEM_WARNING_REPORTUNCLOSED\n" );
		Warning( "\t2:\tFILESYSTEM_WARNING_REPORTUSAGE\n" );
		Warning( "\t3:\tFILESYSTEM_WARNING_REPORTALLACCESSES\n" );
		Warning( "\t4:\tFILESYSTEM_WARNING_REPORTALLACCESSES_READ\n" );
		Warning( "\t5:\tFILESYSTEM_WARNING_REPORTALLACCESSES_READWRITE\n" );
		Warning( "\t6:\tFILESYSTEM_WARNING_REPORTALLACCESSES_ASYNC\n" );
		return;
	}

	int level = atoi( args[ 1 ] );
	switch( level )
	{
	case FILESYSTEM_WARNING_QUIET:
		Warning( "fs_warning_level = FILESYSTEM_WARNING_QUIET\n" );
		break;
	case FILESYSTEM_WARNING_REPORTUNCLOSED:
		Warning( "fs_warning_level = FILESYSTEM_WARNING_REPORTUNCLOSED\n" );
		break;
	case FILESYSTEM_WARNING_REPORTUSAGE:
		Warning( "fs_warning_level = FILESYSTEM_WARNING_REPORTUSAGE\n" );
		break;
	case FILESYSTEM_WARNING_REPORTALLACCESSES:
		Warning( "fs_warning_level = FILESYSTEM_WARNING_REPORTALLACCESSES\n" );
		break;
	case FILESYSTEM_WARNING_REPORTALLACCESSES_READ:
		Warning( "fs_warning_level = FILESYSTEM_WARNING_REPORTALLACCESSES_READ\n" );
		break;
	case FILESYSTEM_WARNING_REPORTALLACCESSES_READWRITE:
		Warning( "fs_warning_level = FILESYSTEM_WARNING_REPORTALLACCESSES_READWRITE\n" );
		break;
	case FILESYSTEM_WARNING_REPORTALLACCESSES_ASYNC:
		Warning( "fs_warning_level = FILESYSTEM_WARNING_REPORTALLACCESSES_ASYNC\n" );
		break;

	default:
		Warning( "fs_warning_level = UNKNOWN!!!!!!!\n" );
		return;
		break;
	}
	g_pFileSystem->SetWarningLevel( ( FileWarningLevel_t )level );
}


//-----------------------------------------------------------------------------
// Purpose: Wrap Sys_LoadModule() with a filesystem GetLocalCopy() call to
//			ensure have the file to load when running Steam.
//-----------------------------------------------------------------------------
CSysModule *FileSystem_LoadModule(const char *path)
{
	if ( g_pFileSystem )
		return g_pFileSystem->LoadModule( path );
	else
		return Sys_LoadModule(path);
}

//-----------------------------------------------------------------------------
// Purpose: Provided for symmetry sake with FileSystem_LoadModule()...
//-----------------------------------------------------------------------------
void FileSystem_UnloadModule(CSysModule *pModule)
{
	Sys_UnloadModule(pModule);
}


void FileSystem_SetWhitelistSpewFlags()
{
#if defined( _DEBUG )
	if ( !g_pFileSystem )
	{
		Assert( !"FileSystem_InitSpewFlags - no filesystem." );
		return;
	}
	
	g_pFileSystem->SetWhitelistSpewFlags( fs_whitelist_spew_flags.GetInt() );
#endif
}

CON_COMMAND( fs_syncdvddevcache, "Force the 360 to get updated files that are in your p4 changelist(s) from the host PC when running with -dvddev." )
{
	if( g_pFileSystem )
	{
		g_pFileSystem->SyncDvdDevCache();
	}
}

//---------------------------------------------------------------------------------------------------------------------
// Copies any addons staged under <STEAMDIR>\steamapps\SourceMods\addons\<APPID> to the addons directory
//---------------------------------------------------------------------------------------------------------------------
void CopyStagedAddons( IFileSystem *pFileSystem, const char *pModPath )
{
#if (defined( PLATFORM_WINDOWS ) && !defined( _X360 )  ) || defined( PLATFORM_OSX )

#ifdef IS_WINDOWS_PC
	HKEY hKey;

	// Find the Steam installation path in the registry
	if ( ERROR_SUCCESS == RegOpenKeyEx( HKEY_CURRENT_USER, "Software\\Valve\\Steam", 0, KEY_READ, &hKey) )
	{
		DWORD nReadLength = MAX_PATH;
		char szAddonInstallPath[MAX_PATH];

		if ( ERROR_SUCCESS == RegQueryValueEx( hKey, "SourceModInstallPath", NULL, NULL, (LPBYTE)szAddonInstallPath,  &nReadLength ) )
		{
#else
	{
		{
			char szAddonInstallPath[MAX_PATH];
			char *pszHomeDir = getenv("HOME");
			V_snprintf( szAddonInstallPath, sizeof(szAddonInstallPath), "%s/Library/Application Support/Steam/SteamApps/sourcemods", pszHomeDir );			
#endif
			char szAddonsWildcard[MAX_PATH];
			FileFindHandle_t findHandleDir;
			
			//
			// Loop through the .vpk files in the staged location 
			//
			CUtlVector< CUtlString > vecAddonVPKs;
			V_snprintf( szAddonsWildcard, sizeof( szAddonsWildcard ), "%s%c%s%c%i%c%s", szAddonInstallPath, CORRECT_PATH_SEPARATOR, ADDONS_DIRNAME, 
						CORRECT_PATH_SEPARATOR, GetSteamAppID(), CORRECT_PATH_SEPARATOR, "*.vpk" );
			const char *pFileName = pFileSystem->FindFirst( szAddonsWildcard, &findHandleDir );

			while ( pFileName )
			{	
				char szSrcVPKPath[MAX_PATH];

				V_snprintf( szSrcVPKPath, sizeof( szSrcVPKPath), "%s%c%s%c%i%c%s", szAddonInstallPath, CORRECT_PATH_SEPARATOR, ADDONS_DIRNAME, 
							CORRECT_PATH_SEPARATOR, GetSteamAppID(), CORRECT_PATH_SEPARATOR, pFileName);
				vecAddonVPKs.AddToTail( CUtlString( szSrcVPKPath ) );
				pFileName = pFileSystem->FindNext( findHandleDir );
			}

			pFileSystem->FindClose( findHandleDir );

			//
			// Copy each of the VPKs to the addons directory
			//
			FOR_EACH_VEC( vecAddonVPKs, i )
			{
				char szDestPath[MAX_PATH];

				V_snprintf( szDestPath, sizeof( szDestPath ),"%s%s%c%s", pModPath, ADDONS_DIRNAME, CORRECT_PATH_SEPARATOR, V_UnqualifiedFileName( vecAddonVPKs[i] ) );
				pFileSystem->RemoveFile( szDestPath );
				pFileSystem->RenameFile( vecAddonVPKs[i], szDestPath );
			}
		}

#ifdef IS_WINDOWS_PC
		RegCloseKey( hKey );
#endif
	}
#endif
}

// Owned by the main thread. The mounted GAME path already contains the Steam-resolved
// app 550 directory; only MOD is writable. Keep manifest names independent of either root.
static char s_Mod[MAX_PATH];
static char s_Retail[MAX_PATH];

struct Addon_t
{
	CUtlString name, path;
	CUtlVector<CUtlString> missions, modes;
	bool enabled, mounted, vpk, workshop;
};
static CUtlVector<Addon_t *> s_Addons;
static bool s_HasEnabledAddons;

static void RefreshAddons();
// Set when the Workshop mount setting changes in a game; applied when the client returns to the menu.
static bool s_RefreshPending;

static void OnMountWorkshopChanged( IConVar *, const char *, float )
{
	// The startup config runs before FileSystem_InitAddons, which reads the value itself.
	if ( !*s_Mod )
		return;
#ifndef DEDICATED
	if ( GetBaseLocalClient().IsConnected() )
	{
		s_RefreshPending = true;
		Msg( "addon_mount_workshop takes effect when you return to the main menu.\n" );
		return;
	}
#endif
	Cbuf_AddText( Cbuf_GetCurrentPlayer(), "update_addon_paths\nmission_reload\n" );
}

static ConVar addon_mount_workshop( "addon_mount_workshop", "0", FCVAR_ARCHIVE | FCVAR_RELEASE,
	"Mount Steam Workshop addons (addons/workshop). 0 mounts only addons placed directly in addons/.", OnMountWorkshopChanged );

static bool ShouldMount( const Addon_t &addon )
{
	return addon.enabled && ( !addon.workshop || addon_mount_workshop.GetBool() );
}

static Addon_t *FindAddon( const char *name )
{
	char key[MAX_PATH];
	V_strcpy_safe( key, name );
	V_FixSlashes( key, '/' );
	FOR_EACH_VEC( s_Addons, i )
		if ( !V_stricmp( s_Addons[i]->name, key ) )
			return s_Addons[i];
	return nullptr;
}

bool FileSystem_ResolveAddonPath( const char *name, char *path, int size )
{
	Addon_t *addon = FindAddon( name );
	if ( !addon )
		return false;
	V_strncpy( path, addon->path, size );
	return true;
}

// Workshop can check the retail copy before the engine is ready to mount addons.
static void FindRetailAddonRoot( IFileSystem *fs )
{
	char game[32 * MAX_PATH];
	fs->GetSearchPath( "GAME", false, game, sizeof( game ) );
	CUtlStringList paths;
	V_SplitString( game, ";", paths );
	s_Retail[0] = 0;
	FOR_EACH_VEC( paths, i )
	{
		V_StripTrailingSlash( paths[i] );
		if ( !V_stricmp( V_UnqualifiedFileName( paths[i] ), "left4dead2" ) )
		{
			V_strcpy_safe( s_Retail, paths[i] );
			V_AppendSlash( s_Retail, sizeof( s_Retail ) );
			break;
		}
	}
}

bool FileSystem_RetailWorkshopCurrent( uint64 id, uint32 updated )
{
	if ( !*s_Retail )
		FindRetailAddonRoot( g_pFileSystem );
	if ( !s_Retail[0] )
		return false;
	const long modified = g_pFileSystem->GetFileTime( CFmtStr( "%saddons/workshop/%llu.vpk", s_Retail, id ) );
	return modified > 0 && uint32( modified ) >= updated;
}

static void ScanAddons( IFileSystem *fs, const char *root, bool workshopDir )
{
	const char *prefix = workshopDir ? "workshop/" : "";
	FileFindHandle_t h;
	CFmtStr directory( "%saddons/%s", root, prefix );
	for ( const char *file = fs->FindFirst( CFmtStr( "%s*", directory.Get() ), &h ); file; file = fs->FindNext( h ) )
	{
		if ( file[0] == '.' )
			continue;
		const bool vpk = !fs->FindIsDirectory( h );
		char path[MAX_PATH];
		V_ComposeFileName( directory, file, path, sizeof( path ) );
#ifdef _WIN32
		V_strlower( path );
#endif
		if ( vpk )
		{
			if ( V_stricmp( V_GetFileExtensionSafe( file ), "vpk" ) )
				continue;
		}
		else if ( workshopDir || !V_stricmp( file, "workshop" ) || fs->FileExists( CFmtStr( "%s.vpk", path ) ) ||
				  !fs->FileExists( CFmtStr( "%s/addoninfo.txt", path ) ) )
			continue;

		CFmtStr name( "%s%s", prefix, file );
		Addon_t *addon = FindAddon( name );
		if ( !addon )
		{
			addon = new Addon_t{};
			addon->name = name.Get();
			addon->enabled = true;
			addon->workshop = workshopDir;
			s_Addons.AddToTail( addon );
		}
		else if ( workshopDir )
		{
			// Retail was scanned first. Offline, prefer whichever copy is newer.
			const uint64 id = V_atoui64( file );
			extern IWorkshop *workshop;
			const auto *info = workshop->GetPublishedFileInfoByID( id );
			if ( FileSystem_RetailWorkshopCurrent( id, info ? info->m_rtimeUpdated : fs->GetFileTime( path ) ) )
				continue;
		}
		addon->path = path;
		addon->vpk = vpk;
	}
	fs->FindClose( h );
}

static void RemoveOldWorkshopFiles( IFileSystem *fs )
{
	extern IWorkshop *workshop;
	const CWorkshop *service = static_cast<CWorkshop *>( workshop );
	// Completion can also mean offline. Never prune on an error, partial page or failed details request.
	if ( !service->HasSubscriptionBaseline() )
		return;
	FileFindHandle_t h;
	CFmtStr dir( "%saddons/workshop/", s_Mod );
	for ( const char *file = fs->FindFirst( CFmtStr( "%s*", dir.Get() ), &h ); file; file = fs->FindNext( h ) )
	{
		const char *ext = file;
		while ( V_isdigit( *ext ) )
			++ext;
		if ( ext == file || ( V_stricmp( ext, ".vpk" ) && V_stricmp( ext, ".jpg" ) ) || fs->FindIsDirectory( h ) )
			continue;
		if ( !service->IsSubscribed( V_atoui64( file ) ) )
			fs->RemoveFile( CFmtStr( "%s%s", dir.Get(), file ) );
	}
	fs->FindClose( h );
}

static void ReconcileAddonListFile( IFileSystem *fs )
{
	// Keep our order and flags, then append first sightings from retail in retail's order.
	// Iterate values directly: a Workshop key contains a literal slash, not a KV subkey.
	CUtlVector<Addon_t *> ordered;
	for ( const char *root : { s_Mod, s_Retail } )
	{
		if ( !*root )
			continue;
		KeyValues *list = ReadKeyValuesFile( CFmtStr( "%s" ADDONLIST_FILENAME, root ) );
		if ( !list )
			continue;
		for ( KeyValues *p = list->GetFirstValue(); p; p = p->GetNextValue() )
		{
			Addon_t *addon = FindAddon( p->GetName() );
			if ( addon && !ordered.HasElement( addon ) )
			{
				addon->enabled = p->GetInt() != 0;
				ordered.AddToTail( addon );
			}
		}
		list->deleteThis();
	}
	FOR_EACH_VEC( s_Addons, i )
		if ( !ordered.HasElement( s_Addons[i] ) )
			ordered.AddToTail( s_Addons[i] );
	s_Addons.Swap( ordered );
	KeyValues *list = new KeyValues( "AddonList" );
	FOR_EACH_VEC( s_Addons, i )
	{
		KeyValues *p = new KeyValues( s_Addons[i]->name );
		p->SetInt( nullptr, s_Addons[i]->enabled );
		list->AddSubKey( p );
	}
	CFmtStr file( "%s" ADDONLIST_FILENAME, s_Mod );
	if ( list->GetFirstValue() )
		list->SaveToFile( fs, file );
	else if ( fs->FileExists( file ) )
		fs->RemoveFile( file );
	list->deleteThis();
}

static void Unmount( IFileSystem *fs, Addon_t &addon )
{
	if ( addon.mounted )
	{
		if ( addon.vpk )
			fs->RemoveVPKFile( addon.path );
		else
			fs->RemoveSearchPath( addon.path, "GAME" );
		addon.mounted = false;
	}
}

static void Mount( IFileSystem *fs, Addon_t &addon, SearchPathAdd_t where )
{
	if ( addon.vpk )
		fs->AddVPKFile( addon.path, where );
	else
	{
		Unmount( fs, addon );
		fs->AddSearchPath( addon.path, "GAME", where );
	}
	addon.mounted = true;
}

static void CollectAddonsOfType( IFileSystem *fs, const char *pattern, bool mission )
{
	CUtlVector<CUtlString> paths;
	fs->FindFileAbsoluteList( paths, pattern, "GAME" );
	FOR_EACH_VEC( paths, i )
	{
		char path[MAX_PATH], name[MAX_PATH];
		V_strcpy_safe( path, paths[i].Get() );
		V_FixSlashes( path );
		V_FileBase( path, name, sizeof( name ) );
		V_StripFilename( path );
		V_StripFilename( path );
		FOR_EACH_VEC( s_Addons, j )
		{
			Addon_t &addon = *s_Addons[j];
			if ( !V_stricmp( addon.path, path ) )
				( mission ? addon.missions : addon.modes ).AddToTail( name );
		}
	}
}

static bool Contains( const CUtlVector<CUtlString> &names, const char *name )
{
	if ( name )
		FOR_EACH_VEC( names, i )
			if ( !V_stricmp( names[i], name ) )
				return true;
	return false;
}

// Search path changes and the corresponding resource invalidation must be atomic
// with respect to asynchronous reads and queued rendering.
#ifndef DEDICATED
extern CThreadMutex g_SndMutex;
#endif
struct ResourceLocker
{
	ResourceLocker()
	{
#ifndef DEDICATED
		g_SndMutex.Lock();
		S_FlushStreamingMetadata();
#endif
		g_pFileSystem->AsyncFinishAll();
		g_pFileSystem->AsyncSuspend();
		queued = Host_AllowQueuedMaterialSystem( false );
		lock = materials->Lock();
	}
	~ResourceLocker()
	{
		materials->Unlock( lock );
		Host_AllowQueuedMaterialSystem( queued );
		g_pFileSystem->AsyncResume();
#ifndef DEDICATED
		g_SndMutex.Unlock();
#endif
	}
	bool queued;
	MaterialLock_t lock;
};

static void ReloadAddonResources( bool soundPathsChanged = true )
{
#ifndef DEDICATED
	if ( !sv.IsDedicated() )
	{
		if ( soundPathsChanged )
		{
			GetBaseLocalClient().ClearSounds();
			extern ConVar snd_stream;
			if ( snd_stream.GetBool() )
				S_InvalidateStreamingSounds( false );
			else
				wavedatacache->Flush();
		}
		extern IVEngineClient *engineClient;
		engineClient->ClientCmd_Unrestricted( "cl_engine_reload_rosetta; hud_reloadscheme" );
		if ( g_ClientDLL )
			g_ClientDLL->ReloadClientParticleDefinitions();
	}
#endif
	materials->UncacheAllMaterials();
	modelloader->Studio_ReloadModels( IModelLoader::RELOAD_EVERYTHING );
}

// Main menu: expose every mission/mode (including menu customizations). In a
// session only dedicated servers keep inactive campaigns and modes for discovery.
static void OrderAddons( IFileSystem *fs, bool vanilla, const char *mission, const char *mode )
{
	const bool active = mission || mode;
	if ( vanilla )
	{
		if ( mission && StringHasPrefix( mission, L4D2_OFFICIAL_MISSION_SUBSTR ) )
		{
			int id = atoi( mission + V_strlen( L4D2_OFFICIAL_MISSION_SUBSTR ) );
			if ( id >= L4D2_FIRST_OFFICIAL_MISSION_IDX && id <= L4D2_LAST_OFFICIAL_MISSION_IDX )
				mission = nullptr;
		}
		KeyValues *settings = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( nullptr );
		KeyValues::AutoDelete cleanup( settings );
		if ( settings && !settings->GetBool( "Game/ModeInfo/addon" ) )
			mode = nullptr;
	}

	enum { CONTENT, MODE, MISSION, IDLE_MISSION, IDLE_MODE, COUNT };
	CUtlVector<Addon_t *> groups[COUNT];
	FOR_EACH_VEC( s_Addons, i )
	{
		Addon_t &addon = *s_Addons[i];
		if ( !ShouldMount( addon ) )
			continue;
		int group = CONTENT;
		if ( active ? Contains( addon.modes, mode ) : addon.modes.Count() != 0 )
			group = MODE;
		else if ( active ? Contains( addon.missions, mission ) : addon.missions.Count() != 0 )
			group = MISSION;
		else if ( addon.missions.Count() || addon.modes.Count() )
			group = addon.missions.Count() ? IDLE_MISSION : IDLE_MODE;

		if ( ( vanilla && group == CONTENT ) || ( group >= IDLE_MISSION && !sv.IsDedicated() ) )
			Unmount( fs, addon );
		else
			groups[group].AddToTail( &addon );
	}
	for ( int group = MISSION; group >= CONTENT; --group )
		FOR_EACH_VEC_BACK( groups[group], i )
			Mount( fs, *groups[group][i], PATH_ADD_TO_HEAD );
	for ( int group = IDLE_MISSION; group < COUNT; ++group )
		FOR_EACH_VEC( groups[group], i )
			Mount( fs, *groups[group][i], PATH_ADD_TO_TAIL );
}

// Session ordering runs on both sides of a listen server. Compare actual mounted
// paths, not mission names or addon counts. Explicit refreshes still invalidate in place.
static void GetSoundSearchOrder( CUtlVector<char> &paths )
{
	int bytes = g_pFileSystem->GetSearchPath( "GAME", false, NULL, 0 );
	paths.SetCount( bytes );
	g_pFileSystem->GetSearchPath( "GAME", false, paths.Base(), bytes );
	CUtlVector<CUtlString> packs;
	g_pFileSystem->GetVPKFileNames( packs );
	FOR_EACH_VEC( packs, i )
		paths.AddMultipleToTail( packs[i].Length() + 1, packs[i].Get() );
	FOR_EACH_VEC( s_Addons, i )
		paths.AddToTail( ShouldMount( *s_Addons[i] ) && s_Addons[i]->mounted );
}

void FileSystem_ManageAddonsForActiveSession( bool vanilla, const char *mission, const char *mode )
{
	if ( !g_pFileSystem || !s_HasEnabledAddons )
		return;
	ResourceLocker lock;
	CUtlVector<char> before, after;
	GetSoundSearchOrder( before );
	OrderAddons( g_pFileSystem, vanilla, mission, mode );
	GetSoundSearchOrder( after );
	ReloadAddonResources( before.Count() != after.Count() || memcmp( before.Base(), after.Base(), before.Count() ) );
}

static void RemoveAllAddons( IFileSystem *fs )
{
	FOR_EACH_VEC( s_Addons, i )
		Unmount( fs, *s_Addons[i] );
	s_Addons.PurgeAndDeleteElements();
	s_HasEnabledAddons = false;
}

static void FileSystem_UpdateAddonSearchPaths( IFileSystem *fs )
{
	RemoveAllAddons( fs );
	RemoveOldWorkshopFiles( fs );
	if ( *s_Retail )
	{
		ScanAddons( fs, s_Retail, false );
		ScanAddons( fs, s_Retail, true );
	}
	ScanAddons( fs, s_Mod, false );
	ScanAddons( fs, s_Mod, true );
	ReconcileAddonListFile( fs );

	FOR_EACH_VEC( s_Addons, i )
	{
		if ( !ShouldMount( *s_Addons[i] ) )
			continue;
		s_HasEnabledAddons = true;
		Mount( fs, *s_Addons[i], PATH_ADD_TO_TAIL );
	}
	if ( !s_HasEnabledAddons )
		return;
	CollectAddonsOfType( fs, "missions/*.txt", true );
	CollectAddonsOfType( fs, "modes/*.txt", false );
	OrderAddons( fs, false, nullptr, nullptr );
}

static void RefreshAddons()
{
	s_RefreshPending = false;
	ResourceLocker lock;
	const bool hadAddons = s_HasEnabledAddons;
	FileSystem_UpdateAddonSearchPaths( g_pFileSystem );
	if ( hadAddons || s_HasEnabledAddons )
		ReloadAddonResources();
}

static void ReloadMissions()
{
	if ( ConCommand *reload = g_pCVar->FindCommand( "mission_reload" ) )
		reload->Dispatch( CCommand() );
}

void FileSystem_InitAddons()
{
	// Don't let Workshop or a config refresh mount content during host/client initialization.
	g_pFileSystem->GetSearchPath( "MOD", false, s_Mod, sizeof( s_Mod ) );
	if ( !*s_Mod )
		return;

	COM_TimestampedLog( "Mounting addons" );
	FindRetailAddonRoot( g_pFileSystem );
	g_pFileSystem->CreateDirHierarchy( ADDONS_DIRNAME, "MOD" );
	CopyStagedAddons( g_pFileSystem, s_Mod );
	RefreshAddons();

	// Matchmaking indexed the base game during startup. Include addon campaigns before +map.
	if ( s_HasEnabledAddons )
		ReloadMissions();
}

void FileSystem_ShowMainMenuAddons()
{
	if ( !s_RefreshPending )
	{
		// Inactive missions were unmounted on entry; expose them again before the menu queries maps.
		FileSystem_ManageAddonsForActiveSession( false, nullptr, nullptr );
		return;
	}
	RefreshAddons();
	ReloadMissions();
}

void FileSystem_ShutdownAddons()
{
	RemoveAllAddons( g_pFileSystem );
	s_Mod[0] = s_Retail[0] = 0;
	s_RefreshPending = false;
}

CON_COMMAND_F( update_addon_paths, "Refresh the addon list", 0 )
{
	if ( !*s_Mod )
		return;
#ifndef DEDICATED
	if ( GetBaseLocalClient().IsConnected() )
		return;
#endif
	RefreshAddons();
}

CON_COMMAND_F( unload_all_addons, "Remove all loaded addons", 0 )
{
	if ( !s_HasEnabledAddons )
		return;
#ifndef DEDICATED
	if ( GetBaseLocalClient().IsConnected() )
		return;
#endif
	ResourceLocker lock;
	RemoveAllAddons( g_pFileSystem );
	ReloadAddonResources();
}

CON_COMMAND_F( show_addon_load_order, "List addons in search order", FCVAR_RELEASE )
{
	char game[128 * MAX_PATH];
	g_pFileSystem->GetSearchPath( "GAME", false, game, sizeof( game ) );
	CUtlStringList paths;
	V_SplitString( game, ";", paths );
	FOR_EACH_VEC( paths, i )
		Msg( "%s\n", paths[i] );
}

CON_COMMAND_F( show_addon_metadata, "Show installed addons with their missions and modes", FCVAR_RELEASE )
{
	FOR_EACH_VEC( s_Addons, i )
	{
		const Addon_t &addon = *s_Addons[i];
		Msg( "%s %s\n", addon.enabled ? "enabled" : "disabled", addon.path.Get() );
		FOR_EACH_VEC( addon.missions, j )
			Msg( "  MISSION: %s\n", addon.missions[j].Get() );
		FOR_EACH_VEC( addon.modes, j )
			Msg( "  MODE: %s\n", addon.modes[j].Get() );
	}
}
