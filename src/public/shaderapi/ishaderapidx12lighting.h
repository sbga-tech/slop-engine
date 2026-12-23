//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Resource admission, receiver-view lifetimes and statistics for
// retained DX12 lighting. Obtained from shaderapidx12's factory.
//          Every queued method is called DIRECTLY by the caller from any
//          thread at the point of use: the implementation copies every array, acquires
//          the texture references of every named depth page immediately, and then either
//          executes on the recording owner (when the caller is it) or QueueRefCalls its
//          own refcounted packet through the current render context. Callers never wrap
//          these methods in a second queue. No caller-owned array survives the call.
//
//          Lighting ABI 7 (L4D2_LIGHTING_REDESIGN.md 6.3): every light is baked or
//          runtime. A view carries its runtime lights as compact records sorted by view
//          depth, the shadow chart slots those records point at, and two culling tables:
//          a first/last record range per view-depth bin and one bit per record per
//          16-pixel tile. Static props are ordinary models.
//
//===========================================================================//
#ifndef ISHADERAPIDX12LIGHTING_H
#define ISHADERAPIDX12LIGHTING_H
#ifdef _WIN32
#pragma once
#endif

#include "tier0/platform.h"
#include "tier1/interface.h"

#define SHADERAPIDX12_LIGHTING_INTERFACE_VERSION "ShaderAPIDX12Lighting_023"

//-----------------------------------------------------------------------------
// Fixed contract literals (HLSL twins are emitted by gencommon / declared in shadowmap_lighting.hlsli)
//-----------------------------------------------------------------------------
#define DX12_LIGHTING_SHADER_ABI				8

#define DX12_SHADOW_PCSS_MAX_TEXELS				16		// search/filter radius cap, texels
#define DX12_SHADOW_GUARD_TEXELS				18		// rendered guard on every edge of every slot/face/cascade
#define DX12_SHADOW_PCSS_BLOCKER_SAMPLES		16		// High blocker-search budget; PBR receivers pick 8..32 by SHADOWQUALITY (shadow_pcss_disks.hlsli)
#define DX12_SHADOW_PCSS_FILTER_SAMPLES			32		// High comparison budget; PBR receivers pick 8..64 by SHADOWQUALITY

// Per-instance model rows of batched shadow casters: vertex-stage root SRV t0 space7, StructuredBuffer<float4>,
// three float4 rows per instance (cModel[0] layout, translation in .w). Only depthwrite_instanced_vs51 declares it.
#define DX12_INSTANCE_REGISTER_SPACE			7
#define DX12_INSTANCE_T_MODEL_ROWS				0
#define DX12_INSTANCE_ROW_STRIDE				16

// Sun shadow-chart sky clip in pixel-stage space 6 (native_src/shadow_sky_clip.hlsli).
// t4 is Texture2D<float> sky entry depth; b2 is cbuffer DX12ShadowSkyClip (byte-identical twin
// below). Backend-filled for clipped caster draws; playable-region exemptions retain the table but set enabled=0,
// while every other draw sees zero constants and a typed-null texture.
struct alignas( 16 ) DX12ShadowSkyClipConstants	// 16 bytes
{
	float	rectOrigin[2];			// chart rect origin in target texels (the sky map is chart-local, origin 0,0)
	float	depthBias;				// chart depth units ([0,1] over cShadowDepthRecords near..far)
	float	enabled;				// 1 while clipping is enabled, else 0 (including playable-region caster exemptions)
};
static_assert( sizeof( DX12ShadowSkyClipConstants ) == 16, "DX12ShadowSkyClipConstants must match HLSL DX12ShadowSkyClip" );

#define DX12_SHADOW_LOCAL_SLOT_SIZE				512		// work-page slot side S for the top-N overlay charts
#define DX12_SHADOW_LOCAL_SLOT_USEFUL			476		// U = S - 2*18

#define DX12_SHADOW_CSM_CASCADES				4
#define DX12_SHADOW_SUN_MAP_COUNT				5		// CSM0..3 + static sun (index 4)
#define DX12_SHADOW_MAX_FACES					6

#define DX12_SHADOW_TILE_PIXELS					16		// CPU light-list tile size in screen pixels
#define DX12_SHADOW_RASTER_DEPTH_BIAS			1		// raw DepthBias of every private shadow PSO (receiver-plane compares need almost none)
#define DX12_SHADOW_RASTER_SLOPE_BIAS			0.1f	// SlopeScaledDepthBias; 2.0 erased ~2 texels of wall/ceiling contact shadow (sun leak)
#define DX12_SHADOW_CUBE_NEAR					0.1f

// Pixel-stage resource space 2 (feature variants only; ordinary logicals never declare it)
#define DX12_LIGHTING_REGISTER_SPACE			2
#define DX12_LIGHTING_S_COMPARISON				0		// linear, LESS_EQUAL, clamp
#define DX12_LIGHTING_B_VIEW					0		// DX12LightingViewConstantsV1 (CBV)

// PBR projected-light (flashlight / env_projectedtexture) resources: pixel-stage space 5, every root signature.
// Separate ordinary-cookie and survivor-flashlight slots; dimensions shared with HLSL.
#include "shaderapi/projected_light_limits.h"
#define DX12_PBR_REGISTER_SPACE					5
#define DX12_PBR_T_LIGHTS						0		// StructuredBuffer<PBRSpotGpu>, stride sizeof( DX12ProjectedLightDesc )
#define DX12_PBR_T_COOKIE_FIRST					1
#define DX12_PBR_S_LINEAR						0
#define DX12_PBR_S_COMPARISON					1
#define DX12_PBR_LIGHT_WORLD					1		// DX12ProjectedLightDesc::flags: lights world receivers
#define DX12_PBR_LIGHT_MODELS					2		// DX12ProjectedLightDesc::flags: lights model receivers
// Ambient probe resources: pixel-stage space 4, lighting and highres root signatures only.
#define DX12_PROBE_REGISTER_SPACE				4
#define DX12_PROBE_TABLE_COUNT					10		// t0..t9
#define DX12_PROBE_T_INDIRECTION				0		// Texture3D<uint>: brick slot or hlight::kMissing
#define DX12_PROBE_T_DC							1		// Texture3D<float3>: R11G11B10_FLOAT flat irradiance
#define DX12_PROBE_T_BANDS_FIRST				2		// Texture3D<float4> ProbeBands[6]: RGBA8_SNORM, texture 2c + h = channel c bands 1..4 / 5..8
#define DX12_PROBE_T_VALIDITY					8		// Texture3D<float>: R8_UNORM
#define DX12_PROBE_T_FREE_DISTANCE				9		// Texture3D<uint4>: v6 sectors in xyz; v4/v5 axial rays in x
#define DX12_PROBE_S_LINEAR						0		// static sampler s0 space4: linear, clamp
#define DX12_PROBE_B_CONSTANTS					0		// DX12ProbeConstantsV1 (root CBV)

// Filter / debug modes snapshotted into each view packet
#define DX12_SHADOW_FILTER_PCF					0
#define DX12_SHADOW_FILTER_PCSS					1
#define DX12_SHADOW_DEBUG_NONE					0
#define DX12_SHADOW_DEBUG_CASCADE				1		// cascade ownership
#define DX12_SHADOW_DEBUG_VISIBILITY			2		// evaluated sun visibility
#define DX12_SHADOW_DEBUG_CASTER_BOUNDS			4		// client-side overlay; shader passes through
#define DX12_SHADOW_DEBUG_PCSS_BLOCKERS			5		// diagnostics.x (blockerCount/16)
#define DX12_SHADOW_DEBUG_PCSS_RADIUS			6		// diagnostics.y (filterRadiusTexels/16)

// Runtime light type (ShadowMapLightDiskV7::light.type / DX12LightingSelectedLight::type)
#define DX12_SHADOW_LIGHT_SUN					0
#define DX12_SHADOW_LIGHT_POINT					1		// six faces
#define DX12_SHADOW_LIGHT_SPOT					2		// one face (narrow) or six (wide: stopdot2 <= cos 89deg)

// DX12LightingViewConstantsV1::cShadowView1.w flags
#define DX12_SHADOW_VIEW_HAS_SUN				0x1
#define DX12_SHADOW_VIEW_CSM_VALID				0x2		// f > n and at least one initialized cascade (all four unless DEFERRED)
#define DX12_SHADOW_VIEW_STATIC_SUN_VALID		0x4
#define DX12_SHADOW_VIEW_UNSHADOWED				0x8		// selected direct active; skip runtime depth sampling (baked world sun cap remains)
#define DX12_SHADOW_VIEW_DEFERRED				0x10	// budgeted warm-up: missing charts are wholly zero; direct lighting remains active
#define DX12_SHADOW_VIEW_LOCAL_SMOOTH			0x20	// local lights use the sharpened cubic 4x4 PCF instead of four bilinear taps
#define DX12_SHADOW_VIEW_EDITOR_PREVIEW			0x40	// replace baked lighting with the editor's direct lights

// DX12LightRecordV1::slots or DX12LightingSelectedLight-derived record flags that enable in-scattering.
// BEAM is valid only alongside ENABLED on baked map spotlight records; it selects the independent beam medium.
#define DX12_VOLUMETRIC_LIGHT_ENABLED			0x1
#define DX12_VOLUMETRIC_LIGHT_BEAM				0x2

//-----------------------------------------------------------------------------
// GPU-visible record layouts retained from ABI 1. Row-major float4x4; HLSL mul(matrix, float4(world,1)).
//-----------------------------------------------------------------------------
struct DX12LightingViewConstantsV1		// 672 bytes, cbuffer b0 space2 (see HLSL twin)
{
	uint32	cShadowView0[4];			// mapGeneration, viewGeneration, filterMode, debugMode
	uint32	cShadowView1[4];			// tileCountX, tileCountY, recordCount, DX12_SHADOW_VIEW_* flags
	float	cShadowViewport[4];			// viewportX, viewportY, 1/viewportWidth, 1/viewportHeight (tile = floor((pixel-xy)/16))
	float	cSunRadiance[4];			// rgb linear irradiance * LightStyleValue(sun.style) applied once; w = tan(sunAngularRadius)
	float	cSunTravel[4];				// xyz light->receiver (receiverToLight = -xyz); w = eye distance where the cascades end (0 none)
	float	cSunBasisX[4];				// xyz stable light-space X; w = eye distance where the cascades start fading to the static sun
	float	cSunBasisY[4];				// xyz stable light-space Y; w = contact tile start in cascade 0 depth (0 absent)
	float	cEyePosition[4];			// xyz; w = CSM near n
	float	cViewForward[4];			// xyz; receiverDistance = dot(positionWS - eye, xyz); w = shadow filter dither: 0 off, 1 + noise index (shadow_dither.hlsli)
	float	cCascadeSplits[4];			// per-cascade slope-scaled depth bias, in multiples of the receiver's depth slope per texel
	float	cCascadeBlend[4];			// per-cascade constant depth bias, in [0,1] chart depth
	float	cShadowDepthRecords[DX12_SHADOW_SUN_MAP_COUNT][4];	// near, far, worldUnitsPerTexel, 0
	float	cSunWorldToClip[DX12_SHADOW_CSM_CASCADES][16];		// rendered projection * view per cascade
	float	cStaticSunWorldToClip[16];
	uint32	cCascadeRects[DX12_SHADOW_CSM_CASCADES][4];			// slotX, slotY, slotSize, 0 inside the cascade atlas
	uint32	cStaticSunRect[4];			// 0, 0, 4096, 0
	// Under DEFERRED each missing sun chart has zero rect, depth record and matrix.
	// Validity flags require initialized charts with retained target leases.
	uint32	cSunIdentity[4];			// sun lightId (0xFFFFFFFF none), sunStyle, tile words per tile, binsPerUnit bits
};

struct DX12ProjectedLightDesc			// 128 bytes, byte-identical to HLSL PBRSpotGpu
{
	float	worldToTexture[16];			// row-major ClientShadow_t::m_WorldToShadow
	float	origin[3], farZ;
	float	color[3], constantAttn;		// color pre-scaled by the client (HDR / sRGB-blend factors applied)
	float	linearAttn, quadraticAttn, shadowAtten, unused0;
	int32	cookieSlot, unused1;		// unused1 = -1
	uint32	flags;						// DX12_PBR_LIGHT_*
	uint32	reserved;					// DX12_VOLUMETRIC_LIGHT_ENABLED or zero (HLSL PBRSpotGpu::slotsFlags.w); no unknown bits
};

struct alignas( 16 ) DX12ProbeConstantsV1	// 64 bytes, cbuffer b0 space4, pixel stage (HLSL twin: pbr_probe.hlsli)
{
	float	cProbeOrigin[4];			// xyz grid origin; w = 1 / spacing
	uint32	cProbeBricks[4];			// xyz indirection brick dims; w = 1 enabled (0: every pixel takes the engine ambient cube)
	float	cProbeAtlas[4];				// xyz 1 / (atlasBricks * 5); w = sample bias = 0.25 * spacing
	uint32	cProbeAtlasBricks[4];		// xyz atlasBricks; w = 1 for sector visibility
};

COMPILE_TIME_ASSERT( sizeof( DX12LightingViewConstantsV1 ) == 672 );
COMPILE_TIME_ASSERT( sizeof( DX12ProjectedLightDesc ) == 128 );
COMPILE_TIME_ASSERT( sizeof( DX12ProbeConstantsV1 ) == 64 );

//-----------------------------------------------------------------------------
// Control-plane descriptors
//-----------------------------------------------------------------------------
class ITexture;

enum DX12LightingStatus
{
	DX12_LIGHTING_STATUS_PENDING = 0,
	DX12_LIGHTING_STATUS_READY = 1,
	DX12_LIGHTING_STATUS_FAILED = 2,	// latched error text via GetStatus
};

struct DX12LightingSelectedLight		// immutable copy of a selected worldlight (map lifetime)
{
	uint32	lightId;					// index into the map's selected list (ShadowMapLightDiskV7 order)
	uint32	type;						// DX12_SHADOW_LIGHT_*
	int32	style;
	float	origin[3];
	float	direction[3];				// travel direction (sun/spot)
	float	radiance[3];				// unstyled linear irradiance
	float	constantAttn, linearAttn, quadraticAttn;
	float	exponent;					// cone exponent; an authored 0 is stored as 1 (both mean a linear cone)
	float	innerConeCos, outerConeCos;
	float	attenuationRadius;
	float	startFade, endFade, capDist;
	float	shadowSourceRadius;			// locals (world units)
	float	shadowSunAngularRadius;		// sun (degrees)
};

struct DX12LightingSunVisibilityStats
{
	uint32	receiverFaces;
	uint32	mappedFaces;
	uint32	pages;
	uint32	unresolvedDraws;
};

//=============================================================================
// Lighting ABI 7, ShaderAPIDX12Lighting_022 (L4D2_LIGHTING_REDESIGN.md 6.3)
//
// Every light is baked or runtime. A view carries its runtime lights as compact records sorted by view depth, the
// shadow chart slots those records point at, and two culling tables: a first/last record range per view-depth bin
// and one bit per record per 16-pixel tile. Nothing per light is baked, there is no light count limit below
// DX12_LIGHT_MAX_VIEW_LIGHTS, and static props are ordinary models.
//=============================================================================
// Pixel-stage resource space 2 of ABI 7: one eight-entry table per view, bound through the lighting root signature
// only. s0 (DX12_LIGHTING_S_COMPARISON) and b0 (DX12_LIGHTING_B_VIEW) live in the same space.
#define DX12_LIGHTING_V7_T_STATIC_ATLAS			0		// Texture2D<float>: cached static charts of the runtime lights
#define DX12_LIGHTING_V7_T_WORK_PAGE			1		// Texture2D<float>: per-frame charts of the overlay (top-N) lights
#define DX12_LIGHTING_V7_T_CASCADE_ATLAS		2		// Texture2D<float>
#define DX12_LIGHTING_V7_T_STATIC_SUN			3		// Texture2D<float>
#define DX12_LIGHTING_V7_T_RECORDS				4		// StructuredBuffer<DX12LightRecordV1>
#define DX12_LIGHTING_V7_T_SHADOW_SLOTS			5		// StructuredBuffer<DX12ShadowSlotV1>
#define DX12_LIGHTING_V7_T_ZBINS				6		// StructuredBuffer<uint>, DX12_LIGHT_ZBIN_COUNT entries
#define DX12_LIGHTING_V7_T_TILE_WORDS			7		// StructuredBuffer<uint>, tile count * words per tile
#define DX12_LIGHTING_V7_TABLE_COUNT			8

#define DX12_SHADOW_STATIC_ATLAS_SIZE			4096	// Regular page; Extra doubles cell size and page side together.
#define DX12_SHADOW_MAX_ATLAS_SIZE				8192
#define DX12_SHADOW_STATIC_SLOT_MAX				2048
#define DX12_SHADOW_MEDIUM_SLOT_SIZE			768
#define DX12_SHADOW_STATIC_SLOT_MIN				64

// Culling tables. Records are sorted by the view depth of their range sphere's nearest point, so the records that
// can reach a depth bin are one index range. Bin of a pixel = min( uint( max( viewDepth, 0 ) * binsPerUnit ),
// DX12_LIGHT_ZBIN_COUNT - 1 ). Entry = first | last << 16 (inclusive record indices); an empty bin holds
// DX12_LIGHT_ZBIN_EMPTY (first > last). Tile words: bit ( l & 31 ) of word ( ty * tilesX + tx ) * words + ( l >> 5 )
// is set when record l's range sphere, cut by its cone, touches the tile; tiles are DX12_SHADOW_TILE_PIXELS wide.
#define DX12_LIGHT_ZBIN_COUNT					512
#define DX12_LIGHT_ZBIN_EMPTY					0x0000FFFFu
#define DX12_LIGHT_MAX_VIEW_LIGHTS				65535	// bin entries hold 16-bit record indices

// DX12LightRecordV1::slots: the chart slots of the light in DX12LightingViewPacketV2::shadowSlots.
#define DX12_LIGHT_SLOT_NONE					0x3FFFu
#define DX12_LIGHT_SLOT_STATIC_MASK				0x00003FFFu	// first static slot (static atlas); NONE: unshadowed light
#define DX12_LIGHT_SLOT_OVERLAY_SHIFT			14			// first overlay slot, 14 bits (work page); NONE: not top-N
#define DX12_LIGHT_SLOT_CUBE					0x10000000u	// a chart is six consecutive slots: +X, -X, +Y, -Y, +Z, -Z
#define DX12_LIGHT_SLOT_VOLUMETRIC				0x20000000u	// DX12_VOLUMETRIC_LIGHT_ENABLED
#define DX12_LIGHT_SLOT_VOLUMETRIC_BEAM			0x40000000u	// DX12_VOLUMETRIC_LIGHT_BEAM
// Projectors use fadeStart as the cookie row and zero generic radiance. Only an overlay slot is legal.
#define DX12_LIGHT_SLOT_PROJECTED				0x80000000u
#define DX12_LIGHT_SLOTS( staticSlot, overlaySlot, flags ) \
	( ( staticSlot ) | ( ( overlaySlot ) << DX12_LIGHT_SLOT_OVERLAY_SHIFT ) | ( flags ) )

// outerConeCos of a point light. It marks the type: a spot's cone factor applies only for outerConeCos >= -1.
#define DX12_LIGHT_POINT_OUTER_CONE				-2.0f

// One runtime light of a view (HLSL twin PBRLightRecord, native_src/pbr_light_record.hlsli). The shading loop reads
// the rows in order and stops at the first test that fails: range (row 0), cone (row 1), then radiance.
// Radiance at distance d along receiverToLight L, with e = min( max( d, 1 ), capDist ):
//   radiance / ( constantAttn + e * linearAttn + e * e * quadraticAttn )
//   * spot ? coneDot * pow( saturate( ( coneDot - outerConeCos ) / ( innerConeCos - outerConeCos ) ), exponent ) : 1
//   * fadeEnd > fadeStart ? quintic( 1 - saturate( ( max( d, 1 ) - fadeStart ) / ( fadeEnd - fadeStart ) ) ) : 1
//   * saturate( 1 - ( d / cullRadius )^4 )^2
// with coneDot = -dot( L, axis ): ReSTIR_BakedLocalRadiance times ShadowMap_RuntimeWindow, the same falloff the
// bake subtracts its remainder from. The 64-byte layout the design hoped for does not exist: the falloff needs seven
// independent scalars besides the cone pair (three attenuation terms, exponent, capDist and the two fade distances).
struct DX12LightRecordV1					// 80 bytes
{
	float	origin[3];
	float	cullRadius;					// > 0 for local records; 0 for an unbounded directional record
	float	axis[3];					// light -> receiver (spot/directional axis); zero for a point light
	float	outerConeCos;				// stopdot2; DX12_LIGHT_POINT_OUTER_CONE for a point light
	float	radiance[3];				// linear irradiance units * LightStyleValue * the light's fade-in weight
	float	innerConeCos;				// stopdot after ShadowMap_SpotInnerConeCos; point: DX12_LIGHT_POINT_OUTER_CONE
	float	constantAttn, linearAttn, quadraticAttn;
	float	exponent;					// cone exponent; an authored 0 is stored as 1 (both mean a linear cone)
	float	capDist, fadeStart, fadeEnd;	// capDist: the manifest's 1e22 when unset, negative for a diffuse-only light;
										// no fade: fadeEnd <= fadeStart
	uint32	slots;						// DX12_LIGHT_SLOTS
};

// One shadow chart face, static or overlay (HLSL twin PBRShadowSlot). clip = worldToClip * float4( world, 1 );
// texel = rect.xy + ( clip.xy / clip.w * ( 0.5, -0.5 ) + 0.5 ) * rect.z, depth = clip.z / clip.w in [0,1].
// 96 bytes rather than the design's 80: the top-N filter needs planeToTexel (ShadowMap_LocalPCFChart), and the
// overlay fade weight belongs to the chart it fades.
struct DX12ShadowSlotV1						// 96 bytes
{
	float	worldToClip[16];			// rendered (guard-expanded) projection * view, row-major
	uint32	rect[4];					// x, y, size in texels of the slot's texture, 0
	float	depthNear, depthFar;		// the chart's projection planes
	float	planeToTexel;				// size / ( 2 * tan( rendered half fov ) )
	float	weight;						// overlay slot: [0,1] share of the overlay in the visibility; static slot: 1
};

COMPILE_TIME_ASSERT( sizeof( DX12LightRecordV1 ) == 80 );
COMPILE_TIME_ASSERT( sizeof( DX12ShadowSlotV1 ) == 96 );
COMPILE_TIME_ASSERT( ( DX12_SHADOW_STATIC_ATLAS_SIZE / DX12_SHADOW_STATIC_SLOT_MIN ) *
                     ( DX12_SHADOW_STATIC_ATLAS_SIZE / DX12_SHADOW_STATIC_SLOT_MIN ) < DX12_LIGHT_SLOT_NONE );

struct DX12LightingMapDescV2
{
	uint32	mapGeneration;				// client map load counter; UnloadMap retires it
	uint32	mode;						// SHADOWMAP_MODE_LDR / HDR
	uint32	shaderAbi;					// must be DX12_LIGHTING_SHADER_ABI
	uint64	nativeMapGeneration;		// exact bridge generation supplied by client admission
	uint32	selectedLightCount;			// the manifest's runtime lights
	const DX12LightingSelectedLight *selectedLights;
	int32	sunLightIndex;				// index into selectedLights of the sun, -1 none
	float	worldMins[3];
	float	worldMaxs[3];
};

// constants keeps the DX12LightingViewConstantsV1 layout (the cbuffer of every lighting shader) with these fields
// redefined: cShadowView1.z = recordCount; cSunIdentity.z = tile words per tile, ( recordCount + 31 ) / 32;
// cSunIdentity.w = bit pattern of the float binsPerUnit. A positive cSunBasisY.w reserves atlas tile 3 for contact depth.
struct DX12LightingViewPacketV2
{
	uint32	mapGeneration;
	uint32	viewGeneration;				// unique per BeginView; packets for nested views nest in order
	uint64	nativeMapGeneration;		// exact native bridge generation; never inferred from mapGeneration
	uint32	highresRoute;				// 1: explicit highres replacement, 0: ordinary receiver route
	float	styles[64];					// immutable public LightStyleValue snapshot, indexed by authored style
	int		viewportX, viewportY, viewportWidth, viewportHeight;
	DX12LightingViewConstantsV1 constants;
	ITexture *cascadeAtlasTarget;		// NULL when CSM invalid
	ITexture *staticSunTarget;			// NULL when no sun
	ITexture *staticAtlasTarget;		// NULL when no record has a static slot
	ITexture *workPageTarget;			// NULL when no record has an overlay slot
	const DX12LightRecordV1 *records;	// sorted by the view depth of the range sphere's nearest point
	uint32	recordCount;				// <= DX12_LIGHT_MAX_VIEW_LIGHTS
	const DX12ShadowSlotV1 *shadowSlots;
	uint32	shadowSlotCount;			// < DX12_LIGHT_SLOT_NONE
	const uint32 *zbins;				// DX12_LIGHT_ZBIN_COUNT entries; NULL when recordCount is 0
	const uint32 *tileWords;			// tileCount * cSunIdentity.z words, tiles in row order
	uint32	tileCount;					// cShadowView1.x * cShadowView1.y
};

abstract_class IShaderAPIDX12LightingV2
{
public:
	virtual bool ValidateMap( const DX12LightingMapDescV2 &map, char *error, int errorBytes ) = 0;
	virtual void PrepareMap( const DX12LightingMapDescV2 &map ) = 0;
	virtual DX12LightingStatus GetStatus( uint32 mapGeneration, uint32 viewGeneration, char *error, int errorBytes ) = 0;
	// Queued. Copies every array of the packet and takes the texture references before it returns.
	virtual void BeginView( const DX12LightingViewPacketV2 &view ) = 0;
	virtual void EndView() = 0;
	virtual void UnloadMap( uint32 mapGeneration ) = 0;
	virtual void SetReceiverFeatureGeneration( uint32 mapGeneration ) = 0;
	virtual uint32 ReceiverFeatureGeneration() = 0;
	virtual void RejectUnsupportedLitShader( const char *shaderName ) = 0;
	virtual void GetSunVisibilityStats( uint32 mapGeneration, DX12LightingSunVisibilityStats &stats ) = 0;
};

// Client-side handoff from the shadow atlas (game/client/shadowmaps_dx12.cpp) to the light culling builder
// (game/client/light_cull_dx12.cpp). Main thread; valid from the chart placement of the view being built until its
// packet is submitted. lightSlots is indexed by the client's light owner index and holds that light's
// DX12LightRecordV1::slots word for this view.
struct DX12ViewShadowSlots
{
	const DX12ShadowSlotV1 *slots;
	uint32	slotCount;
	const uint32 *lightSlots;
	uint32	lightSlotCount;
};
void ShadowMapsDX12_ViewShadowSlots( DX12ViewShadowSlots &out );

#endif // ISHADERAPIDX12LIGHTING_H
