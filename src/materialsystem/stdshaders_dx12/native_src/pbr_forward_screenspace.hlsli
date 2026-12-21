// Scoped forward textures and camera published by the client before water, translucency, or viewmodel draws.
// Ordinary PBR uses radiance mips 1+ from before SSR; water uses the opaque framebuffer at mip zero.
// Viewmodels also receive the GTAO term if their depths were present when it was computed.
//
// Reflection: one ray per pixel, clipped to the opaque camera and marched in screen pixels with perspective-correct
// depth, then binary-refined. A hit replaces the cubemap term like ssr_composite_cs51 does: C * K - confidence * E.
// Occlusion: the term multiplies the pixel's lit colour before fog, exactly what gtao_apply_ps51 does to the scene.
#ifndef PBR_FORWARD_SCREENSPACE_HLSLI
#define PBR_FORWARD_SCREENSPACE_HLSLI
#ifdef SSR_WATER
#define g_ScreenSSRScene DX12SSRWaterColor
#else
#define g_ScreenSSRScene DX12SSRForwardColor
#endif
#define g_ScreenSSRDepth DX12SSRViewDepth
#define g_ScreenAO DX12GTAOViewModel
#include "ssr_ray.hlsli"

Texture2D<float4> g_ScreenSSRScene : register( t5, space6 );
Texture2D<float> g_ScreenSSRDepth : register( t6, space6 );
Texture2D<float> g_ScreenAO : register( t7, space6 );

cbuffer DX12SSRForward : register( b3, space6 )
{
	row_major float4x4 gForwardWorldToClip;
	float4 gForwardViewport;
	float4 gForwardLimits; // distance, thickness, normal bias, first ray distance
	float4 gForwardFade;   // edge fade in pixels
	uint4 gForwardControl; // steps/refinements/flags, packed AO extent
};

// gForwardControl.x: steps (bits 0-7), refinements (8-15), and these flags.
static const uint PBR_FORWARD_SSR = 0x10000u;
static const uint PBR_FORWARD_AO = 0x20000u;
static const uint PBR_FORWARD_AO_PACKED = 0x40000u; // the term is stored / 1.5 (gtao_main_cs51)
static const uint PBR_FORWARD_SSR_DEBUG = 0x80000u;

#ifndef SSR_WATER
#include "ssr_adaptive.hlsli"
static const uint PBR_FORWARD_ADAPTIVE = 0x100000u;
static const uint PBR_FORWARD_BUDGET_DEBUG = 0x200000u;

float SSR_ForwardBudgetRoughness( float roughness )
{
	// The legacy Phong adapter caps the exponent at 150, so even polished glass arrives at
	// (2/152)^0.25 = 0.339. Remap only the step ramp, not the reflection lobe or its fade.
	if ( g_Misc.z != 0.0 )
		return 0.25 + 0.20 * saturate( ( roughness - 0.34 ) / ( 0.45 - 0.34 ) );
	return roughness;
}
#endif

bool PBR_ForwardSSREnabled()
{
	return ( gForwardControl.x & PBR_FORWARD_SSR ) != 0u;
}

#ifndef SSR_WATER
float3 PBR_ForwardSSRDebug( float3 color, float confidence, float roughness )
{
	if ( ( gForwardControl.x & PBR_FORWARD_SSR_DEBUG ) == 0u )
		return color;
	if ( gForwardControl.x & PBR_FORWARD_BUDGET_DEBUG )
		return SSR_BudgetColor( confidence >= 0.0, SSR_ForwardBudgetRoughness( roughness ), gForwardControl.x & 0xffu,
			( gForwardControl.x & PBR_FORWARD_ADAPTIVE ) != 0u );
	return confidence >= 0.0 ? float3( 1.0 - confidence, confidence, 0.0 ) : 0.0;
}
#endif

float SSR_ForwardSeparation( float2 local, float invW )
{
	const int2 texel = clamp( int2( floor( local ) ), 0, int2( gForwardViewport.zw ) - 1 );
	return rcp( invW ) - g_ScreenSSRDepth.Load( int3( texel, 0 ) );
}

// Bilinear t5 at a viewport-local full-resolution pixel. t5 mip m is scene mip m + 1 (texel centres at (i + 0.5) * 2^(m+1)).
float3 SSR_ForwardSceneBilinear( float2 local, uint mip, uint2 baseSize )
{
	const int2 last = int2( max( baseSize >> mip, 1u ) ) - 1;
	const float2 p = max( local, 0.0 ) * exp2( -float( mip + 1u ) ) - 0.5;
	const float2 f = frac( p );
	const int2 base = int2( floor( p ) );
	const int2 i0 = clamp( base, 0, last ), i1 = clamp( base + 1, 0, last );
	const float3 a = g_ScreenSSRScene.Load( int3( i0.x, i0.y, mip ) ).rgb, b = g_ScreenSSRScene.Load( int3( i1.x, i0.y, mip ) ).rgb;
	const float3 c = g_ScreenSSRScene.Load( int3( i0.x, i1.y, mip ) ).rgb, d = g_ScreenSSRScene.Load( int3( i1.x, i1.y, mip ) ).rgb;
	return lerp( lerp( a, b, f.x ), lerp( c, d, f.x ), f.y );
}

// Return viewport-local hit XY, normalized ray distance, inverse W, and penetration into the hit.
bool SSR_TraceForward( float3 start, float3 R, float2 svPos, out float4 hit, out float penetration, uint steps )
{
	hit = 0.0;
	penetration = 0.0;
	// Halving the budget at most doubles the stride. Keep the half-pixel refinement guarantee.
	const uint refinements = ( ( gForwardControl.x >> 8u ) & 0xffu ) + ( steps < ( gForwardControl.x & 0xffu ) ? 1u : 0u );
	const float maxDistance = gForwardLimits.x, thickness = gForwardLimits.y;
	// P and R are in world space, even for a viewmodel. Its raster FOV and compressed device depth are
	// irrelevant here: trace with the opaque projection and compare to opaque linear view depth.
	const float4 clipStart = mul( gForwardWorldToClip, float4( start, 1.0 ) );
	const float4 clipEnd = mul( gForwardWorldToClip, float4( start + R * maxDistance, 1.0 ) );
	float t0, t1;
	if ( !SSR_ClipSegment( clipStart, clipEnd, t0, t1 ) )
		return false;
	const float4 q0 = lerp( clipStart, clipEnd, t0 ), q1 = lerp( clipStart, clipEnd, t1 );
	const float2 viewport = gForwardViewport.zw;
	const float2 pixel0 = SSR_ClipToPixel( q0, viewport ), pixel1 = SSR_ClipToPixel( q1, viewport );
	const float invW0 = rcp( q0.w ), invW1 = rcp( q1.w );
	const float2 span = abs( pixel1 - pixel0 );
	const uint count = min( steps, max( 1u, uint( ceil( max( span.x, span.y ) ) ) ) );
	const float jitter = frac( 52.9829189 * frac( dot( svPos, float2( 0.06711056, 0.00583715 ) ) ) );
	// Keep an actual front-side sample. A clipped entry may be behind the first opaque surface.
	float previousU = 0.0, previousSeparation = SSR_ForwardSeparation( pixel0, invW0 ), hitU = -1.0;
	float2 hitLocal = 0.0;
	[loop] for ( uint step = 1u; step <= count && hitU < 0.0; ++step )
	{
		// Spend the step budget on the visible part of the ray, not on world units behind the near
		// receiver. Include the interval endpoint so subpixel rays still test the complete depth span.
		const float u = step == count ? 1.0 : ( float( step ) - jitter ) / float( count );
		const float2 local = lerp( pixel0, pixel1, u );
		const float separation = SSR_ForwardSeparation( local, lerp( invW0, invW1, u ) );
		[branch] if ( previousSeparation <= 0.0 && separation > 0.0 )
		{
			float lo = previousU, hi = u, hiSeparation = separation;
			[loop] for ( uint r = 0u; r < refinements; ++r )
			{
				const float mid = 0.5 * ( lo + hi );
				const float midSeparation = SSR_ForwardSeparation( lerp( pixel0, pixel1, mid ), lerp( invW0, invW1, mid ) );
				if ( midSeparation > 0.0 )
				{
					hi = mid;
					hiSeparation = midSeparation;
				}
				else
					lo = mid;
			}
			if ( hiSeparation <= thickness )
			{
				hitU = hi;
				hitLocal = lerp( pixel0, pixel1, hi );
				penetration = hiSeparation;
			}
		}
		previousU = u;
		previousSeparation = separation;
	}
	[branch] if ( hitU < 0.0 )
		return false;
	const float hitInvW = lerp( invW0, invW1, hitU );
	const float hitT = lerp( t0 * invW0, t1 * invW1, hitU ) / hitInvW;
	hit = float4( hitLocal, hitT, hitInvW );
	return true;
}

float SSR_ForwardEdgeFade( float2 hitLocal, float hitT )
{
	const float2 viewport = gForwardViewport.zw;
	const float edge = min( min( hitLocal.x, hitLocal.y ), min( viewport.x - hitLocal.x, viewport.y - hitLocal.y ) );
	return saturate( edge / max( gForwardFade.x, 1.0 ) ) * ( 1.0 - smoothstep( 0.8, 1.0, hitT ) );
}

#ifndef SSR_WATER
// Forward receivers have no deferred handoff. Classify their own material, not the opaque pixel behind it.
float3 PBR_ForwardCorrection( PBRSurface s, float3 P, float2 svPos, float3 response, float3 environment,
	out float confidence )
{
	confidence = -1.0;
	[branch] if ( !PBR_ForwardSSREnabled() || !any( response > 0.0 ) )
		return 0.0;
	const bool adaptive = ( gForwardControl.x & PBR_FORWARD_ADAPTIVE ) != 0u;
	float weight = adaptive ? SSR_ReplacementWeight( s.roughness, s.NdotV, s.F0, response,
		environment * LINEAR_LIGHT_SCALE ) : 1.0;
	[branch] if ( weight == 0.0 )
		return 0.0;
	confidence = 0.0;
	const uint steps = SSR_MarchSteps( gForwardControl.x & 0xffu, SSR_ForwardBudgetRoughness( s.roughness ), adaptive );
	const float3 R = reflect( -s.V, s.N );
	const float3 start = P + s.N * gForwardLimits.z + R * gForwardLimits.w;
	float4 hit;
	float penetration;
	[branch] if ( !SSR_TraceForward( start, R, svPos, hit, penetration, steps ) )
		return 0.0;
	// A wider lobe sees a larger footprint around the same mirror hit. t5 starts at scene mip 1;
	// mip 0 of the underlying texture has already been reused for the opaque composite delta.
	const float footprint = s.roughness * s.roughness * hit.z * gForwardLimits.x * hit.w * gForwardViewport.w;
	uint mipWidth, mipHeight, mipCount;
	g_ScreenSSRScene.GetDimensions( 0, mipWidth, mipHeight, mipCount );
	// Trilinear between the two mips around the footprint: one unfiltered texel of a coarse mip shows as a block.
	const float level = clamp( log2( max( footprint * 0.5, 1.0 ) ), 0.0, float( mipCount - 1u ) );
	const uint mip0 = uint( level ), mip1 = min( mip0 + 1u, mipCount - 1u );
	const uint2 baseSize = uint2( mipWidth, mipHeight );
	const float3 radiance = lerp( SSR_ForwardSceneBilinear( hit.xy, mip0, baseSize ),
		SSR_ForwardSceneBilinear( hit.xy, mip1, baseSize ), level - float( mip0 ) );
	confidence = weight * SSR_ForwardEdgeFade( hit.xy, hit.z );
	return radiance * response * ( confidence / LINEAR_LIGHT_SCALE ) - confidence * environment;
}
#endif

// The GTAO visibility at this pixel (1 when no term is bound).
float PBR_ForwardAO( float2 svPos )
{
	[branch] if ( ( gForwardControl.x & PBR_FORWARD_AO ) == 0u )
		return 1.0;
	const uint2 aoSize = max( uint2( gForwardControl.y & 0xffffu, gForwardControl.y >> 16u ), 1u );
	const float2 local = svPos - gForwardViewport.xy;
	const uint2 texel = min( uint2( max( local, 0.0 ) * float2( aoSize ) / gForwardViewport.zw ), aoSize - 1u );
	const float ao = g_ScreenAO.Load( int3( texel, 0 ) );
	return saturate( ( gForwardControl.x & PBR_FORWARD_AO_PACKED ) != 0u ? ao * 1.5 : ao );
}
#endif
