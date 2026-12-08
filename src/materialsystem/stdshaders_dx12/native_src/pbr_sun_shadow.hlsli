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
	float4 cSunTravel;              // xyz light->receiver, w = CSM far f
	float4 cSunBasisX;              // xyz stable light-space X, w = 0.9*f
	float4 cSunBasisY;              // xyz stable light-space Y, w = 0
	float4 cEyePosition;            // xyz; w = CSM near n
	float4 cViewForward;            // xyz; w = shadow filter dither control
	float4 cCascadeSplits;          // s1, s2, s3, s4 (= f)
	float4 cCascadeBlend;           // w1, w2, w3 half blend widths; w = 0
	float4 cShadowDepthRecords[DX12_SHADOW_SUN_MAP_COUNT]; // near, far, worldUnitsPerTexel, axial bias in texels
	row_major float4x4 cSunWorldToClip[DX12_SHADOW_CSM_CASCADES];
	row_major float4x4 cStaticSunWorldToClip;
	uint4 cCascadeRects[DX12_SHADOW_CSM_CASCADES];          // slotX, slotY, slotSize, 0
	uint4 cStaticSunRect;                                   // 0, 0, 4096, 0
	uint4 cSunIdentity;                                     // sun lightId, sunStyle, tile words per tile, bits(binsPerUnit)
};
#endif

static const float2 g_ShadowPCFOffsets[4] =
{
	float2( -0.5, -0.5 ), float2( 0.5, -0.5 ),
	float2( -0.5, 0.5 ), float2( 0.5, 0.5 )
};

// The sun receiver of a deferred pixel: position, the plane normal rebuilt from depth, the vertex normal for the
// terminator offset, the baked sun scalar and its dilation, and the viewport pixel for the contact mask.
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
float3 ShadowMap_SunReceiverCenter( float3 p, float3 planeNormal, float4 depth )
{
	const float3 offset = depth.w > 0.0 ? -cSunTravel.xyz * depth.w : planeNormal * 0.5;
	return p + offset * depth.z;
}
bool ShadowMap_SunProjectionValid( row_major float4x4 worldToClip, float4 depth, uint size, float3 p, float3 normal )
{
	bool result = false;
	if ( !( depth.y <= depth.x || depth.z <= 0.0 || !ShadowMap_InCore( mul( worldToClip, float4( p, 1.0 ) ), size ) ) )
	{
		float4 centerClip = mul( worldToClip, float4( ShadowMap_SunReceiverCenter( p, normal, depth ), 1.0 ) );
		result = centerClip.w > 0.0 && centerClip.z >= 0.0 && centerClip.z <= centerClip.w;
	}
	return result;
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
	float2 atlasSize;
	float centerAxial;
	float4 clipCenter;
	float4 clipAxisX, clipAxisY;
	float4 clipPlaneX, clipPlaneY;
	float2 depthGradient;
	bool planeValid;
	uint mapIndex;
	bool valid;
};
ShadowMapSunChart ShadowMap_MakeSunChart( uint mapIndex, float3 p, float3 normal )
{
	ShadowMapSunChart c = (ShadowMapSunChart)0;
	c.mapIndex = mapIndex;
	row_major float4x4 worldToClip;
	if ( mapIndex < DX12_SHADOW_CSM_CASCADES )
	{
		worldToClip = cSunWorldToClip[mapIndex];
		c.rect = cCascadeRects[mapIndex];
	}
	else
	{
		worldToClip = cStaticSunWorldToClip;
		c.rect = cStaticSunRect;
	}
	c.depth = cShadowDepthRecords[mapIndex];
	c.valid = ShadowMap_SunSlotInitialized( mapIndex ) && ShadowMap_SunProjectionValid( worldToClip, c.depth, c.rect.z, p, normal );
	float planeDenominator = dot( normal, cSunTravel.xyz );
	c.clipCenter = mul( worldToClip, float4( ShadowMap_SunReceiverCenter( p, normal, c.depth ), 1.0 ) );
	c.centerAxial = c.depth.x;
	c.atlasSize = 1.0;
	if ( c.valid )
	{
		c.centerAxial += ( c.clipCenter.z / c.clipCenter.w ) * ( c.depth.y - c.depth.x );
		// Texture v points down, whereas the world basis Y / clip Y points up.
		float3 dx = cSunBasisX.xyz * c.depth.z;
		float3 dy = -cSunBasisY.xyz * c.depth.z;
		c.clipAxisX = mul( worldToClip, float4( dx, 0.0 ) );
		c.clipAxisY = mul( worldToClip, float4( dy, 0.0 ) );
		c.clipPlaneX = c.clipAxisX;
		c.clipPlaneY = c.clipAxisY;
		c.planeValid = planeDenominator != 0.0 && abs( planeDenominator ) >= 1e-4 * length( cSunTravel.xyz );
		if ( c.planeValid )
		{
			dx -= cSunTravel.xyz * ( dot( normal, dx ) / planeDenominator );
			dy -= cSunTravel.xyz * ( dot( normal, dy ) / planeDenominator );
			c.clipPlaneX = mul( worldToClip, float4( dx, 0.0 ) );
			c.clipPlaneY = mul( worldToClip, float4( dy, 0.0 ) );
			c.depthGradient = float2( c.clipPlaneX.z, c.clipPlaneY.z ) / c.clipCenter.w;
		}
		uint width = 0, height = 0;
		if ( mapIndex < DX12_SHADOW_CSM_CASCADES ) g_PbrCascadeAtlas.GetDimensions( width, height );
		else g_PbrStaticSun.GetDimensions( width, height );
		c.atlasSize = float2( width, height );
	}
	return c;
}
float4 ShadowMap_SunClip( ShadowMapSunChart c, float2 offset, bool usePlane )
{
	float4 stepX = usePlane ? c.clipPlaneX : c.clipAxisX;
	float4 stepY = usePlane ? c.clipPlaneY : c.clipAxisY;
	return c.clipCenter + offset.x * stepX + offset.y * stepY;
}
// The receiver plane is admitted only while every footprint tap stays inside the cascade AND within a few checked
// footprints of the center depth.
bool ShadowMap_SunPreflight( ShadowMapSunChart c, float footprint )
{
	bool result = c.planeValid;
	if ( result )
	{
		float planeAxialLimit = 4.0 * max( footprint, 1.0 ) * c.depth.z;
		[loop] for ( uint i = 0; i < 4; ++i )
		{
			float4 clip = ShadowMap_SunClip( c, g_ShadowPCFOffsets[i] * ( 2.0 * footprint ), true );
			if ( clip.w <= 0.0 ) { result = false; break; }
			float axial = c.depth.x + clip.z / clip.w * ( c.depth.y - c.depth.x );
			if ( axial <= 0.0 || axial < c.depth.x || axial > c.depth.y || abs( axial - c.centerAxial ) > planeAxialLimit ) { result = false; break; }
		}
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
float4 ShadowMap_SunDepthFootprint( ShadowMapSunChart c, int2 first )
{
	if ( c.mapIndex < DX12_SHADOW_CSM_CASCADES )
		return float4( g_PbrCascadeAtlas.Load( int3( first, 0 ) ),
			g_PbrCascadeAtlas.Load( int3( first + int2( 1, 0 ), 0 ) ),
			g_PbrCascadeAtlas.Load( int3( first + int2( 0, 1 ), 0 ) ),
			g_PbrCascadeAtlas.Load( int3( first + int2( 1, 1 ), 0 ) ) );
	return float4( g_PbrStaticSun.Load( int3( first, 0 ) ),
		g_PbrStaticSun.Load( int3( first + int2( 1, 0 ), 0 ) ),
		g_PbrStaticSun.Load( int3( first + int2( 0, 1 ), 0 ) ),
		g_PbrStaticSun.Load( int3( first + int2( 1, 1 ), 0 ) ) );
}
float ShadowMap_SunCompare( ShadowMapSunChart c, float2 offset, bool usePlane )
{
	float result = 1.0;
	if ( c.valid )
	{
		float4 clip = ShadowMap_SunClip( c, offset, usePlane );
		float2 atlasUV = ( float2( c.rect.xy ) + ShadowMap_ClipUV( clip ) * c.rect.z ) / c.atlasSize;
		float reference = usePlane ? clip.z / clip.w : ( c.centerAxial - c.depth.x ) / ( c.depth.y - c.depth.x );
		if ( usePlane )
		{
			float2 pixel = ShadowMap_ClipUV( clip ) * c.rect.z - 0.5;
			int2 first = int2( floor( pixel ) ) + int2( c.rect.xy );
			float4 stored = ShadowMap_SunDepthFootprint( c, first );
			result = ShadowMap_ComparePlaneTexels( stored, reference, c.depthGradient, frac( pixel ) );
		}
		else if ( c.mapIndex < DX12_SHADOW_CSM_CASCADES ) result = g_PbrCascadeAtlas.SampleCmpLevelZero( g_ShadowCmpSampler, atlasUV, reference );
		else result = g_PbrStaticSun.SampleCmpLevelZero( g_ShadowCmpSampler, atlasUV, reference );
	}
	return result;
}
float ShadowMap_SunPCFChart( ShadowMapSunChart c )
{
	float result = 1.0;
	if ( c.valid )
	{
		bool usePlane = ShadowMap_SunPreflight( c, 0.5 * ShadowDither_PCFPreflightScale() );
		float visibility = 0.0;
		[loop] for ( uint i = 0; i < 4; ++i ) visibility += ShadowMap_SunCompare( c, ShadowDither_Rotate( g_ShadowPCFOffsets[i] ), usePlane );
		result = visibility * 0.25;
	}
	return result;
}
struct ShadowMapSunBlockers
{
	float sum;
	uint count;
	float nearest, farthest;
};
ShadowMapSunBlockers ShadowMap_SunBlockers( ShadowMapSunChart c, float searchRadius )
{
	ShadowMapSunBlockers b = (ShadowMapSunBlockers)0;
	b.farthest = 1.0;
	float2 centerUV = ShadowMap_ClipUV( c.clipCenter );
	float depthRange = c.depth.y - c.depth.x;
	[loop] for ( uint base = 0; base < DX12_SUN_PCSS_BLOCKER_TAPS; base += 4 )
	{
		[unroll] for ( uint tap = 0; tap < 4; ++tap )
		{
			uint i = base + tap;
			float2 offset = ShadowDither_Rotate( g_ShadowBlockerDisk[i] ) * searchRadius;
			float4 clip = ShadowMap_SunClip( c, offset, true );
			int2 texel = clamp( int2( floor( ShadowMap_ClipUV( clip ) * c.rect.z ) ), int2( 0, 0 ), int2( c.rect.z - 1, c.rect.z - 1 ) );
			int3 address = int3( int2( c.rect.xy ) + texel, 0 );
			float stored = 1.0;
			if ( c.mapIndex < DX12_SHADOW_CSM_CASCADES ) stored = g_PbrCascadeAtlas.Load( address );
			else stored = g_PbrStaticSun.Load( address );
			// Reference is on the ACTUAL point-loaded texel center, not the Vogel ray.
			float2 loadedOffset = float2( texel ) + 0.5 - centerUV * c.rect.z;
			float4 loadedClip = ShadowMap_SunClip( c, loadedOffset, true );
			float reference = loadedClip.z / loadedClip.w;
			if ( stored < 1.0 && stored < reference )
			{
				b.sum += c.depth.x + stored * depthRange;
				++b.count;
				b.nearest = max( b.nearest, stored );
				b.farthest = min( b.farthest, stored );
			}
		}
	}
	return b;
}
// One plane-corrected bilinear PCSS tap, evaluated three ways from one set of loads: x every blocker, y only
// near-layer blockers (stored >= splitStored), z only far-layer blockers.
float3 ShadowMap_SunCompareLayers( ShadowMapSunChart c, float2 offset, float splitStored )
{
	float4 clip = ShadowMap_SunClip( c, offset, true );
	float2 pixel = ShadowMap_ClipUV( clip ) * c.rect.z - 0.5;
	int2 first = int2( floor( pixel ) ) + int2( c.rect.xy );
	float4 stored = ShadowMap_SunDepthFootprint( c, first );
	float2 fraction = frac( pixel );
	float firstReference = clip.z / clip.w - dot( c.depthGradient, fraction );
	float4 references = firstReference + float4( 0.0, c.depthGradient.x, c.depthGradient.y, c.depthGradient.x + c.depthGradient.y );
	float4 lit = float4( references <= stored );
	float4 nearBlocker = float4( stored >= splitStored );
	float4 weights = float4( ( 1.0 - fraction.x ) * ( 1.0 - fraction.y ), fraction.x * ( 1.0 - fraction.y ),
		( 1.0 - fraction.x ) * fraction.y, fraction.x * fraction.y );
	return float3( dot( lit, weights ), dot( max( lit, 1.0 - nearBlocker ), weights ), dot( max( lit, nearBlocker ), weights ) );
}
float3 ShadowMap_SunFilter( ShadowMapSunChart c, float filterRadius, float splitStored )
{
	float3 visibility = 0.0;
	[loop] for ( uint base = 0; base < DX12_SUN_PCSS_FILTER_TAPS; base += 2 )
	{
		[unroll] for ( uint tap = 0; tap < 2; ++tap )
			visibility += ShadowMap_SunCompareLayers( c, ShadowDither_Rotate( g_ShadowFilterDisk[base + tap] ) * filterRadius, splitStored );
	}
	return visibility / DX12_SUN_PCSS_FILTER_TAPS;
}
static const float DX12_SUN_PCSS_LAYER_RATIO_START = 6.0;
static const float DX12_SUN_PCSS_LAYER_RATIO_WIDTH = 4.0;
// Called with a valid chart only, so the map validity is evaluated once.
float SampleSunPCSS( ShadowMapSunChart c, out float2 diagnostics )
{
	float result = 1.0;
	diagnostics = 0.0;
#if defined( PBR_LEAN )
	// The compact path keeps the affine depth compare for broad/grazing surfaces without restoring the kernel.
	result = ShadowMap_SunCompare( c, 0.0, ShadowMap_SunPreflight( c, 0.5 ) );
#else
	bool pcss = cShadowView0.z == DX12_SHADOW_FILTER_PCSS && cSunRadiance.w > 0.0;
	if ( pcss ) pcss = ShadowMap_SunPreflight( c, DX12_SHADOW_GUARD_TEXELS );
	if ( pcss )
	{
		float searchRadius = ShadowMap_CappedRadius( cSunRadiance.w, max( 0.0, c.centerAxial - c.depth.x ) / c.depth.z );
		ShadowMapSunBlockers b = ShadowMap_SunBlockers( c, searchRadius );
		diagnostics.x = float( b.count ) / DX12_SUN_PCSS_BLOCKER_TAPS;
		if ( b.count > 0 )
		{
			float depthRange = c.depth.y - c.depth.x;
			float meanBlocker = b.sum / float( b.count );
			float filterRadius = ShadowMap_CappedRadius( cSunRadiance.w, max( 0.0, c.centerAxial - meanBlocker ) / c.depth.z );
			diagnostics.y = filterRadius / DX12_SHADOW_PCSS_MAX_TEXELS;
			float nearestDistance = max( c.centerAxial - ( c.depth.x + b.nearest * depthRange ), c.depth.z );
			float farthestDistance = max( c.centerAxial - ( c.depth.x + b.farthest * depthRange ), c.depth.z );
			float layered = saturate( ( farthestDistance / nearestDistance - DX12_SUN_PCSS_LAYER_RATIO_START ) / DX12_SUN_PCSS_LAYER_RATIO_WIDTH );
			float splitStored = ( c.centerAxial - sqrt( nearestDistance * farthestDistance ) - c.depth.x ) / depthRange;
			float2 classic = ShadowMap_SunFilter( c, filterRadius, splitStored ).xz;
			result = classic.x;
			[branch] if ( layered > 0.0 && classic.x > 1.0 / 255.0 && classic.x < 254.0 / 255.0 )
			{
				float nearRadius = ShadowMap_CappedRadius( cSunRadiance.w, nearestDistance / c.depth.z );
				float nearVisibility = ShadowMap_SunFilter( c, nearRadius, splitStored ).y;
				result = lerp( classic.x, nearVisibility * classic.y, layered );
			}
		}
	}
	else result = ShadowMap_SunPCFChart( c );
#endif
	return result;
}
// Select by camera-forward distance, NEVER Euclidean camera distance.
uint ShadowMap_Cascade( float distance )
{
	uint result = 3;
	if ( distance < cCascadeSplits.x ) result = 0;
	else if ( distance < cCascadeSplits.y ) result = 1;
	else if ( distance < cCascadeSplits.z ) result = 2;
	return result;
}
bool ShadowMap_SunMapValid( uint mapIndex, float3 p, float3 normal )
{
	bool result = false;
	if ( ShadowMap_SunSlotInitialized( mapIndex ) )
	{
		if ( mapIndex < DX12_SHADOW_CSM_CASCADES ) result = ShadowMap_SunProjectionValid( cSunWorldToClip[mapIndex], cShadowDepthRecords[mapIndex], cCascadeRects[mapIndex].z, p, normal );
		else result = ShadowMap_SunProjectionValid( cStaticSunWorldToClip, cShadowDepthRecords[4], cStaticSunRect.z, p, normal );
	}
	return result;
}
// Complete results (visibility, blocker fraction, filter radius) share selection and blending. Invalid CSM never
// dilutes the static visibility with white. charted reports whether any entry sampled a valid chart; csmWeight is the
// summed weight of valid cascade entries.
float3 ShadowMap_SunResultCharted( ShadowMapReceiver r, float invalidVisibility, out bool charted, out float csmWeight )
{
	uint map0 = 4, map1 = 4, map2 = 4;
	float weight0 = 1.0, weight1 = 0.0, weight2 = 0.0;
	uint entryCount = 1;
	float distance = dot( r.positionWS - cEyePosition.xyz, cViewForward.xyz );
	float farDistance = cSunTravel.w;
	// Every chart includes the receiver's own mesh: start the footprint outside the faceted surface, two texels along
	// the projected vertex normal.
	float3 lateral = r.vertexNormalWS - cSunTravel.xyz * dot( r.vertexNormalWS, cSunTravel.xyz );
	if ( ( cShadowView1.w & DX12_SHADOW_VIEW_CSM_VALID ) != 0 && farDistance > cEyePosition.w && distance >= cEyePosition.w && distance < farDistance )
	{
		uint first = ShadowMap_Cascade( distance );
		uint second = first;
		float blend = 0.0;
		[loop] for ( uint i = 0; i < 3; ++i )
		{
			float split = cCascadeSplits[i];
			float width = cCascadeBlend[i];
			if ( width > 0.0 && distance >= split - width && distance <= split + width )
			{
				first = i;
				second = i + 1;
				blend = saturate( ( distance - ( split - width ) ) / ( 2.0 * width ) );
			}
		}
		bool firstValid = ShadowMap_SunMapValid( first, r.positionWS + lateral * ( 2.0 * cShadowDepthRecords[first].z ), r.planeNormalWS );
		bool secondValid = second != first && ShadowMap_SunMapValid( second, r.positionWS + lateral * ( 2.0 * cShadowDepthRecords[second].z ), r.planeNormalWS );
		if ( firstValid || secondValid )
		{
			float coverage = 1.0 - smoothstep( 0.9 * farDistance, farDistance, distance );
			entryCount = 0;
			if ( firstValid )
			{
				map0 = first;
				weight0 = coverage * ( secondValid ? 1.0 - blend : 1.0 );
				entryCount = 1;
			}
			if ( secondValid )
			{
				float secondWeight = coverage * ( firstValid ? blend : 1.0 );
				if ( entryCount == 0 ) { map0 = second; weight0 = secondWeight; }
				else { map1 = second; weight1 = secondWeight; }
				++entryCount;
			}
			if ( coverage < 1.0 )
			{
				if ( entryCount == 1 ) { map1 = 4; weight1 = 1.0 - coverage; }
				else { map2 = 4; weight2 = 1.0 - coverage; }
				++entryCount;
			}
		}
	}
	float3 result = 0.0;
	charted = false;
	csmWeight = 0.0;
	[loop] for ( uint entry = 0; entry < entryCount; ++entry )
	{
		float weight = entry == 0 ? weight0 : entry == 1 ? weight1 : weight2;
		if ( weight <= 0.0 ) continue;
		uint mapIndex = entry == 0 ? map0 : entry == 1 ? map1 : map2;
		float3 mapResult = float3( invalidVisibility, 0.0, 0.0 );
		ShadowMapSunChart c = ShadowMap_MakeSunChart( mapIndex, r.positionWS + lateral * ( 2.0 * cShadowDepthRecords[mapIndex].z ), r.planeNormalWS );
		if ( c.valid )
		{
			float2 diagnostics;
			float visibility = SampleSunPCSS( c, diagnostics );
			mapResult = float3( visibility, diagnostics );
			charted = true;
			if ( mapIndex < DX12_SHADOW_CSM_CASCADES ) csmWeight += weight;
		}
		result += weight * mapResult;
	}
	return result;
}
// Inside valid CSM coverage the cascades already hold the static casters, so the baked mask only vetoes beyond about
// a texel of any lit texel; elsewhere the interpolated scalar caps exactly.
float ShadowMap_SunCap( ShadowMapReceiver r, float csmWeight )
{
	return lerp( r.bakedSunVisibility, r.bakedSunDilated, saturate( csmWeight ) );
}

#endif
