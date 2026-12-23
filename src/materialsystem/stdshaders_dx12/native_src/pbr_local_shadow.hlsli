// Chart sampling of the ABI 7 light table: the cached local chart's light-space coverage,
// the cubic-filtered work chart of a top-N (overlay) light and the visibility the PBR and
// legacy receivers share. Stage-neutral; the caller owns the receiver position, plane normal and screen pixel.
#ifndef PBR_LOCAL_SHADOW_HLSLI
#define PBR_LOCAL_SHADOW_HLSLI
#include "shadow_dither.hlsli"
#include "screenspace_contact.hlsli"
#include "pbr_light_record.hlsli"
#include "pbr_shadow_atlas.hlsli"
#include "pbr_sun_shadow.hlsli"

#define DX12_SHADOW_VIEW_LOCAL_SMOOTH 0x20

uint PBR_CubeFace( float3 v )
{
	uint result = v.z >= 0.0 ? 4 : 5;
	float3 a = abs( v );
	if ( a.x >= a.y && a.x >= a.z ) result = v.x >= 0.0 ? 0 : 1;
	else if ( a.y >= a.z ) result = v.y >= 0.0 ? 2 : 3;
	return result;
}

// One hardware comparison of a chart slot, 2x2 filtered by the comparison sampler, through the receiver moved 1.5 of
// the chart's texels along its normal: the comparison footprint then clears the receiver's own depth at any slope (a
// wall the light grazes would otherwise shadow itself in stripes). Outside the slot's projection the pixel is fully
// lit (the chart does not cover it).
float PBR_ShadowSlotCompare( Texture2D<float> page, uint slot, float3 lightToReceiver, float3 positionWS, float3 normal )
{
	const float planeToTexel = g_LightShadowSlots[slot].depthPlaneWeight.z;
	float3 texelDepth;
	if ( !( planeToTexel > 0.0 ) ||
		!PBR_ShadowSlotProject( slot, positionWS + normal * ( 1.5 * length( lightToReceiver ) / planeToTexel ), texelDepth ) )
		return 1.0;
	uint width, height;
	page.GetDimensions( width, height );
	return page.SampleCmpLevelZero( g_ShadowCmpSampler, texelDepth.xy / float2( width, height ), texelDepth.z );
}
// A depth SRV returns (depth, 0, 0, 1). The accumulated chart instead holds two conditional depths
// encoded as sqrt(1-z) to retain precision at distance, their mixing weight and a zero alpha.
float PBR_StaticTexel( int2 address, float reference )
{
	float4 layers = g_PbrStaticAtlas.Load( int3( address, 0 ) );
	float2 depths = 1.0 - layers.xy * layers.xy;
	return layers.w ? float( reference <= layers.x ) :
		lerp( float( reference <= depths.x ), float( reference <= depths.y ), layers.z );
}
// Volume samples keep the compact bilinear kernel.
float PBR_StaticVisibility( float3 texelDepth )
{
	float2 pixel = texelDepth.xy - 0.5;
	int2 p = int2( floor( pixel ) );
	float2 f = frac( pixel );
	float a = PBR_StaticTexel( p, texelDepth.z );
	float b = PBR_StaticTexel( p + int2( 1, 0 ), texelDepth.z );
	float c = PBR_StaticTexel( p + int2( 0, 1 ), texelDepth.z );
	float d = PBR_StaticTexel( p + int2( 1, 1 ), texelDepth.z );
	return lerp( lerp( a, b, f.x ), lerp( c, d, f.x ), f.y );
}
// Integrate bilinear PCF over one texel. The quadratic B-spline joins with continuous slope and
// fits the existing 1.5-texel receiver offset. Compare both layers before weighting the samples.
float PBR_StaticPCF( float3 texelDepth )
{
	int2 center = int2( floor( texelDepth.xy ) );
	float2 f = frac( texelDepth.xy );
	float2 hi = 0.5 * f * f;
	float2 lo = 0.5 * ( 1.0 - f ) * ( 1.0 - f );
	float2 mid = 1.0 - lo - hi;
	float3 wx = float3( lo.x, mid.x, hi.x );
	float3 wy = float3( lo.y, mid.y, hi.y );
	float2 d = f - 0.5;
	float3 tx = float3( max( -d.x, 0.0 ), 1.0 - abs( d.x ), max( d.x, 0.0 ) );
	float3 ty = float3( max( -d.y, 0.0 ), 1.0 - abs( d.y ), max( d.y, 0.0 ) );
	float mean = 0.0, square = 0.0, sharp = 0.0;
	[unroll] for ( int y = -1; y <= 1; ++y )
	{
		float3 row;
		[unroll] for ( int x = -1; x <= 1; ++x )
			row[x + 1] = PBR_StaticTexel( center + int2( x, y ), texelDepth.z );
		mean += wy[y + 1] * dot( wx, row );
		square += wy[y + 1] * dot( wx, row * row );
		sharp += ty[y + 1] * dot( tx, row );
	}
	// Keep the bilinear contrast of fine cutouts. Blend to the full kernel as the local standard
	// deviation of visibility reaches a quarter of the lit-to-shadow range.
	return lerp( sharp, mean, saturate( ( square - mean * mean ) * 16.0 ) );
}
// The cached static chart of a light. A cube light's chart is six consecutive slots: the face that holds the direction
// light -> receiver is chosen here.
float PBR_ShadowStaticCompare( uint slots, float3 lightToReceiver, float3 positionWS, float3 normal )
{
	uint slot = PBR_LightStaticSlot( slots ) + PBR_LightSlotFace( slots, lightToReceiver );
	float planeToTexel = g_LightShadowSlots[slot].depthPlaneWeight.z;
	float3 texelDepth;
	if ( !( planeToTexel > 0.0 ) ||
		!PBR_ShadowSlotProject( slot, positionWS + normal * ( 1.5 * length( lightToReceiver ) / planeToTexel ), texelDepth ) )
		return 1.0;
	return PBR_StaticPCF( texelDepth );
}
#if defined( PBR_LEAN )
// The same comparison against a top-N light's work chart (its overlay slots), for the compact variant; the cubic
// filter offsets and slopes its reference instead.
float PBR_ShadowOverlayCompare( uint slots, float3 lightToReceiver, float3 positionWS, float3 normal )
{
	return PBR_ShadowSlotCompare( g_PbrWorkPage, PBR_LightOverlaySlot( slots ) + PBR_LightSlotFace( slots, lightToReceiver ),
		lightToReceiver, positionWS, normal );
}
#endif

// The work chart of a top-N light around one receiver: the home face's projection and the receiver-plane depth
// gradient the cubic filter needs. The chart's matrices, rects and planes come from the light's overlay slots
// (PBR_LightOverlaySlot); the light record supplies only the origin the chart is built from.
struct PBRShadowChart
{
	float2 homePlane;
	float radial;
	float planeNumerator;
	uint homeFace;
	float planeDepthScale;
	float2 homeDepthGradient;
	float centerDepth;
	float2 centerPixel;
	uint4 homeRect;
	float tanHalfFov;
	float nearPlane, farPlane;
	float3 forward, right, up;
	float3 normal;
	uint faceCount;
	bool valid;
};
PBRShadowChart PBR_MakeShadowChart( bool smoothReceiver, PBRLightRecord light, uint slots, float3 p, float3 normal )
{
	PBRShadowChart c = (PBRShadowChart)0;
	c.homeFace = 0;
	c.normal = normal;
	c.faceCount = ( slots & PBR_LIGHT_SLOT_CUBE ) != 0u ? 6u : 1u;
	const uint base = PBR_LightOverlaySlot( slots );
	PBRShadowSlot slot = g_LightShadowSlots[base];
	c.nearPlane = slot.depthPlaneWeight.x;
	c.farPlane = slot.depthPlaneWeight.y;
	const float planeToTexel = slot.depthPlaneWeight.z;
	c.tanHalfFov = float( slot.rect.z ) / ( 2.0 * planeToTexel );
	float3 relative = p - light.originRadius.xyz;
	float radial = length( relative );
	c.radial = radial;
	c.planeNumerator = dot( normal, relative );
	// Admission publishes cubes atomically (all six initialized or all zero).
	c.valid = slot.rect.z > 2u * DX12_SHADOW_GUARD_TEXELS && c.farPlane > c.nearPlane && c.nearPlane > 0.0 && planeToTexel > 0.0 && radial > 0.0;
	if ( c.valid )
	{
		// A smooth model normal is not the caster triangle's plane. Extrapolating it across the filter
		// puts taps behind the mesh, especially at grazing angles. Compare at one depth and clear the
		// footprint along the normal, as in the compact path. Planar receivers keep per-tap correction.
		const bool wide = ( cShadowView1.w & DX12_SHADOW_VIEW_LOCAL_SMOOTH ) == 0;
		const float bias = smoothReceiver ? ( wide ? 2.0 : 1.5 ) : 0.5;
		float3 center = p + normal * ( bias * radial / planeToTexel );
		relative = center - light.originRadius.xyz;
		radial = length( relative );
		c.radial = radial;
		c.planeNumerator = dot( normal, relative );
		c.homeFace = c.faceCount == 6u ? PBR_CubeFace( relative ) : 0u;
		c.homeRect = g_LightShadowSlots[base + c.homeFace].rect;
		float4 centerPoint = float4( center, 1.0 ), originalPoint = float4( p, 1.0 );
		float4 clip, originalClip;
		float4 row = g_LightShadowSlots[base + c.homeFace].worldToClip[0];
		float3 rightAxis = row.xyz;
		clip.x = dot( row, centerPoint ); originalClip.x = dot( row, originalPoint );
		row = g_LightShadowSlots[base + c.homeFace].worldToClip[1];
		float3 upAxis = row.xyz;
		clip.y = dot( row, centerPoint ); originalClip.y = dot( row, originalPoint );
		row = g_LightShadowSlots[base + c.homeFace].worldToClip[2];
		clip.z = dot( row, centerPoint ); originalClip.z = dot( row, originalPoint );
		row = g_LightShadowSlots[base + c.homeFace].worldToClip[3];
		float3 forwardAxis = row.xyz;
		clip.w = dot( row, centerPoint ); originalClip.w = dot( row, originalPoint );
		c.valid = clip.w > 0.0 && clip.z >= 0.0 && clip.z <= clip.w && c.radial > 0.0;
		// The receiver itself may lie on another face than its offset center; that face's projection decides the core.
		uint originalFace = c.faceCount == 6u ? PBR_CubeFace( p - light.originRadius.xyz ) : 0u;
		bool otherFace = originalFace != c.homeFace;
		c.valid = c.valid && ( otherFace || ShadowMap_InCore( originalClip, c.homeRect.z ) );
		if ( c.valid )
		{
			c.homePlane = clip.xy / clip.w * c.tanHalfFov;
			c.centerDepth = clip.z / clip.w;
			c.centerPixel = ShadowMap_ClipUV( clip ) * float( c.homeRect.z ) - 0.5;
			c.forward = normalize( forwardAxis );
			c.right = normalize( rightAxis );
			c.up = normalize( upAxis );
			if ( !smoothReceiver && c.planeNumerator != 0.0 )
			{
				c.planeDepthScale = -c.nearPlane / ( 1.0 - c.nearPlane / c.farPlane ) / c.planeNumerator / planeToTexel;
				c.homeDepthGradient = c.planeDepthScale * float2( dot( c.normal, c.right ), -dot( c.normal, c.up ) );
			}
			[branch] if ( otherFace )
			{
				float4 otherClip;
				otherClip.x = dot( g_LightShadowSlots[base + originalFace].worldToClip[0], originalPoint );
				otherClip.y = dot( g_LightShadowSlots[base + originalFace].worldToClip[1], originalPoint );
				otherClip.z = dot( g_LightShadowSlots[base + originalFace].worldToClip[2], originalPoint );
				otherClip.w = dot( g_LightShadowSlots[base + originalFace].worldToClip[3], originalPoint );
				c.valid = ShadowMap_InCore( otherClip, g_LightShadowSlots[base + originalFace].rect.z );
			}
		}
	}
	return c;
}
// Four texel centers of the work page starting at atlas texel first, ordered top-left, top-right, bottom-left,
// bottom-right.
float4 PBR_WorkPageFootprint( int2 first )
{
#if defined( PBR_DEFERRED_HLSLI )
	return ShadowMap_SunDepthFootprint( g_PbrWorkPage, first );
#else
	return float4( g_PbrWorkPage.Load( int3( first, 0 ) ),
		g_PbrWorkPage.Load( int3( first + int2( 1, 0 ), 0 ) ),
		g_PbrWorkPage.Load( int3( first + int2( 0, 1 ), 0 ) ),
		g_PbrWorkPage.Load( int3( first + int2( 1, 1 ), 0 ) ) );
#endif
}
// Split the local chart into four interleaved half-resolution grids. Reconstruct them separately,
// then average their visibilities, not their depths. Projected cookies retain their original filter.
// A quadratic spline on each grid has a continuous slope and needs just three taps per axis.
float3 PBR_ShadowPhaseWeights( float f )
{
	float lo = 0.5 * ( 1.0 - f ) * ( 1.0 - f );
	float hi = 0.5 * f * f;
	return float3( lo, 1.0 - lo - hi, hi );
}
float PBR_ShadowOverlayCoverage( PBRShadowChart c )
{
	float2 base = floor( c.centerPixel );
	float2 f = ( c.centerPixel - base ) * 0.5;
	float3 evenX = PBR_ShadowPhaseWeights( f.x + 0.5 );
	float3 oddX = PBR_ShadowPhaseWeights( f.x );
	float3 evenY = PBR_ShadowPhaseWeights( f.y + 0.5 );
	float3 oddY = PBR_ShadowPhaseWeights( f.y );
	int2 origin = int2( base ) + int2( c.homeRect.xy ) - 2;
	float reference = c.centerDepth - dot( c.homeDepthGradient, 2.0 + 2.0 * f );
	float2 gradient = c.homeDepthGradient;
	float4 plane = float4( 0, gradient.x, gradient.y, gradient.x + gradient.y );
	float4 visibility = 0;
	[unroll] for ( int y = 0; y < 3; ++y )
	{
		float4 row = 0;
		[unroll] for ( int x = 0; x < 3; ++x )
		{
			int2 tap = 2 * int2( x, y );
			float4 depths = PBR_WorkPageFootprint( origin + tap );
			float4 receiver = reference + dot( gradient, float2( tap ) ) + plane;
			row += float4( receiver <= depths ) * float2( evenX[x], oddX[x] ).xyxy;
		}
		visibility += row * float2( evenY[y], oddY[y] ).xxyy;
	}
	return saturate( dot( visibility, float4( 0.25, 0.25, 0.25, 0.25 ) ) );
}

// The full 4x4 footprint is already integrated. Rotating a half-texel offset moves the entire edge every
// frame, especially on grazing receivers where one chart texel can cover many screen pixels. Keep the
// B-spline centered and its transition intact; contrast expansion exposes the chart's texel staircase.
float PBR_ShadowOverlayCubic( PBRShadowChart c )
{
	float2 pixel = c.centerPixel;
	float2 base = floor( pixel );
	float2 f = pixel - base;
	float2 g = 1.0 - f;
	float2 f2 = f * f;
	float2 f3 = f2 * f;
	float2 w0 = g * g * g * ( 1.0 / 6.0 );
	float2 w1 = f3 * 0.5 - f2 + ( 2.0 / 3.0 );
	float2 w3 = f3 * ( 1.0 / 6.0 );
	float2 w2 = 1.0 - w0 - w1 - w3;
	float4 wx = float4( w0.x, w1.x, w2.x, w3.x );
	float4 wy = float4( w0.y, w1.y, w2.y, w3.y );
	// The wider local filter is a bilinearly interpolated 3x3 box on the same plane-corrected samples.
	if ( ( cShadowView1.w & DX12_SHADOW_VIEW_LOCAL_SMOOTH ) == 0 )
	{
		wx = float4( g.x, 1.0, 1.0, f.x ) / 3.0;
		wy = float4( g.y, 1.0, 1.0, f.y ) / 3.0;
	}
	int2 origin = int2( base ) + int2( c.homeRect.xy ) - 1;
	float4 columnReference = ( c.centerDepth + dot( c.homeDepthGradient, -f - 1.0 ) ) +
		c.homeDepthGradient.x * float4( 0.0, 1.0, 2.0, 3.0 );
	float visibility = 0.0;
	[unroll] for ( uint rowIdx = 0; rowIdx < 4; rowIdx += 2 )
	{
		float4 left = PBR_WorkPageFootprint( origin + int2( 0, rowIdx ) );
		float4 right = PBR_WorkPageFootprint( origin + int2( 2, rowIdx ) );
		float4 top = columnReference + c.homeDepthGradient.y * rowIdx;
		float4 bottom = top + c.homeDepthGradient.y;
		visibility += wy[rowIdx] * dot( wx, float4( top <= float4( left.xy, right.xy ) ) );
		visibility += wy[rowIdx + 1] * dot( wx, float4( bottom <= float4( left.zw, right.zw ) ) );
	}
	return saturate( visibility );
}

// 4.3: V = lerp( V_static, min( wideFilter * contact, V_static ), overlayWeight ). A light without a static chart is
// unshadowed on the static side; a top-N light without a valid work chart keeps its static visibility. contact: the
// receiver has a per-pixel surface whose Bend masks this frame (a detail sprite gathered in the vertex stage has not).
// The compact variant (PBR_LEAN) replaces the wide filter and contact mask with one comparison of the work chart.
float PBR_LocalVisibility( bool smoothReceiver, PBRLightRecord light, uint slots, float3 positionWS, float3 normal,
	float2 screenPos, bool sample, bool contact, inout uint samples )
{
	[branch] if ( !sample )
		return 1.0;
	uint staticSlot = PBR_LightStaticSlot( slots );
	float staticVisibility = 1.0;
	[branch] if ( staticSlot != PBR_LIGHT_SLOT_NONE )
	{
		staticVisibility = PBR_ShadowStaticCompare( slots, positionWS - light.originRadius.xyz, positionWS, normal );
		samples += 9;
#if defined( PBR_DEFERRED_HLSLI )
		// The overlay only darkens the static visibility; it cannot revive an occluded light.
		[branch] if ( staticVisibility == 0.0 ) return 0.0;
#endif
	}
	float visibility = staticVisibility;
	uint overlaySlot = PBR_LightOverlaySlot( slots );
	[branch] if ( overlaySlot != PBR_LIGHT_SLOT_NONE )
	{
		float weight = saturate( g_LightShadowSlots[overlaySlot].depthPlaneWeight.w );
#if defined( PBR_DEFERRED_SKIP_UNUSED_SHADOWS )
		// At zero overlay weight neither the work chart nor the contact mask can change static visibility.
		[branch] if ( weight == 0.0 ) return staticVisibility;
#endif
#if defined( PBR_LEAN )
		float dynamicVisibility = min( PBR_ShadowOverlayCompare( slots, positionWS - light.originRadius.xyz, positionWS, normal ), staticVisibility );
		visibility = lerp( staticVisibility, dynamicVisibility, weight );
		++samples;
#else
		PBRShadowChart chart = PBR_MakeShadowChart( smoothReceiver, light, slots, positionWS, normal );
		[branch] if ( chart.valid )
		{
			// The contact masks are keyed by the record's static chart slot (the frozen record carries no lightId).
			float contactVisibility = contact ? DX12_LocalContactVisibility( screenPos, staticSlot ) : 1.0;
			// Only planar receivers can extrapolate the comparison depth over the larger footprint.
			// Smooth models keep the narrower normal-biased kernel to avoid self-shadowing.
			float overlay;
			[branch] if ( ( slots & PBR_LIGHT_SLOT_PROJECTED ) == 0u && !smoothReceiver &&
				( cShadowView1.w & DX12_SHADOW_VIEW_LOCAL_SMOOTH ) != 0 )
			{
				overlay = PBR_ShadowOverlayCoverage( chart );
				samples += 36;
			}
			else
			{
				overlay = PBR_ShadowOverlayCubic( chart );
				samples += 16;
			}
			visibility = lerp( staticVisibility, min( overlay * contactVisibility, staticVisibility ), weight );
		}
#endif
	}
	return visibility;
}

#endif
