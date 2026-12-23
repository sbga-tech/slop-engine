// Shadow-lit receivers at lighting ABI 7 (L4D2_LIGHTING_REDESIGN.md 6.3): the sun chart chain of pbr_sun_shadow.hlsli
// and the view's runtime light records of pbr_light_record.hlsli, shaded without a PBR material (weather, water,
// NekoToon, detail sprites, fullscreen highres receivers). Every light is shaded from its record; a light with a
// cached static chart takes one comparison per pixel, and the top-N overlay of a light adds the cubic work-chart
// filter and the screen-space contact mask (pbr_local_shadow.hlsli). Nothing per light is baked and there is no
// static-prop visibility domain: a static prop is an ordinary model.
#ifndef DX12_SHADOWMAP_LIGHTING_HLSLI
#define DX12_SHADOWMAP_LIGHTING_HLSLI
#include "shadow_dither.hlsli"
#include "shadow_pcss_disks.hlsli"
#include "screenspace_contact.hlsli"
#include "pbr_light_record.hlsli"
#include "pbr_local_shadow.hlsli"
#include "projected_lighting.hlsli"

// Modes: 0 Lambert, 1 squared half-Lambert, 2 three world-space bump bases, 3 Phong, 4 full-sphere detail gather
// (no receiver cosine).
float ShadowMap_Angular( uint mode, float3 L, float3 N, float3 basis1, float3 basis2, float3 weights, float3 E, float exponent )
{
	float result = 0.0;
	if ( mode == 4 ) result = 1.0;
	// Match PixelShaderDoSpecularLight: back-facing lights contribute no Phong.
	else if ( mode == 3 ) result = saturate( dot( N, L ) ) * pow( saturate( dot( reflect( -L, N ), E ) ), exponent );
	else if ( mode == 2 ) result = dot( weights, saturate( float3( dot( N, L ), dot( basis1, L ), dot( basis2, L ) ) ) );
	else
	{
		float ndotl = dot( N, L );
		if ( mode == 1 )
		{
			float halfLambert = saturate( ndotl * 0.5 + 0.5 );
			result = halfLambert * halfLambert;
		}
		else result = saturate( ndotl );
	}
	return result;
}
struct ShadowMapShading
{
	uint mode;
	float3 N;
	float3 basis1;
	float3 basis2;
	float3 weights;
	float3 E;
	float exponent;
	bool specular;
	float ggxA2; // > 0 selects the GGX specular lobe (ShadowMap_WithGGXSpecular) instead of Phong
	float ggxF0;
	float3 ggxN; // GGX shading normal; N is the first diffuse basis in bumped mode
	float projectedTransmissionEta; // Nonzero for projected light entering a scattering medium.
};
ShadowMapShading ShadowMap_ShadeLambert( float3 N )
{
	ShadowMapShading s;
	s.mode = 0;
	s.N = N;
	s.basis1 = 0.0;
	s.basis2 = 0.0;
	s.weights = 0.0;
	s.E = 0.0;
	s.exponent = 1.0;
	s.specular = false;
	s.ggxA2 = 0.0;
	s.ggxF0 = 0.0;
	s.ggxN = N;
	s.projectedTransmissionEta = 0.0;
	return s;
}
ShadowMapShading ShadowMap_ShadeHalfLambert( float3 N, bool halfLambert )
{
	ShadowMapShading s = ShadowMap_ShadeLambert( N );
	s.mode = halfLambert ? 1 : 0;
	return s;
}
ShadowMapShading ShadowMap_ShadeBumped( float3 basisWS0, float3 basisWS1, float3 basisWS2, float3 weights )
{
	ShadowMapShading s = ShadowMap_ShadeLambert( basisWS0 );
	s.mode = 2;
	s.basis1 = basisWS1;
	s.basis2 = basisWS2;
	s.weights = weights;
	return s;
}
ShadowMapShading ShadowMap_WithSpecular( ShadowMapShading s, float3 eyeDirWS, float specExponent )
{
	s.specular = true;
	s.E = eyeDirWS;
	s.exponent = specExponent;
	return s;
}
// Unpolarized dielectric Fresnel; eta = n(incident side) / n(transmitted side). Total internal reflection is 1.
float ShadowMap_DielectricFresnel( float cosI, float eta )
{
	float sinT2 = eta * eta * saturate( 1.0 - cosI * cosI );
	float result = 1.0;
	[flatten] if ( sinT2 < 1.0 )
	{
		float cosT = sqrt( 1.0 - sinT2 );
		float rs = ( eta * cosI - cosT ) / ( eta * cosI + cosT );
		float rp = ( cosI - eta * cosT ) / ( cosI + eta * cosT );
		result = 0.5 * ( rs * rs + rp * rp );
	}
	return result;
}
// Dielectric GGX (height-correlated Smith, Schlick F), pi-premultiplied like pbr_brdf.hlsli PBR_Specular.
static const float SHADOWMAP_MAX_SPECULAR = 60000.0;
float ShadowMap_GGX( float3 L, float3 N, float3 V, float alpha2, float F0 )
{
	float NdotL = dot( N, L );
	float result = 0.0;
	[branch] if ( NdotL > 0.0 )
	{
		float NdotV = max( dot( N, V ), 1e-4 );
		float3 H = normalize( L + V );
		float NdotH = saturate( dot( N, H ) );
		float VdotH = saturate( dot( V, H ) );
		float d = NdotH * NdotH * ( alpha2 - 1.0 ) + 1.0;
		float D = alpha2 / ( d * d );
		float lambdaV = NdotL * sqrt( NdotV * NdotV * ( 1.0 - alpha2 ) + alpha2 );
		float lambdaL = NdotV * sqrt( NdotL * NdotL * ( 1.0 - alpha2 ) + alpha2 );
		float Vis = 0.5 / ( lambdaV + lambdaL );
		float x = 1.0 - VdotH;
		float x2 = x * x;
		float F = F0 + ( 1.0 - F0 ) * x2 * x2 * x;
		result = min( D * Vis, SHADOWMAP_MAX_SPECULAR ) * F * NdotL;
	}
	return result;
}
// GGX specular instead of Phong around shading normal N; E is the unit direction toward the eye.
ShadowMapShading ShadowMap_WithGGXSpecular( ShadowMapShading s, float3 N, float3 eyeDirWS, float alpha2, float F0 )
{
	s.specular = true;
	s.E = eyeDirWS;
	s.ggxN = N;
	s.ggxA2 = max( alpha2, 1e-6 );
	s.ggxF0 = F0;
	return s;
}
float ShadowMap_SpecularAngular( ShadowMapShading s, float3 L )
{
	return s.ggxA2 > 0.0 ? ShadowMap_GGX( L, s.ggxN, s.E, s.ggxA2, s.ggxF0 ) : ShadowMap_Angular( 3, L, s.N, 0.0, 0.0, 0.0, s.E, s.exponent );
}
struct ShadowMapDirect
{
	float3 diffuse;
	float3 specular;
	float sunVisibility;
};
ShadowMapDirect ShadowMap_NoDirect()
{
	ShadowMapDirect d;
	d.diffuse = 0.0;
	d.specular = 0.0;
	d.sunVisibility = 1.0;
	return d;
}
// Gather the records shared by legacy receivers and the projected-only model twins.
void ShadowMap_GatherRecords( ShadowMapReceiver r, ShadowMapShading s, bool projectedOnly, inout ShadowMapDirect d )
{
	// The runtime lights: the tile/bin cull, then the range, cone, window and angular tests, then the charts.
	const uint tilesX = cShadowView1.x, tilesY = cShadowView1.y;
	const bool editorPreview = ShadowMap_EditorPreview();
	[branch] if ( tilesX > 0u && tilesY > 0u && cSunIdentity.z > 0u && cShadowView1.z > 0u )
	{
		const uint2 tile = uint2( max( ( r.screenPos - cShadowViewport.xy ) * ( 1.0 / DX12_SHADOW_TILE_PIXELS ), 0.0 ) );
		[branch] if ( tile.x < tilesX && tile.y < tilesY )
		{
			const float viewDepth = dot( r.positionWS - cEyePosition.xyz, cViewForward.xyz );
			PBRLightCull cull = PBR_BeginLightCull( tile, viewDepth, tilesX, cSunIdentity.z, asfloat( cSunIdentity.w ) );
			[branch] if ( cull.first <= cull.last )
			{
				uint samples = 0;
				const uint firstWord = PBR_LightCullFirstWord( cull ), lastWord = PBR_LightCullLastWord( cull );
				[loop] for ( uint word = firstWord; word <= lastWord; ++word )
				{
					uint bits = PBR_LightCullWord( cull, word );
					[loop] while ( bits != 0u )
					{
						const uint index = ( word << 5u ) + firstbitlow( bits );
						bits &= bits - 1u;
						// Row 0: origin and cull radius.
						float4 originRadius = g_LightRecords[index].originRadius;
						float3 offset;
						float distanceSquared;
						if ( !PBR_LightInRange( originRadius, r.positionWS, offset, distanceSquared ) )
							continue;
						// Row 1: the cone (a point light passes).
						float4 axisOuter = g_LightRecords[index].axisOuter;
						float coneDot;
						const float3 L = PBR_LightDirection( axisOuter, offset, distanceSquared );
						if ( !PBR_LightInCone( axisOuter, L, coneDot ) )
							continue;
						uint slots = g_LightRecords[index].slots;
						bool projected = ( slots & PBR_LIGHT_SLOT_PROJECTED ) != 0;
						if ( projectedOnly && !projected ) continue;
						PBRLightRecord light;
						light.originRadius = originRadius;
						light.axisOuter = axisOuter;
						light.radianceInner = g_LightRecords[index].radianceInner;
						light.attenuationExp = g_LightRecords[index].attenuationExp;
						light.capFade = g_LightRecords[index].capFade;
						light.slots = slots;
						float3 radiance;
						float shadowAtten = 0.0;
						[branch] if ( projected )
						{
							uint row = uint( light.capFade.y );
							float2 uv;
							if ( !( uint( g_ProjectedLights[row].slotsFlags.z ) & r.receiverClass ) ||
								!DX12_ProjectedWindow( row, r.positionWS, uv ) ) continue;
							PBRSpotGpu spot = g_ProjectedLights[row];
							float3 direction;
							float distanceToLight;
							if ( !DX12_ProjectedIncident( spot, r.positionWS, uv, direction, distanceToLight, radiance ) ) continue;
							shadowAtten = spot.attnShadow.z;
						}
						else radiance = PBR_LightRadiance( light, distanceSquared, coneDot, editorPreview );
						[branch] if ( any( radiance != 0.0 ) )
						{
							float angular = ShadowMap_Angular( s.mode, L, s.N, s.basis1, s.basis2, s.weights, s.E, s.exponent );
							// The projected beam can enter the water body. Share its cookie and shadow with the glint.
							if ( projected && s.projectedTransmissionEta != 0.0 )
							{
								float cosine = saturate( dot( s.N, L ) );
								angular = cosine * ( 1.0 - ShadowMap_DielectricFresnel( cosine, s.projectedTransmissionEta ) );
							}
							float specularAngular = s.specular && !PBR_LightDiffuseOnly( light ) ? ShadowMap_SpecularAngular( s, L ) : 0.0;
							[branch] if ( angular > 0.0 || specularAngular > 0.0 )
							{
								const bool contact = s.mode != 4 && r.noScreenMasks == 0;
								float visibility = PBR_LocalVisibility( false, light, light.slots, r.positionWS,
									r.planeNormalWS, r.screenPos, true, contact, samples );
								visibility = lerp( visibility, 1.0, shadowAtten );
								if ( angular > 0.0 ) d.diffuse += radiance * angular * visibility;
								if ( specularAngular > 0.0 ) d.specular += radiance * specularAngular * visibility;
							}
						}
					}
				}
			}
		}
	}
}
ShadowMapDirect ShadowMap_GatherProjected( ShadowMapReceiver r, ShadowMapShading s )
{
	ShadowMapDirect d = ShadowMap_NoDirect();
	ShadowMap_GatherRecords( r, s, true, d );
	return d;
}
ShadowMapDirect ShadowMap_GatherDirect( ShadowMapReceiver r, ShadowMapShading s )
{
	ShadowMapDirect d = ShadowMap_NoDirect();
	if ( ShadowMap_EditorPreview() )
		r.bakedSunVisibility = r.bakedSunDilated = 1.0;
	if ( ( cShadowView1.w & DX12_SHADOW_VIEW_HAS_SUN ) != 0 )
	{
		// Geometric surface backfaces skip the map (silhouette taps can read "lit").
		// Detail gathers are full-sphere point receivers: their orientation is NOT a sun cosine gate.
		float3 sunResult = float3( 0.0, 0.0, 0.0 );
		float csmWeight = 0.0;
		// In the private chart, let the smooth lighting lobe, not the sign of a triangle's flat normal, handle the
		// terminator.
		[branch] if ( r.bakedSunDilated != 0.0 &&
			( s.mode == 4 || cShadowDepthRecords[0].w > 0.0 || dot( r.planeNormalWS, -cSunTravel.xyz ) > 0.0 ) )
		{
			sunResult = float3( 1.0, 0.0, 0.0 );
			[branch] if ( ( cShadowView1.w & DX12_SHADOW_VIEW_UNSHADOWED ) == 0 )
			{
				// The precomputed sun contact mask affects runtime direct visibility before the baked cap.
				// Detail point receivers have no per-pixel surface and do not consume the mask.
				bool charted;
				sunResult = ShadowMap_SunResultCharted( r, 1.0, charted, csmWeight );
				[branch] if ( charted && sunResult.x > 0.0 && s.mode != 4 && r.noScreenMasks == 0 )
					sunResult.x *= DX12_SunContactVisibility( r.screenPos );
			}
		}
		d.sunVisibility = min( saturate( sunResult.x ), ShadowMap_SunCap( r, csmWeight ) );
		float3 L = -cSunTravel.xyz;
		float angular = ShadowMap_Angular( s.mode, L, s.N, s.basis1, s.basis2, s.weights, s.E, s.exponent );
		if ( angular > 0.0 ) d.diffuse += cSunRadiance.rgb * angular * d.sunVisibility;
		if ( s.specular )
		{
			float specularAngular = ShadowMap_SpecularAngular( s, L );
			if ( specularAngular > 0.0 ) d.specular += cSunRadiance.rgb * specularAngular * d.sunVisibility;
		}
	}
	ShadowMap_GatherRecords( r, s, false, d );
	return d;
}
// Detail sprite point receiver, evaluated once per sprite in the vertex stage (dx12_detailshadowlit_vs51): the gather
// point and orientation are per-sprite constants, so there is no derivative plane, and the sprite origin's scene
// pixel selects the light tile and the filter dither rotation.
float3 ShadowMap_DetailDirect( float3 lightingOriginWS, float3 orientationNormalWS, float2 pixelXY, bool hasProbe )
{
	ShadowMapReceiver r;
	r.positionWS = lightingOriginWS;
	r.vertexNormalWS = normalize( orientationNormalWS );
	r.planeNormalWS = r.vertexNormalWS;
	r.screenPos = pixelXY;
	ShadowDither_Begin( pixelXY, cViewForward.w );
	r.bakedSunVisibility = 1.0;
	r.bakedSunDilated = 1.0;
	r.noScreenMasks = 0;
	r.receiverClass = DX12_PBR_LIGHT_MODELS;
	ShadowMapShading s = ShadowMap_ShadeLambert( orientationNormalWS );
	s.mode = 4;
	// The VRAD fallback already contains the static direct light, but never runtime projectors.
	[branch] if ( !hasProbe && !ShadowMap_EditorPreview() ) return ShadowMap_GatherProjected( r, s ).diffuse;
	ShadowMapDirect d = ShadowMap_GatherDirect( r, s );
	return d.diffuse;
}
// ABI 7 has no per-light baked visibility or static-prop domain: an ordinary lightmapped receiver is a surface like
// any other, and the writer no longer joins a face or a prop.
ShadowMapReceiver ShadowMap_BeginLightmappedReceiver( float3 positionWS, float3 vertexNormalWS, float2 svPositionXY, float2 baseLightmapUV )
{
	ShadowMapReceiver r = ShadowMap_BeginReceiver( positionWS, vertexNormalWS, svPositionXY );
	r.receiverClass = DX12_PBR_LIGHT_WORLD;
	return r;
}
void ShadowMap_SetBakedFace( inout ShadowMapReceiver r, uint faceId, float2 q, uint eligible, uint bakedDirectEligible, uint2 unbakedLocalRange )
{
	r.receiverClass = DX12_PBR_LIGHT_WORLD;
}
void ShadowMap_SetBakedProp( inout ShadowMapReceiver r, uint primitiveId ) {}

float3 ShadowMap_DebugCascadeColor( uint cascade )
{
	float3 result = float3( 0.5, 0.5, 0.5 );
	if ( cascade == 0 ) result = float3( 1.0, 0.2, 0.2 );
	else if ( cascade == 1 ) result = float3( 0.2, 1.0, 0.2 );
	else if ( cascade == 2 ) result = float3( 0.2, 0.4, 1.0 );
	else if ( cascade == 3 ) result = float3( 1.0, 1.0, 0.2 );
	return result;
}
// Debug modes 1 (cascade ownership) and 2 (sun visibility) survive ABI 7; the local-chart modes had no per-light
// chart directory to draw. The contact masks keep their own debug view.
float4 ShadowMap_Debug( ShadowMapReceiver r, ShadowMapDirect d, float4 lit )
{
	if ( Contact_DebugEnabled() ) return Contact_DebugColor( lit.a );
	uint mode = cShadowView0.w;
	float3 color = lit.rgb;
	if ( mode == 1 )
	{
		float keep;
		uint cascade = ( cShadowView1.w & DX12_SHADOW_VIEW_HAS_SUN ) != 0 ? ShadowMap_SunCascade( r.positionWS, keep ) : 4;
		color = ShadowMap_DebugCascadeColor( cascade );
	}
	else if ( mode == 2 ) color = d.sunVisibility.xxx;
	return float4( color, lit.a );
}

#endif
