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

// Burley diffuse + GGX for every projected light that lights this receiver class. The shadowed visibility takes the
// screen-space contact ray before the material's shadowAtten blend; cookie and attenuation are DX12_ProjectedSample's.
// Each light's GGX share joins specularSum at its distance (SSR occlusion payload).
float3 PBR_ProjectedSpots( PBRSurface s, float3 P, uint receiverFlag, float noLambert, float diffuseExponent, inout PBRSpecularSum specularSum )
{
	uint count, stride;
	g_ProjectedLights.GetDimensions( count, stride );
	float3 result = 0.0;
	[loop] for ( uint i = 0; i < count; ++i )
	{
		// Receiver-class rejection touches only the flags, and cookie-window rejection only three matrix rows (the same
		// projection and test as DX12_ProjectedSampleClip): the 128-byte spot loads for points it can light.
		[branch] if ( ( uint( g_ProjectedLights[i].slotsFlags.z ) & receiverFlag ) == 0 )
			continue;
		float projectedW = dot( g_ProjectedLights[i].worldToTexture[3], float4( P, 1.0 ) );
		[branch] if ( !( projectedW > 0.0 ) )
			continue;
		float2 projectedUV = float2( dot( g_ProjectedLights[i].worldToTexture[0], float4( P, 1.0 ) ), dot( g_ProjectedLights[i].worldToTexture[1], float4( P, 1.0 ) ) ) / projectedW;
		[branch] if ( !( all( projectedUV >= 0.0 ) && all( projectedUV <= 1.0 ) ) )
			continue;
		PBRSpotGpu light = g_ProjectedLights[i];
		float3 L, radiance;
		float distance, rawVisibility;
		if ( !DX12_ProjectedSample( light, P, L, distance, radiance, rawVisibility ) )
			continue;
		float shadow = lerp( rawVisibility, 1.0, light.attnShadow.z );
		float3 specular;
		float3 diffuse = PBR_LIGHT_DIFFUSE( s, L );
		if ( noLambert != 0.0 )
			diffuse = s.diffuseColor;
		else if ( diffuseExponent > 0.0 )
		{
			float nDotL = saturate( dot( s.N, L ) );
			diffuse *= pow( nDotL, diffuseExponent ) / max( nDotL, 1e-4 );
		}
		float3 ggx = PBR_Specular( s, L );
		specular = ggx * radiance * shadow;
		result += ( diffuse + ggx ) * radiance * shadow;
		PBR_AddSpecular( specularSum, specular, distance );
	}
	return result;
}

struct PBRLightLoopInputs
{
	PBRSurface s;             // diffuse/BRDF surface
	PBRSurface sBump;         // normal-mapped surface (projected lights, environment response)
	float3 positionWS;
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
	uint candidates;          // records the tile/bin cull offered the pixel
	uint shaded;              // records that produced a non-zero contribution
	uint shadowSamples;       // hardware comparisons taken
};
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

	// The sun: the G-buffer writer traced the normal-map self shadow; the cap is the baked visibility.
	[branch] if ( ( cShadowView1.w & DX12_SHADOW_VIEW_HAS_SUN ) != 0 )
	{
		const float3 sunL = -cSunTravel.xyz;
		float3 sunResult = float3( 0.0, 0.0, 0.0 );
		float csmWeight = 0.0;
		[branch] if ( r.bakedSunDilated != 0.0 && ( s.angular != 0 || s.back != 0.0 || dot( r.vertexNormalWS, sunL ) > 0.0 ) )
		{
			sunResult = float3( 1.0, 0.0, 0.0 );
			[branch] if ( ( i.sampling & 1u ) == 0u && ( cShadowView1.w & DX12_SHADOW_VIEW_UNSHADOWED ) == 0 )
			{
				bool charted;
				sunResult = ShadowMap_SunResultCharted( r, 1.0, charted, csmWeight );
				[branch] if ( charted && sunResult.x > 0.0 )
					sunResult.x *= DX12_SunContactVisibility( r.screenPos );
			}
		}
		const float sunVisibility = min( saturate( sunResult.x ), ShadowMap_SunCap( r, csmWeight ) );
		[branch] if ( sunVisibility > 0.0 )
		{
			const float3 radiance = cSunRadiance.rgb * ( sunVisibility * i.receiver.sunNms );
			const float3 specular = radiance * PBR_Specular( s, sunL );
			result.lit += radiance * PBR_LIGHT_DIFFUSE( s, sunL ) + specular;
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
					if ( !PBR_LightInCone( axisOuter, offset * rsqrt( distanceSquared ), coneDot ) )
						continue;
					PBRLightRecord light;
					light.originRadius = originRadius;
					light.axisOuter = axisOuter;
					light.radianceInner = g_LightRecords[index].radianceInner;
					light.attenuationExp = g_LightRecords[index].attenuationExp;
					light.capFade = g_LightRecords[index].capFade;
					light.slots = g_LightRecords[index].slots;
					const float3 radiance = PBR_LightRadiance( light, distanceSquared, coneDot );
					[branch] if ( PBR_Max3( radiance ) > 0.0 )
					{
						const float3 L = offset * rsqrt( distanceSquared );
						const float3 diffuse = PBR_LIGHT_DIFFUSE( s, L );
						const float3 ggx = PBR_Specular( s, L );
						[branch] if ( PBR_Max3( diffuse ) > 0.0 || PBR_Max3( ggx ) > 0.0 )
						{
							const float distance = sqrt( distanceSquared );
							const float visibility = PBR_LocalVisibility( index, light, light.slots, i.positionWS, r.vertexNormalWS, r.screenPos, ( i.sampling & 2u ) == 0u, true, result.shadowSamples );
							result.lit += radiance * visibility * ( diffuse + ggx );
							PBR_AddSpecular( result.specular, radiance * visibility * ggx, distance );
							++result.shaded;
						}
					}
				}
			}
		}
	}

	result.lit += PBR_ProjectedSpots( i.sBump, i.positionWS, i.receiverClass, i.noLambert, i.diffuseExponent, result.specular );

	// Environment: the G-buffer's prefiltered radiance times the mask the writer stored; the legacy Phong envmap uses
	// the mask alone instead of the PBR split-sum response.
	const float3 response = ( i.receiver.flags & PBR_RECEIVER_ENV_UNIT_RESPONSE ) != 0u ? i.reflectionMask :
		i.reflectionMask * PBR_EnvBRDF( i.sBump.F0, i.sBump.roughness, i.sBump.NdotV );
	result.lit += i.environment * response;
	return result;
}

#endif
