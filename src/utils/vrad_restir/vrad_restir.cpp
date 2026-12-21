//========= Copyright Valve Corporation, All rights reserved. ============//
// VRAD ReSTIR host orchestration and command-line surface.

#include "vrad_restir.h"
#include "restir_scene.h"
#include "restir_vulkan.h"
#include "restir_denoiser.h"
#include "restir_staticprops.h"
#include "ambient_cube.h"
#include "bsp_output.h"
#include "prop_lighting.h"
#include "restir_lightmap_rescale.h"
#include "restir_sky_ambient.h"
#include "hlight_output.h"
#include "ambient_probes.h"
#include "hprobe_bsp.h"
#include "pacifier.h"
#include "bsplib.h"
#include "cmdlib.h"
#include "filesystem_tools.h"
#include "loadcmdline.h"
#include "light_overrides.h"
#include "tools_minidump.h"
#include "tier0/icommandline.h"
#include "tier1/strtools.h"
#include "mathlib/mathlib.h"

#include <errno.h>
#include <float.h>
#include <limits.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

// bsplib's per-mode arrays, which bsplib.h exposes only through the selected-mode pointers.
extern int numworldlightsLDR, numworldlightsHDR;
extern dworldlight_t dworldlightsLDR[MAX_MAP_WORLDLIGHTS], dworldlightsHDR[MAX_MAP_WORLDLIGHTS];
extern CUtlVector<dleafambientindex_t> g_LeafAmbientIndexLDR, g_LeafAmbientIndexHDR;
extern CUtlVector<dleafambientlighting_t> g_LeafAmbientLightingLDR, g_LeafAmbientLightingHDR;

ReSTIROptions g_ReSTIROptions;
static CUtlString s_ShadowMapDiagnosticsPath;
dface_t *g_pFaces = NULL;

// Owned by the loaded BSP on the bake thread. Ordinary BSP writes see the original epair heads.
struct OriginalLightEpairs
{
	int entityIndex;
	epair_t *head;
};
static CUtlVector<OriginalLightEpairs> s_OriginalLightEpairs;
static CUtlVector<uint8> s_LightOverrideFlags;
static CUtlVector<ReSTIRDirectionalIdentity> s_EditedDirectionals;
static CUtlBuffer s_LightOverrideText;

int ReSTIR_LightEntityCount()
{
	return s_LightOverrideFlags.Count() ? s_LightOverrideFlags.Count() : num_entities;
}

int ReSTIR_LightOverrideFlags( int entityIndex )
{
	return s_LightOverrideFlags.Count() ? s_LightOverrideFlags[entityIndex] : 0;
}

void ReSTIR_UnparseOriginalEntities()
{
	for ( OriginalLightEpairs &original : s_OriginalLightEpairs )
		V_swap( entities[original.entityIndex].epairs, original.head );
	UnparseEntities();
	for ( OriginalLightEpairs &original : s_OriginalLightEpairs )
		V_swap( entities[original.entityIndex].epairs, original.head );
}

static bool LoadLightOverrides( const ReSTIROptions &options )
{
	const char *map = options.mapPath.String();
	KeyValues::AutoDelete root( "LightOverrides" );
	// A mounted addon's GAME files must not shadow the draft the editor saved in the mod.
	const bool loaded = LightOverrides::Load( g_pFullFileSystem, options.editor ? "MOD" : "GAME", map,
		dentdata.Base(), dentdata.Count(), root, options.shadowMaps ? &s_LightOverrideText : NULL );
	if ( !loaded )
		return false;
	if ( !root->GetFirstTrueSubKey() )
		return true;

	// Only light parsing sees the synthetic tail; all other BSP consumers see the pristine entity count.
	int lightEntityCount;
	if ( !LightOverrides::ValidateOrdinals( root, num_entities, lightEntityCount ) )
	{
		Warning( "Light overrides for %s: invalid BSP entity ordinals or noncontiguous added lights\n", map );
		return false;
	}

	// Validate every original entity and capture original directional identities before changing any epairs.
	int count = 0;
	for ( KeyValues *row = root->GetFirstTrueSubKey(); row; row = row->GetNextTrueSubKey(), ++count )
	{
		const int id = row->GetInt( "id" );
		const char *name = row->GetString( "classname" );
		if ( LightOverrides::IsAdded( row ) )
			continue;
		const char *original = ValueForKey( &entities[id], "classname" );
		if ( V_strcmp( original, name ) )
		{
			Warning( "Light overrides for %s: entity %d is %s, not %s\n", map, id, original, name );
			return false;
		}
		if ( options.shadowMaps &&
			( !V_strcmp( name, "light_environment" ) || !V_strcmp( name, "light_directional" ) ) )
			s_EditedDirectionals.AddToTail( ReSTIR_ReadDirectionalIdentity( id ) );
	}

	s_LightOverrideFlags.SetCount( lightEntityCount );
	V_memset( s_LightOverrideFlags.Base(), 0, s_LightOverrideFlags.Count() );
	for ( KeyValues *row = root->GetFirstTrueSubKey(); row; row = row->GetNextTrueSubKey() )
	{
		const int id = row->GetInt( "id" );
		entity_t *entity = &entities[id];
		const bool added = LightOverrides::IsAdded( row );
		if ( added )
		{
			const char *name = row->GetString( "classname" );
			SetKeyValue( entity, "classname", name, true );
			if ( V_strcmp( name, "light_directional" ) )
			{
				char quadratic[32];
				V_snprintf( quadratic, sizeof( quadratic ), "%.9g", LightOverrides::kAddedQuadraticAttn );
				SetKeyValue( entity, "_constant_attn", "1", true );
				SetKeyValue( entity, "_quadratic_attn", quadratic, true );
			}
		}
		else if ( !options.shadowMaps )
			s_OriginalLightEpairs.AddToTail( { id, entity->epairs } );
		int flags = RESTIR_OVERRIDE_LIGHT;
		if ( !added && row->FindKey( "angles" ) )
			SetKeyValue( entity, "target", "", true ); // Explicit angles detach an authored aim target.
		for ( KeyValues *field = row->GetFirstValue(); field; field = field->GetNextValue() )
		{
			const char *key = field->GetName();
			if ( !V_strcmp( key, "id" ) || !V_strcmp( key, "classname" ) || !V_strcmp( key, "_added" ) )
				continue;
			if ( !V_strcmp( key, "_disabled" ) )
			{
				if ( field->GetBool() ) flags |= RESTIR_OVERRIDE_DISABLED;
				continue;
			}
			if ( !V_strcmp( key, "_distance" ) )
				flags |= RESTIR_OVERRIDE_DISTANCE;
			if ( !V_strcmp( key, "_inner_cone" ) )
				flags |= RESTIR_OVERRIDE_INNER_CONE;
			if ( !V_strcmp( key, "_cookie" ) && *field->GetString() )
				flags |= RESTIR_OVERRIDE_COOKIE;
			if ( !V_strcmp( key, "_shadowmap" ) )
				flags |= RESTIR_OVERRIDE_SHADOW;
			SetKeyValue( entity, key, field->GetString(), true );
		}
		s_LightOverrideFlags[id] = uint8( flags );
	}
	Msg( "VRAD ReSTIR: applied light overrides to %d entities\n", count );
	return true;
}

// Only the editor launcher owns this stdout stream. The orchestration thread reports actual
// work, not elapsed time. GPU services can restart their counters for each batch.
void ReSTIR_EditorProgress( LightBake::Phase phase, unsigned done, unsigned total )
{
	if ( !g_ReSTIROptions.editor ) return;
	static unsigned last = 0;
	if ( phase == LightBake::Load ) last = 0;
	const auto &step = LightBake::kSteps[phase];
	unsigned percent = step.start;
	if ( total && phase != LightBake::Ready )
	{
		const unsigned span = LightBake::kSteps[phase + 1].start - step.start - 1;
		percent += unsigned( uint64( span ) * MIN( done, total ) / total );
	}
	if ( percent <= last ) return;
	last = percent;
	fprintf( stdout, "%s%02u %s\n", LightBake::kPrefix, percent, step.token );
	fflush( stdout );
}

struct ReSTIRPhaseProgress
{
	const char *name;
	unsigned int done;
	unsigned int total;
	double start;
	bool active;
};

static void ReSTIRPhaseBegin( ReSTIRPhaseProgress &progress, const char *name );
static void ReSTIRPhaseEnd( ReSTIRPhaseProgress &progress );

static void ReSTIRPhaseCallback( const char *phase, unsigned int done, unsigned int total, void *user )
{
	ReSTIRPhaseProgress *progress = static_cast< ReSTIRPhaseProgress * >( user );
	if ( !Q_stricmp( phase, "scene-bvh" ) && !Q_stricmp( progress->name, "textures/albedo" ) )
	{
		ReSTIRPhaseEnd( *progress );
		ReSTIRPhaseBegin( *progress, "scene/BVH" );
	}
	progress->done = done;
	progress->total = total;
	if ( !g_ReSTIROptions.editor )
		UpdatePacifier( total ? MIN( 1.0f, static_cast< float >( done ) / total ) : 1.0f );
	else if ( !Q_stricmp( phase, "textures-albedo" ) )
		ReSTIR_EditorProgress( LightBake::Textures, done, total );
	else if ( !Q_stricmp( phase, "scene-bvh" ) )
		ReSTIR_EditorProgress( LightBake::Acceleration, done, total );
	else if ( !Q_stricmp( phase, "bake" ) && done < total )
		ReSTIR_EditorProgress( LightBake::Transport, done, total - 1 );
}

static void ReSTIRPhaseBegin( ReSTIRPhaseProgress &progress, const char *name )
{
	progress.name = name;
	progress.done = 0;
	progress.total = 1;
	progress.start = Plat_FloatTime();
	progress.active = true;
	Msg( "VRAD ReSTIR: %s\n", name );
	if ( !g_ReSTIROptions.editor ) StartPacifier( "  " );
}

static void ReSTIRPhaseEnd( ReSTIRPhaseProgress &progress )
{
	if ( !progress.active )
		return;
	progress.active = false;
	if ( !g_ReSTIROptions.editor )
	{
		UpdatePacifier( 1.0f );
		EndPacifier( false );
	}
	Msg( " done=%u/%u elapsed=%.3f s\n", progress.done, progress.total,
		Plat_FloatTime() - progress.start );
}

static CVRadRestirDLL g_VRadRestirDLL;
EXPOSE_SINGLE_INTERFACE( CVRadRestirDLL, IVRadDLL, VRAD_INTERFACE_VERSION );

static bool ParseIntValue( const char *pOption, const char *pValue, int minValue, int maxValue, int &outValue )
{
	if ( !pValue || !pValue[0] )
	{
		Warning( "Error: expected a value after '%s'\n", pOption );
		return false;
	}

	char *pEnd = NULL;
	errno = 0;
	long value = strtol( pValue, &pEnd, 10 );
	if ( errno == ERANGE || pEnd == pValue || *pEnd != 0 || value < minValue || value > maxValue )
	{
		Warning( "Error: invalid value '%s' after '%s' (expected %d..%d)\n", pValue, pOption, minValue, maxValue );
		return false;
	}

	outValue = (int)value;
	return true;
}

static bool ParseFloatValue( const char *pOption, const char *pValue, float minValue, float maxValue, float &outValue )
{
	if ( !pValue || !pValue[0] )
	{
		Warning( "Error: expected a value after '%s'\n", pOption );
		return false;
	}

	char *pEnd = NULL;
	errno = 0;
	double value = strtod( pValue, &pEnd );
	if ( errno == ERANGE || pEnd == pValue || *pEnd != 0 || value < minValue || value > maxValue || value != value || value > FLT_MAX || value < -FLT_MAX )
	{
		Warning( "Error: invalid value '%s' after '%s' (expected %.3f..%.3f)\n", pValue, pOption, minValue, maxValue );
		return false;
	}

	outValue = (float)value;
	return true;
}

static bool IsOption( const char *pArg, const char *pName )
{
	return pArg && pName && !Q_stricmp( pArg, pName );
}

static bool ParseCubemapMaterials( const char *list, CUtlVector<CUtlString> &cubemapMaterials )
{
	if ( !list || !*list || *list == '-' )
		return false;
	for ( const char *begin = list;; )
	{
		const char *comma = strchr( begin, ',' );
		const char *end = comma ? comma : begin + strlen( begin );
		while ( begin < end && ( *begin == ' ' || *begin == '\t' ) ) ++begin;
		while ( begin < end && ( end[-1] == ' ' || end[-1] == '\t' ) ) --end;
		const size_t length = end - begin;
		if ( !length || length > MAX_PATH - sizeof( "materials/.vmt" ) || cubemapMaterials.Count() >= MAX_MAP_TEXDATA )
			return false;
		// A list names materials exactly; it is not a glob.
		for ( const char *p = begin; p < end; ++p )
			if ( (unsigned char)*p < ' ' || strchr( "\"<>:|?*", *p ) )
				return false;
		cubemapMaterials[cubemapMaterials.AddToTail()].SetDirect( begin, int( length ) );
		if ( !comma )
			return true;
		begin = comma + 1;
	}
}

static bool IsIgnoredOption( const char *pArg )
{
	static const char *const s_pIgnored[] =
	{
		"-extra", "-noextra", "-low", "-fastambient", "-nodetaillight",
		"-nossprops", "-StaticPropNormals", "-OnlyStaticProps", "-centersamples",
		"-novconfig", "-StopOnExit", "-steam", "-allowdebug", "-FullMinidumps", "-insert_search_path",
		"-debugextra", "-rederrors", "-dump", "-dumpnormals", "-dumptrace", "-LargeDispSampleRadius",
		"-dumppropmaps", "-noskyboxrecurse", "-loghash", "-onlydetail", "-dlightmap", "-luxeldensity",
		"-maxchop", "-scale", "-ambient", "-dlight", "-sky", "-notexscale", "-coring", NULL
	};

	for ( int i = 0; s_pIgnored[i]; ++i )
	{
		if ( IsOption( pArg, s_pIgnored[i] ) )
			return true;
	}
	return false;
}

static bool IsMPIOptionWithValue( const char *pArg )
{
	return IsOption( pArg, "-mpi_pw" ) || IsOption( pArg, "-mpi_worker" ) ||
		IsOption( pArg, "-mpi_Port" ) || IsOption( pArg, "-mpi_WorkerCount" ) ||
		IsOption( pArg, "-mpi_FileTransmitRate" ) || IsOption( pArg, "-mpi_Verbose" );
}

static bool ConsumeIgnoredValue( int argc, char **argv, int &i, const char *pOption, bool required )
{
	if ( i + 1 >= argc || !argv[i + 1] || ( argv[i + 1][0] == '-' && required ) )
	{
		if ( required )
			Warning( "Error: expected a value after '%s'\n", pOption );
		return !required;
	}
	++i;
	return true;
}

// Preset values are measured on ep2_outland_09 (RTX 4070 SUPER, 920k luxels, per mode):
//   fast    32 it / 4 cand:   ~9 s, p10 face ratio vs VRAD 0.71 (previews, iteration)
//   default 128 it / 8 cand:  ~14 s, p10 0.83
//   final   512 it / 16 cand: ~34 s, p10 0.88, lowest residual noise before denoising
// Presets leave the bounce depth unlimited. Only knobs the user did not set explicitly are touched.
struct ReSTIRExplicitOptions
{
	bool iterations;
	bool candidates;
	bool denoiserQuality;
	bool ambientGridSamples;
	ReSTIRExplicitOptions()
	    : iterations( false ), candidates( false ), denoiserQuality( false ), ambientGridSamples( false ) {}
};

static void ApplyPreset( ReSTIROptions &options, const ReSTIRExplicitOptions &explicitOptions )
{
	int iterations = options.iterations;
	int candidates = options.candidates;
	int probeSamples = options.ambientGridSamples;
	ReSTIRDenoiserQuality quality = options.denoiserQuality;
	switch ( options.preset )
	{
	case RESTIR_PRESET_FAST:
		iterations = 32;
		candidates = 4;
		probeSamples = 256;
		quality = RESTIR_DENOISER_QUALITY_FAST;
		break;
	case RESTIR_PRESET_FINAL:
		iterations = 512;
		candidates = 16;
		probeSamples = 4096;
		quality = RESTIR_DENOISER_QUALITY_HIGH;
		break;
	default:
		return;
	}
	if ( !explicitOptions.iterations )
		options.iterations = iterations;
	if ( !explicitOptions.candidates )
		options.candidates = candidates;
	if ( !explicitOptions.denoiserQuality )
		options.denoiserQuality = quality;
	if ( !explicitOptions.ambientGridSamples )
		options.ambientGridSamples = probeSamples;
}

static bool IsAbsoluteEditorPath( const char *path )
{
	// V_IsAbsolutePath also accepts drive-relative paths (e.g. C:maps).
	return V_strlen( path ) < MAX_PATH && V_IsAbsolutePath( path ) &&
		( path[1] != ':' || path[2] == '/' || path[2] == '\\' );
}

static bool IsEditorDirectory( const char *path )
{
	if ( !IsAbsoluteEditorPath( path ) )
		return false;
	const DWORD attributes = GetFileAttributesA( path );
	return attributes != INVALID_FILE_ATTRIBUTES && ( attributes & FILE_ATTRIBUTE_DIRECTORY ) != 0;
}

static bool IsEditorBspPath( const char *path )
{
	const int length = V_strlen( path );
	// Leave room for the longest map-relative auxiliary filename.
	if ( length <= 9 || length - 4 + int( sizeof( "_light_overrides.txt" ) ) > MAX_PATH ||
		V_strncmp( path, "maps/", 5 ) || V_stricmp( path + length - 4, ".bsp" ) )
		return false;
	const char *stem = path + 5;
	const char *end = path + length - 4;
	if ( end[-1] == '.' || end[-1] == ' ' )
		return false;
	for ( const char *p = stem; p != end; ++p )
		if ( static_cast<unsigned char>( *p ) < 32 || *p == 127 || V_strchr( "\";:/\\*?<>|", *p ) )
			return false;
	return true;
}

static bool ReadEditorPipe( HANDLE input, void *data, DWORD bytes )
{
	char *out = static_cast<char *>( data );
	while ( bytes )
	{
		DWORD read;
		if ( !::ReadFile( input, out, bytes, &read, NULL ) || !read )
			return false;
		out += read;
		bytes -= read;
	}
	return true;
}

static bool SplitEditorGamePaths( char *list, CUtlVector<const char *> &paths )
{
	for ( char *path = list; ; )
	{
		char *end = V_strchr( path, ';' );
		if ( end )
			*end = '\0';
		if ( !IsAbsoluteEditorPath( path ) )
			return false;
		paths.AddToTail( path );
		if ( !end )
			return true;
		path = end + 1;
	}
}

static bool ReadEditorMounts( CUtlVector<char> &payload, CUtlVector<const char *> &gamePaths,
	CUtlVector<const char *> &packs )
{
	// The parent's byte count and strings are binary, even if the CRT's stdin is in text mode.
	const HANDLE input = GetStdHandle( STD_INPUT_HANDLE );
	uint32 bytes;
	const uint32 kMaxMountPayload = 1024 * 1024 - sizeof( bytes );
	if ( !ReadEditorPipe( input, &bytes, sizeof( bytes ) ) || !bytes || bytes > kMaxMountPayload )
		return false;
	payload.SetCount( static_cast<int>( bytes ) );
	char *const end = payload.Base() + bytes;
	if ( !ReadEditorPipe( input, payload.Base(), bytes ) || end[-1] != '\0' )
		return false;
	char *path = payload.Base();
	char *pack = path + V_strlen( path ) + 1;
	if ( !SplitEditorGamePaths( path, gamePaths ) )
		return false;
	for ( ; pack != end; pack += V_strlen( pack ) + 1 )
	{
		const int length = V_strlen( pack );
		if ( length <= 4 || V_strcmp( pack + length - 4, ".vpk" ) || !IsAbsoluteEditorPath( pack ) )
			return false;
		packs.AddToTail( pack );
	}
	return true;
}

static bool MountEditorInput( const ReSTIROptions &options )
{
	CUtlVector<char> payload;
	CUtlVector<const char *> gamePaths, packs;
	if ( !ReadEditorMounts( payload, gamePaths, packs ) )
	{
		Warning( "VRAD ReSTIR: invalid or incomplete editor mount snapshot on stdin\n" );
		return false;
	}
	if ( !FileSystem_Init( NULL, 0, FS_INIT_EMPTY ) )
	{
		Warning( "VRAD ReSTIR: could not start filesystem_stdio for the editor\n" );
		return false;
	}
	IFileSystem &fs = *g_pFullFileSystem;
	if ( FileSystem_SetBasePaths( &fs ) != FS_OK )
		return false;
	fs.MarkPathIDByRequestOnly( "EXECUTABLE_PATH", true );
	fs.AddSearchPath( options.gameDir.String(), "MOD" );
	fs.MarkPathIDByRequestOnly( "MOD", true );
	FileSystem_SetupStandardDirectories( options.mapPath.String(), options.gameDir.String() );

	// Attach base VPKs to their owning dirs even when the VPK order is different from GAME's path order.
	// Keep the store IDs alive while placing the final GAME entries; an addon VPK itself creates a GAME slot.
	const char *const kMountStores = "RESTIR_MOUNT_STORES";
	fs.MarkPathIDByRequestOnly( kMountStores, true );
	for ( const char *path : gamePaths )
		fs.AddSearchPath( path, kMountStores );
	CUtlVector<CUtlString> mounted;
	fs.GetVPKFileNames( mounted );
	for ( const CUtlString &pack : mounted )
		fs.RemoveVPKFile( pack.String() ); // AddSearchPath discovers packs; only replay the parent's actual list.
	for ( const char *pack : packs )
		fs.AddVPKFile( pack );
	FOR_EACH_VEC_BACK( gamePaths, i )
		fs.AddSearchPath( gamePaths[i], "GAME", PATH_ADD_TO_HEAD );
	fs.RemoveSearchPaths( kMountStores );

	mounted.RemoveAll();
	fs.GetVPKFileNames( mounted );
	// Repositioning the GAME slots can discover extra base packs again. These are appended, never part of the snapshot.
	for ( int i = mounted.Count() - 1; i >= packs.Count(); --i )
		fs.RemoveVPKFile( mounted[i].String() );
	bool matches = mounted.Count() >= packs.Count();
	for ( int i = 0; matches && i < packs.Count(); ++i )
		matches = !V_stricmp( mounted[i].String(), packs[i] );

	CUtlVector<char> actualPaths;
	CUtlVector<const char *> gameOrder;
	actualPaths.SetCount( fs.GetSearchPath( "GAME", false, NULL, 0 ) );
	fs.GetSearchPath( "GAME", false, actualPaths.Base(), actualPaths.Count() );
	matches = matches && SplitEditorGamePaths( actualPaths.Base(), gameOrder ) && gameOrder.Count() == gamePaths.Count();
	for ( int i = 0; matches && i < gamePaths.Count(); ++i )
		matches = !V_stricmp( gameOrder[i], gamePaths[i] );
	if ( !matches )
		Warning( "VRAD ReSTIR: could not reproduce the editor's GAME and VPK mount order\n" );
	return matches;
}

// Ported command-line coverage from utils/vrad/vrad.cpp:2380-2795; unlike
// legacy VRAD, unknown option tokens are hard errors rather than map names.
static bool ParseRestirOptions( int argc, char **argv, ReSTIROptions &options )
{
	options = ReSTIROptions();
	s_ShadowMapDiagnosticsPath = "";
	ReSTIRExplicitOptions explicitOptions;
	int mapArg = -1;
	bool loggedIgnored = false;

	for ( int i = 1; i < argc; ++i )
	{
		const char *pArg = argv[i];
		if ( !pArg || !pArg[0] )
			continue;

		if ( pArg[0] != '-' )
		{
			if ( mapArg != -1 )
			{
				Warning( "Error: more than one BSP/map argument was supplied ('%s')\n", pArg );
				return false;
			}
			mapArg = i;
			continue;
		}

		if ( IsOption( pArg, "-ldr" ) || IsOption( pArg, "-hdr" ) || IsOption( pArg, "-both" ) )
		{
			Warning( "Error: '%s' was removed; vrad_restir bakes HDR lighting only\n", pArg );
			return false;
		}
		if ( IsOption( pArg, "-fast" ) || IsOption( pArg, "-final" ) )
		{
			ReSTIRPreset preset = IsOption( pArg, "-fast" ) ? RESTIR_PRESET_FAST : RESTIR_PRESET_FINAL;
			if ( options.preset != RESTIR_PRESET_DEFAULT && options.preset != preset )
			{
				Warning( "Error: -fast and -final are mutually exclusive\n" );
				return false;
			}
			options.preset = preset;
			continue;
		}
		if ( IsOption( pArg, "-restir_shadowmap_diagnostics" ) )
		{
			if ( i + 1 >= argc || !argv[i + 1] || !argv[i + 1][0] || argv[i + 1][0] == '-' )
			{
				Warning( "Error: expected a filepath after '-restir_shadowmap_diagnostics'\n" );
				return false;
			}
			s_ShadowMapDiagnosticsPath = argv[++i];
			continue;
		}
		if ( IsOption( pArg, "-restir_lightdir" ) )
		{
			if ( i + 1 >= argc || !argv[i + 1] || !argv[i + 1][0] || argv[i + 1][0] == '-' )
			{
				Warning( "Error: expected a directory after '-restir_lightdir'\n" );
				return false;
			}
			options.lightDir = argv[++i];
			continue;
		}
		if ( IsOption( pArg, "-restir_cubemap_materials" ) || IsOption( pArg, "-restir_cubemap_exclude" ) )
		{
			auto &target = IsOption( pArg, "-restir_cubemap_exclude" ) ? options.cubemapExclude : options.cubemapMaterials;
			if ( ++i >= argc || !ParseCubemapMaterials( argv[i], target ) )
			{
				Warning( "Error: %s expects comma-separated exact material names\n", pArg );
				return false;
			}
			continue;
		}
		if ( IsOption( pArg, "-restir_hlight_density" ) )
		{
			if ( i + 1 >= argc || !ParseIntValue( pArg, argv[++i], 1, 16382, options.highresDensity ) )
				return false;
			continue;
		}
		if ( IsOption( pArg, "-restir_ambientgrid" ) )
		{
			if ( i + 1 >= argc || !ParseIntValue( pArg, argv[++i], hprobe::kMinSpacing, hprobe::kMaxSpacing, options.ambientGridSpacing ) )
				return false;
			continue;
		}
		if ( IsOption( pArg, "-restir_ambientgrid_adaptive" ) )
		{
			if ( ++i >= argc || !ParseIntValue( pArg, argv[i], 0, 1, options.ambientGridAdaptive ) )
				return false;
			continue;
		}
		if ( IsOption( pArg, "-restir_ambientgrid_error" ) )
		{
			if ( ++i >= argc || !ParseFloatValue( pArg, argv[i], 0.0f, 1.0f, options.ambientGridError ) )
				return false;
			continue;
		}
		if ( IsOption( pArg, "-restir_ambientgrid_samples" ) )
		{
			if ( ++i >= argc || !ParseIntValue( pArg, argv[i], 16, 65536, options.ambientGridSamples ) )
				return false;
			explicitOptions.ambientGridSamples = true;
			continue;
		}
		if ( IsOption( pArg, "-restir_ambientgrid_min" ) || IsOption( pArg, "-restir_ambientgrid_max" ) )
		{
			int &spacing = IsOption( pArg, "-restir_ambientgrid_min" ) ? options.ambientGridMin : options.ambientGridMax;
			if ( ++i >= argc || !ParseIntValue( pArg, argv[i], hprobe::kMinSpacing, hprobe::kMaxSpacing, spacing ) )
				return false;
			continue;
		}
		if ( IsOption( pArg, "-restir_ambientgrid_reach" ) )
		{
			if ( i + 1 >= argc || !ParseIntValue( pArg, argv[++i], 0, hprobe::kMaxReach, options.ambientGridReach ) )
				return false;
			continue;
		}
		if ( IsOption( pArg, "-restir_ambientgrid_budget" ) )
		{
			// One grid is one signed pak member, so 2047 MiB is the ceiling.
			if ( i + 1 >= argc || !ParseIntValue( pArg, argv[++i], 1, 2047, options.ambientGridBudgetMB ) )
				return false;
			continue;
		}
		if ( IsOption( pArg, "-restir_shadowmaps" ) )
		{
			options.shadowMaps = true;
			continue;
		}
		if ( IsOption( pArg, "-restir_preview" ) )
		{
			options.preview = true;
			continue;
		}
		if ( IsOption( pArg, "-restir_editor" ) )
		{
			options.editor = true;
			continue;
		}
		if ( IsOption( pArg, "-restir_runtime_all" ) )
		{
			options.runtimeAll = true;
			continue;
		}
		if ( IsOption( pArg, "-restir_runtime_cutoff" ) )
		{
			if ( i + 1 >= argc || !ParseFloatValue( pArg, argv[++i], 0.0001f, 1000.0f, options.runtimeCutoff ) )
				return false;
			continue;
		}
		if ( IsOption( pArg, "-StaticPropLighting" ) )
		{
			options.staticPropLighting = true;
			continue;
		}
		if ( IsOption( pArg, "-restir_notexturealbedo" ) )
		{
			options.textureAlbedo = false;
			continue;
		}
		if ( IsOption( pArg, "-restir_texturealbedo" ) )
		{
			options.textureAlbedo = true;
			continue;
		}
		if ( IsOption( pArg, "-TextureShadows" ) || IsOption( pArg, "-textureshadows" ) )
		{
			options.textureShadows = true;
			continue;
		}
		if ( IsOption( pArg, "-StaticPropPolys" ) )
		{
			Msg( "Ignoring -StaticPropPolys: VRAD ReSTIR always traces static props at polygon precision.\n" );
			continue;
		}
		if ( IsOption( pArg, "-lights" ) )
		{
			if ( i + 1 >= argc || !argv[i + 1] || !argv[i + 1][0] || argv[i + 1][0] == '-' )
			{
				Warning( "Error: expected a filepath after '-lights'\n" );
				return false;
			}
			options.lightsFile = argv[++i];
			continue;
		}
		if ( IsOption( pArg, "-game" ) )
		{
			if ( !ConsumeIgnoredValue( argc, argv, i, pArg, true ) )
				return false;
			options.gameDir = argv[i];
			continue;
		}
		if ( IsOption( pArg, "-vproject" ) || IsOption( pArg, "-insert_search_path" ) )
		{
			if ( !ConsumeIgnoredValue( argc, argv, i, pArg, true ) )
				return false;
			continue;
		}
		if ( IsOption( pArg, "-smooth" ) )
		{
			float degrees;
			if ( i + 1 >= argc || !ParseFloatValue( pArg, argv[++i], 0.0f, 180.0f, degrees ) )
				return false;
			options.smoothingThreshold = cosf( degrees * ( M_PI / 180.0f ) );
			continue;
		}

		if ( IsOption( pArg, "-restir_iterations" ) || IsOption( pArg, "-restir_candidates" ) ||
			IsOption( pArg, "-restir_spatial_radius" ) || IsOption( pArg, "-restir_maxbounces" ) ||
			IsOption( pArg, "-restir_seed" ) || IsOption( pArg, "-restir_gpu" ) ||
			IsOption( pArg, "-restir_vram_budget" ) || IsOption( pArg, "-restir_push_constant_limit" ) )
		{
			if ( i + 1 >= argc )
			{
				Warning( "Error: expected a value after '%s'\n", pArg );
				return false;
			}
			int value = 0;
			int minValue = 0;
			int maxValue = 0;
			if ( IsOption( pArg, "-restir_iterations" ) ) { minValue = 1; maxValue = 65535; }
			else if ( IsOption( pArg, "-restir_candidates" ) ) { minValue = 1; maxValue = 4096; }
			else if ( IsOption( pArg, "-restir_spatial_radius" ) ) { minValue = 0; maxValue = 128; }
			else if ( IsOption( pArg, "-restir_maxbounces" ) ) { minValue = -1; maxValue = 128; }
			else if ( IsOption( pArg, "-restir_seed" ) ) { minValue = 0; maxValue = 0x7fffffff; }
			else if ( IsOption( pArg, "-restir_vram_budget" ) ) { minValue = 256; maxValue = 262144; }
			else if ( IsOption( pArg, "-restir_push_constant_limit" ) ) { minValue = 1; maxValue = INT_MAX; }
			else { minValue = 0; maxValue = 255; }
			if ( !ParseIntValue( pArg, argv[++i], minValue, maxValue, value ) )
				return false;
			if ( IsOption( pArg, "-restir_iterations" ) ) { options.iterations = value; explicitOptions.iterations = true; }
			else if ( IsOption( pArg, "-restir_candidates" ) ) { options.candidates = value; explicitOptions.candidates = true; }
			else if ( IsOption( pArg, "-restir_spatial_radius" ) ) Msg( "Ignoring -restir_spatial_radius: lighting samples are not reused between luxels.\n" );
			else if ( IsOption( pArg, "-restir_maxbounces" ) ) options.maxBounces = value;
			else if ( IsOption( pArg, "-restir_seed" ) ) options.seed = value;
			else if ( IsOption( pArg, "-restir_vram_budget" ) ) options.vramBudgetMB = value;
			else if ( IsOption( pArg, "-restir_push_constant_limit" ) ) options.pushConstantLimit = value;
			else options.gpuIndex = value;
			continue;
		}
		if ( IsOption( pArg, "-restir_force_compute_bvh" ) )
		{
			options.forceComputeBvh = true;
			continue;
		}
		if ( IsOption( pArg, "-restir_lightmapscale" ) )
		{
			if ( i + 1 >= argc )
			{
				Warning( "Error: expected a value in (0,1] after '-restir_lightmapscale'\n" );
				return false;
			}
			if ( !ParseFloatValue( pArg, argv[++i], 0.0625f, 1.0f, options.lightmapScale ) )
				return false;
			continue;
		}
		if ( IsOption( pArg, "-restir_emissivescale" ) )
		{
			if ( i + 1 >= argc )
			{
				Warning( "Error: expected a value after '%s'\n", pArg );
				return false;
			}
			if ( !ParseFloatValue( pArg, argv[++i], 0.0f, 1000.0f, options.emissiveScale ) )
				return false;
			continue;
		}
		if ( IsOption( pArg, "-restir_skyambientscale" ) )
		{
			if ( i + 1 >= argc )
			{
				Warning( "Error: expected a value after '%s'\n", pArg );
				return false;
			}
			if ( !ParseFloatValue( pArg, argv[++i], 0.0f, 100.0f, options.skyAmbientScale ) )
				return false;
			continue;
		}
		if ( IsOption( pArg, "-restir_sunscale" ) )
		{
			if ( i + 1 >= argc )
			{
				Warning( "Error: expected a value after '%s'\n", pArg );
				return false;
			}
			if ( !ParseFloatValue( pArg, argv[++i], 0.0f, 100.0f, options.sunScale ) )
				return false;
			continue;
		}
		if ( IsOption( pArg, "-restir_skyibl" ) )
		{
			options.skyAmbientIbl = true;
			continue;
		}
		if ( IsOption( pArg, "-restir_bouncescale" ) )
		{
			if ( i + 1 >= argc )
			{
				Warning( "Error: expected a value after '%s'\n", pArg );
				return false;
			}
			if ( !ParseFloatValue( pArg, argv[++i], 0.0f, 10.0f, options.bounceScale ) )
				return false;
			continue;
		}
		if ( IsOption( pArg, "-restir_probe" ) )
		{
			// Diagnostic: evaluate LightPoints at a world point/normal after the bake and print it.
			if ( i + 6 >= argc )
			{
				Warning( "Error: expected 'x y z nx ny nz' after '-restir_probe'\n" );
				return false;
			}
			for ( int k = 0; k < 6; ++k )
			{
				float value = 0.0f;
				if ( !ParseFloatValue( pArg, argv[i + 1 + k], -1.0e9f, 1.0e9f, value ) )
					return false;
				options.probe[k] = value;
			}
			options.probeEnabled = true;
			i += 6;
			continue;
		}
		if ( IsOption( pArg, "-restir_denoiser" ) )
		{
			if ( i + 1 >= argc || !argv[i + 1] )
			{
				Warning( "Error: expected oidn or none after '-restir_denoiser'\n" );
				return false;
			}
			const char *pValue = argv[++i];
			if ( !Q_stricmp( pValue, "oidn" ) ) options.denoiser = RESTIR_DENOISER_OIDN;
			else if ( !Q_stricmp( pValue, "none" ) ) options.denoiser = RESTIR_DENOISER_NONE;
			else { Warning( "Error: invalid denoiser '%s'\n", pValue ); return false; }
			continue;
		}
		if ( IsOption( pArg, "-restir_denoiser_quality" ) )
		{
			if ( i + 1 >= argc || !argv[i + 1] ) { Warning( "Error: expected fast, balanced, or high after '-restir_denoiser_quality'\n" ); return false; }
			const char *pValue = argv[++i];
			if ( !Q_stricmp( pValue, "fast" ) ) options.denoiserQuality = RESTIR_DENOISER_QUALITY_FAST;
			else if ( !Q_stricmp( pValue, "balanced" ) ) options.denoiserQuality = RESTIR_DENOISER_QUALITY_BALANCED;
			else if ( !Q_stricmp( pValue, "high" ) ) options.denoiserQuality = RESTIR_DENOISER_QUALITY_HIGH;
			else { Warning( "Error: invalid denoiser quality '%s'\n", pValue ); return false; }
			explicitOptions.denoiserQuality = true;
			continue;
		}
		if ( IsOption( pArg, "-restir_denoiser_device" ) )
		{
			if ( i + 1 >= argc || !argv[i + 1] ) { Warning( "Error: expected default, cpu, or gpu after '-restir_denoiser_device'\n" ); return false; }
			const char *pValue = argv[++i];
			if ( !Q_stricmp( pValue, "default" ) ) options.denoiserDevice = RESTIR_DENOISER_DEVICE_DEFAULT;
			else if ( !Q_stricmp( pValue, "cpu" ) ) options.denoiserDevice = RESTIR_DENOISER_DEVICE_CPU;
			else if ( !Q_stricmp( pValue, "gpu" ) ) options.denoiserDevice = RESTIR_DENOISER_DEVICE_GPU;
			else { Warning( "Error: invalid denoiser device '%s'\n", pValue ); return false; }
			continue;
		}

		// Additional value-taking legacy switches present in vrad.cpp. They are
		// consumed so a following value is never mistaken for the map name.
		if ( IsOption( pArg, "-luxeldensity" ) || IsOption( pArg, "-maxchop" ) ||
			IsOption( pArg, "-scale" ) || IsOption( pArg, "-dlight" ) ||
			IsOption( pArg, "-sky" ) || IsOption( pArg, "-coring" ) )
		{
			if ( i + 1 >= argc )
			{
				Warning( "Error: expected a value after '%s'\n", pArg );
				return false;
			}
			float ignoredValue = 0.0f;
			const float minValue = IsOption( pArg, "-luxeldensity" ) || IsOption( pArg, "-maxchop" ) ? 0.000001f : -FLT_MAX;
			if ( !ParseFloatValue( pArg, argv[++i], minValue, FLT_MAX, ignoredValue ) )
				return false;
			if ( !loggedIgnored ) { Msg( "Ignoring legacy VRAD options not used by ReSTIR.\n" ); loggedIgnored = true; }
			continue;
		}
		if ( IsOption( pArg, "-ambient" ) )
		{
			if ( i + 3 >= argc )
			{
				Warning( "Error: expected three color values after '-ambient'\n" );
				return false;
			}
			for ( int component = 0; component < 3; ++component )
			{
				float ignoredValue = 0.0f;
				if ( !ParseFloatValue( pArg, argv[++i], -FLT_MAX, FLT_MAX, ignoredValue ) )
					return false;
			}
			if ( !loggedIgnored ) { Msg( "Ignoring legacy VRAD options not used by ReSTIR.\n" ); loggedIgnored = true; }
			continue;
		}

		// Legacy options whose value-taking behavior follows vrad.cpp:2380-2800.
		if ( IsOption( pArg, "-extrasky" ) || IsOption( pArg, "-threads" ) || IsOption( pArg, "-bounce" ) ||
			IsOption( pArg, "-chop" ) || IsOption( pArg, "-dispchop" ) || IsOption( pArg, "-disppatchradius" ) ||
			IsOption( pArg, "-softsun" ) || IsOption( pArg, "-maxdispsamplesize" ) || IsOption( pArg, "-StaticPropSampleScale" ) )
		{
			if ( i + 1 >= argc )
			{
				Warning( "Error: expected a value after '%s'\n", pArg );
				return false;
			}
			if ( IsOption( pArg, "-threads" ) || IsOption( pArg, "-bounce" ) )
			{
				int ignoredValue = 0;
				const int minValue = IsOption( pArg, "-threads" ) ? 1 : 0;
				if ( !ParseIntValue( pArg, argv[++i], minValue, 65535, ignoredValue ) )
					return false;
			}
			else
			{
				float ignoredValue = 0.0f;
				float minValue = 0.000001f;
				float maxValue = FLT_MAX;
				if ( IsOption( pArg, "-extrasky" ) ) minValue = 0.0f;
				else if ( IsOption( pArg, "-chop" ) || IsOption( pArg, "-dispchop" ) ) minValue = 1.0f;
				else if ( IsOption( pArg, "-disppatchradius" ) ) minValue = 10.0f;
				else if ( IsOption( pArg, "-softsun" ) ) { minValue = 0.0f; maxValue = 180.0f; }
				if ( !ParseFloatValue( pArg, argv[++i], minValue, maxValue, ignoredValue ) )
					return false;
			}
			if ( !loggedIgnored ) { Msg( "Ignoring legacy VRAD options not used by ReSTIR.\n" ); loggedIgnored = true; }
			continue;
		}
		if ( IsOption( pArg, "-verbose" ) || IsOption( pArg, "-v" ) )
		{
			verbose = true;
			continue;
		}
		if ( IsMPIOptionWithValue( pArg ) )
		{
			if ( !ConsumeIgnoredValue( argc, argv, i, pArg, true ) ) return false;
			if ( !loggedIgnored ) { Msg( "Ignoring legacy VRAD options not used by ReSTIR.\n" ); loggedIgnored = true; }
			continue;
		}
		if ( !Q_strnicmp( pArg, "-mpi", 4 ) || IsIgnoredOption( pArg ) )
		{
			if ( !loggedIgnored ) { Msg( "Ignoring legacy VRAD options not used by ReSTIR.\n" ); loggedIgnored = true; }
			continue;
		}

		Warning( "Error: unknown option '%s'\n", pArg );
		return false;
	}

	if ( mapArg == -1 )
	{
		Warning( "Error: no BSP/map file was supplied\n" );
		return false;
	}
	ApplyPreset( options, explicitOptions );
	if ( options.editor )
	{
		if ( !options.shadowMaps || options.preview || !s_ShadowMapDiagnosticsPath.IsEmpty() )
		{
			Warning( "Error: -restir_editor requires -restir_shadowmaps and cannot write diagnostics "
				"or use the no-GI -restir_preview preset\n" );
			return false;
		}
		if ( !IsEditorDirectory( options.gameDir.String() ) || !IsEditorDirectory( options.lightDir.String() ) )
		{
			Warning( "Error: -restir_editor requires absolute, existing -game and -restir_lightdir directories\n" );
			return false;
		}
		if ( !IsEditorBspPath( argv[mapArg] ) )
		{
			Warning( "Error: -restir_editor requires maps/<basename>.bsp\n" );
			return false;
		}
		const int stemBytes = V_strlen( argv[mapArg] ) - 9;
		if ( options.lightDir.Length() + 1 + stemBytes + int( sizeof( ".preview.light.restir.tmp" ) ) > MAX_PATH )
		{
			Warning( "Error: -restir_editor output path is too long\n" );
			return false;
		}
	}
	if ( ( options.preview || options.runtimeAll || options.runtimeCutoff != ReSTIROptions().runtimeCutoff ) && !options.shadowMaps )
	{
		Warning( "Error: -restir_preview, -restir_runtime_all and -restir_runtime_cutoff require -restir_shadowmaps\n" );
		return false;
	}
	if ( options.preview )
	{
		// L4D2_LIGHTING_REDESIGN.md 5.3: a bake for iterating on light classes and shadow charts in minutes.
		options.maxBounces = 0;
		options.iterations = 8;
		options.candidates = 4;
		options.denoiser = RESTIR_DENOISER_NONE;
		options.highresDensity = 1;
		options.ambientGridSpacing = MIN( options.ambientGridSpacing * 2, (int)hprobe::kMaxSpacing );
		Msg( "Preview: no bounce light (flat ambient instead), 8 iterations, 4 candidates, no denoiser, "
			"-restir_hlight_density 1, -restir_ambientgrid %d\n", options.ambientGridSpacing );
	}
	if ( !options.ambientGridAdaptive )
		options.ambientGridMin = options.ambientGridMax = options.ambientGridSpacing;
	else
	{
		if ( !options.ambientGridMin )
			options.ambientGridMin = MAX( (int)hprobe::kMinSpacing, options.ambientGridSpacing / 2 );
		if ( !options.ambientGridMax )
		{
			options.ambientGridMax = options.ambientGridMin * 8;
			while ( options.ambientGridMax > (int)hprobe::kMaxSpacing )
				options.ambientGridMax /= 2;
		}
		const int ratio = options.ambientGridMax / options.ambientGridMin;
		if ( !ratio || ratio > 8 || ( ratio & ( ratio - 1 ) ) || ratio * options.ambientGridMin != options.ambientGridMax )
		{
			Warning( "Error: -restir_ambientgrid_max must be 1, 2, 4 or 8 times -restir_ambientgrid_min\n" );
			return false;
		}
	}
	if ( options.maxBounces > 0 && options.iterations < options.maxBounces + 1 )
	{
		Warning( "Error: -restir_maxbounces %d needs at least %d iterations (one per bounce generation)\n",
			options.maxBounces, options.maxBounces + 1 );
		return false;
	}
	if ( ( options.cubemapMaterials.Count() || options.cubemapExclude.Count() ) && !options.shadowMaps )
	{
		Warning( "Error: -restir_cubemap_materials and -restir_cubemap_exclude require -restir_shadowmaps\n" );
		return false;
	}
	if ( options.shadowMaps )
	{
		options.textureShadows = true;
		Msg( "Shadowmaps: implies -TextureShadows=true\n" );
		if ( options.staticPropLighting )
			Msg( "Shadowmaps: -StaticPropLighting ignored; with a .light static props take baked light from the probes\n" );
		options.staticPropLighting = false;
		if ( options.lightmapScale != 1.0f )
		{
			Warning( "Hlight: -restir_shadowmaps retains the native BSP grid; use -restir_hlight_density, not -restir_lightmapscale\n" );
			return false;
		}
		Msg( "Hlight: independent interval density=%d; output <map>%s.light, BSP unchanged\n",
			options.highresDensity, options.editor ? ".preview" : "" );
	}

	char mapPath[MAX_PATH];
	Q_strncpy( mapPath, argv[mapArg], sizeof( mapPath ) );
	Q_DefaultExtension( mapPath, ".bsp", sizeof( mapPath ) );
	options.mapPath = mapPath;
	return true;
}

// -restir_preview bakes no bounce light, so a room lit only by bounce would be black. A flat ambient term stands in
// for the first bounce: the area-weighted mean irradiance of all light on the lit faces times their area-weighted
// mean reflectivity, added to every plane of style 0. The probes gather it from the lightmap like any other light.
static void ApplyPreviewAmbient( const ReSTIRScene &scene, ReSTIRLightmapResult &result )
{
	const CUtlVector<Vector> &source = result.sourceRadiance.Count() ? result.sourceRadiance : result.radiance;
	double area = 0.0, irradiance[3] = {}, reflectivity[3] = {};
	for ( int fi = 0; fi < scene.faces.Count(); ++fi )
	{
		const ReSTIRGpuFace &face = scene.faces[fi];
		// L4D2's tools/fogvolume brushes are translucent and nodraw, carry magenta reflectivity (0.59 0.04 1.0) and make
		// up 48% of c1m1's lit area; they are volume markers, not bounce surfaces, so they stay out of the mean.
		if ( texinfo[g_pFaces[face.dface].texinfo].flags & ( SURF_TRANS | SURF_NODRAW ) )
			continue;
		double faceArea = 0.0, mean[3] = {};
		for ( int s = 0; s < face.numSamples; ++s )
			faceArea += scene.samples[face.firstSample + s].position[3];
		int valid = 0;
		for ( int j = 0; j < face.luxelW * face.luxelH; ++j )
		{
			if ( !result.luxelValid[face.firstLuxel + j] )
				continue;
			for ( int c = 0; c < 3; ++c )
				mean[c] += source[face.firstOutput + j][c];
			++valid;
		}
		if ( !valid )
			continue;
		area += faceArea;
		for ( int c = 0; c < 3; ++c )
		{
			irradiance[c] += faceArea * mean[c] / valid;
			reflectivity[c] += faceArea * face.reflectivity[c];
		}
	}
	if ( area <= 0.0 )
		return;
	Vector ambient;
	for ( int c = 0; c < 3; ++c )
		ambient[c] = (float)( irradiance[c] / area * reflectivity[c] / area );
	for ( int fi = 0; fi < scene.faces.Count(); ++fi )
	{
		const ReSTIRGpuFace &face = scene.faces[fi];
		for ( int j = 0; j < face.numChannels * face.luxelW * face.luxelH; ++j )
		{
			result.radiance[face.firstOutput + j] += ambient;
			if ( result.sourceRadiance.Count() )
				result.sourceRadiance[face.firstOutput + j] += ambient;
		}
	}
	Msg( "Preview: flat ambient (%.3f %.3f %.3f) stands in for bounce light (mean reflectivity %.3f %.3f %.3f)\n",
		ambient.x, ambient.y, ambient.z, reflectivity[0] / area, reflectivity[1] / area, reflectivity[2] / area );
}

// Pre-denoise evidence: <path>.hdr.json; ordinary RGB is also the full source.
static bool WriteShadowMapDiagnostics( const ReSTIRScene &scene, const ReSTIRLightmapResult &result )
{
	if ( !s_ShadowMapDiagnosticsPath.Length() )
		return true;
	CUtlString diagnosticPath( s_ShadowMapDiagnosticsPath.String() );
	diagnosticPath += ".hdr.json";
	FILE *file = fopen( diagnosticPath.String(), "wb" );
	if ( !file )
	{
		Warning( "Shadowmaps: cannot write diagnostics %s\n", diagnosticPath.String() );
		return false;
	}
	fprintf( file, "{\"mode\":\"%s\",\"split\":%s,\"sunLightIndex\":%d,\"shadowSunAngularRadius\":%.9g,\"selectedLightCount\":%d",
		"hdr", result.sourceRadiance.Count() ? "true" : "false",
		scene.HasRuntimeSun() ? 0 : -1, scene.shadowSunAngularRadius, scene.shadowLights.Count() );
	fprintf(file,",\"hlightDensity\":%d,\"sampleCellCount\":%d,\"highGridCount\":%d,\"assetRGBScale\":%.9g",
		g_ReSTIROptions.shadowMaps ? g_ReSTIROptions.highresDensity : 1,scene.samples.Count(),scene.luxels.Count(),1.0/255.0);
	const CUtlVector<Vector> &source = result.sourceRadiance.Count() ? result.sourceRadiance : result.radiance;
	for ( int image = 0; image < 2; ++image )
	{
		const CUtlVector<Vector> &values = image == 0 ? source : result.radiance;
		fprintf( file, ",\"%s\":[", image == 0 ? "sourceRadiance" : "receiverRadiance" );
		for ( int i = 0; i < values.Count(); ++i )
			fprintf( file, "%s[%.9g,%.9g,%.9g]", i ? "," : "", values[i].x, values[i].y, values[i].z );
		fprintf( file, "]" );
	}
	fprintf( file, ",\"luxelValid\":[" );
	for ( int i = 0; i < result.luxelValid.Count(); ++i )
		fprintf( file, "%s%u", i ? "," : "", (unsigned int)result.luxelValid[i] );
	fprintf( file, "],\"faces\":[" );
	for ( int i = 0; i < scene.faces.Count(); ++i )
	{
		const ReSTIRGpuFace &face = scene.faces[i];
		const dface_t &native = g_pFaces[face.dface];
		fprintf( file, "%s{\"dface\":%d,\"firstOutput\":%d,\"firstLuxel\":%d,\"luxelW\":%d,\"luxelH\":%d,\"nativeW\":%d,\"nativeH\":%d,\"firstSample\":%d,\"numSamples\":%d,\"numChannels\":%d,\"numStyles\":%d,\"flags\":%d,\"styles\":[",
			i ? "," : "", face.dface, face.firstOutput, face.firstLuxel, face.luxelW, face.luxelH,
			native.m_LightmapTextureSizeInLuxels[0]+1,native.m_LightmapTextureSizeInLuxels[1]+1,
			face.firstSample,face.numSamples,face.numChannels, face.numStyles, face.flags );
		for ( int slot = 0; slot < face.numStyles; ++slot )
			fprintf( file, "%s%d", slot ? "," : "", face.styles[slot] );
		fprintf( file, "]}" );
	}
	fprintf( file, "],\"luxelPositions\":[" );
	for ( int i = 0; i < scene.luxels.Count(); ++i )
	{
		const float *position = scene.luxels[i].position;
		fprintf( file, "%s[%.9g,%.9g,%.9g]", i ? "," : "", position[0], position[1], position[2] );
	}
	fprintf(file,"],\"sunVisibility\":[");
	for (int i = 0; i < result.sunVisibility.Count(); ++i)
		fprintf(file,"%s%.9g",i ? "," : "",result.sunVisibility[i]);
	fprintf(file,"],\"sampleCells\":[");
	for (int i = 0; i < scene.samples.Count(); ++i)
	{
		const ReSTIRGpuSample &s = scene.samples[i];
		fprintf(file,"%s{\"face\":%d,\"s\":%d,\"t\":%d,\"position\":[%.9g,%.9g,%.9g],\"worldArea\":%.9g,\"coord\":[%.9g,%.9g],\"mins\":[%.9g,%.9g],\"maxs\":[%.9g,%.9g]}",
			i ? "," : "",s.face,s.s,s.t,s.position[0],s.position[1],s.position[2],s.position[3],
			s.lmCoord[0],s.lmCoord[1],s.lmCoord[2],s.lmCoord[3],s.lmMaxs[0],s.lmMaxs[1]);
	}
	fprintf( file, "]}\n" );
	const bool written = ferror( file ) == 0;
	const bool closed = fclose( file ) == 0;
	if ( !written || !closed )
		Warning( "Shadowmaps: cannot write diagnostics %s\n", diagnosticPath.String() );
	return written && closed;
}
// -restir_probe diagnostic: GPU direct/indirect at one point, plus the light table the GPU sees.
static void RunProbe( const ReSTIRScene &scene, CReSTIRVulkanDevice &device )
{
	static const char *s_pTypeNames[] = { "surface", "point", "spot", "skylight", "quake", "skyambient" };
	Msg( "probe: %d GPU lights\n", scene.lights.Count() );
	for ( int i = 0; i < scene.lights.Count(); ++i )
	{
		const ReSTIRGpuLight &l = scene.lights[i];
		Msg( "  light %3d %-10s style %d intensity (%.2f %.2f %.2f) origin (%.0f %.0f %.0f) normal (%.3f %.3f %.3f) tris %d emissionTexture %d flags 0x%x attn (%.3g %.3g %.3g) radius %.0f\n",
			i, l.type >= 0 && l.type <= 5 ? s_pTypeNames[l.type] : "?", l.style, l.intensity[0], l.intensity[1], l.intensity[2],
			l.origin[0], l.origin[1], l.origin[2], l.normal[0], l.normal[1], l.normal[2], l.numTris, l.emissionTexture, (unsigned int)l.lightFlags,
			l.attenuation[0], l.attenuation[1], l.attenuation[2], l.origin[3] );
	}
	CUtlVector<ReSTIRGpuPointQuery> queries;
	ReSTIRGpuPointQuery q;
	memset( &q, 0, sizeof( q ) );
	for ( int k = 0; k < 3; ++k )
	{
		q.position[k] = g_ReSTIROptions.probe[k];
		q.normal[k] = g_ReSTIROptions.probe[3 + k];
	}
	queries.AddToTail( q );
	CUtlVector<ReSTIRGpuPointResult> results;
	if ( !device.LightPoints( queries, results ) )
	{
		Warning( "probe: LightPoints failed\n" );
		return;
	}
	for ( int s = 0; s < scene.sceneStyles.Count() && s < results.Count(); ++s )
	{
		const ReSTIRGpuPointResult &r = results[s];
		Msg( "probe: style %d direct (%.2f %.2f %.2f) indirect (%.2f %.2f %.2f)\n", scene.sceneStyles[s],
			r.direct[0], r.direct[1], r.direct[2], r.indirect[0], r.indirect[1], r.indirect[2] );
	}
}

// -restir_bouncescale: scales what every bounce surface reflects (GPU HitAlbedo reads face.reflectivity, or the
// material's albedoScale times the linear texel, which the shader already caps at 0.99 per channel). Face
// reflectivity is capped at 0.99 by its largest channel so the hue is kept and each bounce still loses energy.
// The OIDN albedo guide reads the same face.reflectivity, so it sees the boosted value.
static void ApplyBounceScale( const ReSTIROptions &options, ReSTIRScene &scene )
{
	const float scale = options.bounceScale;
	if ( scale == 1.0f )
		return;
	int capped = 0;
	for ( int i = 0; i < scene.faces.Count(); ++i )
	{
		float *reflectivity = scene.faces[i].reflectivity;
		const float largest = scale * Max( reflectivity[0], Max( reflectivity[1], reflectivity[2] ) );
		float factor = scale;
		if ( largest > 0.99f )
		{
			factor *= 0.99f / largest;
			++capped;
		}
		for ( int c = 0; c < 3; ++c )
			reflectivity[c] *= factor;
	}
	for ( int i = 0; i < scene.materials.Count(); ++i )
	{
		for ( int c = 0; c < 3; ++c )
			scene.materials[i].albedoScale[c] *= scale;
	}
	Msg( "VRAD ReSTIR: bounce reflectivity scaled by %g (-restir_bouncescale), %d of %d faces capped at 0.99\n",
		scale, capped, scene.faces.Count() );
}

// Port of the HDR face setup in utils/vrad/vrad.cpp:2223-2236: an input without HDR faces lights a copy of its LDR faces.
static void SelectHDRFaces()
{
	g_pFaces = dfaces_hdr;
	if ( numfaces_hdr == 0 )
	{
		numfaces_hdr = numfaces;
		memcpy( dfaces_hdr, dfaces, numfaces * sizeof( dfaces[0] ) );
	}
}

CVRadRestirDLL::CVRadRestirDLL()
	: m_pInterfaceDevice( NULL ), m_bFileSystemInitialized( false ), m_bBSPLoaded( false ),
	  m_bGpuInitialized( false ), m_bBakeComplete( false ), m_bInterrupted( false ), m_flProgress( 0.0f )
{
}

CVRadRestirDLL::~CVRadRestirDLL()
{
	Release();
}

// Lifecycle port based on utils/vrad/vrad.cpp:2133-2242.
static void FreeEntities();
bool CVRadRestirDLL::LoadSelectedBSP( const ReSTIROptions &options )
{
	UnloadSelectedBSP();
	if ( !m_bFileSystemInitialized )
	{
		if ( options.editor )
		{
			if ( !MountEditorInput( options ) )
				return false;
		}
		else
			CmdLib_InitFileSystem( options.mapPath.String() );
		m_bFileSystemInitialized = true;
	}

	const char *bspPath = options.mapPath.String();
	if ( options.editor )
	{
		g_pFullFileSystem->AddSearchPath( bspPath, "GAME", PATH_ADD_TO_HEAD );
		g_pFullFileSystem->BeginMapAccess();
		m_bEditorMapAccess = true;
	}
	Msg( "Loading %s\n", bspPath );
	ReSTIRPhaseProgress phase = { NULL, 0, 0, 0.0, false };
	ReSTIRPhaseBegin( phase, "BSP load/v21 canonicalize" );
	LoadBSPFile( bspPath );
	ParseEntities();
	m_bBSPLoaded = true;
	phase.done = phase.total = 1;
	ReSTIRPhaseEnd( phase );
	// The .light binds to the BSP's own HDR faces and lighting, which the engine must load as they are. A map compiled
	// without HDR lighting binds to its LDR lumps instead, which the game then loads as the HDR ones (kShadowMapLdrStandIns).
	if ( options.shadowMaps && ShadowMap_NeedsLdrStandIns( numfaces_hdr, dlightdataHDR.Count(), dlightdataLDR.Count() ) )
	{
		numfaces_hdr = numfaces;
		memcpy( dfaces_hdr, dfaces, numfaces * sizeof( dfaces[0] ) );
		dlightdataHDR = dlightdataLDR;
		numworldlightsHDR = numworldlightsLDR;
		memcpy( dworldlightsHDR, dworldlightsLDR, numworldlightsLDR * sizeof( dworldlightsLDR[0] ) );
		g_LeafAmbientIndexHDR = g_LeafAmbientIndexLDR;
		g_LeafAmbientLightingHDR = g_LeafAmbientLightingLDR;
		Msg( "Shadowmaps: the map has no HDR lighting; its LDR faces, lighting and worldlights stand in for the HDR ones\n" );
	}
	if ( options.shadowMaps && ( !numfaces_hdr || !dlightdataHDR.Count() ) )
	{
		Warning( "Error: -restir_shadowmaps needs a map compiled with lighting: HDR faces and HDR lighting, or LDR lighting alone\n" );
		UnloadSelectedBSP();
		return false;
	}
	SetHDRMode( true );
	SelectHDRFaces();

	if ( g_pFullFileSystem )
	{
		if ( !options.editor )
		{
			g_pFullFileSystem->AddSearchPath( bspPath, "GAME", PATH_ADD_TO_HEAD );
			g_pFullFileSystem->AddSearchPath( bspPath, "MOD", PATH_ADD_TO_HEAD );
		}
		if ( verbose )
		{
			char searchPaths[4096];
			g_pFullFileSystem->GetSearchPath( "GAME", true, searchPaths, sizeof( searchPaths ) );
			Msg( "GAME search paths: %s\n", searchPaths );
		}
	}

	if ( !LoadLightOverrides( options ) )
	{
		UnloadSelectedBSP();
		return false;
	}
	return true;
}

// ParseEntities pushes onto each entity's existing epair list, so the entities of a load must be dropped with it.
static void FreeEntities()
{
	for ( int i = 0; i < ReSTIR_LightEntityCount(); ++i )
	{
		epair_t *pair = entities[i].epairs;
		while ( pair )
		{
			epair_t *next = pair->next;
			free( pair->key );
			free( pair->value );
			free( pair );
			pair = next;
		}
		entities[i].epairs = NULL;
	}
	num_entities = 0;
}

void CVRadRestirDLL::UnloadSelectedBSP()
{
	if ( m_bBSPLoaded )
	{
		if ( m_bEditorMapAccess )
		{
			g_pFullFileSystem->EndMapAccess();
			m_bEditorMapAccess = false;
		}
		UnloadBSPFile();
		FreeEntities();
		s_OriginalLightEpairs.Purge();
		s_LightOverrideFlags.Purge();
		s_EditedDirectionals.Purge();
		s_LightOverrideText.Purge();
		m_bBSPLoaded = false;
		g_pFaces = NULL;
	}
}

void CVRadRestirDLL::ClearState()
{
	m_bBakeComplete = false;
	m_bInterrupted = false;
	m_flProgress = 0.0f;
}

// Orchestration follows utils/vrad/vrad.cpp:2910-2953 and the module
// contract's scene/device/denoiser/output ordering.
int CVRadRestirDLL::main( int argc, char **argv )
{
	CommandLine()->CreateCmdLine( argc, argv );
	InstallAllocationFunctions();
	InstallSpewFunction();
	SetupDefaultToolsMinidumpHandler();
	MathLib_Init( 2.2f, 2.2f, 0.0f, 2.0f, false, false, false, false );
	ClearState();

	if ( !ParseRestirOptions( argc, argv, g_ReSTIROptions ) )
	{
		DeleteCmdLine( argc, argv );
		return 1;
	}
	ReSTIR_EditorProgress( LightBake::Load );
	if ( !LoadSelectedBSP( g_ReSTIROptions ) )
	{
		DeleteCmdLine( argc, argv );
		CmdLib_Cleanup();
		m_bFileSystemInitialized = false;
		return 1;
	}
	Msg( "VRAD ReSTIR: baking HDR lighting into %s\n", g_ReSTIROptions.editor ? "<map>.preview.light (BSP unchanged)" :
		( g_ReSTIROptions.shadowMaps ? "<map>.light (BSP unchanged)" : "the BSP" ) );
	const int exitCode = Bake();
	UnloadSelectedBSP();
	CmdLib_Cleanup();
	m_bFileSystemInitialized = false;
	if ( exitCode )
		m_bBakeComplete = false;
	DeleteCmdLine( argc, argv );
	return exitCode;
}

int CVRadRestirDLL::Bake()
{
	m_bBakeComplete = false;
	m_flProgress = 0.0f;

	const double startTime = Plat_FloatTime();
	CReSTIRSceneBuilder sceneBuilder;
	ReSTIRScene scene;
	CReSTIRVulkanDevice device;
	CReSTIRDenoiser denoiser;
	ReSTIRLightmapResult result;
	bool staticPropsInitialized = false;
	bool success = false;
	const char *pFailedStage = NULL;
	ReSTIRPhaseProgress phase = { NULL, 0, 0, 0.0, false };

	// Every stage names itself on failure so a non-zero exit is never silent.
	#define RESTIR_STAGE( name, expr ) \
		if ( m_bInterrupted ) { pFailedStage = "interrupted"; goto cleanup; } \
		if ( !( expr ) ) { pFailedStage = name; goto cleanup; }
	ReSTIR_EditorProgress( LightBake::Props );
	RESTIR_STAGE( "loading static props", g_ReSTIRStaticPropMgr.Init() );
	staticPropsInitialized = true;
	m_flProgress = 0.10f;
	ReSTIR_EditorProgress( LightBake::Geometry );
	RESTIR_STAGE( "rescaling lightmaps", ReSTIR_RescaleLightmaps( g_ReSTIROptions ) );
	RESTIR_STAGE( "building scene", sceneBuilder.Build( g_ReSTIROptions, scene ) );
	{
		int coverageCount = 0;
		int albedoCount = 0;
		int materialEmitterCount = 0;
		for ( int i = 0; i < scene.lights.Count(); ++i )
		{
			if ( scene.lights[i].lightFlags & RESTIR_LIGHT_MATERIAL )
				++materialEmitterCount;
		}
		for ( int i = 0; i < scene.textures.Count(); ++i )
		{
			if ( scene.textures[i].channels == 4 )
				++albedoCount;
			else
				++coverageCount;
		}
		Msg( "VRAD ReSTIR: %d triangles, %d materials (%d alpha, %d albedo textures), %d lights (%d exported, %d material emitters), %d emitter triangles, %d lit faces, %d samples, %d luxels\n",
			scene.triangles.Count(), scene.materials.Count(), coverageCount, albedoCount, scene.lights.Count(), scene.exportLights.Count(),
			materialEmitterCount, scene.emitterTriangles.Count(), scene.faces.Count(), scene.samples.Count(), scene.luxels.Count() );
	}
	// The probe grid is planned again when it is captured; only its budget is checked this early.
	ReSTIR_EditorProgress( LightBake::Sky );
	RESTIR_STAGE( "planning ambient probe grid", !g_ReSTIROptions.shadowMaps || ReSTIR_PlanAmbientProbeGrid( g_ReSTIROptions, scene ) );
	m_flProgress = 0.25f;
	ReSTIR_BuildSkyEnvironment( g_ReSTIROptions, scene );
	ApplyBounceScale( g_ReSTIROptions, scene );
	RESTIR_STAGE( "initializing Vulkan", device.Init( g_ReSTIROptions ) );
	device.SetProgressCallback( ReSTIRPhaseCallback, &phase );
	ReSTIR_EditorProgress( LightBake::Textures );
	ReSTIRPhaseBegin( phase, "textures/albedo" );
	RESTIR_STAGE( "uploading scene", device.UploadScene( scene ) );
	RESTIR_STAGE( "resolving light styles", ReSTIR_ResolveFaceStyles( scene, device ) );
	ReSTIRPhaseEnd( phase );
	if ( g_ReSTIROptions.shadowMaps )
		Msg( "Shadowmaps: light styles without a face slot: %d faces, %d dropped (face, style) pairs "
			"(%d runtime remainders, %d with baked lights)\n", scene.styleDropFaces,
			scene.styleDropRuntime + scene.styleDropBaked, scene.styleDropRuntime, scene.styleDropBaked );
	m_flProgress = 0.40f;
	ReSTIR_EditorProgress( LightBake::Transport );
	ReSTIRPhaseBegin( phase, "bake" );
	RESTIR_STAGE( "baking lightmaps", device.BakeLightmaps( g_ReSTIROptions, result ) );
	ReSTIRPhaseEnd( phase );
	device.PrintBakeStageSummaries();
	device.PrintBakeSummary();
	if ( g_ReSTIROptions.preview )
		ApplyPreviewAmbient( scene, result );
	RESTIR_STAGE( "writing shadowmap diagnostics", WriteShadowMapDiagnostics( scene, result ) );
	m_flProgress = 0.65f;

	device.SetProgressCallback( NULL, NULL );
	ReSTIRPhaseBegin( phase, "denoise" );
	phase.done = phase.total = 1;
	if ( g_ReSTIROptions.denoiser == RESTIR_DENOISER_NONE )
	{
		denoiser.Init( g_ReSTIROptions, device.GetDeviceInfo() );
	}
	else
	{
		ReSTIR_EditorProgress( LightBake::Denoise );
		RESTIR_STAGE( "initializing denoiser", denoiser.Init( g_ReSTIROptions, device.GetDeviceInfo() ) );
		RESTIR_STAGE( "denoising", denoiser.Denoise( scene, result ) );
	}
	ReSTIRPhaseEnd( phase );
	m_flProgress = 0.75f;
	RESTIR_STAGE( "uploading final lightmap", device.UploadFinalLightmap( result ) );

	{
		CReSTIRBSPOutput output;
		ReSTIR_EditorProgress( LightBake::Probes );
		ReSTIRPhaseBegin( phase, "static-prop/ambient/probe gathers" );
		device.SetProgressCallback( ReSTIRPhaseCallback, &phase );
		if ( g_ReSTIROptions.probeEnabled )
			RunProbe( scene, device );
		// The .light keeps the BSP's leaf ambient, detail lighting and worldlight flags: the probes fold in the
		// INAMBIENTCUBE surface lights exactly as the engine does with the flags it loads.
		if ( !g_ReSTIROptions.shadowMaps )
		{
			RESTIR_STAGE( "computing leaf ambient lighting", ReSTIR_ComputeLeafAmbientLighting( g_ReSTIROptions, scene, device, result ) );
		}
		RESTIR_STAGE( "capturing ambient probe grid", ReSTIR_CaptureAmbientProbes( g_ReSTIROptions, scene, device ) );
		RESTIR_STAGE( "computing static prop lighting", ReSTIR_ComputeStaticPropLighting( g_ReSTIROptions, scene, device ) );
		if ( !g_ReSTIROptions.shadowMaps )
		{
			RESTIR_STAGE( "computing detail prop lighting", ReSTIR_ComputeDetailPropLighting( g_ReSTIROptions, scene, device ) );
		}
		ReSTIRPhaseEnd( phase );
		device.SetProgressCallback( NULL, NULL );

		ReSTIR_EditorProgress( LightBake::Encode );
		ReSTIRPhaseBegin( phase, "write" );
		if ( g_ReSTIROptions.shadowMaps )
		{
			RESTIR_STAGE( "capturing high-resolution lightmaps", output.CaptureHighres( g_ReSTIROptions, scene, result ) );
			RESTIR_STAGE( "pairing fake spotlight beams", ReSTIR_CaptureSpotlightPairs( g_ReSTIROptions, scene, device ) );
			ReSTIR_EditorProgress( LightBake::Write );
			RESTIR_STAGE( "writing the .light sidecar",
				ReSTIR_WriteLightSidecar( g_ReSTIROptions, s_LightOverrideText, s_EditedDirectionals ) );
		}
		else
		{
			RESTIR_STAGE( "encoding lightmaps", output.EncodeLightmaps( g_ReSTIROptions, scene, result ) );
			RESTIR_STAGE( "validating output", output.Validate( g_ReSTIROptions ) );
			ReSTIR_WriteSkyAmbientMatch( g_ReSTIROptions, scene );
			RESTIR_STAGE( "writing BSP", output.Write( g_ReSTIROptions ) );
			output.PrintWriteSummary();
		}
		phase.done = phase.total;
		ReSTIRPhaseEnd( phase );
	}
	#undef RESTIR_STAGE
	m_flProgress = 1.0f;
	ReSTIR_EditorProgress( LightBake::Ready );
	m_bBakeComplete = true;
	success = true;

cleanup:
	ReSTIRPhaseEnd( phase );
	if ( staticPropsInitialized )
		g_ReSTIRStaticPropMgr.Shutdown();
	if ( success )
	{
		const ReSTIRDeviceInfo &info = device.GetDeviceInfo();
		const char *pBackend = info.backend == RESTIR_BACKEND_HARDWARE_RT ? "hardware-rt" : "compute-bvh";
		const char *pDenoiser = g_ReSTIROptions.denoiser == RESTIR_DENOISER_NONE ? "disabled" : denoiser.GetModeString();
		const char *pPreset = g_ReSTIROptions.preset == RESTIR_PRESET_FAST ? "fast" : ( g_ReSTIROptions.preset == RESTIR_PRESET_FINAL ? "final" : "default" );
		char bounces[16];
		if ( g_ReSTIROptions.maxBounces < 0 )
			Q_strncpy( bounces, "unlimited", sizeof( bounces ) );
		else
			Q_snprintf( bounces, sizeof( bounces ), "%d", g_ReSTIROptions.maxBounces );
		Msg( "VRAD ReSTIR: gpu=%s backend=%s luxels=%d ambient-samples=%d preset=%s iterations=%d candidates=%d bounces=%s denoiser=%s elapsed=%.3f s\n",
			info.deviceName.String(), pBackend, scene.luxels.Count(), g_pLeafAmbientLighting ? g_pLeafAmbientLighting->Count() : 0,
			pPreset, g_ReSTIROptions.iterations, g_ReSTIROptions.candidates, bounces, pDenoiser, Plat_FloatTime() - startTime );
	}
	else
	{
		Warning( "VRAD ReSTIR: FAILED while %s; nothing was written for %s.\n",
			pFailedStage ? pFailedStage : "starting", g_ReSTIROptions.mapPath.String() );
	}
	denoiser.Shutdown();
	device.Shutdown();
	UnloadSelectedBSP();
	// Close the BSP's pak mount without running process cleanup callbacks twice.
	CmdLib_TermFileSystem();
	m_bFileSystemInitialized = false;
	return success ? 0 : 1;
}

bool CVRadRestirDLL::Init( char const *pFilename )
{
	if ( !pFilename || !pFilename[0] )
		return false;
	ClearState();
	g_ReSTIROptions = ReSTIROptions();
	g_ReSTIROptions.mapPath = pFilename;
	char mapPath[MAX_PATH];
	Q_strncpy( mapPath, g_ReSTIROptions.mapPath.String(), sizeof( mapPath ) );
	Q_DefaultExtension( mapPath, ".bsp", sizeof( mapPath ) );
	g_ReSTIROptions.mapPath = mapPath;
	if ( !m_bFileSystemInitialized )
	{
		CmdLib_InitFileSystem( g_ReSTIROptions.mapPath.String() );
		m_bFileSystemInitialized = true;
	}
	if ( !LoadSelectedBSP( g_ReSTIROptions ) )
		return false;
	if ( m_pInterfaceDevice )
	{
		m_pInterfaceDevice->Shutdown();
		delete m_pInterfaceDevice;
		m_pInterfaceDevice = NULL;
		m_bGpuInitialized = false;
	}
	m_pInterfaceDevice = new CReSTIRVulkanDevice();
	if ( !m_pInterfaceDevice->Init( g_ReSTIROptions ) )
	{
		delete m_pInterfaceDevice;
		m_pInterfaceDevice = NULL;
		return false;
	}
	m_bGpuInitialized = true;
	return true;
}

void CVRadRestirDLL::Release()
{
	if ( m_pInterfaceDevice )
	{
		m_pInterfaceDevice->Shutdown();
		delete m_pInterfaceDevice;
		m_pInterfaceDevice = NULL;
		m_bGpuInitialized = false;
	}
	UnloadSelectedBSP();
	if ( m_bFileSystemInitialized )
	{
		CmdLib_Cleanup();
		m_bFileSystemInitialized = false;
	}
	ClearState();
}

void CVRadRestirDLL::GetBSPInfo( CBSPInfo *pInfo )
{
	if ( !pInfo )
		return;
	memset( pInfo, 0, sizeof( *pInfo ) );
	pInfo->dlightdata = pdlightdata ? pdlightdata->Base() : NULL;
	pInfo->lightdatasize = pdlightdata ? pdlightdata->Count() : 0;
	pInfo->dfaces = g_pFaces;
	pInfo->m_pFacesTouched = NULL;
	pInfo->numfaces = g_bHDR ? numfaces_hdr : numfaces;
	pInfo->dvertexes = dvertexes;
	pInfo->numvertexes = numvertexes;
	pInfo->dedges = dedges;
	pInfo->numedges = numedges;
	pInfo->dsurfedges = dsurfedges;
	pInfo->numsurfedges = numsurfedges;
	pInfo->texinfo = texinfo.Base();
	pInfo->numtexinfo = texinfo.Count();
	pInfo->g_dispinfo = g_dispinfo.Base();
	pInfo->g_numdispinfo = g_dispinfo.Count();
	pInfo->dtexdata = dtexdata;
	pInfo->numtexdata = numtexdata;
	pInfo->texDataStringData = g_TexDataStringData.Base();
	pInfo->nTexDataStringData = g_TexDataStringData.Count();
	pInfo->texDataStringTable = g_TexDataStringTable.Base();
	pInfo->nTexDataStringTable = g_TexDataStringTable.Count();
}

bool CVRadRestirDLL::DoIncrementalLight( char const *pVMFFile )
{
	(void)pVMFFile;
	Warning( "VRAD ReSTIR does not support incremental relighting; run a complete bake instead.\n" );
	return false;
}

bool CVRadRestirDLL::Serialize()
{
	return m_bBakeComplete;
}

float CVRadRestirDLL::GetPercentComplete()
{
	return m_flProgress;
}

void CVRadRestirDLL::Interrupt()
{
	m_bInterrupted = true;
}
