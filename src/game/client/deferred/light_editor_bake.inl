// The editor launches only the installed baker. Its stdin carries the live mounts; no scripts or extracted assets.
#include "vstdlib/iprocessutils.h"
#include "light_bake_progress.h"

namespace LightEditor
{
static ConVar r_light_editor_preview_map( "r_light_editor_preview_map", "", FCVAR_HIDDEN | FCVAR_CHEAT | FCVAR_DONTRECORD );

// Client thread. The child writes a sidecar; only FRAME_START may adopt it.
struct BakeSession
{
	IProcess *process = nullptr;
	char map[MAX_PATH] = {};
	uint32 draftCRC = 0;
	LightBake::Reader progress;
	double showUntil = 0;
	bool applying = false;
	const char *message = "Bake preview";
};
static BakeSession s_Bake;

static bool BakeBusy()
{
	return s_Bake.process || s_Bake.applying;
}

static void BakeMessage( const char *text )
{
	s_Bake.message = text;
	s_Bake.showUntil = BakeBusy() ? 0 : Plat_FloatTime() + ( s_Bake.progress.percent == 100 ? 2.5 : 5.0 );
	Msg( "Light editor: %s\n", text );
}

static void CancelBake()
{
	if ( !BakeBusy() ) return;
	s_Bake.applying = false;
	if ( s_Bake.process ) s_Bake.process->Release();
	s_Bake.process = nullptr;
	BakeMessage( "Bake canceled" );
}

static bool CanReload()
{
	// The new lighting is only available to the local client.
	const C_BasePlayer *host = C_BasePlayer::GetLocalPlayer( 0 );
	if ( !host ) return false;
	for ( int i = 1; i <= gpGlobals->maxClients; ++i )
	{
		player_info_t info;
		if ( i != host->entindex() && engine->GetPlayerInfo( i, &info ) && !info.fakeplayer && !info.ishltv )
			return false;
	}
	return true;
}

static bool BakePreview()
{
	if ( !Active() || BakeBusy() ) return false;
	s_Bake.progress = {};
	if ( !CanReload() )
	{
		BakeMessage( "Solo map required" );
		return false;
	}
	char executable[MAX_PATH];
	if ( !Plat_GetExecutablePath( executable, sizeof( executable ) ) ) return false;
	V_StripFilename( executable );
	char baker[MAX_PATH];
	V_ComposeFileName( executable, "bin/x64/vrad_restir.exe", baker, sizeof( baker ) );
	char level[MAX_PATH];
	V_strncpy( level, engine->GetLevelName(), sizeof( level ) );
	V_FixSlashes( level, '/' );
	V_FileBase( level, s_Bake.map, sizeof( s_Bake.map ) );
	if ( !*s_Bake.map || V_stricmp( level, CFmtStr( "maps/%s.bsp", s_Bake.map ) ) )
	{
		BakeMessage( "Invalid map path" );
		return false;
	}
	for ( const char *p = s_Bake.map; *p; ++p )
	{
		if ( (unsigned char)*p < 32 || V_strchr( "\";:/\\*?<>|", *p ) || ( p == s_Bake.map && *p == '-' ) )
		{
			BakeMessage( "Invalid map name" );
			return false;
		}
	}
	if ( !g_pProcessUtils || !filesystem->FileExists( baker ) )
	{
		BakeMessage( "Baker unavailable" );
		return false;
	}
	if ( !Save() )
	{
		BakeMessage( "Save failed" );
		return false;
	}

	const int dirs = filesystem->GetSearchPath( "GAME", false, nullptr, 0 );
	CUtlBuffer mounts;
	mounts.EnsureCapacity( dirs );
	filesystem->GetSearchPath( "GAME", false, (char *)mounts.Base(), dirs );
	mounts.SeekPut( CUtlBuffer::SEEK_HEAD, dirs );
	CUtlVector<CUtlString> packs;
	filesystem->GetVPKFileNames( packs );
	for ( const CUtlString &pack : packs ) mounts.PutString( pack.String() );
	const uint32 bytes = mounts.TellPut();
	// The large stdin pipe can take the whole snapshot immediately, even during process startup.
	if ( bytes > 1024 * 1024 - sizeof( bytes ) )
	{
		BakeMessage( "Mount list too large" );
		return false;
	}
	char command[MAX_PATH * 5];
	char mod[MAX_PATH];
	V_strncpy( mod, engine->GetGameDirectory(), sizeof( mod ) );
	V_StripTrailingSlash( mod );
	// Keep preview resolution, but use the fast preset's transport and denoiser for indirect surfaces.
	V_snprintf( command, sizeof( command ), "\"%s\" -game \"%s\" -restir_editor -restir_shadowmaps "
		"-fast -restir_ambientgrid 64 -restir_ambientgrid_samples 32 "
		"-restir_maxbounces 2 -restir_hlight_density 1 -restir_skyibl "
		"-restir_lightdir \"%s/maps\" \"maps/%s.bsp\"",
		baker, mod, mod, s_Bake.map );
	s_Bake.process = g_pProcessUtils->StartProcess( command, STARTPROCESS_CONNECTSTDPIPES | STARTPROCESS_FATPIPES,
		executable );
	uint32 count = bytes;
	if ( !s_Bake.process || s_Bake.process->WriteStdin( (char *)&count, sizeof( count ) ) != sizeof( count ) ||
		s_Bake.process->WriteStdin( (char *)mounts.Base(), mounts.TellPut() ) != mounts.TellPut() )
	{
		CancelBake();
		BakeMessage( "Launch failed" );
		return false;
	}
	BakeMessage( "Baking..." );
	return true;
}

static void BakeLevelShutdown()
{
	CancelBake();
	r_light_editor_preview_map.SetValue( "" );
	s_Bake.message = "Bake preview";
	s_Bake.showUntil = 0;
}

static void ReadBakeOutput()
{
	if ( !s_Bake.process ) return;
	IPipeRead *pipe = s_Bake.process->GetStdout();
	const bool complete = s_Bake.process->IsComplete();
	while ( pipe->GetNumBytesAvailable() )
	{
		CUtlString text;
		pipe->ReadAvailable( text, 4096 );
		s_Bake.progress.Consume( text.String(), text.Length(), []( const char *data, int bytes )
		{
			Msg( "%.*s", bytes, data );
		} );
	}
	if ( !complete ) return;
	const int code = s_Bake.process->GetExitCode();
	s_Bake.process->Release();
	s_Bake.process = nullptr;
	if ( code || !filesystem->FileExists( CFmtStr( "maps/%s.preview.light", s_Bake.map ), "MOD" ) )
	{
		BakeMessage( "Bake failed" );
		return;
	}
	// Let the user see the application stage for one frame before the synchronous GPU transaction.
	s_Bake.applying = true;
	s_Bake.progress.percent = 99;
	s_Bake.progress.label = LightBake::kSteps[LightBake::Ready].label;
}

void UpdateBake()
{
	if ( !s_Bake.applying )
	{
		ReadBakeOutput();
		return;
	}
	s_Bake.applying = false;
	static ConVarRef cheats( "sv_cheats" );
	char map[MAX_PATH];
	V_FileBase( engine->GetLevelName(), map, sizeof( map ) );
	if ( !Active() || !cheats.GetBool() || V_stricmp( map, s_Bake.map ) || !CanReload() )
	{
		BakeMessage( "Refresh skipped" );
		return;
	}
	CreateInterfaceFn serverFactory = nullptr;
	s_Tools->GetServerFactory( serverFactory );
	const CUtlString previous( r_light_editor_preview_map.GetString() );
	r_light_editor_preview_map.SetValue( s_Bake.map );
	char error[256] = {};
	if ( !ReloadLighting( serverFactory, s_Bake.draftCRC, error, sizeof( error ) ) )
	{
		r_light_editor_preview_map.SetValue( previous.String() );
		Warning( "Light editor: keeping previous lighting: %s\n", error );
		BakeMessage( "Refresh failed" );
		return;
	}
	s_Bake.progress.percent = 100;
	BakeMessage( "Preview loaded" );
}
}

CON_COMMAND_F( light_editor_bake, "Save edits, bake GI and refresh only the lighting", FCVAR_CHEAT | FCVAR_DONTRECORD )
{
	if ( LightEditor::Active() && LightEditor::CommitPanelEdits() ) LightEditor::BakePreview();
}
