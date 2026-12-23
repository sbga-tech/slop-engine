// Sun shadows of the deferred light loop (L4D2_LIGHTING_REDESIGN.md 6.4 step 2): the surviving part of
// shadowmap_lighting.hlsli, at lighting ABI 7 registers. The sun's PCSS, cascade blend, baked-mask cap and the
// normal-map self shadow are unchanged; only the two charts it samples and the receiver it takes moved: the cascade
// atlas and the static sun map are t2/t3 space2, and a receiver carries no baked-local or prop identity any more.
// The ABI 6 header stays untouched (the writers still include it) until W6 switches them; nothing here may be
// included beside it.
#ifndef PBR_SUN_SHADOW_HLSLI
#define PBR_SUN_SHADOW_HLSLI
#include "shadow_dither.hlsli"
#include "shadow_pcss_disks.hlsli"

// The two sun charts: space 2 t2/t3 (DX12_LIGHTING_V7_T_CASCADE_ATLAS / _STATIC_SUN) in the frozen ABI 7 layout;
// the PBR_DEFERRED_STUB build publishes them under the scene-buffer names at space 6 instead, because the worktree's
// backend still validates the ABI 6 space-2 table. The sampler stays the lighting table's space-2 comparison sampler.
#if defined( PBR_DEFERRED_STUB )
Texture2D<float> g_PbrCascadeAtlas : register( t6, space6 );
Texture2D<float> g_PbrStaticSun : register( t7, space6 );
#else
Texture2D<float> g_PbrCascadeAtlas : register( t2, space2 );
Texture2D<float> g_PbrStaticSun : register( t3, space2 );
#endif
SamplerComparisonState g_ShadowCmpSampler : register( s0, space2 );
#if defined( PBR_DEFERRED_HLSLI )
// Gather uses only addressing from the G-buffer normal sampler. All footprints are inside the chart guard.
SamplerState g_ShadowGatherSampler : register( s0, space0 );
#elif defined( DX12_WATER_SHADOW_GATHER )
// Water's s0 is a material sampler. The lighting root already has a fixed clamp sampler for projectors.
#include "projected_lighting.hlsli"
#define g_ShadowGatherSampler g_CookieSampler
#endif

#ifndef DX12_SHADOW_CSM_CASCADES
#define DX12_SHADOW_CSM_CASCADES 4
#define DX12_SHADOW_SUN_MAP_COUNT 5
#define DX12_SHADOW_FILTER_PCF 0
#define DX12_SHADOW_FILTER_PCSS 1
#define DX12_SHADOW_VIEW_HAS_SUN 0x1
#define DX12_SHADOW_VIEW_CSM_VALID 0x2
#define DX12_SHADOW_VIEW_STATIC_SUN_VALID 0x4
#define DX12_SHADOW_VIEW_UNSHADOWED 0x8
#endif
#ifndef DX12_SHADOW_PCSS_MAX_TEXELS
#define DX12_SHADOW_PCSS_MAX_TEXELS 16
#define DX12_SHADOW_GUARD_TEXELS 18
#endif
#ifndef DX12_SHADOW_VIEW_UNSHADOWED
#define DX12_SHADOW_VIEW_UNSHADOWED 0x8
#endif
#define DX12_SHADOW_VIEW_EDITOR_PREVIEW 0x40

// b0 space2: dx12_engine_cbuffers.h declares DX12LightingViewConstantsV1 only for a DX12_SHADOWMAPS source; a
// deferred/forward source that never sets that macro (the deferred pass, its writers) declares the same block here.
// The layout is unchanged by ABI 7 and the shader validator accepts it by name and member layout.
#if !defined( DX12_SHADOWMAPS )
cbuffer DX12LightingViewConstantsV1 : register( b0, space2 )
{
	uint4 cShadowView0;             // mapGeneration, viewGeneration, filterMode, debugMode
	uint4 cShadowView1;             // tileCountX, tileCountY, recordCount, DX12_SHADOW_VIEW_* flags
	float4 cShadowViewport;         // viewportX, viewportY, 1/viewportWidth, 1/viewportHeight
	float4 cSunRadiance;            // rgb styled linear irradiance, w = tan(sun angular radius)
	float4 cSunTravel;              // xyz light->receiver, w = eye distance where the cascades end
	float4 cSunBasisX;              // xyz stable light-space X, w = eye distance where their fade starts
	float4 cSunBasisY;              // xyz stable light-space Y, w = contact tile start in cascade 0 depth (0 absent)
	float4 cEyePosition;            // xyz; w = CSM near n
	float4 cViewForward;            // xyz; w = shadow filter dither control
	float4 cCascadeSplits;          // per-cascade slope-scaled depth bias
	float4 cCascadeBlend;           // per-cascade constant depth bias
	float4 cShadowDepthRecords[DX12_SHADOW_SUN_MAP_COUNT]; // near, far, worldUnitsPerTexel, 0
	row_major float4x4 cSunWorldToClip[DX12_SHADOW_CSM_CASCADES];
	row_major float4x4 cStaticSunWorldToClip;
	uint4 cCascadeRects[DX12_SHADOW_CSM_CASCADES];          // slotX, slotY, slotSize, 0
	uint4 cStaticSunRect;                                   // 0, 0, 4096, 0
	uint4 cSunIdentity;                                     // sun lightId, sunStyle, tile words per tile, bits(binsPerUnit)
};
#endif

bool ShadowMap_EditorPreview()
{
	return ( cShadowView1.w & DX12_SHADOW_VIEW_EDITOR_PREVIEW ) != 0;
}

static const float2 g_ShadowPCFOffsets[4] =
{
	float2( -0.5, -0.5 ), float2( 0.5, -0.5 ),
	float2( -0.5, 0.5 ), float2( 0.5, 0.5 )
};

// The sun receiver of a deferred pixel: position, the plane normal rebuilt from depth, the vertex normal for the
// terminator offset, the baked sun scalar and its dilation, and the viewport pixel for the contact mask.
#define DX12_PBR_LIGHT_WORLD 1u
#define DX12_PBR_LIGHT_MODELS 2u

struct ShadowMapReceiver
{
	float3 positionWS;
	float3 vertexNormalWS;
	float3 planeNormalWS;
	float2 screenPos;
	float bakedSunVisibility;
	float bakedSunDilated;
	// 1: this surface is not in the scene depth the contact masks were traced from (water drawn after the opaque
	// pass); a mask texel there belongs to whatever is behind it.
	uint noScreenMasks;
	uint receiverClass;
};

// The plane normal is translation invariant, so its derivatives may come from any translate of positionWS. Far from
// the origin a world-space interpolant keeps ~1e-3 unit steps; receivers that carry a camera-relative interpolant
// pass it as relativePositionWS.
ShadowMapReceiver ShadowMap_BeginReceiverRelative( float3 positionWS, float3 relativePositionWS, float3 vertexNormalWS, float2 svPositionXY )
{
	ShadowMapReceiver r;
	r.positionWS = positionWS;
	r.vertexNormalWS = normalize( vertexNormalWS );
	// Derivatives occur exactly here, before ANY divergent per-light work.
	float3 dx = ddx( relativePositionWS );
	float3 dy = ddy( relativePositionWS );
	float3 plane = cross( dx, dy );
	float planeLengthSquared = dot( plane, plane );
	float derivativeScale = dot( dx, dx ) * dot( dy, dy );
	r.planeNormalWS = planeLengthSquared > max( derivativeScale * 1e-12, 1e-30 ) ? normalize( plane ) : r.vertexNormalWS;
	if ( dot( r.planeNormalWS, r.vertexNormalWS ) < 0.0 ) r.planeNormalWS = -r.planeNormalWS;
	r.screenPos = svPositionXY;
	ShadowDither_Begin( svPositionXY, cViewForward.w );
	r.bakedSunVisibility = 1.0;
	r.bakedSunDilated = 1.0;
	r.noScreenMasks = 0;
	r.receiverClass = DX12_PBR_LIGHT_MODELS;
	return r;
}
ShadowMapReceiver ShadowMap_BeginReceiver( float3 positionWS, float3 vertexNormalWS, float2 svPositionXY )
{
	return ShadowMap_BeginReceiverRelative( positionWS, positionWS, vertexNormalWS, svPositionXY );
}
// Every baked sun producer goes through here so the dilated bound never falls below the interpolated value.
void ShadowMap_SetBakedSun( inout ShadowMapReceiver r, float visibility, float dilated )
{
	r.bakedSunVisibility = visibility;
	r.bakedSunDilated = max( dilated, visibility );
}

float2 ShadowMap_ClipUV( float4 clip )
{
	return clip.xy / clip.w * float2( 0.5, -0.5 ) + 0.5;
}
bool ShadowMap_InCore( float4 clip, uint size )
{
	bool result = false;
	if ( !( clip.w <= 0.0 || size <= 2 * DX12_SHADOW_GUARD_TEXELS ) )
	{
		float2 uv = ShadowMap_ClipUV( clip );
		float guard = float( DX12_SHADOW_GUARD_TEXELS ) / float( size );
		result = all( uv >= guard ) && all( uv <= 1.0 - guard ) && clip.z >= 0.0 && clip.z <= clip.w;
	}
	return result;
}
// Saturate BEFORE multiplying by an arbitrarily large finite authored emitter.
float ShadowMap_CappedRadius( float emitter, float ratio )
{
	float result = 1.0;
	if ( !( emitter <= 0.0 || ratio <= 0.0 ) )
	{
		if ( emitter >= float( DX12_SHADOW_PCSS_MAX_TEXELS ) / ratio ) result = float( DX12_SHADOW_PCSS_MAX_TEXELS );
		else result = max( 1.0, emitter * ratio );
	}
	return result;
}
// The static sun map starts the receiver half a texel off its plane.
float3 ShadowMap_StaticSunReceiverCenter( float3 p, float3 planeNormal, float4 depth )
{
	return p + planeNormal * ( 0.5 * depth.z );
}
// clip: the receiver's clip position, centerClip: the chart center's (the static map's sits off the receiver plane).
bool ShadowMap_SunProjectionValid( float4 depth, uint size, float4 clip, float4 centerClip )
{
	return !( depth.y <= depth.x || depth.z <= 0.0 || !ShadowMap_InCore( clip, size ) ) && centerClip.w > 0.0 &&
		centerClip.z >= 0.0 && centerClip.z <= centerClip.w;
}
bool ShadowMap_SunSlotInitialized( uint mapIndex )
{
	bool result = false;
	if ( ( cShadowView1.w & DX12_SHADOW_VIEW_UNSHADOWED ) == 0 )
	{
		if ( mapIndex < DX12_SHADOW_CSM_CASCADES )
			result = ( cShadowView1.w & DX12_SHADOW_VIEW_CSM_VALID ) != 0 && cCascadeRects[mapIndex].z > 0;
		else if ( mapIndex == 4 )
			result = ( cShadowView1.w & DX12_SHADOW_VIEW_STATIC_SUN_VALID ) != 0 && cStaticSunRect.z > 0;
	}
	return result;
}

// The sun maps are orthographic, so a tap's clip position is affine in its texel offset: the chart keeps the receiver
// center's clip position and the clip-space step per texel of lateral offset, with (clipPlane*) and without
// (clipAxis*) the receiver-plane correction. A tap is then two MADs.
struct ShadowMapSunChart
{
	uint4 rect;
	float4 depth;
	float centerAxial;
	float4 clipCenter;
	float4 clipAxisX, clipAxisY;
	float4 clipPlaneX, clipPlaneY;
	float2 depthGradient;
	float contactStart;
	bool planeValid;
	bool valid;
};
// The sun maps are orthographic: their world-to-clip's last row is (0, 0, 0, 1), so clip w is exactly 1 for a point
// and 0 for a direction, and only rows 0..2 need evaluating.
float4 ShadowMap_SunPointClip( row_major float3x4 worldToClip, float3 p )
{
	return float4( mul( worldToClip, float4( p, 1.0 ) ), 1.0 );
}
float4 ShadowMap_SunDirectionClip( row_major float3x4 worldToClip, float3 direction )
{
	return float4( mul( worldToClip, float4( direction, 0.0 ) ), 0.0 );
}
// Maximum axial travel per texel of the receiver plane, in world texel widths.
static const float DX12_SUN_MAX_PLANE_SLOPE = 4.0;
ShadowMapSunChart ShadowMap_MakeSunChart( uint mapIndex, float3 p, float3 normal )
{
	ShadowMapSunChart c = (ShadowMapSunChart)0;
	const bool cascade = mapIndex < DX12_SHADOW_CSM_CASCADES;
	row_major float3x4 worldToClip;
	if ( cascade )
	{
		worldToClip = (row_major float3x4)cSunWorldToClip[mapIndex];
		if ( mapIndex == 0 ) c.contactStart = cSunBasisY.w;
		c.rect = cCascadeRects[mapIndex];
	}
	else
	{
		worldToClip = (row_major float3x4)cStaticSunWorldToClip;
		c.rect = cStaticSunRect;
	}
	c.depth = cShadowDepthRecords[mapIndex];
	const float4 clip = ShadowMap_SunPointClip( worldToClip, p );
	c.clipCenter = clip;
	if ( !cascade )
		c.clipCenter = ShadowMap_SunPointClip( worldToClip, ShadowMap_StaticSunReceiverCenter( p, normal, c.depth ) );
	c.valid = ShadowMap_SunSlotInitialized( mapIndex ) &&
		ShadowMap_SunProjectionValid( c.depth, c.rect.z, clip, c.clipCenter );
	float planeDenominator = dot( normal, cSunTravel.xyz );
	c.centerAxial = c.depth.x;
	if ( c.valid )
	{
		// Texture v points down, whereas the world basis Y / clip Y points up.
		float3 dx = cSunBasisX.xyz * c.depth.z;
		float3 dy = -cSunBasisY.xyz * c.depth.z;
		c.clipAxisX = ShadowMap_SunDirectionClip( worldToClip, dx );
		c.clipAxisY = ShadowMap_SunDirectionClip( worldToClip, dy );
		c.clipPlaneX = c.clipAxisX;
		c.clipPlaneY = c.clipAxisY;
		c.planeValid = planeDenominator != 0.0 && abs( planeDenominator ) >= 1e-4 * length( cSunTravel.xyz );
		if ( c.planeValid )
		{
			dx -= cSunTravel.xyz * ( dot( normal, dx ) / planeDenominator );
			dy -= cSunTravel.xyz * ( dot( normal, dy ) / planeDenominator );
			c.clipPlaneX = ShadowMap_SunDirectionClip( worldToClip, dx );
			c.clipPlaneY = ShadowMap_SunDirectionClip( worldToClip, dy );
			c.depthGradient = float2( c.clipPlaneX.z, c.clipPlaneY.z );
		}
		// CS:GO's cascade depth bias: the constant and slope-scaled raster bias it renders each cascade with, plus its
		// texture-matrix bias, all moving the comparison toward the sun.
		if ( cascade )
		{
			// At grazing incidence the plane gradient diverges. Even when preflight rejects that plane,
			// the fallback still compares at this center, so bound its slope bias before moving it.
			float maxSlope = DX12_SUN_MAX_PLANE_SLOPE * c.depth.z / ( c.depth.y - c.depth.x );
			float slope = max( abs( c.depthGradient.x ), abs( c.depthGradient.y ) );
			c.clipCenter.z -= cCascadeBlend[mapIndex] + cCascadeSplits[mapIndex] * min( slope, maxSlope );
		}
		c.centerAxial += c.clipCenter.z * ( c.depth.y - c.depth.x );
	}
	return c;
}
// A tap is its map UV and its clip depth (w is 1, see ShadowMap_SunPointClip).
float3 ShadowMap_SunTap( ShadowMapSunChart c, float2 offset, bool usePlane )
{
	float4 stepX = usePlane ? c.clipPlaneX : c.clipAxisX;
	float4 stepY = usePlane ? c.clipPlaneY : c.clipAxisY;
	float3 clip = c.clipCenter.xyz + offset.x * stepX.xyz + offset.y * stepY.xyz;
	return float3( clip.xy * float2( 0.5, -0.5 ) + 0.5, clip.z );
}
// The receiver plane is admitted only while every footprint tap stays inside the cascade AND within a few checked
// footprints of the center depth.
bool ShadowMap_SunPreflight( ShadowMapSunChart c, float footprint )
{
	bool result = c.planeValid;
	if ( result )
	{
		float planeAxialLimit = DX12_SUN_MAX_PLANE_SLOPE * max( footprint, 1.0 ) * c.depth.z;
#if defined( PBR_DEFERRED_HLSLI ) || defined( DX12_WATER_SHADOW_GATHER )
		// The chart is affine. The two corners parallel and antiparallel to the gradient
		// bound all four depths, including the maximum departure from the centre.
		float2 delta = abs( c.depthGradient ) * footprint;
		float2 z = c.clipCenter.z + float2( -delta.x, delta.x ) + float2( -delta.y, delta.y );
		float2 axial = c.depth.x + z * ( c.depth.y - c.depth.x );
		result = axial.x > 0.0 && axial.x >= c.depth.x && axial.y <= c.depth.y &&
			all( abs( axial - c.centerAxial ) <= planeAxialLimit );
#else
		// The full kernel runs faster with the corners unrolled, the compact variant with the loop kept (measured).
#if defined( PBR_LEAN )
		[loop]
#else
		[unroll]
#endif
		for ( uint i = 0; i < 4; ++i )
		{
			float3 tap = ShadowMap_SunTap( c, g_ShadowPCFOffsets[i] * ( 2.0 * footprint ), true );
			float axial = c.depth.x + tap.z * ( c.depth.y - c.depth.x );
			if ( axial <= 0.0 || axial < c.depth.x || axial > c.depth.y || abs( axial - c.centerAxial ) > planeAxialLimit )
			{
				result = false;
				break;
			}
		}
#endif
	}
	return result;
}
float ShadowMap_ComparePlaneTexels( float4 stored, float reference, float2 gradient, float2 fraction )
{
	float first = reference - dot( gradient, fraction );
	float4 references = first + float4( 0.0, gradient.x, gradient.y, gradient.x + gradient.y );
	float4 visibility = float4( references <= stored );
	return lerp( lerp( visibility.x, visibility.y, fraction.x ), lerp( visibility.z, visibility.w, fraction.x ), fraction.y );
}
// The four physical texel centers, ordered top-left, top-right, bottom-left, bottom-right.
float4 ShadowMap_SunDepthFootprint( Texture2D<float> map, int2 first )
{
#if defined( PBR_DEFERRED_HLSLI ) || defined( DX12_WATER_SHADOW_GATHER )
	uint width, height;
	map.GetDimensions( width, height );
	// Gather around the intersection of the four centres. D3D returns BL, BR, TR, TL.
	float2 uv = ( float2( first ) + 1.0 ) / float2( width, height );
	return map.GatherRed( g_ShadowGatherSampler, uv ).wzxy;
#else
	const int3 location = int3( first, 0 );
	return float4( map.Load( location ), map.Load( location, int2( 1, 0 ) ), map.Load( location, int2( 0, 1 ) ),
		map.Load( location, int2( 1, 1 ) ) );
#endif
}
// The sun reaches a receiver only through an entry sky face of its sealed region, as in the vrad_restir bake. The
// caster sky clip removes every caster on the sun side of the deepest entry sky of a light column, so a receiver in
// front of that entry, with no entry sky of its own toward the sun (a closed room above a sky wall the column meets
// far behind it), lost its real occluders and read lit. A static sun target taller than wide holds the sun-sky tile
// below its chart (shadowmaps_dx12.cpp, UpdateSunSkyTile): per texel 0.75 - 0.5 * the static chart depth of the entry
// sky nearest the sun, faces dilated by 1.5 tile texels; 0 = no entry sky, 1 = no test.
static const float DX12_SUN_SKY_TOLERANCE_UNITS = 4.0;
bool ShadowMap_SunSkyHidden( float3 p )
{
	bool result = false;
	if ( ( cShadowView1.w & DX12_SHADOW_VIEW_STATIC_SUN_VALID ) != 0 )
	{
		uint width, height;
		g_PbrStaticSun.GetDimensions( width, height );
		if ( height > width )
		{
			const int tile = int( height - width );
			const float4 clip = ShadowMap_SunPointClip( (row_major float3x4)cStaticSunWorldToClip, p );
			// The tile's depth is affine over each dilated face, so its least value over the four texel centers
			// around p is no deeper than the entry sky at p itself.
			const float2 pixel = ( clip.xy * float2( 0.5, -0.5 ) + 0.5 ) * float( tile ) - 0.5;
			const int2 first = clamp( int2( floor( pixel ) ), int2( 0, 0 ), int2( tile - 2, tile - 2 ) );
			const float4 stored = ShadowMap_SunDepthFootprint( g_PbrStaticSun, first + int2( 0, width ) );
			const float entry = 1.5 - 2.0 * max( max( stored.x, stored.y ), max( stored.z, stored.w ) );
			const float4 depth = cShadowDepthRecords[4];
			result = clip.z + DX12_SUN_SKY_TOLERANCE_UNITS / ( depth.y - depth.x ) < entry;
		}
	}
	return result;
}
// The sampling below takes the chart's map as a parameter: the caller picks the cascade atlas or the static sun map
// once per chart, so no tap branches between the two textures.
float ShadowMap_SunCompare( ShadowMapSunChart c, Texture2D<float> map, float2 offset, bool usePlane )
{
	float result = 1.0;
	if ( c.valid )
	{
		float3 tap = ShadowMap_SunTap( c, offset, usePlane );
		float reference = usePlane ? tap.z : ( c.centerAxial - c.depth.x ) / ( c.depth.y - c.depth.x );
		if ( usePlane )
		{
			float2 pixel = tap.xy * c.rect.z - 0.5;
			int2 first = int2( floor( pixel ) ) + int2( c.rect.xy );
			float4 stored = ShadowMap_SunDepthFootprint( map, first );
			result = ShadowMap_ComparePlaneTexels( stored, reference, c.depthGradient, frac( pixel ) );
		}
		else
		{
			uint width, height;
			map.GetDimensions( width, height );
			float2 atlasUV = ( float2( c.rect.xy ) + tap.xy * c.rect.z ) / float2( width, height );
			result = map.SampleCmpLevelZero( g_ShadowCmpSampler, atlasUV, reference );
		}
	}
	return result;
}
float ShadowMap_SunPCFChart( ShadowMapSunChart c, Texture2D<float> map )
{
	float result = 1.0;
	if ( c.valid )
	{
		const bool usePlane = ShadowMap_SunPreflight( c, 0.5 * ShadowDither_PCFPreflightScale() );
		float visibility = 0.0;
		// The plane choice sits outside the unrolled taps, so all four issue their loads together.
		[branch] if ( usePlane )
		{
			[unroll] for ( uint i = 0; i < 4; ++i )
				visibility += ShadowMap_SunCompare( c, map, ShadowDither_Rotate( g_ShadowPCFOffsets[i] ), true );
		}
		else
		{
			[unroll] for ( uint i = 0; i < 4; ++i )
				visibility += ShadowMap_SunCompare( c, map, ShadowDither_Rotate( g_ShadowPCFOffsets[i] ), false );
		}
		result = visibility * 0.25;
	}
	return result;
}
// A PCSS pass's taps in map texels: disk point d lands on pixel + d.x * pixelU + d.y * pixelV and compares at clip
// depth depth + d.x * depthU + d.y * depthV, with the dither rotation, the radius and the texel scale folded in once
// per pass. pixelShift 0.5 puts the bilinear footprint's first texel at floor( pixel ).
struct ShadowMapSunPass
{
	float2 pixel, pixelU, pixelV;
	float depth, depthU, depthV;
};
ShadowMapSunPass ShadowMap_SunPass( ShadowMapSunChart c, float radius, float pixelShift )
{
	const float2 rotateU = ShadowDither_Rotate( float2( radius, 0.0 ) );
	const float2 rotateV = ShadowDither_Rotate( float2( 0.0, radius ) );
	const float3 u = rotateU.x * c.clipPlaneX.xyz + rotateU.y * c.clipPlaneY.xyz;
	const float3 v = rotateV.x * c.clipPlaneX.xyz + rotateV.y * c.clipPlaneY.xyz;
	const float2 scale = float2( 0.5, -0.5 ) * c.rect.z;
	ShadowMapSunPass pass;
	pass.pixel = c.clipCenter.xy * scale + ( 0.5 * c.rect.z - pixelShift );
	pass.pixelU = u.xy * scale;
	pass.pixelV = v.xy * scale;
	pass.depth = c.clipCenter.z;
	pass.depthU = u.z;
	pass.depthV = v.z;
	return pass;
}
struct ShadowMapSunBlockers
{
	float sum;
	uint count;
};
ShadowMapSunBlockers ShadowMap_SunBlockers( ShadowMapSunChart c, Texture2D<float> map, float searchRadius, float endDepth )
{
	const ShadowMapSunPass pass = ShadowMap_SunPass( c, searchRadius, 0.0 );
	ShadowMapSunBlockers b = (ShadowMapSunBlockers)0;
	const float2 centerPixel = pass.pixel;
#if defined( PBR_DEFERRED_HLSLI ) && DX12_SUN_PCSS_BLOCKER_TAPS == 8
	[unroll]
#else
	[loop]
#endif
	for ( uint base = 0; base < DX12_SUN_PCSS_BLOCKER_TAPS; base += 4 )
	{
		[unroll] for ( uint tap = 0; tap < 4; ++tap )
		{
			const float2 disk = g_ShadowBlockerDisk[base + tap];
			const float2 pixel = pass.pixel + disk.x * pass.pixelU + disk.y * pass.pixelV;
			int2 texel = clamp( int2( floor( pixel ) ), int2( 0, 0 ), int2( c.rect.z - 1, c.rect.z - 1 ) );
			int3 address = int3( int2( c.rect.xy ) + texel, 0 );
			float stored = map.Load( address );
			// Reference is on the ACTUAL point-loaded texel center, not the Vogel ray.
			float2 loadedOffset = float2( texel ) + 0.5 - centerPixel;
			float reference = ShadowMap_SunTap( c, loadedOffset, true ).z;
			if ( stored < endDepth && stored < reference )
			{
				b.sum += reference - stored;
				++b.count;
			}
		}
	}
	return b;
}
// The full chart includes both layers. Exclude contact texels from its soft
// shadow before interpolation, not after the four depth comparisons have mixed.
float ShadowMap_SunVisibilityTap( ShadowMapSunChart c, Texture2D<float> map, ShadowMapSunPass pass, float2 disk, float endDepth )
{
	float2 pixel = pass.pixel + disk.x * pass.pixelU + disk.y * pass.pixelV;
	int2 first = int2( floor( pixel ) ) + int2( c.rect.xy );
	float4 stored = ShadowMap_SunDepthFootprint( map, first );
	float2 fraction = frac( pixel );
	float firstReference = pass.depth + disk.x * pass.depthU + disk.y * pass.depthV - dot( c.depthGradient, fraction );
	float4 references = firstReference + float4( 0.0, c.depthGradient.x, c.depthGradient.y, c.depthGradient.x + c.depthGradient.y );
	float4 lit = float4( min( references, endDepth ) <= stored );
	return lerp( lerp( lit.x, lit.y, fraction.x ), lerp( lit.z, lit.w, fraction.x ), fraction.y );
}
float ShadowMap_SunLayer( ShadowMapSunChart c, Texture2D<float> map, float endDepth, inout float2 diagnostics )
{
	float depthScale = ( c.depth.y - c.depth.x ) / c.depth.z;
	float searchRadius = ShadowMap_CappedRadius( cSunRadiance.w, c.clipCenter.z * depthScale );
	ShadowMapSunBlockers b = ShadowMap_SunBlockers( c, map, searchRadius, endDepth );
	if ( !b.count ) return 1.0;
	float radius = ShadowMap_CappedRadius( cSunRadiance.w, b.sum * depthScale / float( b.count ) );
	diagnostics = max( diagnostics, float2( float( b.count ) / DX12_SUN_PCSS_BLOCKER_TAPS, radius / DX12_SHADOW_PCSS_MAX_TEXELS ) );
	const ShadowMapSunPass pass = ShadowMap_SunPass( c, radius, 0.5 );
	float visibility = 0.0;
	// Issue independent gathers together. Avoid a fully unrolled 64-tap kernel on Extra.
#if defined( PBR_DEFERRED_HLSLI ) || defined( DX12_WATER_SHADOW_GATHER )
	const uint batch = 4;
#else
	const uint batch = 2;
#endif
	[loop] for ( uint base = 0; base < DX12_SUN_PCSS_FILTER_TAPS; base += batch )
	{
		[unroll] for ( uint tap = 0; tap < batch; ++tap )
			visibility += ShadowMap_SunVisibilityTap( c, map, pass, g_ShadowFilterDisk[base + tap], endDepth );
	}
	return visibility / DX12_SUN_PCSS_FILTER_TAPS;
}
// Called with a valid chart only, so the map validity is evaluated once.
float SampleSunPCSS( ShadowMapSunChart c, Texture2D<float> map, out float2 diagnostics )
{
	float result = 1.0;
	diagnostics = 0.0;
#if defined( PBR_LEAN )
	// The compact path keeps the affine depth compare for broad/grazing surfaces without restoring the kernel.
	result = ShadowMap_SunCompare( c, map, 0.0, ShadowMap_SunPreflight( c, 0.5 ) );
#else
	bool pcss = cShadowView0.z == DX12_SHADOW_FILTER_PCSS && cSunRadiance.w > 0.0;
	if ( pcss ) pcss = ShadowMap_SunPreflight( c, DX12_SHADOW_GUARD_TEXELS );
	if ( pcss )
	{
		float split = c.contactStart;
		bool layered = split > 0.0 && c.clipCenter.z > split;
		result = ShadowMap_SunLayer( c, map, layered ? split : 1.0, diagnostics );
		[branch] if ( layered && result > 0.0 )
		{
			// The lower-right chart shares XY and the far plane with cascade 0.
			// Remap the biased receiver and its gradients once, so the contact
			// search and filter run entirely in the clipped chart's depth units.
			float scale = rcp( 1.0 - split );
			c.rect.xy = c.rect.zz;
			c.clipCenter.z = ( c.clipCenter.z - split ) * scale;
			c.clipPlaneX.z *= scale;
			c.clipPlaneY.z *= scale;
			c.depthGradient *= scale;
			c.depth.x = lerp( c.depth.x, c.depth.y, split );
			result *= ShadowMap_SunLayer( c, map, 1.0, diagnostics );
		}
	}
	else result = ShadowMap_SunPCFChart( c, map );
#endif
	return result;
}
// CS:GO's cascade choice and blend (csm_common_pc_fxc.h, CSMComputeShadowing at CSM_MODE_HIGH). A cascade's square is the
// one ShadowMapsCSM_Fit fitted, [0,1] here; the guard band lies outside it.
float2 ShadowMap_CascadeUV( float4 clip, uint size )
{
	const float scale = float( size ) / float( size - 2 * DX12_SHADOW_GUARD_TEXELS );
	return clip.xy / clip.w * ( scale * float2( 0.5, -0.5 ) ) + 0.5;
}
// CSMRangeTestNonExpanded.
bool ShadowMap_CascadeHolds( float2 uv )
{
	return all( uv == saturate( uv ) );
}
// CSMComputeSplitLerpFactor with cl_csm_shadow_split_lerp_factor_range: 1 inside the inner square, falling to 0 over
// the outer fifth toward each edge.
static const float DX12_SUN_CSM_SPLIT_LERP_RANGE = 0.2;
float ShadowMap_CascadeSplitLerp( float2 uv )
{
	float2 inner = 1.0 - saturate( ( abs( uv - 0.5 ) - ( 0.5 - DX12_SUN_CSM_SPLIT_LERP_RANGE ) ) / DX12_SUN_CSM_SPLIT_LERP_RANGE );
	return inner.x * inner.y;
}
// The next cascade an edge blends into: the static sun map (4) after the last, where CS:GO fades to unshadowed.
uint ShadowMap_NextSunCascade( uint cascade )
{
	const uint next = cascade + 1;
	uint result = 4;
	if ( next < DX12_SHADOW_CSM_CASCADES && cCascadeRects[next].z > 0 ) result = next;
	return result;
}
// The first initialized cascade whose square holds p (4: none) and the share it keeps against the next one.
uint ShadowMap_SunCascade( float3 p, out float keep )
{
	uint result = 4;
	keep = 1.0;
	if ( ( cShadowView1.w & DX12_SHADOW_VIEW_CSM_VALID ) != 0 )
	{
		[loop] for ( uint i = 0; i < DX12_SHADOW_CSM_CASCADES; ++i )
		{
			if ( cCascadeRects[i].z == 0 ) continue;
			float2 uv = ShadowMap_CascadeUV( mul( cSunWorldToClip[i], float4( p, 1.0 ) ), cCascadeRects[i].z );
			if ( ShadowMap_CascadeHolds( uv ) )
			{
				result = i;
				keep = ShadowMap_CascadeSplitLerp( uv );
				break;
			}
		}
	}
	return result;
}
// CS:GO's quadratic radial fade between cSunBasisX.w and cSunTravel.w from the eye; 1 leaves only the static sun map.
float ShadowMap_SunCascadeFade( float3 p )
{
	const float3 delta = p - cEyePosition.xyz;
	const float start = cSunBasisX.w, end = cSunTravel.w;
	float result = 1.0;
	if ( end > start ) result = saturate( ( dot( delta, delta ) - start * start ) / ( end * end - start * start ) );
	return result;
}
// Complete results (visibility, blocker fraction, filter radius) share selection and blending. Invalid CSM never
// dilutes the static visibility with white: its share goes to the static sun map. charted reports whether any entry
// sampled a valid chart (or the sun-sky tile hid the receiver); csmWeight is the summed weight of valid cascade entries.
float3 ShadowMap_SunResultAfterSky( ShadowMapReceiver r, float invalidVisibility, out bool charted, out float csmWeight )
{
	charted = false;
	csmWeight = 0.0;
	float keep;
	const uint first = ShadowMap_SunCascade( r.positionWS, keep );
	const bool cascaded = first < DX12_SHADOW_CSM_CASCADES;
	const uint second = cascaded ? ShadowMap_NextSunCascade( first ) : 4;
	const float fade = cascaded ? ShadowMap_SunCascadeFade( r.positionWS ) : 1.0;
#if defined( PBR_DEFERRED_HLSLI )
	// Outside CSM, skip the two zero-weight cascade entries. Within it, stop
	// once the first valid chart has taken the entire weight.
	const uint startEntry = fade == 1.0 ? 2u : 0u;
#else
	const uint startEntry = 0u;
#endif
	// The static map holds the receiver's own mesh: its footprint starts outside the faceted surface, two texels along
	// the projected vertex normal.
	const float3 lateral = r.vertexNormalWS - cSunTravel.xyz * dot( r.vertexNormalWS, cSunTravel.xyz );
	float3 result = 0.0;
	float staticWeight = fade;
	// Entries: the cascade, the one its edge blends into, then the static sun map, which takes every share the others
	// could not serve.
	[loop] for ( uint entry = startEntry; entry < 3; ++entry )
	{
		const uint mapIndex = entry == 0 ? first : entry == 1 ? second : 4;
		const float weight = entry == 2 ? staticWeight : ( 1.0 - fade ) * ( entry == 0 ? keep : 1.0 - keep );
		if ( weight <= 0.0 ) continue;
		const bool cascade = mapIndex < DX12_SHADOW_CSM_CASCADES;
		if ( entry < 2 && !cascade ) { staticWeight += weight; continue; }
		const float3 p = cascade ? r.positionWS : r.positionWS + lateral * ( 2.0 * cShadowDepthRecords[4].z );
		ShadowMapSunChart c = ShadowMap_MakeSunChart( mapIndex, p, r.planeNormalWS );
		float3 mapResult = float3( invalidVisibility, 0.0, 0.0 );
		if ( c.valid )
		{
			float2 diagnostics;
			float visibility;
			[branch] if ( cascade ) visibility = SampleSunPCSS( c, g_PbrCascadeAtlas, diagnostics );
			else visibility = SampleSunPCSS( c, g_PbrStaticSun, diagnostics );
			mapResult = float3( visibility, diagnostics );
			charted = true;
			if ( cascade ) csmWeight += weight;
		}
		else if ( cascade ) { staticWeight += weight; continue; }
		result += weight * mapResult;
#if defined( PBR_DEFERRED_HLSLI )
		if ( entry == 0u && keep == 1.0 && fade == 0.0 ) break;
#endif
	}
	return result;
}
float3 ShadowMap_SunResultCharted( ShadowMapReceiver r, float invalidVisibility, out bool charted, out float csmWeight )
{
	[branch] if ( ShadowMap_SunSkyHidden( r.positionWS ) )
	{
		charted = true;
		csmWeight = 0.0;
		return 0.0;
	}
	return ShadowMap_SunResultAfterSky( r, invalidVisibility, charted, csmWeight );
}
// Inside valid CSM coverage the cascades already hold the static casters, so the baked mask only vetoes beyond about
// a texel of any lit texel; elsewhere the interpolated scalar caps exactly.
float ShadowMap_SunCap( ShadowMapReceiver r, float csmWeight )
{
	return lerp( r.bakedSunVisibility, r.bakedSunDilated, saturate( csmWeight ) );
}

#endif
