// Engine-facing high-resolution lightmap bridge. The engine queries this interface from the material-system factory
// and passes copied map data at the points where the SDK 2013 build needed entry hooks (plan §5.5). All policy stays
// in the renderer: the engine describes what it loaded and what it is about to rebuild, never what to do about it.
// Append-only once shipped.
#ifndef IMATERIALSYSTEMHLIGHT_DX12_H
#define IMATERIALSYSTEMHLIGHT_DX12_H
#ifdef _WIN32
#pragma once
#endif

#include "tier0/platform.h"
#include "tier1/interface.h"

class IMaterialSystem;

#define MATERIALSYSTEM_HLIGHT_DX12_INTERFACE_VERSION "MaterialSystemHlightDX12_001"

#define ENGINE_HLIGHT_RELOAD_VERSION "EngineHlightReload001"

// The caller has drained queued rendering. Rebind lighting to the existing world, never reload the level.
abstract_class IEngineHlightReload : public IBaseInterface
{
public:
	virtual bool ReloadLighting( char *error, int errorBytes ) = 0;
};

// BSP lump directory size (bspfile.h HEADER_LUMPS); duplicated so the engine needs no BSP header for this interface.
const int HLIGHT_NATIVE_LUMPS = 64;

// Effective identity of one loaded lump: what the renderer compares a .light sidecar against.
struct HlightNativeLumpIdentity
{
	uint32 lump, version;
	uint64 bytes;
	uint32 crc32;
};

// Face selection flag: the renderer's own hlight::kFaceDisplacement bit, restated so the engine does not include the
// sidecar format header. Bumped allocations are reported per placement, once R_LevelInit registered the lightmaps.
enum HlightNativeFaceFlags
{
	HLIGHT_FACE_DISPLACEMENT = 2, // SURFDRAW_HAS_DISP: interpolated lightmap UVs
};

// One native face as Mod_LoadFaces built it: lightmap rectangle, styles and the selection flags above.
struct HlightNativeFace
{
	int32 mins[2];
	uint32 extents[2];
	uint8 styles[4];
	uint32 flags;
};

// Captured when Mod_LoadFaces finished. faceLump and lightingLump name the lumps this map actually loaded (HDR or
// LDR); the renderer matches them against the identities it recorded from OnLump.
struct HlightNativeDomainView
{
	const char *mapName;
	uint32 faceLump, lightingLump;
	const HlightNativeFace *faces;
	uint32 faceCount;
};

// Where the engine placed a face's lightmap rectangle. page is the material-system lightmap page ID; native special
// pages are negative (MATERIAL_SYSTEM_LIGHTMAP_PAGE_WHITE and friends). origin is MSurf_OffsetIntoLightmapPage, the
// first luxel of the base plane; planeCount is 1 or 4, and the planes lie edge to edge, extents[0] + 1 luxels apart.
struct HlightNativePlacement
{
	int32 page;
	uint32 origin[2];
	uint32 planeCount;
};

// Faces of one world model, in the order Mod_LoadFaces built them.
struct HlightNativeModelRange
{
	uint32 firstFace, faceCount;
};

// The native lightmap layout after R_LevelInit packed its pages or after world geometry was rebuilt. placements is
// indexed by native face ordinal and models by world-model ordinal; both cover every face exactly once.
struct HlightNativeAtlasView
{
	const HlightNativePlacement *placements;
	const HlightNativeModelRange *models;
	uint32 faceCount, modelCount;
};

// One overlay vertex, copied from the native overlay mesh. lightCoord is the native lightmap UV, the only value the
// renderer corrects; every other field is identity it checks before writing.
struct HlightOverlayVertex
{
	float position[3];
	float normal[3];
	float texCoord[2][2];
	float dispUV[2];
	float lightCoord[2];
	uint32 packedColor;
};

// One overlay polygon on one brush face. luxelsPerWorldUnits holds the parent texinfo's lightmap projection rows.
// projectable is false for a displacement (its lightmap UVs interpolate) and for a parent without a planar
// projection; such vertices are never reprojected, only re-scaled.
struct HlightOverlayFragment
{
	uint32 overlay, fragment;
	uint32 face;
	bool projectable;
	float luxelsPerWorldUnits[2][4];
	HlightOverlayVertex *vertices;
	uint32 vertexCount;
};

enum HlightAtlasPass
{
	// First lightmap layout of a map: overlay vertices are kept inside their parent faces.
	HLIGHT_ATLAS_INITIAL,
	// World geometry was rebuilt after the first layout: captured overlay coordinates are restored.
	HLIGHT_ATLAS_REBUILD,
	// Pages were released and recreated with the same rectangles; only handles and pages may differ.
	HLIGHT_ATLAS_RESOURCE_RESTORE,
};

// Lifecycle methods run on the main thread; the dynamic-light methods run on the material-system build thread for the
// face that thread is building. The renderer copies everything it keeps: no engine surface, lump buffer, vertex array
// or view pointer is retained past the call that supplies it.
abstract_class IMaterialSystemHlightDX12
{
public:
	// Once per map, at its first effective lump. May only start asynchronous preparation; it never fails a map.
	virtual void OnMapLoad( const char *mapName ) = 0;
	// Removal list of the map's validated .light sidecar. The returned array is owned by the material system and is
	// valid until the next call; false when the map has no valid sidecar. worldlightsCRC32 is the CRC of the worldlight
	// lump the list was validated against.
	virtual bool SidecarWorldlights( const char *mapName, uint32 &worldlightsCRC32, const uint32 **removed,
	    uint32 &removedCount ) = 0;
	// True when the map's validated .light lights static props from the worldlights: the BSP's baked-prop-lighting
	// flags must not take effect.
	virtual bool SidecarDropsBakedPropLighting( const char *mapName ) = 0;
	// Every effective lump the map loads, with the data it actually returned. An empty lump is reported with bytes 0
	// and a null data pointer.
	virtual void OnLump( uint32 lump, uint32 version, const void *data, uint32 bytes ) = 0;
	// After Mod_LoadFaces, from the loading brush. False when the map has no enhanced asset or cannot be captured; the
	// map then keeps its own lighting.
	virtual bool OnDomain( const HlightNativeDomainView &domain ) = 0;
	// Main thread, after the domain and before R_LevelInit builds world meshes from material vertex formats.
	virtual void OnLevelInit( IMaterialSystem *materials ) = 0;
	// After the engine packed lightmap pages. fragments is null only for a resource restore, which may not change
	// rectangles. On the initial pass the renderer corrects the copied overlay vertices in place; on a rebuild it
	// validates them and writes the restored coordinates back into vertices[].lightCoord.
	virtual bool OnAtlas( HlightAtlasPass pass, const HlightNativeAtlasView &atlas, HlightOverlayFragment *fragments,
	    uint32 fragmentCount ) = 0;
	// True while the current map's lightmaps are captured: the engine then hands the renderer its overlay identity at
	// the geometry and atlas boundaries.
	virtual bool Captured() const = 0;
	// Before world geometry is rebuilt: the renderer checks the overlay identity it captured on the initial pass.
	virtual bool OnGeometryRebuildBegin( const HlightOverlayFragment *fragments, uint32 fragmentCount ) = 0;
	// One brush face's dynamic-light pass. planes are the native float4 accumulation buffers, planeMask the planes this
	// build executes (bit 0 base, bits 1..3 bump). Both are ignored when the face cannot belong to this domain.
	virtual bool BeginDynamicFace( uint32 faceOrdinal, uint32 planeMask, const float *const planes[4] ) = 0;
	// Top of every native per-light accumulation of the current face; parentFace is the face that owns the lightmap
	// (a displacement's parent brush face). A face with no call publishes zero dynamic light.
	virtual void DynamicLightApplied( uint32 parentFace ) = 0;
	// Closes the face's dynamic-light pass and publishes its contribution.
	virtual void EndDynamicFace() = 0;
	// The material system releases its lightmap pages: the renderer retires its associations before the engine
	// rebuilds them.
	virtual void OnResourceRelease() = 0;
	// The native brush model is gone; the renderer retires the map's associations.
	virtual void OnUnload() = 0;
	// Validate and replace the current domain's lighting, retaining the previous resources on failure.
	virtual bool ReloadLighting( const HlightNativeAtlasView &atlas, HlightOverlayFragment *fragments,
		uint32 fragmentCount, char *error, int errorBytes ) = 0;

protected:
	virtual ~IMaterialSystemHlightDX12() = default;
};

#endif
