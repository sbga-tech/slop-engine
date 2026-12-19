//========= Copyright Valve Corporation, All rights reserved. ============//
#ifndef HLIGHT_ENGINE_BRIDGE_H
#define HLIGHT_ENGINE_BRIDGE_H
#ifdef _WIN32
#pragma once
#endif

#include "hlight_bsp.h"
#include "materialsystem/imaterialsystemhlight_dx12.h"
#include "shaderapi/ishaderapi.h"
#include <array>
#include <memory>
#include <vector>

class IMaterialSystem;

namespace materialsystem_mod
{
class IMaterialSystemDX12Host;
}

namespace shaderapidx12
{
struct HlightNativeDomain
{
	uint64 mapGeneration = 0;
	char mapName[260] = {};
	uint32 faceLump = 0, lightingLump = 0;
	std::array<hlight::LumpIdentity, HEADER_LUMPS> identities = {};
	std::array<bool, HEADER_LUMPS> identityPresent = {};
	std::vector<HlightNativeFace> faces;
};

struct HlightNativePage
{
	ShaderAPITextureHandle_t handle = (ShaderAPITextureHandle_t)-1;
	uint32 width = 0, height = 0;
};

struct HlightNativeAtlas
{
	std::shared_ptr<const HlightNativeDomain> domain;
	uint64 layoutGeneration = 0;
	uint64 allocationGeneration = 0; // Owned page-table generation; zero identifies the stock profile.
	ShaderAPITextureHandle_t white[2] = { INVALID_SHADERAPI_TEXTURE_HANDLE, INVALID_SHADERAPI_TEXTURE_HANDLE };
	std::vector<HlightNativePage> pages;
	std::vector<HlightNativePlacement> placements; // indexed by exact native face ordinal
	std::vector<HlightNativeModelRange> models;
};

// What a validated maps/<name>.light asks of the map's own lumps while the engine loads them: the selected lights
// leave the HDR worldlights (they are drawn by the runtime shadow-mapped lights instead), and static props are lit
// from those worldlights rather than from the BSP's VHVs, which still contain the selected lights.
struct HlightSidecarPatch
{
	uint32 worldlightsCRC32 = 0;            // CRC of the effective worldlight lump, before any handoff
	std::vector<uint32> removedWorldlights; // sorted record indices
};

// All data is copied/owned. No engine surface, helper-buffer, vector, or overlay pointer
// crosses this boundary. Lifecycle notifications execute on the controlling thread after
// queued work drains. Dynamic publication executes on the actual native build thread.
class IHlightNativeSink
{
public:
	virtual ~IHlightNativeSink() = default;
	// Main thread, once per native map load at its first effective lump, long before the face domain exists. May only
	// start asynchronous preparation; it never rejects, admits or fails the map.
	virtual void OnNativeMapLoad( const char *mapName ) = 0;
	// Main thread, from the native lump loader, for LUMP_MAP_FLAGS and LUMP_WORLDLIGHTS_HDR of the loading map. Fills
	// the patch and returns true only when the map has a valid .light; may read and cache that file's manifest.
	virtual bool SidecarLumpPatch( const char *mapName, HlightSidecarPatch &out ) = 0;
	// Retain the live domain even for ordinary maps so a preview can adopt it later. The return value only
	// requests initial dynamic capture.
	virtual bool OnNativeDomain( std::shared_ptr<const HlightNativeDomain> domain ) = 0;
	// Main thread, inside the native transaction after OnNativeDomain and before the original R_LevelInit builds world
	// meshes from material vertex formats. Materials cached for this load were snapshotted before the domain existed.
	virtual void OnNativeLevelInit( IMaterialSystem *materials ) = 0;
	virtual void OnNativeAtlas( std::shared_ptr<const HlightNativeAtlas> atlas ) = 0;
	// Stage and commit a preview against the already live world. Failure has no effect on the current lighting.
	virtual bool ReloadLighting( std::shared_ptr<const HlightNativeAtlas> atlas, HlightSidecarPatch &patch,
	    char *error, int errorBytes ) = 0;
	// planeMask selects actual executed native planes. Each non-null span is packed RGB,
	// width*height triples, valid only during this call. mask==0 publishes whole-face zero.
	virtual void OnNativeDynamic( uint64 mapGeneration, uint32 faceOrdinal, uint32 planeMask,
	    uint32 width, uint32 height, const float *const rgb[4] ) = 0;
	// Retire associations after CPU queue drain; GPU resources retain fence ownership.
	virtual void OnNativeRetire( uint64 mapGeneration ) = 0;
	virtual void OnNativeResourceRelease( uint64 mapGeneration ) = 0;
	// Explicit error channel, including worker errors; never use the old Present latch.
	virtual void OnNativeFailure( const char *reason ) = 0;
};

namespace HlightEngineBridge
{
// Called by the renderer once its device and host exist, before the first map load. The engine reaches the renderer
// through the versioned material-system interface (imaterialsystemhlight_dx12.h) and finds nothing until then.
bool Initialize( IMaterialSystem *materials, materialsystem_mod::IMaterialSystemDX12Host *host, IHlightNativeSink *sink );
void Shutdown();
bool Supported();
const char *CompatibilityError();
// Pair around owned-client level shutdown BEFORE entity/leaf teardown. Nested native
// transactions preserve prior queue permission, ideal mode, and service-thread selection.
void BeginClientLevelShutdown();
void EndClientLevelShutdown();
// Resource readmission uses the same drain but retains native domain/atlas/dynamics.
bool BeginClientResourceReadmission();
void EndClientResourceReadmission();
} // namespace HlightEngineBridge
} // namespace shaderapidx12
#endif
