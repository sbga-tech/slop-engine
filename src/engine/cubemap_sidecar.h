// The cubemap sidecar (plan §5.5): buildcubemaps writes a map's cubemaps into its loose maps/<map>.light instead of the
// read-only retail BSP, and a client world load serves them, with the baker's cubemap binding, from there. The format
// and its rules are the previous port's; see cubemap_sidecar.cpp.
#ifndef CUBEMAP_SIDECAR_H
#define CUBEMAP_SIDECAR_H
#ifdef _WIN32
#pragma once
#endif

#include "filesystem.h"
#include "tier1/utlvector.h"

namespace cubemap_sidecar
{
// buildcubemaps, one bounce on the main thread: BeginPack, then PackFile/PackBuffer for every cubemap VTF (RejectPack
// for one the bounce could not produce), then WritePack. In place of CS:GO's bsppack, which rewrote the BSP, the VTFs
// replace the cubemaps in the pak of the map's sidecar. BeginPack fails, with a console line, when the map has no
// valid sidecar; any rejected input makes WritePack leave the sidecar untouched.
bool BeginPack( const char *pMapPath, bool bHDR );
void PackFile( const char *pName, const char *pFullPath );
void PackBuffer( const char *pName, const void *pData, int nBytes );
void RejectPack( const char *pReason, const char *pName );
bool WritePack();

// A lump of the sidecar's cubemap binding that replaces the BSP's: where its bytes lie in the .light.
struct BoundLump
{
	int id, version, offset, bytes;
};

// Map_LoadModel, client main thread, with the map's BSP open as hMap: starts serving the map's sidecar cubemaps to the
// material system and returns the lumps of its cubemap binding when the binding still matches this BSP. externalLumps
// marks the lumps an external .lmp file replaces; the binding is refused when one of them is involved. What a world
// load serves stays until the next one: materials of an unloaded world still reload (a material config change during
// a level change), and a reload of the same map finds them already in the material system.
void LoadWorld( const char *pMapPath, FileHandle_t hMap, const bool *externalLumps, CUtlVector<BoundLump> &bound,
	char *pLightPath, int nLightPathBytes );
} // namespace cubemap_sidecar

#endif
