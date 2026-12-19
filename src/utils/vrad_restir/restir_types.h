//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Shared data model for VRAD ReSTIR. Every module (scene builder,
//          Vulkan backend, denoiser, ambient cubes, prop lighting, BSP output)
//          communicates exclusively through these types. GPU-visible structs
//          are std430 compatible: every member is 16-byte aligned, no vec3.
//
//=============================================================================//

#ifndef RESTIR_TYPES_H
#define RESTIR_TYPES_H
#pragma once

#include "mathlib/mathlib.h"
#include "mathlib/vector.h"
#include "mathlib/vector2d.h"
#include "mathlib/vector4d.h"
#include "mathlib/bumpvects.h"
#include "tier1/utlvector.h"
#include "tier1/utlstring.h"
#include "bspfile.h"
#include "shadowmap_bsp.h"

//-----------------------------------------------------------------------------
// The .light manifest stores SDK 2013's 88-byte worldlight. 2019's dworldlight_t added
// shadow_cast_offset, a disk-only field of the v21 worldlight record that no runtime light
// carries, so every runtime light is copied field by field into the manifest record.
//-----------------------------------------------------------------------------
inline void ReSTIR_WorldLightToDisk( ShadowMapWorldLight_t &out, const dworldlight_t &in )
{
	out.origin = in.origin;
	out.intensity = in.intensity;
	out.normal = in.normal;
	out.cluster = in.cluster;
	out.type = in.type;
	out.style = in.style;
	out.stopdot = in.stopdot;
	out.stopdot2 = in.stopdot2;
	out.exponent = in.exponent;
	out.radius = in.radius;
	out.constant_attn = in.constant_attn;
	out.linear_attn = in.linear_attn;
	out.quadratic_attn = in.quadratic_attn;
	out.flags = in.flags;
	out.texinfo = in.texinfo;
	out.owner = in.owner;
}

//-----------------------------------------------------------------------------
// Hit classification (identical bit layout to utils/vrad/vrad.h:300-302 so the
// exported semantics match VRAD; lower bits of TRACE_ID_STATICPROP hold the
// static-prop index).
//-----------------------------------------------------------------------------
#define RESTIR_TRACE_ID_SKY         0x01000000
#define RESTIR_TRACE_ID_OPAQUE      0x02000000
#define RESTIR_TRACE_ID_STATICPROP  0x04000000
#define RESTIR_TRACE_ID_PROP_MASK   0x00FFFFFF

//-----------------------------------------------------------------------------
// Triangle flags (ReSTIRGpuTriangle::flags)
//-----------------------------------------------------------------------------
#define RESTIR_TRI_NONOPAQUE   0x1  // alpha-tested: coverage lookup through material.coverageTexture
#define RESTIR_TRI_SKY         0x2  // sky face: hits terminate as "sky" for sky/sun lights
#define RESTIR_TRI_WORLDFACE   0x4  // lightmap gather surface: model-0 dface (not SURF_NOLIGHT) or displacement,
                                    // `face` set. Only geometry the ambient/indirect lightmap gather may hit, and
                                    // only from the front side (VRAD CLightSurface backface-culls, vraddetailprops.cpp:437).
#define RESTIR_TRI_STATICPROP  0x8
#define RESTIR_TRI_SHADOW      0x10 // occluder for lighting/visibility traversal (VRAD g_RtEnv contents:
                                    // MASK_OPAQUE brush-side windings, vrad_brush_cast_shadows entities, sky faces,
                                    // displacements, static props). World dfaces are NOT occluders (they duplicate
                                    // brush sides); they carry only RESTIR_TRI_WORLDFACE.
#define RESTIR_TRI_STATIC_SUN  0x20 // immutable occluder for the baked sun cap; excludes every brush entity

// Ray masks: a triangle is considered when (triangle.flags & mask) != 0.
#define RESTIR_RAY_MASK_ALL        0xFFFFFFFFu
#define RESTIR_RAY_MASK_SHADOW     RESTIR_TRI_SHADOW     // lighting, visibility, TestLine-equivalent probes
#define RESTIR_RAY_MASK_WORLDFACE  RESTIR_TRI_WORLDFACE  // lightmap gather (front faces only)
#define RESTIR_RAY_MASK_STATIC_SUN RESTIR_TRI_STATIC_SUN

// Point-query flags (ReSTIRGpuPointQuery::flags)
#define RESTIR_POINT_IGNORE_NORMALS  0x1  // ambient gather over the full sphere (STATIC_PROP_IGNORE_NORMALS)
#define RESTIR_POINT_NO_SELF_SHADOW  0x2  // skip triangles whose hitId == skipHitId for direct visibility
#define RESTIR_POINT_DETAIL_GATHER   0x4  // `indirect` uses the detail-prop full-sphere semantics (see ReSTIRGpuPointQuery)
#define RESTIR_POINT_EMITTERS_ONLY   0x8  // `direct` sums only RESTIR_LIGHT_MATERIAL lights; `indirect` is not gathered (0)

// Light flags (ReSTIRGpuLight::lightFlags)
#define RESTIR_LIGHT_MATERIAL        0x1  // emit_surface built from an emissive material (UnlitGeneric / $selfillum):
                                          // style 0, not exported to LUMP_WORLDLIGHTS, folded into leaf ambient cubes
#define RESTIR_LIGHT_RUNTIME_DIRECT  0x2  // Direct light has a runtime receiver term, provided by the manifest or a cookie
                                          // projector. The sun's direct term is left out of receiver RGB; a
                                          // point/spot light's direct term is left out inside its window and baked beyond it
                                          // (`cullRadius`, ShadowMap_RuntimeWindow). Every bounce keeps the full light.
#define RESTIR_LIGHT_FIXTURE         0x4  // point/spot inside a no-shadow static prop: `fixture` holds the housing box;
                                          // receivers inside it get no light from this light
#define RESTIR_LIGHT_UNSHADOWED      0x8  // RESTIR_LIGHT_RUNTIME_DIRECT point/spot without a shadow chart (CPU only)

//-----------------------------------------------------------------------------
// Options (parsed by vrad_restir.cpp, read-only everywhere else)
//-----------------------------------------------------------------------------
enum ReSTIRDenoiserMode   { RESTIR_DENOISER_OIDN = 0, RESTIR_DENOISER_NONE };
enum ReSTIRDenoiserQuality{ RESTIR_DENOISER_QUALITY_FAST = 0, RESTIR_DENOISER_QUALITY_BALANCED, RESTIR_DENOISER_QUALITY_HIGH };
enum ReSTIRDenoiserDevice { RESTIR_DENOISER_DEVICE_DEFAULT = 0, RESTIR_DENOISER_DEVICE_CPU, RESTIR_DENOISER_DEVICE_GPU };
enum ReSTIRPreset         { RESTIR_PRESET_DEFAULT = 0, RESTIR_PRESET_FAST, RESTIR_PRESET_FINAL };

struct ReSTIROptions
{
	CUtlString	mapPath;				// full path, ".bsp" appended. Every bake is HDR-only (g_bHDR is always true).
	bool		staticPropLighting;		// -StaticPropLighting
	bool		textureShadows;			// -TextureShadows
	float		smoothingThreshold;		// cos(-smooth deg); VRAD default cos(45deg); 1.0 disables Phong
	CUtlString	lightsFile;				// -lights <file>, empty = none
	float		lightmapScale;			// -restir_lightmapscale (1.0): multiplier on luxel size for brush faces, (0,1];
										// 0.5 = twice the luxel density per axis; faces are re-split to the 32-luxel limit
	bool		textureAlbedo;			// default on: bounce light picks up the base texture's per-texel colour (normalized
										// to the material's reflectivity); -restir_notexturealbedo restores VRAD's one colour per material
	float		emissiveScale;			// -restir_emissivescale (1.0): multiplier on material emission (UnlitGeneric, $selfillum);
										// 0 disables material emitters
	float		skyAmbientScale;		// -restir_skyambientscale (1.0): multiplier on the light_environment sky ambient
										// (_ambient/_ambientHDR x _AmbientScaleHDR) for every output; the 2D skybox match
										// (_skyscale_hdr) keeps using the unscaled ambient
	float		sunScale;				// -restir_sunscale (1.0): multiplier on the light_environment sun for every output (lightmaps,
										// .hlight, probes, props, runtime manifest); its sky ambient and the 2D skybox are unchanged
	bool		skyAmbientIbl;			// -restir_skyibl: an HDR skybox composited into ReSTIRScene::skyEnvironment is the
										// sky ambient radiance per direction (normalized to the ambient luminance, so the
										// sky ambient scale still applies); otherwise, or when the sky has no HDR faces, the
										// sky ambient is the uniform light_environment colour
	float		bounceScale;			// -restir_bouncescale (1.0): multiplier on every bounce surface's reflectivity (face
										// reflectivity and per-texel albedo), capped below 1 so the series still converges;
										// bounce order n gains up to bounceScale^n, so indirect light falls off more slowly
	bool		shadowMaps;				// -restir_shadowmaps: runtime lights + independently dense linear lightmaps and probes,
										// written only to <map>.light (the BSP is not touched); implies textureShadows and
	                                    // disables staticPropLighting; .hlight v7 + .hprobe v5 + rshd v7
	bool		preview;				// -restir_preview: no-GI bake of a .light for iterating on light classes; a flat ambient
										// term stands in for bounce light and the manifest carries hlight::kManifestPreview
	bool		editor = false;			// -restir_editor: replay the live GAME mounts and write only a .preview.light
	CUtlString	gameDir;				// absolute -game for the mounted editor bake
	bool		runtimeAll;				// -restir_runtime_all: every point and spot light is a runtime light (reference arm)
	float		runtimeCutoff;			// -restir_runtime_cutoff (1/32): a runtime light's cullRadius is the distance where its
										// peak radiance (manifest units) falls to this value
	CUtlString	lightDir;				// -restir_lightdir <dir>: where <map>.light goes (default: beside the input BSP)
	CUtlVector<CUtlString> cubemapMaterials;	// -restir_cubemap_materials: restrict automatic binding to these names
	CUtlVector<CUtlString> cubemapExclude;	// -restir_cubemap_exclude: leave these materials unbound
	int			highresDensity;			// -restir_hlight_density, independent intervals; shadowmap conversion only
	int ambientGridSpacing;             // base spacing, or the exact spacing for a uniform grid
	int ambientGridReach;
	int ambientGridBudgetMB; // packed asset ceiling
	int ambientGridAdaptive;
	int ambientGridMin, ambientGridMax; // powers-of-two ratio, at most four levels
	float ambientGridError;
	int ambientGridSamples;             // -restir_ambientgrid_samples (1024; fast 256, final 4096)

	// Quality knobs. -fast / -final set all of them at once (see ApplyPreset in vrad_restir.cpp);
	// an explicit -restir_* value always wins over the preset, whatever the argument order.
	ReSTIRPreset preset;				// -fast / -final (default)
	int			iterations;				// -restir_iterations (128; fast 32, final 512): transport iterations; bounce light is
										// fed back from previous iterations' irradiance, so this also bounds bounce depth
	int			candidates;				// -restir_candidates (8; fast 4, final 16): per sample per iteration, hemisphere rays
										// (sky ambient + bounce) and emit_surface light samples; the sun adds one sample
	int			maxBounces;				// -restir_maxbounces (-1 = unlimited: bounce depth grows with the iterations); 0 disables
										// indirect light; N > 0 runs N + 1 bounce generations so light bounces at most N times
	int			seed;					// -restir_seed (1)
	int			gpuIndex;				// -restir_gpu, -1 = first discrete GPU
	int			vramBudgetMB;			// -restir_vram_budget (0 = queried Vulkan budget)
	int			pushConstantLimit;		// -restir_push_constant_limit (0 = device limit)
	bool		forceComputeBvh;		// -restir_force_compute_bvh
	bool		probeEnabled;			// -restir_probe x y z nx ny nz (diagnostic: prints LightPoints at that point)
	float		probe[6];

	ReSTIRDenoiserMode		denoiser;			// -restir_denoiser (oidn)
	ReSTIRDenoiserQuality	denoiserQuality;	// -restir_denoiser_quality (balanced; fast fast, final high)
	ReSTIRDenoiserDevice denoiserDevice;        // -restir_denoiser_device (default)

	ReSTIROptions()
	    : staticPropLighting( false ), textureShadows( false ), smoothingThreshold( 0.7071067f ), lightmapScale( 1.0f ), textureAlbedo( true ), emissiveScale( 1.0f ), skyAmbientScale( 1.0f ), sunScale( 1.0f ), skyAmbientIbl( false ), bounceScale( 1.0f ), shadowMaps( false ), preview( false ), runtimeAll( false ), runtimeCutoff( 1.0f / 32.0f ), highresDensity( 4 ), ambientGridSpacing( 28 ), ambientGridReach( 512 ), ambientGridBudgetMB( 128 ), ambientGridAdaptive( 1 ), ambientGridMin( 0 ), ambientGridMax( 0 ), ambientGridError( 0.08f ), ambientGridSamples( 1024 ), preset( RESTIR_PRESET_DEFAULT ), iterations( 128 ), candidates( 8 ), maxBounces( -1 ), seed( 1 ), gpuIndex( -1 ), vramBudgetMB( 0 ), pushConstantLimit( 0 ), forceComputeBvh( false ), probeEnabled( false ), denoiser( RESTIR_DENOISER_OIDN ), denoiserQuality( RESTIR_DENOISER_QUALITY_BALANCED ), denoiserDevice( RESTIR_DENOISER_DEVICE_DEFAULT ) {}
};

//-----------------------------------------------------------------------------
// GPU geometry
//-----------------------------------------------------------------------------
struct ReSTIRGpuTriangle				// 80 bytes
{
	float		v0[4];					// xyz = position, w = uv0.x
	float		v1[4];					// xyz = position, w = uv0.y
	float		v2[4];					// xyz = position, w = uv1.x
	float		uv[4];					// uv1.y, uv2.x, uv2.y, pad.
										// RESTIR_TRI_NONOPAQUE: material texture uv (coverage lookup, repeat).
										// Displacement triangles (face has RESTIR_FACE_DISP): the displacement UV in [0,1]
										// per vertex (VRAD CLightSurface DispUV): luxel coord s = u*(luxelW-1), t = v*(luxelH-1).
										// Displacement triangles are therefore never NONOPAQUE (alpha-tested displacement
										// materials shadow as opaque; documented limitation).
	unsigned int hitId;					// RESTIR_TRACE_ID_* (| prop index)
	unsigned int material;				// index into ReSTIRScene::materials
	unsigned int flags;					// RESTIR_TRI_*
	int			face;					// dface index for world faces / displacement faces, -1 otherwise
};

struct ReSTIRGpuMaterial				// 48 bytes
{
	float		reflectivity[4];		// xyz = dtexdata_t::reflectivity (or prop material average), w unused
	float		albedoScale[4];			// xyz = reflectivity / mean linear albedo of albedoTexture, so that
										// albedoScale * linear(albedo(uv)) averages to reflectivity over the texture;
										// w unused. Zero when albedoTexture < 0.
	int			coverageTexture;		// index into ReSTIRScene::textures (R8), -1 = opaque
	int			albedoTexture;			// index into ReSTIRScene::textures (RGBA8, gamma space), -1 = use reflectivity
	int			textureWidth;			// dtexdata_t width/height: brush texture UV = texel coord / size
	int			textureHeight;
};

// Textures sampled on the GPU. channels == 1: R8 coverage for an alpha-tested
// material (-TextureShadows), texel >= 128 is opaque. channels == 4: RGBA8 gamma-space
// colour: the base texture for per-texel bounce albedo, or the emission of an emissive
// material (rgb = (linear emission factor)^(1/2.2), see ReSTIRGpuLight::emissionTexture).
// Row-major, origin top-left, no mips, repeat addressing.
struct ReSTIRSceneTexture
{
	int							width;
	int							height;
	int							channels;
	CUtlVector<unsigned char>	texels;
};

//-----------------------------------------------------------------------------
// GPU lights. One entry per VRAD directlight_t equivalent. Semantics follow
// utils/vrad/lightmap.cpp GatherSampleLight per emittype_t.
//
// emit_surface (texlight faces, I3, and emissive materials): the emitter is the range
// [firstTri, firstTri+numTris) of ReSTIRScene::emitterTriangles. Every emitter triangle is
// stored front-facing (emission leaves along normalize(cross(v1-v0, v2-v0))) and carries
// the inclusive cumulative selection probability of its range in uv.w (last == 1).
// A point x on triangle i is sampled with pdf (cdf_i - cdf_{i-1}) / area_i (cdf_{-1} = 0; area sampling inside the triangle).
// `intensity.rgb` is the emission per unit world area; for texlights VRAD's patch intensity
// (baselight * lightscale * scale[0]*scale[1] / basearea * DIRECT_SCALE). With
// emissionTexture >= 0 it is multiplied per texel by pow(texel.rgb, 2.2) at the triangle UV of x.
// A sample contributes
//     E(x) * max(dot(n_tri, -w), 0) * max(dot(n_recv, w), 0) / d^2 / pdf(x)
// which reproduces VRAD's per-patch (dot * dot2 / dist^2 * intensity) sum.
// `origin.xyz` is the emitter centroid (origin.w stays 0: no radius cutoff), `normal.xyz` the
// area-weighted mean normal (host-side only), `intensity.w` the emitted power bound
// sum_i(area_i * mean luminance of E over triangle i) and `attenuation.x` the bounding-sphere
// radius around origin; RESTIR_LIGHT_MATERIAL lights use the last two to skip negligible
// emitters in exhaustive point lighting. Other attenuation/fade fields are zero.
//
// emit_point / emit_spotlight / emit_quakelight: `origin`, `intensity`,
// attenuation and cone fields exactly as dworldlight_t (VRAD scale, before the
// 1/255 export scale). `fade` carries directlight_t::m_flStartFadeDistance,
// m_flEndFadeDistance, m_flCapDist (-1 end = unset).
//
// emit_skylight: `normal` is the light's TRAVEL direction exactly as VRAD/dworldlight_t store it
// (lightmap.cpp:1686 `dot = -(n . normal)`, :1711 ray towards the sky = -normal); `sunSpreadAngle` in
// degrees; visible when the ray along -normal hits a RESTIR_TRI_SKY triangle.
//
// emit_skyambient: `intensity` is the sky ambient radiance seen by rays that
// reach a RESTIR_TRI_SKY triangle; sampled as a hemispherical light.
//-----------------------------------------------------------------------------
struct ReSTIRGpuLight					// 128 bytes
{
	float		origin[4];				// xyz, w = radius (0 = unlimited)
	float		intensity[4];			// rgb, w = emit_surface power bound (see above)
	float		normal[4];				// xyz, w = stopdot (cos inner cone)
	float		attenuation[4];			// constant, linear, quadratic, exponent; emit_surface: x = bounding radius
	float		fade[4];				// startFade, endFade, capDist, stopdot2 (cos outer cone)
	int			type;					// emittype_t
	int			style;					// light style (0 = none)
	int			firstTri;				// emit_surface only: ReSTIRScene::emitterTriangles
	int			numTris;				// emit_surface only
	float		sunSpreadAngle;			// emit_skylight only, degrees (transport value; the shadow resolver never rewrites it)
	int			styleSlot;				// index into ReSTIRScene::sceneStyles (0 == style 0)
	int			emissionTexture;		// emit_surface: index into ReSTIRScene::textures (RGBA8 gamma), -1 = uniform intensity
	int			lightFlags;				// RESTIR_LIGHT_*
	int			sourceEntity;			// BSP entity ordinal or sidecar-only light ordinal; -1 means none.
										// Set before insertion into ReSTIRScene::lights; whole records travel through FinishActiveLightOrder
	int			fixture[3];				// RESTIR_LIGHT_FIXTURE: housing box x/y/z, each int16 min (low) / max (high) offset
										// from origin in 1/8 units (ReSTIRLightFixture); receivers inside get no light
	float		cullRadius;				// runtime point/spot window; FLT_MAX for cookie-projector bounce sources
	int			pad[3];
};
COMPILE_TIME_ASSERT( sizeof( ReSTIRGpuLight ) == 144 );

struct ReSTIRGpuEmitterTriangle		// 64 bytes. Front-facing emitter triangle (see ReSTIRGpuLight emit_surface)
{
	float		v0[4];					// xyz = position, w = uv0.x
	float		v1[4];					// xyz = position, w = uv0.y
	float		v2[4];					// xyz = position, w = uv1.x
	float		uv[4];					// uv1.y, uv2.x, uv2.y, w = inclusive cumulative selection probability in the light's range
};

//-----------------------------------------------------------------------------
// Lit faces, samples and luxels (I11/I12).
//
// Indexing contract (used by backend, denoiser, ambient, output):
//   face f (index into ReSTIRScene::faces, NOT a dface index):
//     samples          [f.firstSample, +f.numSamples)      -> ReSTIRScene::samples
//     luxels           [f.firstLuxel,  +f.luxelW*f.luxelH)  -> ReSTIRScene::luxels, luxel = s + t*luxelW
//     neighbors        [f.firstNeighbor, +f.numNeighbors)   -> ReSTIRScene::faceNeighbors (face indices)
//     output radiance  f.firstOutput + (slot*f.numChannels + channel)*numLuxels + luxel
//                      slot in [0, f.numStyles), channel in [0, f.numChannels)
//   Luxel-space <-> world (VRAD lightinfo_t):
//     world = luxelOrigin + (s + lmMins[0]) * luxelToWorld[0] + (t + lmMins[1]) * luxelToWorld[1]
//     s     = dot(world - luxelOrigin, worldToLuxel[0]) - lmMins[0]   (same for t)
//-----------------------------------------------------------------------------
#define RESTIR_FACE_BUMPED  0x1		// SURF_BUMPLIGHT: numChannels == NUM_BUMP_VECTS+1
#define RESTIR_FACE_DISP    0x2		// displacement face
#define RESTIR_FACE_SKY     0x4		// not lit (kept for completeness; such faces are never in `faces`)
// Full-source transport retains selected runtime-only styles for ambient/detail gathers.
// Native and high-resolution receiver outputs still have MAXLIGHTMAPS slots.
#define RESTIR_MAX_FACE_STYLES 64

struct ReSTIRGpuFace					// 464 bytes; mirrored by restir_layout.glsl
{
	float		luxelOrigin[4];
	float		luxelToWorld[2][4];
	float		worldToLuxel[2][4];
	float		faceNormal[4];			// plane normal (facing corrected)
	float		reflectivity[4];		// xyz = dtexdata_t::reflectivity; w = RESTIR_FACE_DISP only: VRAD displacement
										// radial radius squared (vraddisps.cpp BuildLuxelRadial: min(2.2*sqrt(2)/luxelsPerUnit,512)^2),
										// the reconstruction gathers disp samples by WORLD distance <= sqrt(w); 0 for brush faces
	float		textureS[4];			// texinfo textureVecsTexelsPerWorldUnits[0]: xyz bump basis (VRAD GetBumpNormals,
										// lightmap.cpp:2473), NOT the lightmap vectors (those are luxelToWorld/worldToLuxel);
										// w = texel offset [3], so texture u = (dot(p, xyz) + w) / material.textureWidth
	float		textureT[4];			// texinfo textureVecsTexelsPerWorldUnits[1], same layout
	int			lmMins[2];				// dface_t::m_LightmapTextureMinsInLuxels
	int			luxelW, luxelH;			// m_LightmapTextureSizeInLuxels + 1
	int			firstSample, numSamples;
	int			firstLuxel, firstOutput;
	int			firstNeighbor, numNeighbors;
	int			numChannels;			// 1 or NUM_BUMP_VECTS+1
	int			numStyles;				// full-source slots; enhanced up to RESTIR_MAX_FACE_STYLES, ordinary up to MAXLIGHTMAPS
	int			styles[RESTIR_MAX_FACE_STYLES]; // style id per slot, 255 = unused; slot 0 is always style 0
	int			dface;					// index into g_pFaces (selected mode's face array)
	int			material;				// index into ReSTIRScene::materials
	int			flags;					// RESTIR_FACE_*
	int			firstReservoir;			// backend-private, scene builder leaves 0
};
COMPILE_TIME_ASSERT( sizeof( ReSTIRGpuFace ) == 464 );

struct ReSTIRGpuSample					// 112 bytes. One VRAD sample_t (BuildFacesamples / BuildDispSamples)
{
	float		position[4];			// xyz = world position (balance point), w = world area.
										// Stored exactly as VRAD stores sample_t::pos: brush faces on the plane; displacement
										// samples already pushed 1.0 along the disp vertex normal (CVRADDispColl). VRAD then
										// pushes EVERY sample (brush and disp) by the face plane normal * 1.0 before direct
										// lighting (lightmap.cpp:2445-2451 ComputeIlluminationPointAndNormalsSSE).
										// Shaders: direct-lighting origin = position + faces[face].faceNormal, always.
	float		normal[4];				// xyz = Phong-smoothed normal (I12), w unused
	float		bump[NUM_BUMP_VECTS][4];// bump normals (GetBumpNormals of `normal`), valid when face is RESTIR_FACE_BUMPED
	float		lmCoord[4];				// brush faces: sample_t::coord.xy, sample_t::mins.xy (luxel space).
										// disp faces: xy = displacement UV in [0,1] (zw unused): VRAD disp reconstruction
										// (CVRadDispMgr::BuildLuxelRadial/SampleRadial) is by world distance, not cells.
	float		lmMaxs[4];				// brush faces: sample_t::maxs.xy, pad, pad; disp faces unused
	int			face;					// index into ReSTIRScene::faces
	int			s, t;					// integer cell (sample_t::s/t)
	int			pad;
};

struct ReSTIRGpuLuxel					// 32 bytes. One grid point of the (w)x(h) luxel grid
{
	float		position[4];			// xyz = world position (VRAD facelight_t::luxel), w unused
	float		normal[4];				// xyz = smoothed normal (facelight_t::luxelNormals), w unused
};

//-----------------------------------------------------------------------------
// Host-side scene (built once by CReSTIRSceneBuilder, uploaded once by the backend)
//-----------------------------------------------------------------------------
#define RESTIR_FIXTURE_MARGIN 8.0f
#define RESTIR_FIXTURE_MAX_EXTENT 64.0f	// larger props (facades, skybox geometry) are never a light's fixture
struct ReSTIRLightFixture
{
	Vector mins, maxs;
	bool Contains( const Vector &point ) const
	{
		return point.x >= mins.x && point.x <= maxs.x && point.y >= mins.y && point.y <= maxs.y &&
			point.z >= mins.z && point.z <= maxs.z;
	}
};

struct ReSTIRScene
{
	// Geometry
	CUtlVector<ReSTIRGpuTriangle>		triangles;
	CUtlVector<ReSTIRGpuMaterial>		materials;
	CUtlVector<ReSTIRSceneTexture>		textures;
	Vector								worldMins, worldMaxs;

	// Lights
	CUtlVector<ReSTIRGpuLight>			lights;			// GPU evaluation set
	CUtlVector<ReSTIRGpuEmitterTriangle> emitterTriangles; // emit_surface geometry, referenced by lights[].firstTri/numTris
	CUtlVector<int>						styleLights;	// lights per scene style slot s other than the sun and sky ambient, in this same array:
														// [styleLights[2s], styleLights[2s+1]) point/spot/light_directional light indices,
														// [styleLights[2s+1], styleLights[2s+2]) emit_surface light indices;
														// the first 2*sceneStyles.Count()+1 entries are those offsets
	CUtlVector<dworldlight_t>			exportLights;	// LUMP_WORLDLIGHTS entries (I2/I3/I13), flags = 0; same order as `lights` for
														// point/spot/sky lights; surface emitters expand to one entry per fixed-chop patch.
														// RESTIR_LIGHT_MATERIAL lights are never exported (they follow every exported light).
	CUtlVector<int>						exportLightToGpuLight; // parallel to exportLights: index into `lights` (ambient-cube flagging)
	CUtlVector<int>						sceneStyles;	// distinct light styles present, sceneStyles[0] == 0 always
	int									skyAmbientLight;// index into `lights` of the emit_skyambient entry, -1 if none
	int									skyLight;		// index into `lights` of the sampled sun: the runtime sun (SelectRuntimeSun), else the
														// first light_environment's sun; -1 if none. Other emit_skylights are exact styleLights
	CUtlVector<Vector4D>				skyEnvironment;	// -restir_skyibl: RESTIR_SKY_ENV_WIDTH x RESTIR_SKY_ENV_HEIGHT equirect (row 0 at the
														// zenith, u = 0 at -x going through +y), rgb sky ambient radiance in the
														// emit_skyambient intensity's units; empty = uniform intensity
	uint64								bakedStyleMask;	// styles 0..63 that carry a baked (not runtime) light; for the dropped-style log

	// Lightmapped faces
	CUtlVector<ReSTIRGpuFace>			faces;
	CUtlVector<int>						dfaceToFace;	// numfaces entries, -1 for faces without lightmaps
	CUtlVector<ReSTIRGpuSample>			samples;
	CUtlVector<ReSTIRGpuLuxel>			luxels;
	CUtlVector<Vector4D>				sunVisibilityOrigins; // runtime sun only; one per geometric luxel, indexed
														// firstLuxel+s+t*luxelW. xyz is the final ray origin, w=1 valid / 0 blocked.
														// Brush: interior grid point, else nearest in-face sample cell balance point;
														// + face-normal push. Disp keeps its geometry push.
	CUtlVector<int>						faceNeighbors;
	int									numOutputValues;// total radiance entries (sum over faces of numStyles*numChannels*numLuxels)

	// Faces reached by more than MAXLIGHTMAPS unshadowed source styles need GPU
	// visibility resolution. Resolution only shrinks the allocated output layout.
	CUtlVector<int>						styleOverflowFaces;		// index into `faces`
	CUtlVector<int>						styleCandidateFirst;	// parallel: first entry in styleCandidateLights
	CUtlVector<int>						styleCandidateCount;	// parallel: entry count
	CUtlVector<int>						styleCandidateLights;	// light indices in VRAD encounter (light) order

	// Per-face encode-time data (host only)
	CUtlVector<Vector>					faceMinLight;	// per `faces` entry: _minlight (radial.cpp:676)

	// Runtime lights (options.shadowMaps; public/hlight_bsp.h manifest v7). Resolved once by the scene builder after
	// FinishActiveLightOrder, before any GPU dispatch.
	float								shadowSunAngularRadius;	// degrees; the runtime sun's authored SunSpreadAngle (the last
														// authored light_environment one for that sun), else 0.27
	CUtlVector<ShadowMapLightDiskV7>	shadowLights;	// the manifest's light list: the runtime sun FIRST (if any), then the runtime
														// point/spot lights in exportLights order; `light` is the complete exportLights
														// record (flags = 0), with resolved shadowSourceRadius / shadowSunAngularRadius,
														// cullRadius, SHADOWMAP_LIGHT_* flags and sourceEntity provenance.
	int									bakedLocalLights;	// point/spot lights that are not runtime lights
	bool								hasCookieProjectors; // direct is supplied at runtime, outside shadowLights
	int									styleDropFaces, styleDropRuntime, styleDropBaked;	// faces that could not hold every style
														// reaching them, and the (face, style) pairs dropped: styles of runtime lights
														// only (their remainder and bounce plane) and styles with a baked light
	bool HasRuntimeSun() const
	{
		return shadowLights.Count() && shadowLights[0].light.type == emit_skylight;
	}
	bool HasReceiverSplit() const
	{
		return hasCookieProjectors || shadowLights.Count() != 0;
	}

	ReSTIRScene() : worldMins( 0, 0, 0 ), worldMaxs( 0, 0, 0 ), skyAmbientLight( -1 ), skyLight( -1 ), bakedStyleMask( 0 ),
		numOutputValues( 0 ), shadowSunAngularRadius( SHADOWMAP_DEFAULT_SUN_ANGULAR_RADIUS ), bakedLocalLights( 0 ),
		hasCookieProjectors( false ),
		styleDropFaces( 0 ), styleDropRuntime( 0 ), styleDropBaked( 0 ) {}
};

//-----------------------------------------------------------------------------
// Lightmap bake result (backend -> denoiser -> ambient/output)
//-----------------------------------------------------------------------------
struct ReSTIRLightmapResult
{
	CUtlVector<Vector>			radiance;		// ReSTIRScene::numOutputValues entries, linear RGB (VRAD light scale), indexed per ReSTIRGpuFace.
												// Receiver RGB: with runtime lights it omits the runtime sun's direct term and the
												// windowed direct term of runtime point/spot lights; otherwise identical to the full
												// transport. EncodeLightmaps and the .hlight capture write this.
	CUtlVector<Vector>			sourceRadiance;	// full-transport RGB (same indexing) when the split is active, else EMPTY: UploadFinalLightmap
												// consumes sourceRadiance when non-empty, otherwise `radiance`. Bounce gathers read full transport.
	CUtlVector<unsigned char>	luxelValid;		// ReSTIRScene::luxels.Count() entries; 0 = no sample reaches the luxel (SampleRadial false,
												// VRAD bRed2Black black), 1 = direct cell coverage, 2 = brush luxel covered only by the
												// AddBouncedToRadial kernel fallback (excluded from the face median like baseSampleOk == false)
	CUtlVector<float>			sunVisibility;	// EMPTY without a runtime sun, else one finite [0,1] scalar per
												// geometric luxel (firstLuxel+s+t*luxelW). Closest-sky ray fraction only:
												// independent of RGB, cosine, intensity, styles, bumps and denoising.
};

//-----------------------------------------------------------------------------
// Generic GPU services used by ambient cubes and prop lighting
//-----------------------------------------------------------------------------
struct ReSTIRGpuRay						// 32 bytes
{
	float		origin[4];				// xyz, w = tMin
	float		direction[4];			// xyz (need not be normalized), w = tMax (fraction space: hit.t in [0,tMax])
};

struct ReSTIRGpuHit						// 32 bytes
{
	float		t;						// parametric hit distance along direction, < 0 = miss
	unsigned int hitId;					// triangle hitId
	int			triangle;				// index into ReSTIRScene::triangles, -1 = miss
	int			face;					// triangle.face
	float		normal[4];				// UNFLIPPED geometric normal from triangle winding (v1-v0)x(v2-v0), normalized; w unused.
										// Callers test orientation themselves (dot(direction, normal) > 0 == back face hit).
};

// Ambient gather at a point: 162 g_anorms rays, lightmap x reflectivity or sky at each hit,
// cosine-weighted into the six g_BoxDirections (I6, leaf_ambient_lighting.cpp:139-180 and
// vraddetailprops.cpp:579-617). Results are per scene style: result index = query*numStyles + styleSlot.
struct ReSTIRGpuAmbientQuery			// 16 bytes
{
	float		position[4];
};

struct ReSTIRGpuAmbientResult			// 96 bytes
{
	float		box[6][4];				// g_BoxDirections order (+x,-x,+y,-y,+z,-z)
};

// Dense SH-L2 ambient probe (hprobe_bsp.h): irradiance coefficients e_k, k = 0..8 in hprobe_bsp.h order, rgb in the engine's
// linear cube units (a uniform environment gives E == cube side). One result per query (style 0 only).
struct ReSTIRGpuProbeResult				// 144 bytes
{
	float		coeff[9][4];			// w unused
};
COMPILE_TIME_ASSERT( sizeof( ReSTIRGpuProbeResult ) == 144 );

// Point lighting for prop vertices/texels. Results per scene style: index = query*numStyles + styleSlot.
//
// `direct` = sum over every GPU light of VRAD GatherSampleLight's falloff*dot*intensity with visibility
// (exhaustive for point/spot/sky lights; fixed stratified sampling for surface emitters; deterministic;
// visibility rays use RESTIR_RAY_MASK_SHADOW and honor RESTIR_POINT_NO_SELF_SHADOW/skipHitId).
//
// `indirect` has two semantics selected by RESTIR_POINT_DETAIL_GATHER:
//  - default (static props, vradstaticprops.cpp ComputeIndirectLightingAtPoint with force_fast=true,
//    vraddetailprops.cpp:658-750): NUMVERTEXNORMALS/4 = 40 directions from mathlib `DirectionalSampler_t`
//    (Halton bases 2 and 3, fresh sampler per query, mathlib/halton.h), dot = normal.dir (or 0.7071/2 with
//    RESTIR_POINT_IGNORE_NORMALS), skip dot <= EQUAL_EPSILON, totalDot += dot; hit a RESTIR_TRI_WORLDFACE
//    front face: skip sky faces and faces with lightofs < 0; color = style-0 lightmap luxel at the hit (or the
//    face average when VRAD has no luxel) * reflectivity * 1/(1 + (hitDistance/128)^2); sum, then / totalDot.
//    Only the style-0 result is meaningful (other styles 0).
//  - RESTIR_POINT_DETAIL_GATHER (detail props, vraddetailprops.cpp:622-652 ComputeAmbientLightingAtPoint):
//    all 162 g_anorms directions over the full sphere, no cosine weight, each via CalcRayAmbientLighting
//    (:579-617: lightmap point sample blended with the face average by distance 20..40, * reflectivity,
//    per style; sky faces add the sky ambient light to style 0); result = sum * 255/162 per style.
//    The normal is ignored.
struct ReSTIRGpuPointQuery				// 32 bytes
{
	float		position[4];			// xyz, w unused
	float		normal[4];				// xyz, w unused
	unsigned int flags;					// RESTIR_POINT_*
	unsigned int skipHitId;				// with RESTIR_POINT_NO_SELF_SHADOW
	int			pad[2];
};

struct ReSTIRGpuPointResult				// 32 bytes
{
	float		direct[4];				// rgb direct light for this style
	float		indirect[4];			// rgb gathered lightmap/sky light for this style
};

//-----------------------------------------------------------------------------
// Backend identification / timings (reported by vrad_restir.cpp)
//-----------------------------------------------------------------------------
enum ReSTIRBackendKind { RESTIR_BACKEND_HARDWARE_RT = 0, RESTIR_BACKEND_COMPUTE_BVH };

struct ReSTIRDeviceInfo
{
	CUtlString			deviceName;
	unsigned int		vendorId;
	unsigned int		driverVersion;
	unsigned int		apiVersion;
	ReSTIRBackendKind	backend;
	bool				luidValid;
	unsigned char		luid[8];
	unsigned char		uuid[16];
};

struct ReSTIRGpuTimings
{
	double		sceneBuildMs;
	double		directMs;
	double		transportMs;
	double		reconstructionMs;
	double		compactionMs;
	double		ambientMs;
	double		propMs;
};

#endif // RESTIR_TYPES_H
