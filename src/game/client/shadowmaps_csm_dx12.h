// The sun's dynamic cascades as CS:GO 2019 builds them (csm_parallel_split.cpp, c_env_cascade_light.cpp): parallel
// split distances, one square per split fitted to its view slice and sized by the slice diagonal so turning never
// changes its texel size, a world-anchored two-texel snap, one depth range shared by every cascade, per-cascade depth
// bias and the radial fade, recomputed from the view every frame. L4D2 has no env_cascade_light: the sun comes from
// light_environment / the .light bake and r_csm_max_shadow_dist stands in for its maxshadowdistance. The depth targets,
// caches and charts stay with shadowmaps_dx12.cpp; the shader half is pbr_sun_shadow.hlsli.
#ifndef SHADOWMAPS_CSM_DX12_H
#define SHADOWMAPS_CSM_DX12_H
#ifdef _WIN32
#pragma once
#endif

#include "mathlib/vector.h"
#include "shaderapi/ishaderapidx12lighting.h"

// The receiver view's frustum and the sun. Corner k (0 left bottom, 1 right bottom, 2 left top, 3 right top) at
// camera-forward distance d is nearCorners[k] + rays[k] * ( d - zNear ).
struct ShadowCsmView_t
{
	Vector nearCorners[4], rays[4];
	float zNear, zFar;
	Vector travel, basisX, basisY;	// light to receiver, and the light-space axes of every sun chart
	int useful;						// core texels on a cascade side; the guard band lies outside the fitted square
};

struct ShadowCsmCascade_t
{
	Vector center;					// square center in the light-space plane through the world origin
	float halfExtent;				// half side of the fitted (core) square
	// Camera-forward distance below which no receiver samples it: the start of the slice before it, whose square edge
	// blends into it (the view's near plane for the nearest one). Every receiver its square holds past that may sample
	// it, not only its own slice.
	float sampledFrom;
	int split;						// CS:GO cascade index of its slice, which picks its depth bias
};

struct ShadowCsmFit_t
{
	int count;
	ShadowCsmCascade_t cascades[DX12_SHADOW_CSM_CASCADES];
	float depthLo, depthHi;			// shared range along the sun's travel
	float fadeStart, fadeEnd;		// eye distance over which the cascades hand over to the static sun map
};

// False when the view has no usable depth range; fit is then undefined.
bool ShadowMapsCSM_Fit( const ShadowCsmView_t &view, ShadowCsmFit_t &fit );
// Radial fade (cSunTravel.w, cSunBasisX.w) and per-cascade depth bias (cCascadeSplits, cCascadeBlend) of a main view.
void ShadowMapsCSM_WriteConstants( const ShadowCsmFit_t &fit, DX12LightingViewConstantsV1 &constants );
// The viewmodel chart's depth bias in every cascade entry (CS:GO's viewmodel cascade values).
void ShadowMapsCSM_WriteViewModelBias( DX12LightingViewConstantsV1 &constants );

#endif // SHADOWMAPS_CSM_DX12_H
