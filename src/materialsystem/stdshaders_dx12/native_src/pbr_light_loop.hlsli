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
	float visibility = PBR_LocalVisibility( i.receiverClass == PBR_RECEIVER_MODEL, light, light.slots,
		i.positionWS, i.shadow.vertexNormalWS, i.shadow.screenPos, ( i.sampling & 2u ) == 0u, true, samples );
	float shadow = lerp( visibility, 1.0, spot.attnShadow.z );
	PBRSurface s = i.sBump;
	float3 diffuse = PBR_LIGHT_DIFFUSE( s, L );
	if ( i.noLambert != 0.0 )
		diffuse = s.diffuseColor;
	else if ( i.diffuseExponent > 0.0 )
	{
		float nDotL = saturate( dot( s.N, L ) );
		diffuse *= pow( nDotL, i.diffuseExponent ) / max( nDotL, 1e-4 );
	}
	float3 ggx = PBR_Specular( s, L );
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
					const float3 L = PBR_LightDirection( axisOuter, offset, distanceSquared );
					if ( !PBR_LightInCone( axisOuter, L, coneDot ) )
						continue;
					PBRLightRecord light;
					light.originRadius = originRadius;
					light.axisOuter = axisOuter;
					light.radianceInner = g_LightRecords[index].radianceInner;
					light.attenuationExp = g_LightRecords[index].attenuationExp;
					light.capFade = g_LightRecords[index].capFade;
					light.slots = g_LightRecords[index].slots;
					[branch] if ( ( light.slots & PBR_LIGHT_SLOT_PROJECTED ) != 0u )
					{
						result.lit += PBR_ProjectedRecord( light, i, result.specular, result.shadowSamples );
						++result.shaded;
						continue;
					}
					const float3 radiance = PBR_LightRadiance( light, distanceSquared, coneDot, editorPreview );
					[branch] if ( PBR_Max3( radiance ) > 0.0 )
					{
						const float3 diffuse = PBR_LIGHT_DIFFUSE( s, L );
						const float3 ggx = PBR_Specular( s, L );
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
	const float3 response = ( i.receiver.flags & PBR_RECEIVER_ENV_UNIT_RESPONSE ) != 0u ? i.reflectionMask :
		i.reflectionMask * PBR_EnvBRDF( i.sBump.F0, i.sBump.roughness, i.sBump.NdotV );
	result.lit += i.environment * response;
	return result;
}

#endif
