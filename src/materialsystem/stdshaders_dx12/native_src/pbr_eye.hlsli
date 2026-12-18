// EyeRefract through the PBR model shaders (pbr_model_ps51 EYE): eye_refract_ps2x.fxc's eyeball frame, sphere ray
// cast, iris parallax, pupil dilation, cornea normal, iris caustic and ambient occlusion colour, lit by the model
// lighting of the face around it. Included before pbr_light_loop.hlsli: the iris caustic joins every light's diffuse
// lobe through PBR_LIGHT_DIFFUSE. The iris and occlusion map are sRGB, the cornea sample is linear. The model's
// environment path supplies the local reflection (or the authored eye cube when no scene cube is available).
#ifndef PBR_EYE_HLSLI
#define PBR_EYE_HLSLI
#include "pbr_brdf.hlsli"

struct PBREye
{
	float3 N;           // eyeball normal at the mesh position, from the eyeball centre
	float3 T;
	float3 B;
	float3 bentN;       // the original vertex-light normal: flattened toward the socket's sides
	float3 corneaN;     // world cornea normal, the shading normal of the lights and the glint
	float3 irisN;       // tangent iris normal, unnormalized as in the original
	float3 tangentView; // camera-to-pixel direction in the eyeball frame
	float3 albedo;      // linear iris/sclera colour plus the cornea noise, the original's unlit colour
	float3 occlusion;   // $ambientocclcolor tinted by the occlusion map: scales every diffuse term but the caustic
	float irisMask;     // cornea alpha: the iris pixels that receive the caustic
};

// Written once per invocation by PBR_EyeBegin, before any light loop runs: the caustic needs this pixel's eye frame
// inside the loops' diffuse lobe.
static PBREye g_PbrEye;

// The original's iris lighting: light refracted by the cornea brightens the iris on the side away from the light, and
// the cone of darkness fades it once the light falls behind the eyeball. L points toward the light.
float PBR_EyeCaustic( float3 L )
{
	const float3 tangentLight = Vec3WorldToTangent( L, g_PbrEye.N, g_PbrEye.T, g_PbrEye.B );
	float3 flattened = -tangentLight;
	flattened.xy *= -0.5;
	flattened.z = max( flattened.z, 0.5 );
	const float facing = pow( abs( dot( g_PbrEye.irisN, normalize( flattened ) ) ), 6.0 ) * 0.5;
	const float darkness = pow( 1.0 - saturate( ( -tangentLight.z - 0.25 ) / 0.75 ), 4.0 );
	return facing * darkness * g_PbrEye.irisMask;
}

#define PBR_LIGHT_DIFFUSE( s, L ) ( PBR_DiffuseBurley( s, L ) + g_PbrEye.albedo * PBR_EyeCaustic( L ) )

// eye_refract_ps2x.fxc's material at mesh position P, seen from camera; aoUV is the mesh texture coordinate.
PBREye PBR_EyeBegin( Texture2D irisTexture, SamplerState irisSampler, Texture2D corneaTexture,
	SamplerState corneaSampler, Texture2D occlusionTexture, SamplerState occlusionSampler,
	float3 P, float3 camera, float2 aoUV )
{
	PBREye e;
	const float3 origin = g_PbrEyeOrigin.xyz;
	const float radius = g_PbrEyeOrigin.w;
	// eye_refract_vs20.fxc: the iris projection rows carry the socket's left and up axes.
	const float3 up = normalize( -g_PbrEyeIrisV.xyz );
	const float3 left = normalize( -g_PbrEyeIrisU.xyz );
	e.N = normalize( P - origin );
	e.T = normalize( cross( up, e.N ) );
	e.B = normalize( cross( e.N, e.T ) );
	e.bentN = normalize( -dot( e.N, left ) * 0.5 * left + e.N );
	const float3 view = normalize( P - camera );
	e.tangentView = normalize( Vec3WorldToTangent( view, e.N, e.T, e.B ) );

	// $raytracesphere: the cornea is mapped where the view ray meets the eyeball sphere, not on the (flexed) mesh.
	float3 position = P;
	float3 shellN = e.N;
	[branch] if ( g_PbrEyeOcclusion.w != 0.0 )
	{
		const float3 offset = camera - origin;
		// Work relative to the centre: subtracting two squared camera distances loses the small eye radius.
		const float3 closest = offset - view * dot( offset, view );
		const float d = radius * radius - dot( closest, closest );
		const float3 hit = d > 0.0 ? closest - view * sqrt( max( d, 0.0 ) ) : e.N * radius;
		position = origin + hit;
		shellN = d > 0.0 ? normalize( hit ) : e.N;
	}

	// The cornea texture is a cropped copy of the iris: b is the iris depth, rg the cornea bulge, a the iris mask.
	const float4 position1 = float4( position, 1.0 );
	const float2 corneaUV = float2( dot( g_PbrEyeIrisU, position1 ), dot( g_PbrEyeIrisV, position1 ) );
	const float2 sphereUV = corneaUV * 0.5 + 0.25;
	const float4 cornea = corneaTexture.Sample( corneaSampler, corneaUV );
	float2 parallax = e.tangentView.xy * cornea.b * g_PbrEyeParams.w / ( 1.0 - e.tangentView.z );
	parallax.x = -parallax.x;
	const float noise = irisTexture.Sample( irisSampler, sphereUV + parallax * 0.5 ).a;

	float3 tangentNormal = float3( ( cornea.rg - 0.5 ) * g_PbrEyeParams.z + noise * 0.1, 1.0 );
	tangentNormal = normalize( tangentNormal );
	// The sharp glint follows the optical surface, not the flexed mesh underneath the iris projection.
	const float3 shellT = normalize( cross( up, shellN ) );
	e.corneaN = Vec3TangentToWorldNormalized( tangentNormal, shellN, shellT, cross( shellN, shellT ) );
	e.irisN = float3( tangentNormal.xy * -2.5, tangentNormal.z );
	e.irisMask = cornea.a;

	// $dilation scales the iris around the pupil (0.2 is the iris radius in UV).
	float2 irisUV = sphereUV - parallax - 0.5;
	irisUV *= lerp( 1.0, saturate( length( irisUV ) / 0.2 ), saturate( g_PbrEyeParams.x ) * 2.5 - 1.25 );
	e.albedo = irisTexture.Sample( irisSampler, irisUV + 0.5 ).rgb + noise * 0.1;
	e.occlusion = lerp( g_PbrEyeOcclusion.rgb, 1.0, occlusionTexture.Sample( occlusionSampler, aoUV ).rgb );
	return e;
}

// Integrate the near-mirror lobe over a pixel's normal footprint. The box variance keeps a subpixel light
// from sparkling between samples; bound it at silhouettes where the neighbouring lane may not be on the eye.
float3 PBR_EyeCoat( inout PBRSurface s, float3 baseColor )
{
	const float3 dx = ddx( s.N ), dy = ddy( s.N );
	s.a2 += min( ( dot( dx, dx ) + dot( dy, dy ) ) / 12.0, 0.0025 );
	const float3 fresnel = s.F0 + ( 1.0 - s.F0 ) * PBR_Pow5( 1.0 - saturate( s.NdotV ) );
	s.diffuseColor = baseColor * ( 1.0 - fresnel );
	return fresnel;
}

// The original brightens the iris toward the viewer by the ambient level, so it reads without local lights.
float3 PBR_EyeAmbientCaustic( PBREye e, float3 ambient )
{
	const float facing = saturate( dot( e.irisN, -e.tangentView ) );
	return e.albedo * ( facing * saturate( PBR_Luminance( ambient ) ) * e.irisMask * 0.5 );
}
#endif
