// Direct engine-side calls into the material system's high-resolution lightmap bridge (plan §5.5). These replace the
// closed engine's entry hooks: each helper reports what the engine loaded or is about to rebuild, and leaves the
// engine's own path untouched whenever no renderer provides the interface.
#ifndef HLIGHT_ENGINE_H
#define HLIGHT_ENGINE_H
#ifdef _WIN32
#pragma once
#endif

class IMaterialSystemHlightDX12;
struct dworldlight_t;
struct model_t;
struct msurface2_t;
struct worldbrushdata_t;
typedef msurface2_t *SurfaceHandle_t;

namespace hlight_engine
{
// The renderer's versioned material-system interface, or null when this build has none (shaderapiempty, dedicated).
IMaterialSystemHlightDX12 *Interface();

// CMapLoadHelper: the map's first effective lump announces the load; every lump records its effective identity.
void NoteLump( const char *mapName, int lump, int version, const void *data, int bytes );

// Mod_LoadWorldlights: whether the worldlight array came from the HDR lump. Once the renderer accepts the map
// (LevelInitExit), the selected lights leave that array and static props stop using the BSP's baked VHVs.
void NoteWorldlights( bool isHDR );

// End of Mod_LoadFaces, from the brush the face lump was written into.
void FacesLoaded( const char *mapName, const worldbrushdata_t *brush, int faceLump, int lightingLump );

// R_LevelInit entry and exit: the domain must exist before world meshes are built, the lightmap pages after. Static
// prop lighting (CL_FullyConnected) and the light cache come after the exit.
void LevelInitEnter();
void LevelInitExit();

// R_LoadWorldGeometry entry and exit. The entry answers whether overlay coordinates were captured for the exit.
bool GeometryEnter();
void GeometryExit( bool captured );

// R_BuildLightMapGuts around the face's dynamic light pass.
bool BeginDynamicFace( SurfaceHandle_t surfID, bool needsLightmap, bool needsBumpmap );
// Top of every native per-light accumulation of that face; parentFace owns the lightmap the light lands on.
void DynamicLightApplied( int parentFace );
void EndDynamicFace( bool began );

// CModelLoader::UnloadModel for a brush model.
void UnloadModel( const model_t *model );

// Material system release and restore callbacks, registered after the engine's own pair.
void ReleaseResources( int nChangeFlags );
void RestoreResources( int nChangeFlags );

// A live worldlight replacement invalidates both cache entries and lighting interpolated by model instances.
void InvalidateWorldLightCaches();
void InvalidateStudioWorldLighting( bool bakedPropModeChanged, bool propStreamsChanged );
} // namespace hlight_engine

#endif
