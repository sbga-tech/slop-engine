// The runtime-light loop of the deferred pass and (later) the forward variant (L4D2_LIGHTING_REDESIGN.md 6.4 steps
// 2-5): the sun, the view's runtime light records through the depth-bin + tile-bitmask cull, the projected lights and
// the environment term. One function, two callers.
//
// Local lights: a pixel's candidates are the record bits of its 16-pixel tile word inside its view-depth bin range
// (pbr_light_record.hlsli). Every candidate passes the range test (row 0), the cone test (row 1) and the windowed
// radiance before any shadow work. A shadowed light pays ONE hardware comparison of its cached static chart; only the
// top-N overlay lights also pay the work chart's cubic filter and the screen-space contact mask (4.3). Lean pays the
// single comparison only.
#ifndef PBR_LIGHT_LOOP_HLSLI
#define PBR_LIGHT_LOOP_HLSLI
#include "pbr_attributes.hlsli"
#include "pbr_brdf.hlsli"
#include "projected_lighting.hlsli"
#include "screenspace_contact.hlsli"
#include "pbr_light_record.hlsli"
#include "pbr_sun_shadow.hlsli"
#include "pbr_local_shadow.hlsli"

#if !defined( PBR_RECEIVER_WORLD )
#define PBR_RECEIVER_WORLD 1
#define PBR_RECEIVER_MODEL 2
#endif

// The diffuse lobe of every light. A receiver whose diffuse response needs more than the surface (the iris caustic,
// pbr_eye.hlsli) defines it before including this file.
#ifndef PBR_LIGHT_DIFFUSE
#define PBR_LIGHT_DIFFUSE( s, L ) PBR_DiffuseBurley( s, L )
#endif

struct PBRLightLoopInputs
{
	PBRSurface s;             // diffuse/BRDF surface
	PBRSurface sBump;         // normal-mapped surface (projected lights, environment response)
	float3 positionWS;
#if defined( PBR_DEFERRED_HLSLI )
	float3 relative;
	float depth;
	bool sunReceiver;
#endif
	ShadowMapReceiver shadow;
	PBRReceiverAttributes receiver;
	uint receiverClass;       // PBR_RECEIVER_WORLD / PBR_RECEIVER_MODEL
	float noLambert;
	float diffuseExponent;
	float3 environment;       // prefiltered cube radiance * ENV_MAP_SCALE, 0 without an envmap
	float3 reflectionMask;    // g_ReflectionTint * mask * ao * envFresnel, PBR_UnpackReflectionMask( texel )
	uint2 tile;
	// Sampling split (9): bit 0 skips the sun's chart sampling, bit 1 the local charts'. The lights keep their baked
	// cap or stay unshadowed, so the split times the sampling alone.
	uint sampling;
};
struct PBRLightLoopResult
{
	float3 lit;
	PBRSpecularSum specular;
	float3 environmentResponse;
	uint candidates;          // records the tile/bin cull offered the pixel
	uint shaded;              // records that produced a non-zero contribution
	uint shadowSamples;       // hardware comparisons taken
};

void PBR_LightLobes( PBRSurface s, float3 L, out float3 diffuse, out float3 ggx )
{
#if defined( PBR_DEFERRED_HLSLI )
	// Share the half vector across the Burley and GGX branches.
	float3 H = normalize( L + s.V );
	diffuse = PBR_DiffuseBurleyHalf( s, L, H );
	ggx = PBR_SpecularHalf( s, L, H );
#else
	diffuse = PBR_LIGHT_DIFFUSE( s, L );
	ggx = PBR_Specular( s, L );
#endif
}

float3 PBR_ProjectedRecord( PBRLightRecord light, PBRLightLoopInputs i,
	inout PBRSpecularSum specularSum, inout uint samples )
{
	uint row = uint( light.capFade.y );
	[branch] if ( ( uint( g_ProjectedLights[row].slotsFlags.z ) & i.receiverClass ) == 0u ) return 0;
	float2 uv;
	[branch] if ( !DX12_ProjectedWindow( row, i.positionWS, uv ) ) return 0;
	PBRSpotGpu spot = g_ProjectedLights[row];
	float3 L, radiance;
	float distance;
	if ( !DX12_ProjectedIncident( spot, i.positionWS, uv, L, distance, radiance ) ) return 0;
#if defined( PBR_DEFERRED_HLSLI )
	// Deferred materials have neither a custom projected diffuse exponent nor a
	// subsurface lobe. Keep half-Lambert and backlit receivers on the full path.
	[branch] if ( i.sBump.angular == 0 && i.sBump.back == 0.0 && dot( i.sBump.N, L ) <= 0.0 )
		return 0;
#endif
	bool sampleShadow = ( i.sampling & 2u ) == 0u;
#if defined( PBR_DEFERRED_SKIP_UNUSED_SHADOWS )
	sampleShadow = sampleShadow && spot.attnShadow.z != 1.0;
#endif
	float visibility = PBR_LocalVisibility( i.receiverClass == PBR_RECEIVER_MODEL, light, light.slots,
		i.positionWS, i.shadow.vertexNormalWS, i.shadow.screenPos, sampleShadow, true, samples );
	float shadow = lerp( visibility, 1.0, spot.attnShadow.z );
	PBRSurface s = i.sBump;
	float3 diffuse, ggx;
	PBR_LightLobes( s, L, diffuse, ggx );
	if ( i.noLambert != 0.0 )
		diffuse = s.diffuseColor;
	else if ( i.diffuseExponent > 0.0 )
	{
		float nDotL = saturate( dot( s.N, L ) );
		diffuse *= pow( nDotL, i.diffuseExponent ) / max( nDotL, 1e-4 );
	}
	PBR_AddSpecular( specularSum, ggx * radiance * shadow, distance );
	return ( diffuse + ggx ) * radiance * shadow;
}

PBRLightLoopResult PBR_LightLoop( PBRLightLoopInputs i )
{
	PBRLightLoopResult result;
	result.lit = 0.0;
	result.specular = PBR_NoSpecularSum();
	result.candidates = 0u;
	result.shaded = 0u;
	result.shadowSamples = 0u;
	PBRSurface s = i.s;
	ShadowMapReceiver r = i.shadow;
	const bool editorPreview = ShadowMap_EditorPreview();
	if ( editorPreview )
		r.bakedSunVisibility = r.bakedSunDilated = 1.0;

	// The sun: the G-buffer writer traced the normal-map self shadow; the cap is the baked visibility.
#if defined( PBR_DEFERRED_HLSLI )
	[branch] if ( i.sunReceiver )
#else
	[branch] if ( ( cShadowView1.w & DX12_SHADOW_VIEW_HAS_SUN ) != 0 )
#endif
	{
		const float3 sunL = -cSunTravel.xyz;
		float3 sunResult = float3( 0.0, 0.0, 0.0 );
		float csmWeight = 0.0;
		const bool wraps = s.angular != 0 || s.back != 0.0;
		bool sunReceiver = r.bakedSunDilated != 0.0 && ( wraps || dot( r.vertexNormalWS, sunL ) > 0.0 );
#if defined( PBR_DEFERRED_HLSLI )
		// Outside the radial fade the undilated cap applies, even if an oversized square still holds P.
		sunReceiver = sunReceiver && i.receiver.sunNms != 0.0 && ( wraps || dot( s.N, sunL ) > 0.0 ) &&
			( r.bakedSunVisibility != 0.0 || ( ( cShadowView1.w & DX12_SHADOW_VIEW_CSM_VALID ) != 0u &&
				ShadowMap_SunCascadeFade( r.positionWS ) < 1.0 ) );
#endif
		[branch] if ( sunReceiver )
		{
			sunResult = float3( 1.0, 0.0, 0.0 );
			[branch] if ( ( i.sampling & 1u ) == 0u && ( cShadowView1.w & DX12_SHADOW_VIEW_UNSHADOWED ) == 0 )
			{
				bool charted;
#if defined( PBR_DEFERRED_HLSLI )
				// A sealed region has no sunlight. Reject it before the four neighbour depths
				// and two inverse projections needed only for chart bias.
				[branch] if ( ShadowMap_SunSkyHidden( r.positionWS ) )
				{
					sunResult = 0.0;
					charted = true;
				}
				else
				{
					r.planeNormalWS = PBRDeferred_PlaneNormal( int2( r.screenPos ), r.screenPos,
						i.depth, i.relative, r.vertexNormalWS );
					sunResult = ShadowMap_SunResultAfterSky( r, 1.0, charted, csmWeight );
				}
#else
				sunResult = ShadowMap_SunResultCharted( r, 1.0, charted, csmWeight );
#endif
				[branch] if ( charted && sunResult.x > 0.0 )
					sunResult.x *= DX12_SunContactVisibility( r.screenPos );
			}
		}
		const float sunVisibility = min( saturate( sunResult.x ), ShadowMap_SunCap( r, csmWeight ) );
		[branch] if ( sunVisibility > 0.0 )
		{
			const float3 radiance = cSunRadiance.rgb * ( sunVisibility * i.receiver.sunNms );
			float3 diffuse, ggx;
			PBR_LightLobes( s, sunL, diffuse, ggx );
			const float3 specular = radiance * ggx;
			result.lit += radiance * diffuse + specular;
			PBR_AddSpecular( result.specular, specular, PBR_SUN_DISTANCE );
		}
	}

	// The runtime lights: the tile/bin cull, then the range, cone, window and BRDF tests, then the shadow.
	const uint tilesX = cShadowView1.x, tilesY = cShadowView1.y;
	[branch] if ( tilesX > 0u && tilesY > 0u && i.tile.x < tilesX && i.tile.y < tilesY && cSunIdentity.z > 0u && cShadowView1.z > 0u )
	{
		const float viewDepth = dot( i.positionWS - cEyePosition.xyz, cViewForward.xyz );
		PBRLightCull cull = PBR_BeginLightCull( i.tile, viewDepth, tilesX, cSunIdentity.z, asfloat( cSunIdentity.w ) );
		[branch] if ( cull.first <= cull.last )
		{
			const uint firstWord = PBR_LightCullFirstWord( cull ), lastWord = PBR_LightCullLastWord( cull );
			[loop] for ( uint word = firstWord; word <= lastWord; ++word )
			{
				uint bits = PBR_LightCullWord( cull, word );
				[loop] while ( bits != 0u )
				{
					const uint index = ( word << 5u ) + firstbitlow( bits );
					bits &= bits - 1u;
					++result.candidates;
					// Row 0: origin and cull radius.
					float4 originRadius = g_LightRecords[index].originRadius;
					float3 offset;
					float distanceSquared;
					if ( !PBR_LightInRange( originRadius, i.positionWS, offset, distanceSquared ) )
						continue;
					// Row 1: the cone (a point light passes).
					float4 axisOuter = g_LightRecords[index].axisOuter;
					float coneDot;
					const float3 L = PBR_LightDirection( axisOuter, offset, distanceSquared );
					if ( !PBR_LightInCone( axisOuter, L, coneDot ) )
						continue;
#if defined( PBR_DEFERRED_HLSLI )
					const uint slots = g_LightRecords[index].slots;
					[branch] if ( ( slots & PBR_LIGHT_SLOT_PROJECTED ) == 0u &&
						s.angular == 0 && s.back == 0.0 && dot( s.N, L ) <= 0.0 )
						continue;
#endif
					PBRLightRecord light;
					light.originRadius = originRadius;
					light.axisOuter = axisOuter;
					light.radianceInner = g_LightRecords[index].radianceInner;
					light.attenuationExp = g_LightRecords[index].attenuationExp;
					light.capFade = g_LightRecords[index].capFade;
#if defined( PBR_DEFERRED_HLSLI )
					light.slots = slots;
#else
					light.slots = g_LightRecords[index].slots;
#endif
					[branch] if ( ( light.slots & PBR_LIGHT_SLOT_PROJECTED ) != 0u )
					{
						result.lit += PBR_ProjectedRecord( light, i, result.specular, result.shadowSamples );
						++result.shaded;
						continue;
					}
					const float3 radiance = PBR_LightRadiance( light, distanceSquared, coneDot, editorPreview );
					[branch] if ( PBR_Max3( radiance ) > 0.0 )
					{
						float3 diffuse, ggx;
						PBR_LightLobes( s, L, diffuse, ggx );
						if ( PBR_LightDiffuseOnly( light ) )
							ggx = 0.0;
						[branch] if ( PBR_Max3( diffuse ) > 0.0 || PBR_Max3( ggx ) > 0.0 )
						{
							const float distance = distanceSquared > 0.0 ? sqrt( distanceSquared ) : PBR_SUN_DISTANCE;
							const float visibility = PBR_LocalVisibility( i.receiverClass == PBR_RECEIVER_MODEL,
								light, light.slots, i.positionWS, r.vertexNormalWS, r.screenPos,
								( i.sampling & 2u ) == 0u, true, result.shadowSamples );
							result.lit += radiance * visibility * ( diffuse + ggx );
							PBR_AddSpecular( result.specular, radiance * visibility * ggx, distance );
							++result.shaded;
						}
					}
				}
			}
		}
	}

	// Environment: the G-buffer's prefiltered radiance times the mask the writer stored; the legacy Phong envmap uses
	// the mask alone instead of the PBR split-sum response.
	{
		const float3 response = ( i.receiver.flags & PBR_RECEIVER_ENV_UNIT_RESPONSE ) != 0u ? i.reflectionMask :
			i.reflectionMask * PBR_EnvBRDF( i.sBump.F0, i.sBump.roughness, i.sBump.NdotV );
		result.environmentResponse = response;
		result.lit += i.environment * response;
	}
	return result;
}

#endif
