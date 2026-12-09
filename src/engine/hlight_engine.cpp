// Direct engine-side calls into the material system's high-resolution lightmap bridge (plan §5.5). See hlight_engine.h.
#include "render_pch.h"
#include "hlight_engine.h"
#include "Overlay.h"
#include "bspfile.h"
#include "modelloader.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imaterialsystemhlight_dx12.h"
#include "tier0/dbg.h"
#include "tier1/utlvector.h"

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
// The renderer accepted the map: the lights its manifest lists leave the engine's worldlight array (they are drawn by
// the runtime shadow-mapped lights), and static props are lit from the remaining worldlights instead of the BSP's
// VHVs, which still contain the handed lights. Runs before CL_FullyConnected computes static prop lighting.
void HandLightsToRenderer( IMaterialSystemHlightDX12 *hlight )
{
	worldbrushdata_t *brush = host_state.worldbrush;
	const char *mapName = host_state.worldmodel ? host_state.worldmodel->szPathName : nullptr;
	if ( !brush || !mapName || !s_bWorldlightsHDR || !brush->worldlights || brush->numworldlights <= 0 )
		return;
	uint32 crc = 0;
	const uint32 *removed = nullptr;
	uint32 removedCount = 0;
	if ( !hlight->SidecarWorldlights( mapName, crc, &removed, removedCount ) )
		return;
	dworldlight_t *lights = brush->worldlights;
	const int count = brush->numworldlights;
	int kept = 0;
	uint32 next = 0;
	for ( int i = 0; i < count; ++i )
	{
		if ( next < removedCount && removed[next] == uint32( i ) )
		{
			++next;
			continue;
		}
		if ( kept != i )
			lights[kept] = lights[i];
		++kept;
	}
	const int handed = count - kept;
	if ( !kept )
	{
		// A map whose worldlight array is empty counts as unlit. One inert point record keeps the level lit by its own
		// lightmaps: zero intensity contributes nothing while a constant attenuation, radius and exponent of 1 keep the
		// engine's falloff finite.
		dworldlight_t inert = {};
		inert.type = emit_point;
		inert.exponent = 1.0f;
		inert.radius = 1.0f;
		inert.constant_attn = 1.0f;
		lights[0] = inert;
		kept = 1;
	}
	brush->numworldlights = kept;
	g_bLoadedMapHasBakedPropLighting = false;
	Msg( "High-resolution lightmaps: %s: %d of %d worldlights handed to the runtime shadow-mapped lights; static props "
	     "are lit from the remaining worldlights\n",
	    mapName, handed, count );
}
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
	if ( hlight )
		hlight->OnLevelInit( g_pMaterialSystem );
}

void LevelInitExit()
{
	if ( PublishAtlas( HLIGHT_ATLAS_INITIAL ) )
		HandLightsToRenderer( CachedInterface() );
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
	IMaterialSystemHlightDX12 *hlight = CachedInterface();
	if ( hlight && model && model->type == mod_brush )
		hlight->OnUnload();
}

} // namespace hlight_engine
