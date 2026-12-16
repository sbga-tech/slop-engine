// Projected lights (flashlight / env_projectedtexture). Materials bind the
// client's scene table and texture slots in space 5; surface and volume share this sampler.
// Stage-neutral: no BRDF, contact rays or shadow-attenuation blend live here.
#ifndef PROJECTED_LIGHTING_HLSLI
#define PROJECTED_LIGHTING_HLSLI
#include "projected_light_limits.h"

#include "projected_light_record.hlsli"

// Reflection binds these names to the client publication. A named texture
// array uses the numeric element suffix (ProjectedLightCookie0, ...).
#define g_ProjectedLights ProjectedLightTable
#define g_ProjectedCookies ProjectedLightCookie
StructuredBuffer<PBRSpotGpu> g_ProjectedLights : register( t0, space5 );
Texture2D<float4> g_ProjectedCookies[DX12_PBR_MAX_PROJECTED_LIGHTS] : register( t1, space5 );
#if !defined( DX12_PBR_SHADOW_GATHER )
SamplerState g_CookieSampler : register( s0, space5 );
#endif

// True when P lies inside the light's depth frustum (w > 0 and 0 <= z <= w): the volume pass requires it in addition
// to the cookie window; surface receivers keep their cookie-window-only behavior.
bool DX12_ProjectedFrustum( PBRSpotGpu light, float3 P )
{
	float4 p = float4( P, 1.0 );
	float z = dot( light.worldToTexture[2], p );
	float w = dot( light.worldToTexture[3], p );
	return w > 0.0 && z >= 0.0 && z <= w;
}

// Incident radiance of one projected light at P, given P already projected by light.worldToTexture. Attenuation order
// is the flashlight shader's: saturate( C + Lin / d + Q / d^2 ) * remap( d, farZ -> 0.6 farZ ), times the cookie.
bool DX12_ProjectedIncident( PBRSpotGpu light, float3 P, float2 uv, out float3 L,
	out float distanceToLight, out float3 incidentRGB )
{
	float3 toLight = light.originFar.xyz - P;
	distanceToLight = length( toLight );
	L = toLight / max( distanceToLight, 1e-4 );
	float d = max( distanceToLight, 1.0 );
	float attenuation = saturate( light.colorConst.w + light.attnShadow.x / d + light.attnShadow.y / ( d * d ) ) *
		RemapValClamped( d, light.originFar.w, 0.6 * light.originFar.w, 0.0, 1.0 );
	incidentRGB = light.colorConst.rgb * attenuation *
		g_ProjectedCookies[NonUniformResourceIndex( light.slotsFlags.x )].SampleLevel( g_CookieSampler, uv, 0 ).rgb;
	return max( incidentRGB.r, max( incidentRGB.g, incidentRGB.b ) ) > 0.0;
}

bool DX12_ProjectedWindow( uint row, float3 P, out float2 uv )
{
	float4 p = float4( P, 1.0 );
	float w = dot( g_ProjectedLights[row].worldToTexture[3], p );
	uv = 0;
	[branch] if ( !( w > 0.0 ) ) return false;
	uv = float2( dot( g_ProjectedLights[row].worldToTexture[0], p ),
		dot( g_ProjectedLights[row].worldToTexture[1], p ) ) / w;
	return all( uv >= 0.0 ) && all( uv <= 1.0 );
}

#endif // PROJECTED_LIGHTING_HLSLI
