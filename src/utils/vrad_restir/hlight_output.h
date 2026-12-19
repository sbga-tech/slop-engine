//========= Copyright Valve Corporation, All rights reserved. ============//
#ifndef RESTIR_HLIGHT_OUTPUT_H
#define RESTIR_HLIGHT_OUTPUT_H
#pragma once
#include "restir_types.h"
#include "hlight_bsp.h"

struct ReSTIRDirectionalIdentity
{
    int entityIndex;
    int style;
    Vector origin, normal, intensity;
};
ReSTIRDirectionalIdentity ReSTIR_ReadDirectionalIdentity( int entityIndex );
class CUtlBuffer;
// Called before native RGBExp style pruning. Callback applies the ordinary
// encode-time minlight/macro treatment without native RGBExp/gamma conversion.
typedef Vector (*ReSTIRHighresColorFn)(void *, int, int, int, const Vector &);
bool ReSTIR_CaptureHighres(const ReSTIROptions &, const ReSTIRScene &, const ReSTIRLightmapResult &,
    ReSTIRHighresColorFn, void *);
class CReSTIRVulkanDevice;
// Dense SH-L2 ambient probe grid, written as the .hprobe member paired to the .hlight. No-op without
// -restir_shadowmaps. Runs after the leaf ambient stage and UploadFinalLightmap.
bool ReSTIR_CaptureAmbientProbes(const ReSTIROptions &, const ReSTIRScene &, CReSTIRVulkanDevice &);
// Bake-time fake-beam replacement: scores every point_spotlight/beam_spotlight against the runtime light_spots
// (traced beam-volume overlap, switchability, colour) and stores the .hspot records. Runs after ReSTIR_CaptureHighres.
bool ReSTIR_CaptureSpotlightPairs(const ReSTIROptions &, const ReSTIRScene &, CReSTIRVulkanDevice &);
// Enhanced bake output: write the lighting assets, runtime manifest and any editor snapshot to <map>.light.
bool ReSTIR_WriteLightSidecar( const ReSTIROptions &, const CUtlBuffer &overrideText,
    const CUtlVector<ReSTIRDirectionalIdentity> &editedDirectionals );
#endif
