//========= Copyright Valve Corporation, All rights reserved. ============//
// High-resolution lightmap bridge: implements the engine-facing interface (imaterialsystemhlight_dx12.h) and keeps
// the renderer's policy for the map data the engine reports at plan §5.5. The renderer is the only owner of every
// decision here; the engine calls in at the points a closed engine could only reach through entry hooks.
#include "hlight_engine_bridge.h"
#include "shaderdevice_dx12.h"
#include "../mod_impl/mod_dx12_host.h"
#include "materialsystem/imaterialsystem.h"
#include "tier0/threadtools.h"
#include "tier1/interface.h"
#include "tier1/strtools.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <memory>
#include <new>
#include <utility>
#include <vector>

namespace shaderapidx12
{
namespace
{
static_assert( HEADER_LUMPS == HLIGHT_NATIVE_LUMPS, "The engine interface reports one identity per native BSP lump" );
static_assert( HLIGHT_FACE_DISPLACEMENT == hlight::kFaceDisplacement, "Face selection flags are the renderer's own bits" );

constexpr uint32 kMaxLuxels = 16384; // One native blocklights plane
constexpr size_t kPackedStride = 3;

struct FragmentKey
{
	uint32 overlay, fragment, face;

	bool operator<( const FragmentKey &b ) const
	{
		if ( overlay != b.overlay )
			return overlay < b.overlay;
		if ( fragment != b.fragment )
			return fragment < b.fragment;
		return face < b.face;
	}

	bool operator==( const FragmentKey &b ) const
	{
		return overlay == b.overlay && fragment == b.fragment && face == b.face;
	}
};

// One native overlay fragment, copied. index is its position in the array the engine submitted, which is where the
// corrected lightmap coordinates are written back.
struct NativeOverlay
{
	size_t index;
	FragmentKey key;
	std::vector<HlightOverlayVertex> vertices;
};

struct PreservedVertex
{
	double local[2];
	uint32 currentUV[2]; // float bits of the coordinate the renderer last wrote into the native vertex
};

struct PreservedFragment
{
	FragmentKey key;
	std::vector<PreservedVertex> vertices;
};

// One native face build. Lives on the material-system thread that owns the accumulation planes.
struct BuildScope
{
	uint32 ordinal = 0, width = 0, height = 0, mask = 0;
	bool executed = false, valid = false;
	const float *planes[4] = {};
};

struct DynamicScratch
{
	std::vector<float> beforeRGB, finalRGB;
	uint32 luxels = 0;
};

struct State
{
	IMaterialSystem *materials = nullptr;
	materialsystem_mod::IMaterialSystemDX12Host *host = nullptr;
	IHlightNativeSink *sink = nullptr;
	std::atomic<bool> supported{ false };
	char compatibility[256] = "High-resolution lightmaps: native bridge is not initialized";
	char observedMap[260] = {};
	bool loadAnnounced = false;
	std::array<hlight::LumpIdentity, HEADER_LUMPS> identities = {};
	std::array<bool, HEADER_LUMPS> identityPresent = {};
	HlightSidecarPatch sidecarPatch;
	bool reloaded = false;
	std::shared_ptr<const HlightNativeDomain> domain;
	std::shared_ptr<HlightNativeDomain> pendingDomain;
	std::shared_ptr<const HlightNativeAtlas> atlas;
	std::vector<PreservedFragment> overlays;
	std::vector<NativeOverlay> rebuildBefore;
	bool rebuildCaptured = false;
	DynamicScratch dynamic;
	uint64 nextMapGeneration = 1, nextLayoutGeneration = 1;
	uint64 releasedLayoutGeneration = 0;
	bool awaitingRestore = false;
	unsigned transactionDepth = 0;
	std::atomic<bool> capture{ false };
	std::atomic_flag buildBusy = ATOMIC_FLAG_INIT;
} g;

// Material-system build thread only.
thread_local BuildScope t_Scope;
thread_local BuildScope *t_Build = nullptr;

bool Ready()
{
	return g.supported.load( std::memory_order_acquire ) && g.sink;
}

void Failure( const char *reason )
{
	g.capture.store( false, std::memory_order_release );
	if ( g.sink )
		g.sink->OnNativeFailure( reason );
}

template <class F>
bool OwnedWork( F &&work )
{
	try
	{
		return work();
	}
	catch ( const std::bad_alloc & )
	{
		Failure( "High-resolution lightmaps: native metadata allocation failed" );
		return false;
	}
}

bool BeginTransaction()
{
	if ( !ThreadInMainThread() )
	{
		Failure( "High-resolution lightmaps: native lifecycle left the main thread" );
		return false;
	}
	if ( !g.transactionDepth++ )
		g.host->BeginMaterialTransaction();
	return true;
}

void EndTransaction()
{
	if ( !g.transactionDepth || --g.transactionDepth )
		return;
	g.host->EndMaterialTransaction();
}

void Retire()
{
	g.capture.store( false, std::memory_order_release );
	if ( g.domain && g.sink )
		g.sink->OnNativeRetire( g.domain->mapGeneration );
	g.atlas.reset();
	g.domain.reset();
	g.pendingDomain.reset();
	g.awaitingRestore = false;
	g.rebuildCaptured = false;
	g.rebuildBefore.clear();
	g.overlays.clear();
	g.reloaded = false;
	g.dynamic = {};
}

bool PrepareDynamicStorage( const HlightNativeDomain &domain, DynamicScratch &scratch )
{
	uint32 maximum = 0;
	for ( const auto &face : domain.faces )
	{
		if ( face.styles[0] == 255 || face.extents[0] == hlight::kMissing || face.extents[1] == hlight::kMissing )
			continue;
		const uint64 count = ( uint64( face.extents[0] ) + 1 ) * ( uint64( face.extents[1] ) + 1 );
		if ( count > kMaxLuxels )
			return false;
		maximum = std::max( maximum, static_cast<uint32>( count ) );
	}
	scratch.beforeRGB.resize( size_t( maximum ) * 4 * kPackedStride );
	scratch.finalRGB.resize( size_t( maximum ) * 4 * kPackedStride );
	scratch.luxels = maximum;
	return true;
}

bool SnapshotHostPages( HlightNativeAtlas &atlas )
{
	Assert( g.host && g.transactionDepth );
	const auto view = g.host->BorrowLightmapAtlas();
	if ( !view.generation || view.pageCount <= 0 )
		return false;
	atlas.allocationGeneration = view.generation;
	atlas.white[0] = view.white;
	atlas.white[1] = view.whiteBumped;
	atlas.pages.resize( view.pageCount );
	for ( int p = 0; p < view.pageCount; ++p )
	{
		const auto &page = view.pages[p];
		if ( page.width <= 0 || page.height <= 0 || page.width > 16384 || page.height > 16384 )
			return false;
		atlas.pages[p] = { page.handle, uint32( page.width ), uint32( page.height ) };
	}
	return true;
}

bool SnapshotAtlas( const HlightNativeAtlasView &view, std::shared_ptr<HlightNativeAtlas> &out )
{
	if ( !g.domain || !view.placements || !view.models )
		return false;
	const size_t faces = g.domain->faces.size();
	if ( view.faceCount != faces || !view.faceCount )
		return false;
	if ( view.modelCount == 0 || view.modelCount > MAX_MAP_MODELS )
		return false;
	auto atlas = std::make_shared<HlightNativeAtlas>();
	atlas->domain = g.domain;
	if ( !SnapshotHostPages( *atlas ) )
		return false;
	const int count = static_cast<int>( atlas->pages.size() );
	if ( !g.nextLayoutGeneration )
		return false;
	atlas->layoutGeneration = g.nextLayoutGeneration;
	atlas->placements.resize( faces );
	for ( size_t i = 0; i < faces; ++i )
	{
		const auto &in = view.placements[i];
		const auto &face = g.domain->faces[i];
		auto &placement = atlas->placements[i];
		placement.page = in.page;
		if ( in.page < 0 )
		{
			if ( in.page < -3 )
				return false;
			continue;
		}
		if ( in.page >= count )
			return false;
		placement.origin[0] = in.origin[0];
		placement.origin[1] = in.origin[1];
		// The engine decides bumped allocations when it registers the lightmaps, after the face domain was captured.
		if ( in.planeCount != 1 && in.planeCount != 4 )
			return false;
		placement.planeCount = in.planeCount;
		// The engine packs a face's planes edge to edge, extents + 1 luxels apart, with no border.
		const auto &page = atlas->pages[placement.page];
		const uint64 width = ( uint64( face.extents[0] ) + 1 ) * placement.planeCount;
		const uint64 height = uint64( face.extents[1] ) + 1;
		if ( placement.origin[0] + width > page.width || placement.origin[1] + height > page.height )
			return false;
	}
	atlas->models.resize( view.modelCount );
	uint32 nextFace = 0;
	for ( uint32 i = 0; i < view.modelCount; ++i )
	{
		const auto &range = view.models[i];
		if ( range.firstFace != nextFace || uint64( range.firstFace ) + range.faceCount > faces )
			return false;
		atlas->models[i] = range;
		nextFace += range.faceCount;
	}
	if ( nextFace != faces )
		return false;
	out = std::move( atlas );
	return true;
}

// Everything except the lightmap coordinate: the engine must not have touched the mesh behind the renderer's back.
bool SameOverlayIdentity( const HlightOverlayVertex &a, const HlightOverlayVertex &b )
{
	return !std::memcmp( a.position, b.position, sizeof( a.position ) ) &&
	    !std::memcmp( a.normal, b.normal, sizeof( a.normal ) ) &&
	    !std::memcmp( a.texCoord, b.texCoord, sizeof( a.texCoord ) ) &&
	    !std::memcmp( a.dispUV, b.dispUV, sizeof( a.dispUV ) ) && a.packedColor == b.packedColor;
}

// Sorted by key so a rebuild matches fragments by identity rather than by native list order.
bool SnapshotNative( const HlightOverlayFragment *fragments, uint32 count, std::vector<NativeOverlay> &out )
{
	out.clear();
	out.reserve( count );
	for ( uint32 f = 0; f < count; ++f )
	{
		const auto &in = fragments[f];
		if ( !g.domain || in.face >= g.domain->faces.size() || in.vertexCount > 65535 ||
		    ( in.vertexCount && !in.vertices ) )
			return false;
		NativeOverlay fragment;
		fragment.index = f;
		fragment.key = { in.overlay, in.fragment, in.face };
		if ( in.vertexCount )
			fragment.vertices.assign( in.vertices, in.vertices + in.vertexCount );
		out.push_back( std::move( fragment ) );
	}
	std::sort( out.begin(), out.end(), []( const NativeOverlay &a, const NativeOverlay &b )
	    {
		    return a.key < b.key;
	    } );
	for ( size_t i = 1; i < out.size(); ++i )
		if ( out[i - 1].key == out[i].key )
			return false;
	return true;
}

// Brush overlays clip in the decal plane and then project back to the parent plane.
// Native lightmap UV generation clamps to the page, not to the parent allocation.
// Prove an outlier came from the declared parent's projection before correcting it.
bool CheckBrushOverlayProjection( const HlightOverlayFragment &fragment, const HlightNativeFace &face,
    const HlightNativePlacement &place, const HlightNativePage &page, const HlightOverlayVertex &vertex,
    const double ( &pixel )[2] )
{
	if ( !fragment.projectable || ( face.flags & hlight::kFaceDisplacement ) )
		return false;
	float position[3], normal[3];
	std::memcpy( position, vertex.position, sizeof( position ) );
	std::memcpy( normal, vertex.normal, sizeof( normal ) );
	for ( int k = 0; k != 3; ++k )
	{
		if ( !ShadowMap_IsFiniteFloat( position[k] ) || !ShadowMap_IsFiniteFloat( normal[k] ) )
			return false;
		position[k] -= 0.1f * normal[k]; // Native adds this depth bias after calculating the UV.
	}
	for ( int a = 0; a != 2; ++a )
	{
		const float *vec = fragment.luxelsPerWorldUnits[a];
		// The engine evaluates the projection in float, so its rounding grows with the terms, not with the result: an
		// overlay projected almost edge-on onto its parent lands far off the face, where that rounding spans luxels.
		double s = 0.5, terms = 0.0;
		if ( face.extents[0] )
		{
			s += double( vec[3] ) - face.mins[a];
			terms = std::abs( double( vec[3] ) ) + std::abs( double( face.mins[a] ) );
			for ( int k = 0; k != 3; ++k )
			{
				s += double( position[k] ) * vec[k];
				terms += std::abs( double( position[k] ) * vec[k] );
			}
		}
		const double dimension = a ? page.height : page.width;
		if ( pixel[a] < 0.0 || pixel[a] > dimension )
			return false;
		const double expected = std::clamp( s + place.origin[a], 0.0, dimension );
		// Allow float roundoff undoing the bias, evaluating the projection and scaling from/to page UV.
		if ( std::abs( pixel[a] - expected ) > 1.0 / 256.0 + 8.0 * FLT_EPSILON * terms )
			return false;
	}
	return true;
}

// Stage the clamped coordinate and face-local placement without touching the engine's overlay vertices.
bool StageLocal( const HlightNativeAtlas &atlas, const HlightOverlayFragment &fragment, const NativeOverlay &source,
    PreservedFragment &saved, size_t &corrected )
{
	const auto &place = atlas.placements[fragment.face];
	const auto &face = atlas.domain->faces[fragment.face];
	const HlightNativePage *page = place.page >= 0 ? &atlas.pages[place.page] : nullptr;
	saved.key = source.key;
	saved.vertices.resize( source.vertices.size() );
	for ( size_t v = 0; v < source.vertices.size(); ++v )
	{
		PreservedVertex &vertex = saved.vertices[v];
		const HlightOverlayVertex &copy = source.vertices[v];
		double pixel[2];
		bool outside[2] = {};
		for ( int a = 0; a != 2; ++a )
		{
			const float uv = copy.lightCoord[a];
			std::memcpy( &vertex.currentUV[a], &uv, sizeof( uv ) );
			if ( !ShadowMap_IsFiniteFloat( uv ) )
				return false;
			pixel[a] = page ? double( uv ) * ( a ? page->height : page->width ) : 0;
			outside[a] = page && ( pixel[a] < double( place.origin[a] ) ||
			                       pixel[a] >= double( place.origin[a] ) + face.extents[a] + 1.0 );
		}
		if ( outside[0] || outside[1] )
		{
			if ( !page || !CheckBrushOverlayProjection( fragment, face, place, *page, copy, pixel ) )
				return false;
			for ( int a = 0; a != 2; ++a )
			{
				if ( !outside[a] )
					continue;
				// Use the edge luxel center, not the allocation boundary: the
				// provoking vertex must name the parent even after a repack.
				const double first = place.origin[a] + 0.5;
				pixel[a] = std::clamp( pixel[a], first, first + face.extents[a] );
				const float uv = static_cast<float>( pixel[a] / ( a ? page->height : page->width ) );
				std::memcpy( &vertex.currentUV[a], &uv, sizeof( uv ) );
				++corrected;
			}
		}
		for ( int a = 0; a != 2; ++a )
			vertex.local[a] = pixel[a] - place.origin[a] - 0.5;
	}
	return true;
}

bool StageInitialOverlays( const HlightNativeAtlas &atlas, const HlightOverlayFragment *fragments, uint32 count,
    std::vector<PreservedFragment> &saved, std::vector<NativeOverlay> &current, size_t &corrected )
{
	if ( !SnapshotNative( fragments, count, current ) )
		return false;
	saved.reserve( current.size() );
	for ( auto &fragment : current )
	{
		PreservedFragment preserved;
		if ( !StageLocal( atlas, fragments[fragment.index], fragment, preserved, corrected ) )
			return false;
		saved.push_back( std::move( preserved ) );
	}
	return true;
}

void CommitInitialOverlays( HlightOverlayFragment *fragments, std::vector<PreservedFragment> &saved,
    const std::vector<NativeOverlay> &current, size_t corrected )
{
	for ( size_t i = 0; i < current.size(); ++i )
	{
		auto *vertices = fragments[current[i].index].vertices;
		for ( size_t v = 0; v < saved[i].vertices.size(); ++v )
			std::memcpy( vertices[v].lightCoord, saved[i].vertices[v].currentUV, sizeof( vertices[v].lightCoord ) );
	}
	// A transaction keeps native spans stable between validation and commit.
	if ( corrected )
		Msg( "High-resolution lightmaps: kept %zu projected overlay vertices inside their parent lightmaps\n",
		    corrected );
	g.overlays.swap( saved );
}

bool PreserveInitialOverlays( const HlightNativeAtlas &atlas, HlightOverlayFragment *fragments, uint32 count )
{
	std::vector<PreservedFragment> saved;
	std::vector<NativeOverlay> current;
	size_t corrected = 0;
	if ( !StageInitialOverlays( atlas, fragments, count, saved, current, corrected ) )
		return false;
	CommitInitialOverlays( fragments, saved, current, corrected );
	return true;
}

bool CheckPreservedInput( const std::vector<NativeOverlay> &before )
{
	if ( before.size() != g.overlays.size() )
		return false;
	for ( size_t i = 0; i < before.size(); ++i )
	{
		const auto &f = before[i];
		const auto &saved = g.overlays[i];
		if ( !( f.key == saved.key ) || f.vertices.size() != saved.vertices.size() )
			return false;
		for ( size_t v = 0; v < f.vertices.size(); ++v )
		{
			uint32 uv[2];
			std::memcpy( uv, f.vertices[v].lightCoord, sizeof( uv ) );
			if ( std::memcmp( uv, saved.vertices[v].currentUV, sizeof( uv ) ) )
				return false;
		}
	}
	return true;
}

bool RestoreOverlays( const HlightNativeAtlas &oldAtlas, const HlightNativeAtlas &newAtlas,
    HlightOverlayFragment *fragments, uint32 count )
{
	std::vector<NativeOverlay> after;
	if ( !SnapshotNative( fragments, count, after ) || after.size() != g.rebuildBefore.size() ||
	    !CheckPreservedInput( g.rebuildBefore ) )
		return false;
	for ( size_t i = 0; i < after.size(); ++i )
	{
		if ( !( after[i].key == g.rebuildBefore[i].key ) || after[i].vertices.size() != g.rebuildBefore[i].vertices.size() )
			return false;
		const uint32 face = after[i].key.face;
		if ( ( oldAtlas.placements[face].page < 0 ) != ( newAtlas.placements[face].page < 0 ) )
			return false;
		for ( size_t v = 0; v < after[i].vertices.size(); ++v )
			if ( !SameOverlayIdentity( after[i].vertices[v], g.rebuildBefore[i].vertices[v] ) )
				return false;
	}
	// Validate the complete transaction before writing any native coordinate.
	for ( size_t i = 0; i < after.size(); ++i )
	{
		const uint32 face = after[i].key.face;
		const auto &oldPlace = oldAtlas.placements[face], &newPlace = newAtlas.placements[face];
		bool same = oldPlace.page == newPlace.page && oldPlace.origin[0] == newPlace.origin[0] &&
		    oldPlace.origin[1] == newPlace.origin[1];
		if ( newPlace.page >= 0 )
			same = same && oldAtlas.pages[oldPlace.page].width == newAtlas.pages[newPlace.page].width &&
			    oldAtlas.pages[oldPlace.page].height == newAtlas.pages[newPlace.page].height;
		auto it = std::lower_bound( g.overlays.begin(), g.overlays.end(), after[i].key,
		    []( const PreservedFragment &f, const FragmentKey &k )
		    {
			    return f.key < k;
		    } );
		if ( it == g.overlays.end() || !( it->key == after[i].key ) || it->vertices.size() != after[i].vertices.size() )
			return false;
		HlightOverlayVertex *native = fragments[after[i].index].vertices;
		for ( size_t v = 0; v < after[i].vertices.size(); ++v )
		{
			for ( int a = 0; a != 2; ++a )
			{
				float uv;
				if ( same || newPlace.page < 0 )
					uv = g.rebuildBefore[i].vertices[v].lightCoord[a];
				else
				{
					const auto &page = newAtlas.pages[newPlace.page];
					const uint32 dimension = a ? page.height : page.width;
					uv = static_cast<float>( ( it->vertices[v].local[a] + newPlace.origin[a] + 0.5 ) / dimension );
				}
				native[v].lightCoord[a] = uv;
				std::memcpy( &it->vertices[v].currentUV[a], &uv, sizeof( uv ) );
			}
		}
	}
	return true;
}

bool SameAtlasLayout( const HlightNativeAtlas &a, const HlightNativeAtlas &b )
{
	if ( a.placements.size() != b.placements.size() || a.pages.size() != b.pages.size() ||
	    a.models.size() != b.models.size() )
		return false;
	for ( size_t i = 0; i < a.placements.size(); ++i )
	{
		const auto &x = a.placements[i], &y = b.placements[i];
		if ( x.page != y.page || x.origin[0] != y.origin[0] || x.origin[1] != y.origin[1] ||
		    x.planeCount != y.planeCount )
			return false;
	}
	for ( size_t i = 0; i < a.pages.size(); ++i )
		if ( a.pages[i].width != b.pages[i].width || a.pages[i].height != b.pages[i].height )
			return false;
	for ( size_t i = 0; i < a.models.size(); ++i )
		if ( a.models[i].firstFace != b.models[i].firstFace || a.models[i].faceCount != b.models[i].faceCount )
			return false;
	return true;
}

bool PublishAtlas( HlightAtlasPass pass, const HlightNativeAtlasView &view, HlightOverlayFragment *fragments,
    uint32 count )
{
	if ( ( fragments == nullptr ) != ( count == 0 ) )
		return false;
	std::shared_ptr<HlightNativeAtlas> atlas;
	if ( !SnapshotAtlas( view, atlas ) )
		return false;
	switch ( pass )
	{
	case HLIGHT_ATLAS_INITIAL:
		if ( !PreserveInitialOverlays( *atlas, fragments, count ) )
			return false;
		break;
	case HLIGHT_ATLAS_REBUILD:
		if ( !g.atlas )
		{
			if ( !PreserveInitialOverlays( *atlas, fragments, count ) )
				return false;
			break;
		}
		if ( !g.rebuildCaptured || !RestoreOverlays( *g.atlas, *atlas, fragments, count ) )
			return false;
		break;
	case HLIGHT_ATLAS_RESOURCE_RESTORE:
		// A resource-only pass may replace handles, not secretly repack rectangles.
		if ( !g.atlas || !SameAtlasLayout( *g.atlas, *atlas ) )
			return false;
		break;
	}
	g.atlas = atlas;
	++g.nextLayoutGeneration;
	g.rebuildCaptured = false;
	g.rebuildBefore.clear();
	g.awaitingRestore = false;
	g.sink->OnNativeAtlas( std::move( atlas ) );
	return true;
}

void CopyPlanes( std::vector<float> &destination, const BuildScope &scope )
{
	const size_t count = size_t( scope.width ) * scope.height;
	for ( unsigned plane = 0; plane != 4; ++plane )
	{
		if ( !( scope.mask & ( 1u << plane ) ) )
			continue;
		const float *source = scope.planes[plane];
		if ( !source )
			continue;
		float *target = destination.data() + size_t( plane ) * g.dynamic.luxels * kPackedStride;
		for ( size_t i = 0; i < count; ++i )
		{
			target[i * kPackedStride] = source[i * 4];
			target[i * kPackedStride + 1] = source[i * 4 + 1];
			target[i * kPackedStride + 2] = source[i * 4 + 2];
		}
	}
}

bool BridgeBeginDynamicFace( uint32 faceOrdinal, uint32 planeMask, const float *const planes[4] )
{
	if ( !Ready() || !g.capture.load( std::memory_order_acquire ) || !g.domain )
		return false;
	if ( g.buildBusy.test_and_set( std::memory_order_acquire ) )
	{
		const bool nested = t_Build != nullptr;
		if ( nested )
			t_Build->valid = false;
		t_Build = nullptr;
		if ( !nested )
			g.buildBusy.clear( std::memory_order_release );
		Failure( "High-resolution lightmaps: overlapping native lightmap build scopes" );
		return false;
	}
	BuildScope *scope = &t_Scope;
	*scope = {};
	scope->ordinal = faceOrdinal;
	scope->mask = planeMask;
	std::memcpy( scope->planes, planes, sizeof( scope->planes ) );
	if ( faceOrdinal < g.domain->faces.size() )
	{
		const auto &face = g.domain->faces[faceOrdinal];
		scope->width = face.extents[0] + 1;
		scope->height = face.extents[1] + 1;
		scope->valid = scope->width && scope->height && uint64( scope->width ) * scope->height <= g.dynamic.luxels;
	}
	if ( !scope->valid )
	{
		g.buildBusy.clear( std::memory_order_release );
		Failure( "High-resolution lightmaps: native dynamic face does not belong to its captured domain" );
		return false;
	}
	t_Build = scope;
	return true;
}

void BridgeDynamicLightApplied( uint32 parentFace )
{
	if ( !t_Build || !t_Build->valid )
		return;
	if ( parentFace != t_Build->ordinal )
	{
		t_Build->valid = false;
		Failure( "High-resolution lightmaps: dynamic accumulator escaped its native surface scope" );
		return;
	}
	if ( !t_Build->executed )
	{
		CopyPlanes( g.dynamic.beforeRGB, *t_Build );
		t_Build->executed = true;
	}
}

void BridgeEndDynamicFace()
{
	BuildScope &scope = t_Scope;
	const bool valid = t_Build && t_Build->valid;
	const bool executed = valid && scope.executed;
	if ( executed )
		CopyPlanes( g.dynamic.finalRGB, scope );
	t_Build = nullptr;
	g.buildBusy.clear( std::memory_order_release );
	if ( !valid || !g.capture.load( std::memory_order_acquire ) )
		return;
	const float *out[4] = {};
	if ( executed )
	{
		const size_t count = size_t( scope.width ) * scope.height * kPackedStride;
		for ( unsigned plane = 0; plane != 4; ++plane )
		{
			if ( !( scope.mask & ( 1u << plane ) ) )
				continue;
			const size_t start = size_t( plane ) * g.dynamic.luxels * kPackedStride;
			float *last = g.dynamic.finalRGB.data() + start;
			const float *before = g.dynamic.beforeRGB.data() + start;
			for ( size_t i = 0; i < count; ++i )
				last[i] -= before[i];
			out[plane] = last;
		}
	}
	OwnedWork( [&]
	    {
		    g.sink->OnNativeDynamic( g.domain->mapGeneration, scope.ordinal, executed ? scope.mask : 0,
		        scope.width, scope.height, out );
		    return true;
	    } );
}

bool ReloadAtlas( const HlightNativeAtlasView &view, HlightOverlayFragment *fragments, uint32 count,
    char *error, int errorBytes )
{
	const auto fail = [&]( const char *reason )
	{
		if ( error && errorBytes > 0 )
			V_strncpy( error, reason, errorBytes );
		return false;
	};
	if ( ( fragments == nullptr ) != ( count == 0 ) )
		return fail( "High-resolution lightmaps: missing live overlay fragments" );
	std::shared_ptr<HlightNativeAtlas> atlas;
	if ( !SnapshotAtlas( view, atlas ) )
		return fail( "High-resolution lightmaps: invalid live native atlas" );
	std::vector<PreservedFragment> saved;
	std::vector<NativeOverlay> current;
	size_t corrected = 0;
	const bool adopting = !g.atlas;
	if ( adopting )
	{
		if ( !StageInitialOverlays( *atlas, fragments, count, saved, current, corrected ) )
			return fail( "High-resolution lightmaps: invalid live overlay lightmap coordinates" );
	}
	else if ( !SameAtlasLayout( *g.atlas, *atlas ) || !SnapshotNative( fragments, count, current ) ||
	    !CheckPreservedInput( current ) )
		return fail( "High-resolution lightmaps: live atlas or overlay identity changed" );

	DynamicScratch dynamic;
	const bool needsScratch = !g.capture.load( std::memory_order_acquire );
	if ( needsScratch && !PrepareDynamicStorage( *g.domain, dynamic ) )
		return fail( "High-resolution lightmaps: native dynamic sample bounds mismatch" );
	HlightSidecarPatch patch;
	if ( !g.sink->ReloadLighting( atlas, patch, error, errorBytes ) )
		return false;

	if ( adopting )
		CommitInitialOverlays( fragments, saved, current, corrected );
	g.atlas = std::move( atlas );
	++g.nextLayoutGeneration;
	if ( needsScratch )
		g.dynamic = std::move( dynamic );
	g.sidecarPatch = std::move( patch );
	g.reloaded = true;
	g.capture.store( true, std::memory_order_release );
	return true;
}

bool HasReloadedPatch( const char *mapName )
{
	char requested[260], loaded[260];
	return g.reloaded && g.domain && hlight::SidecarPath( mapName, requested, sizeof( requested ) ) &&
	    hlight::SidecarPath( g.domain->mapName, loaded, sizeof( loaded ) ) && !V_stricmp( requested, loaded );
}
} // namespace

// Engine-facing surface. Every method reports "nothing to do" when the renderer never initialized.
class CHlightMaterialSystemDX12 final : public IMaterialSystemHlightDX12
{
public:
	void OnMapLoad( const char *mapName ) override
	{
		if ( !Ready() || !mapName || !*mapName || V_strlen( mapName ) >= sizeof( g.observedMap ) )
			return;
		if ( V_stricmp( g.observedMap, mapName ) )
		{
			V_strncpy( g.observedMap, mapName, sizeof( g.observedMap ) );
			g.identities = {};
			g.identityPresent = {};
			g.sidecarPatch = {};
			g.loadAnnounced = false;
		}
		if ( !g.loadAnnounced )
		{
			// Collision loading reaches this first, seconds before the face domain: time to prepare the pak assets.
			g.loadAnnounced = true;
			g.sink->OnNativeMapLoad( mapName );
		}
	}

	bool SidecarWorldlights( const char *mapName, uint32 &worldlightsCRC32, const uint32 **removed,
	    uint32 &removedCount ) override
	{
		worldlightsCRC32 = 0;
		if ( removed )
			*removed = nullptr;
		removedCount = 0;
		if ( !Ready() || !mapName )
			return false;
		if ( HasReloadedPatch( mapName ) )
		{
			worldlightsCRC32 = g.sidecarPatch.worldlightsCRC32;
			if ( removed )
				*removed = g.sidecarPatch.removedWorldlights.data();
			removedCount = static_cast<uint32>( g.sidecarPatch.removedWorldlights.size() );
			return true;
		}
		if ( !g.identityPresent[LUMP_WORLDLIGHTS_HDR] )
			return false;
		HlightSidecarPatch patch;
		if ( !g.sink->SidecarLumpPatch( mapName, patch ) )
			return false;
		worldlightsCRC32 = g.identities[LUMP_WORLDLIGHTS_HDR].crc32;
		if ( worldlightsCRC32 != patch.worldlightsCRC32 )
		{
			Warning( "High-resolution lightmaps: %s worldlights differ from the .light's; selected lights stay in the engine's lighting\n",
			    mapName );
			return false;
		}
		g.sidecarPatch = std::move( patch );
		if ( removed )
			*removed = g.sidecarPatch.removedWorldlights.data();
		removedCount = static_cast<uint32>( g.sidecarPatch.removedWorldlights.size() );
		return true;
	}

	bool SidecarDropsBakedPropLighting( const char *mapName ) override
	{
		if ( !Ready() || !mapName )
			return false;
		if ( HasReloadedPatch( mapName ) )
			return true;
		HlightSidecarPatch patch;
		return g.sink->SidecarLumpPatch( mapName, patch );
	}

	void OnLump( uint32 lump, uint32 version, const void *data, uint32 bytes ) override
	{
		if ( !Ready() || lump >= HEADER_LUMPS || !g.observedMap[0] )
			return;
		hlight::LumpIdentity identity = {};
		identity.lump = lump;
		identity.version = version;
		identity.bytes = bytes;
		identity.crc32 = ShadowMap_CRC32( data, bytes );
		g.identities[lump] = identity;
		g.identityPresent[lump] = true;
	}

	bool OnDomain( const HlightNativeDomainView &view ) override
	{
		if ( !Ready() )
			return false;
		const bool transaction = BeginTransaction();
		if ( transaction )
			Retire();
		const bool captured = transaction && OwnedWork( [&]
		    {
			    if ( !view.mapName || !*view.mapName || !view.faces || !view.faceCount ||
			        view.faceCount > MAX_MAP_FACES || view.faceLump >= HEADER_LUMPS ||
			        view.lightingLump >= HEADER_LUMPS || !g.identityPresent[view.faceLump] ||
			        !g.identityPresent[view.lightingLump] )
				    return false;
			    auto domain = std::make_shared<HlightNativeDomain>();
			    V_strncpy( domain->mapName, view.mapName, sizeof( domain->mapName ) );
			    domain->faceLump = view.faceLump;
			    domain->lightingLump = view.lightingLump;
			    domain->faces.assign( view.faces, view.faces + view.faceCount );
			    g.pendingDomain = std::move( domain );
			    return true;
		    } );
		if ( transaction )
			EndTransaction();
		if ( !captured )
			Failure( "High-resolution lightmaps: effective face-domain capture failed" );
		return captured;
	}

	void OnLevelInit( IMaterialSystem *pMaterials ) override
	{
		if ( !Ready() )
			return;
		if ( !BeginTransaction() )
			return;
		if ( !g.domain && g.pendingDomain )
		{
			std::shared_ptr<HlightNativeDomain> domain = std::move( g.pendingDomain );
			g.pendingDomain.reset();
			if ( !g.nextMapGeneration )
				Failure( "High-resolution lightmaps: native map generation exhausted" );
			else
			{
				domain->mapGeneration = g.nextMapGeneration++;
				// Mod_LoadFaces runs before the engine loads the worldlights and the rest of the map, so the lump
				// identities the sidecar is checked against are taken once the whole map is in.
				domain->identities = g.identities;
				domain->identityPresent = g.identityPresent;
				g.domain = domain;
				g.compatibility[0] = 0;
				// The sink admits the domain; a false answer keeps the map on its own lighting.
				const bool enhanced = g.sink->OnNativeDomain( domain );
				g.capture.store( enhanced, std::memory_order_release );
				if ( enhanced && !PrepareDynamicStorage( *domain, g.dynamic ) )
					Failure( "High-resolution lightmaps: native sample bounds mismatch" );
			}
		}
		OwnedWork( [&]
		    {
			    g.sink->OnNativeLevelInit( pMaterials );
			    return true;
		    } );
		EndTransaction();
	}

	bool OnAtlas( HlightAtlasPass pass, const HlightNativeAtlasView &atlas, HlightOverlayFragment *fragments,
	    uint32 fragmentCount ) override
	{
		if ( !Ready() || !g.domain || !g.capture.load( std::memory_order_acquire ) )
			return false;
		if ( pass == HLIGHT_ATLAS_RESOURCE_RESTORE && !g.awaitingRestore )
			return false;
		if ( !BeginTransaction() )
			return false;
		const bool ok = OwnedWork( [&]
		    {
			    return PublishAtlas( pass, atlas, fragments, fragmentCount );
		    } );
		if ( !ok )
			Failure( pass == HLIGHT_ATLAS_RESOURCE_RESTORE ?
			         "High-resolution lightmaps: resource restore changed unobserved native layout" :
			         "High-resolution lightmaps: native atlas or overlay identity is invalid" );
		EndTransaction();
		return ok;
	}

	bool Captured() const override
	{
		return Ready() && g.domain && g.capture.load( std::memory_order_acquire );
	}

	bool OnGeometryRebuildBegin( const HlightOverlayFragment *fragments, uint32 fragmentCount ) override
	{
		if ( !Captured() || !g.atlas )
			return false;
		const bool ok = OwnedWork( [&]
		    {
			    return SnapshotNative( fragments, fragmentCount, g.rebuildBefore ) &&
			        CheckPreservedInput( g.rebuildBefore );
		    } );
		g.rebuildCaptured = ok;
		if ( !ok )
			Failure( "High-resolution lightmaps: rebuilt overlay identity or native atlas is invalid" );
		return ok;
	}

	bool BeginDynamicFace( uint32 faceOrdinal, uint32 planeMask, const float *const planes[4] ) override
	{
		return BridgeBeginDynamicFace( faceOrdinal, planeMask, planes );
	}

	void DynamicLightApplied( uint32 parentFace ) override
	{
		BridgeDynamicLightApplied( parentFace );
	}

	void EndDynamicFace() override
	{
		BridgeEndDynamicFace();
	}

	void OnResourceRelease() override
	{
		if ( !g.domain || !g.capture.load( std::memory_order_acquire ) )
			return;
		if ( !BeginTransaction() )
			return;
		g.releasedLayoutGeneration = g.atlas ? g.atlas->layoutGeneration : 0;
		g.awaitingRestore = true;
		g.sink->OnNativeResourceRelease( g.domain->mapGeneration );
		EndTransaction();
	}

	void OnUnload() override
	{
		if ( !Ready() || !BeginTransaction() )
			return;
		Retire();
		g.identities = {};
		g.identityPresent = {};
		g.sidecarPatch = {};
		g.observedMap[0] = 0;
		g.loadAnnounced = false;
		EndTransaction();
	}

	bool ReloadLighting( const HlightNativeAtlasView &atlas, HlightOverlayFragment *fragments, uint32 fragmentCount,
	    char *error, int errorBytes ) override
	{
		if ( !Ready() || !ThreadInMainThread() || !g.domain || g.awaitingRestore )
		{
			if ( error && errorBytes > 0 )
				V_strncpy( error, "High-resolution lightmaps: no stable live native atlas to reload", errorBytes );
			return false;
		}
		BeginTransaction();
		bool ok = false;
		try
		{
			ok = ReloadAtlas( atlas, fragments, fragmentCount, error, errorBytes );
		}
		catch ( const std::bad_alloc & )
		{
			if ( error && errorBytes > 0 )
				V_strncpy( error, "High-resolution lightmaps: insufficient live metadata memory", errorBytes );
		}
		EndTransaction();
		return ok;
	}
};

CHlightMaterialSystemDX12 g_HlightMaterialSystem;

namespace HlightEngineBridge
{
bool Initialize( IMaterialSystem *pMaterials, materialsystem_mod::IMaterialSystemDX12Host *host, IHlightNativeSink *sink )
{
	Assert( host );
	if ( g.supported )
		return pMaterials == g.materials && sink == g.sink;
	if ( !pMaterials || !host || !sink || !ThreadInMainThread() )
	{
		V_strncpy( g.compatibility, "High-resolution lightmaps: bridge requires main-thread material-system initialization",
		    sizeof( g.compatibility ) );
		return false;
	}
	g.materials = pMaterials;
	g.host = host;
	g.sink = sink;
	g.supported.store( true, std::memory_order_release );
	g.compatibility[0] = 0;
	return true;
}

void Shutdown()
{
	if ( !g.supported )
	{
		g.host = nullptr;
		return;
	}
	if ( BeginTransaction() )
	{
		Retire();
		EndTransaction();
	}
	g.supported.store( false, std::memory_order_release );
	g.sink = nullptr;
	g.materials = nullptr;
	g.host = nullptr;
	g.identities = {};
	g.identityPresent = {};
	g.sidecarPatch = {};
	g.observedMap[0] = 0;
	g.loadAnnounced = false;
	V_strncpy( g.compatibility, "High-resolution lightmaps: native bridge is shut down", sizeof( g.compatibility ) );
}

bool Supported()
{
	return g.supported.load( std::memory_order_acquire );
}

const char *CompatibilityError()
{
	return g.compatibility;
}

void BeginClientLevelShutdown()
{
	if ( g.supported && BeginTransaction() )
		Retire();
}

void EndClientLevelShutdown()
{
	if ( g.supported )
		EndTransaction();
}

bool BeginClientResourceReadmission()
{
	return g.supported && g.domain && g.capture.load( std::memory_order_acquire ) && BeginTransaction();
}

void EndClientResourceReadmission()
{
	EndTransaction();
}
} // namespace HlightEngineBridge
} // namespace shaderapidx12

using namespace shaderapidx12;

EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CHlightMaterialSystemDX12, IMaterialSystemHlightDX12,
    MATERIALSYSTEM_HLIGHT_DX12_INTERFACE_VERSION, g_HlightMaterialSystem );
