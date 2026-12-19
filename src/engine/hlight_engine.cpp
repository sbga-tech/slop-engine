// Direct engine-side calls into the material system's high-resolution lightmap bridge (plan §5.5). See hlight_engine.h.
#include "render_pch.h"
#include "hlight_engine.h"
#include "Overlay.h"
#include "bspfile.h"
#include "modelloader.h"
#include "staticpropmgr.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imaterialsystemhlight_dx12.h"
#include "tier0/dbg.h"
#include "tier0/threadtools.h"
#include "tier1/utlvector.h"

extern ConVar r_staticlight_streams;

namespace hlight_engine
{
namespace
{
// The interface object outlives every map; only the material system that answered the query can change.
IMaterialSystemHlightDX12 *CachedInterface()
{
	static IMaterialSystem *s_queried = nullptr;
	static IMaterialSystemHlightDX12 *s_interface = nullptr;
	IMaterialSystem *materials = g_pMaterialSystem;
	if ( !materials )
	{
		s_queried = nullptr;
		s_interface = nullptr;
	}
	else if ( materials != s_queried )
	{
		s_queried = materials;
		s_interface = static_cast<IMaterialSystemHlightDX12 *>(
		    materials->QueryInterface( MATERIALSYSTEM_HLIGHT_DX12_INTERFACE_VERSION ) );
	}
	return s_interface;
}

#if !defined( DEDICATED )

bool BuildAtlasView( CUtlVector<HlightNativePlacement> &placements, CUtlVector<HlightNativeModelRange> &models )
{
	worldbrushdata_t *brush = host_state.worldbrush;
	if ( !brush || brush->numsurfaces <= 0 || !brush->surfaces2 || !materialSortInfoArray || !g_pMaterialSystem )
		return false;
	const int sortCount = g_pMaterialSystem->GetNumSortIDs();
	if ( sortCount <= 0 )
		return false;
	placements.SetCount( brush->numsurfaces );
	for ( int i = 0; i < brush->numsurfaces; ++i )
	{
		SurfaceHandle_t surfID = SurfaceHandleFromIndex( i );
		const int sortID = MSurf_MaterialSortID( surfID );
		if ( sortID < 0 || sortID >= sortCount )
			return false;
		HlightNativePlacement &placement = placements[i];
		placement.page = materialSortInfoArray[sortID].lightmapPageID;
		placement.origin[0] = uint32( MSurf_OffsetIntoLightmapPage( surfID )[0] );
		placement.origin[1] = uint32( MSurf_OffsetIntoLightmapPage( surfID )[1] );
		placement.planeCount = ( MSurf_Flags( surfID ) & SURFDRAW_BUMPLIGHT ) ? 4 : 1;
	}
	models.RemoveAll();
	for ( int index = 0; modelloader; ++index )
	{
		int firstFace = 0, faceCount = 0;
		if ( !modelloader->GetWorldSubmodelFaces( index, firstFace, faceCount ) )
			break;
		HlightNativeModelRange range = { uint32( firstFace ), uint32( faceCount ) };
		models.AddToTail( range );
	}
	return models.Count() != 0;
}

bool PublishAtlas( HlightAtlasPass pass, CUtlVector<HlightOverlayFragment> &fragments )
{
	IMaterialSystemHlightDX12 *hlight = CachedInterface();
	if ( !hlight || !hlight->Captured() )
		return false;
	CUtlVector<HlightNativePlacement> placements;
	CUtlVector<HlightNativeModelRange> models;
	if ( !BuildAtlasView( placements, models ) )
		return false;
	HlightNativeAtlasView view = { placements.Base(), models.Base(), uint32( placements.Count() ),
		uint32( models.Count() ) };
	const bool published = hlight->OnAtlas( pass, view, fragments.Count() ? fragments.Base() : nullptr,
	    uint32( fragments.Count() ) );
	if ( published && fragments.Count() )
		Overlay_ApplyLightmapFragments( fragments );
	return published;
}

bool PublishAtlas( HlightAtlasPass pass )
{
	CUtlVector<HlightOverlayFragment> fragments;
	CUtlVector<HlightOverlayVertex> vertices;
	Overlay_CollectLightmapFragments( fragments, vertices );
	return PublishAtlas( pass, fragments );
}
#endif
} // namespace

IMaterialSystemHlightDX12 *Interface()
{
	return CachedInterface();
}

void NoteLump( const char *mapName, int lump, int version, const void *data, int bytes )
{
	IMaterialSystemHlightDX12 *hlight = CachedInterface();
	if ( !hlight || !mapName || !*mapName || lump < 0 )
		return;
	hlight->OnMapLoad( mapName );
	hlight->OnLump( uint32( lump ), uint32( version ), data, bytes > 0 ? uint32( bytes ) : 0 );
}

// Mod_LoadWorldlights, main thread: whether the loaded worldlight array is the HDR lump the .light is checked against.
static bool s_bWorldlightsHDR = false;

void NoteWorldlights( bool isHDR )
{
	s_bWorldlightsHDR = isHDR;
}

#if !defined( DEDICATED )

namespace
{
// Main thread. Keep the original BSP order once a sidecar first removes a light. Keep the live allocation (and
// its capacity) so a rebake can hand over a different set of lights without replacing any BSP data pointers.
const model_t *s_WorldModel = nullptr;
CUtlVector<dworldlight_t> s_PristineWorldlights;
bool s_BspHasBakedProps = false;
int s_BspPropLightingStreams = 1;

void ApplyWorldlights( worldbrushdata_t &brush, const uint32 *removed, uint32 removedCount )
{
	const int count = s_PristineWorldlights.Count() ? s_PristineWorldlights.Count() : brush.numworldlights;
	if ( !count || ( !removedCount && !s_PristineWorldlights.Count() ) )
		return;
	if ( !s_PristineWorldlights.Count() )
	{
		s_PristineWorldlights.SetCount( count );
		V_memcpy( s_PristineWorldlights.Base(), brush.worldlights, count * sizeof( dworldlight_t ) );
	}

	int kept = 0;
	uint32 next = 0;
	for ( int i = 0; i < count; ++i )
	{
		if ( next < removedCount && removed[next] == uint32( i ) )
			++next;
		else
			brush.worldlights[kept++] = s_PristineWorldlights[i];
	}
	const int handed = count - kept;
	if ( !kept )
	{
		// An empty worldlight array is considered unlit; a finite, inert light keeps the native lightmaps active.
		dworldlight_t inert = {};
		inert.type = emit_point;
		inert.exponent = 1.0f;
		inert.radius = 1.0f;
		inert.constant_attn = 1.0f;
		brush.worldlights[kept++] = inert;
	}
	brush.numworldlights = kept;
	if ( brush.shadowzbuffers )
		V_memset( brush.shadowzbuffers, 0, count * sizeof( lightzbuffer_t ) );
	Msg( "High-resolution lightmaps: %s: %d of %d worldlights handed to the runtime shadow-mapped lights\n",
	    s_WorldModel->szPathName, handed, count );
}

void ApplyPropLightingMode( bool dropBaked )
{
	g_bLoadedMapHasBakedPropLighting = s_BspHasBakedProps && !dropBaked;
	r_staticlight_streams.SetValue( dropBaked ? 1 : s_BspPropLightingStreams );
}

class CEngineHlightReload final : public IEngineHlightReload
{
public:
	bool ReloadLighting( char *error, int errorBytes ) override
	{
		Assert( ThreadInMainThread() );
		IMaterialSystemHlightDX12 *hlight = CachedInterface();
		if ( !hlight )
			return Reject( "High-resolution lighting reload requires the DX12 material system", error, errorBytes );
		if ( !g_RendererInLevel || !s_WorldModel || host_state.worldmodel != s_WorldModel || !host_state.worldbrush )
			return Reject( "No live world lighting to reload", error, errorBytes );

		CUtlVector<HlightNativePlacement> placements;
		CUtlVector<HlightNativeModelRange> models;
		if ( !BuildAtlasView( placements, models ) )
			return Reject( "The live world lightmap layout is unavailable", error, errorBytes );
		const HlightNativeAtlasView atlas = { placements.Base(), models.Base(), uint32( placements.Count() ),
			uint32( models.Count() ) };
		CUtlVector<HlightOverlayFragment> fragments;
		CUtlVector<HlightOverlayVertex> vertices;
		Overlay_CollectLightmapFragments( fragments, vertices );
		if ( !hlight->ReloadLighting( atlas, fragments.Count() ? fragments.Base() : nullptr,
		        uint32( fragments.Count() ), error, errorBytes ) )
			return false;

		Overlay_ApplyLightmapFragments( fragments );
		const char *mapName = s_WorldModel->szPathName;
		const bool dropBaked = hlight->SidecarDropsBakedPropLighting( mapName );
		uint32 crc = 0, removedCount = 0;
		const uint32 *removed = nullptr;
		if ( !hlight->SidecarWorldlights( mapName, crc, &removed, removedCount ) )
			removedCount = 0;
		ApplyWorldlights( *host_state.worldbrush, removed, removedCount );

		const bool wasBaked = g_bLoadedMapHasBakedPropLighting;
		const int oldStreams = r_staticlight_streams.GetInt();
		ApplyPropLightingMode( dropBaked );
		InvalidateWorldLightCaches();
		InvalidateStudioWorldLighting( wasBaked != g_bLoadedMapHasBakedPropLighting,
		    oldStreams != r_staticlight_streams.GetInt() );
		StaticPropMgr()->RecomputeStaticLighting();
		return true;
	}

private:
	static bool Reject( const char *reason, char *error, int errorBytes )
	{
		if ( error && errorBytes > 0 )
			V_strncpy( error, reason, errorBytes );
		return false;
	}
};

CEngineHlightReload s_EngineHlightReload;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CEngineHlightReload, IEngineHlightReload, ENGINE_HLIGHT_RELOAD_VERSION,
    s_EngineHlightReload );
} // namespace

#endif

void FacesLoaded( const char *mapName, const worldbrushdata_t *brush, int faceLump, int lightingLump )
{
	IMaterialSystemHlightDX12 *hlight = CachedInterface();
	if ( !hlight || !mapName || !brush || brush->numsurfaces <= 0 || !brush->surfacelighting || !brush->surfaces2 )
		return;
	CUtlVector<HlightNativeFace> faces;
	faces.SetCount( brush->numsurfaces );
	for ( int i = 0; i < brush->numsurfaces; ++i )
	{
		const msurfacelighting_t &light = brush->surfacelighting[i];
		const msurface2_t &surface = brush->surfaces2[i];
		HlightNativeFace &face = faces[i];
		for ( int a = 0; a != 2; ++a )
		{
			face.mins[a] = light.m_LightmapMins[a];
			face.extents[a] = uint32( light.m_LightmapExtents[a] );
		}
		V_memcpy( face.styles, light.m_nStyles, sizeof( face.styles ) );
		face.flags = ( surface.flags & SURFDRAW_HAS_DISP ) ? HLIGHT_FACE_DISPLACEMENT : 0;
	}
	HlightNativeDomainView view = { mapName, uint32( faceLump ), uint32( lightingLump ), faces.Base(),
		uint32( faces.Count() ) };
	hlight->OnDomain( view );
}

#if !defined( DEDICATED )

void LevelInitEnter()
{
	IMaterialSystemHlightDX12 *hlight = CachedInterface();
	if ( !hlight )
		return;
	if ( s_WorldModel != host_state.worldmodel )
	{
		s_WorldModel = host_state.worldmodel;
		s_BspHasBakedProps = g_bLoadedMapHasBakedPropLighting;
		s_BspPropLightingStreams = r_staticlight_streams.GetInt();
	}
	hlight->OnLevelInit( g_pMaterialSystem );
}

void LevelInitExit()
{
	if ( !s_WorldModel || !PublishAtlas( HLIGHT_ATLAS_INITIAL ) || !s_bWorldlightsHDR )
		return;
	uint32 crc = 0, removedCount = 0;
	const uint32 *removed = nullptr;
	if ( CachedInterface()->SidecarWorldlights( s_WorldModel->szPathName, crc, &removed, removedCount ) )
	{
		ApplyWorldlights( *host_state.worldbrush, removed, removedCount );
		ApplyPropLightingMode( true );
	}
}

bool GeometryEnter()
{
	IMaterialSystemHlightDX12 *hlight = CachedInterface();
	if ( !hlight || !hlight->Captured() )
		return false;
	CUtlVector<HlightOverlayFragment> fragments;
	CUtlVector<HlightOverlayVertex> vertices;
	Overlay_CollectLightmapFragments( fragments, vertices );
	return hlight->OnGeometryRebuildBegin( fragments.Count() ? fragments.Base() : nullptr,
	    uint32( fragments.Count() ) );
}

void GeometryExit( bool captured )
{
	if ( captured )
		PublishAtlas( HLIGHT_ATLAS_REBUILD );
}

bool BeginDynamicFace( SurfaceHandle_t surfID, bool needsLightmap, bool needsBumpmap )
{
	IMaterialSystemHlightDX12 *hlight = CachedInterface();
	if ( !hlight || !surfID || !hlight->Captured() )
		return false;
	const uint32 mask = ( needsLightmap ? 1u : 0u ) | ( needsBumpmap ? 14u : 0u );
	const float *planes[4] = { &blocklights[0][0][0], &blocklights[1][0][0], &blocklights[2][0][0],
		&blocklights[3][0][0] };
	return hlight->BeginDynamicFace( uint32( MSurf_Index( surfID ) ), mask, planes );
}

void DynamicLightApplied( int parentFace )
{
	IMaterialSystemHlightDX12 *hlight = CachedInterface();
	if ( hlight )
		hlight->DynamicLightApplied( uint32( parentFace ) );
}

void EndDynamicFace( bool began )
{
	if ( !began )
		return;
	IMaterialSystemHlightDX12 *hlight = CachedInterface();
	if ( hlight )
		hlight->EndDynamicFace();
}

void ReleaseResources( int )
{
	IMaterialSystemHlightDX12 *hlight = CachedInterface();
	if ( hlight )
		hlight->OnResourceRelease();
}

void RestoreResources( int )
{
	// No fragments: a resource restore may replace pages and handles, not overlay geometry.
	CUtlVector<HlightOverlayFragment> fragments;
	PublishAtlas( HLIGHT_ATLAS_RESOURCE_RESTORE, fragments );
}

#else

void LevelInitEnter() {}
void LevelInitExit() {}
bool GeometryEnter() { return false; }
void GeometryExit( bool ) {}
bool BeginDynamicFace( SurfaceHandle_t, bool, bool ) { return false; }
void DynamicLightApplied( int ) {}
void EndDynamicFace( bool ) {}
void ReleaseResources( int ) {}
void RestoreResources( int ) {}

#endif

void UnloadModel( const model_t *model )
{
#if !defined( DEDICATED )
	if ( model && model == s_WorldModel )
	{
		ApplyPropLightingMode( false );
		s_PristineWorldlights.Purge();
		s_WorldModel = nullptr;
		s_bWorldlightsHDR = false;
	}
#endif
	IMaterialSystemHlightDX12 *hlight = CachedInterface();
	if ( hlight && model && model->type == mod_brush )
		hlight->OnUnload();
}

} // namespace hlight_engine
