// Deferred lighting kernel of the opaque PBR G-buffer (L4D2_LIGHTING_REDESIGN.md 6.4): the pass adds the runtime light
// of every deferred pixel to the scene colour in one fullscreen draw. The writers stored the material and the baked
// light only (pbr_attributes.hlsli); this file rebuilds the surface and evaluates the sun, the view's runtime light
// records, the projected lights and the environment through pbr_light_loop.hlsli, then fogs the pixel with
// pbr_fog.hlsli.
//
// Output 0 is the fogged light: rgb is added with src factor ONE and the destination is scaled by src alpha
// (SRC_ALPHA), so the blend is dst' = light + dst * T; alpha uses ZERO/ONE and leaves the scene alpha untouched.
// Output 1 (SSR brackets) is the handover of pbr_ssr_handover.hlsli: the direct specular (scaled by T), its light
// distance and T.
#ifndef PBR_DEFERRED_HLSLI
#define PBR_DEFERRED_HLSLI
#include "pbr_attributes.hlsli"
#define PBR_DEBUG_MODE g_SubsurfaceTint.w
float3 PBRDeferred_PlaneNormal( int2 p, float2 pixelCenter, float depth, float3 relative, float3 vertexNormal );
#include "pbr_light_loop.hlsli"
#include "pbr_fog.hlsli"
#include "ssr_adaptive.hlsli"

Texture2D<float2> gNormals : register( t0 );
Texture2D<float4> gSpecular : register( t1 );
Texture2D<float4> gAlbedo : register( t2 );
Texture2D<float> gSceneDepth : register( t3 );
// Prefiltered cube radiance * ENV_MAP_SCALE, no response; R11G11B10F in the final layout.
Texture2D<float4> gEnvironment : register( t4 );
// Reflection tint, shading flags and forward overlay visibility.
Texture2D<float4> gReflectionMask : register( t5 );
Texture2D<float4> gReceiver : register( t6 );

// The kernel reads no material: its constants reuse PBRMaterialPS registers c6..c12 (DX12_PBRDeferred.cpp).
// c12: y skips sun shadow sampling, z skips local charts, w material debug mode.
#define cDeferredClipToRelative float4x4( g_Parallax0, g_Parallax1, g_Parallax2, g_EnvmapOrigin )
#define cDeferredViewport g_EmissionTint
#define cDeferredEye g_Options
#define cDeferredControl g_SubsurfaceTint

struct PBRDeferredResult
{
	float3 light;            // added to the scene colour, final scene units, fogged
	float3 specular;         // its direct GGX share (S of the SSR handover), fogged
	float specularDistance;  // specular-luminance-weighted light distance (D)
	float transmission;      // the pixel's fog transmission (output alpha)
	float ssrTransmission;   // replacement share only; never changes scene fog
	uint candidates;         // debug: records the cull offered the pixel
	uint shaded;             // debug: records that produced a non-zero contribution
	uint shadowSamples;      // debug: chart comparisons taken
};

float3 PBRDeferred_Relative( float2 pixelCenter, float depth )
{
	const float2 local = ( pixelCenter - cDeferredViewport.xy ) / cDeferredViewport.zw;
	const float4 relative = mul( cDeferredClipToRelative, float4( local.x * 2.0 - 1.0, 1.0 - local.y * 2.0, depth, 1.0 ) );
	return relative.xyz / relative.w;
}

// The geometric normal from the depth neighbour nearer in depth on each axis: at a silhouette the farther one belongs
// to another surface.
float3 PBRDeferred_PlaneNormal( int2 p, float2 pixelCenter, float depth, float3 relative, float3 vertexNormal )
{
	const float left = gSceneDepth.Load( int3( p + int2( -1, 0 ), 0 ) ), right = gSceneDepth.Load( int3( p + int2( 1, 0 ), 0 ) );
	const float up = gSceneDepth.Load( int3( p + int2( 0, -1 ), 0 ) ), down = gSceneDepth.Load( int3( p + int2( 0, 1 ), 0 ) );
	// Select the two depth samples first, then do two inverse projections rather than four.
	const bool useLeft = abs( left - depth ) < abs( right - depth );
	const bool useUp = abs( up - depth ) < abs( down - depth );
	const float2 step = float2( useLeft ? -1.0 : 1.0, useUp ? -1.0 : 1.0 );
	const float3 px = PBRDeferred_Relative( pixelCenter + float2( step.x, 0.0 ), useLeft ? left : right );
	const float3 py = PBRDeferred_Relative( pixelCenter + float2( 0.0, step.y ), useUp ? up : down );
	const float3 dx = ( px - relative ) * step.x;
	const float3 dy = ( py - relative ) * step.y;
	// The validity and orientation rules of ShadowMap_BeginReceiverRelative.
	const float3 plane = cross( dx, dy );
	const float planeLengthSquared = dot( plane, plane );
	const float derivativeScale = dot( dx, dx ) * dot( dy, dy );
	float3 normal = planeLengthSquared > max( derivativeScale * 1e-12, 1e-30 ) ? normalize( plane ) : vertexNormal;
	if ( dot( normal, vertexNormal ) < 0.0 ) normal = -normal;
	return normal;
}

PBRDeferredResult PBR_DeferredLighting( int2 p, float2 pixelCenter )
{
	PBRDeferredResult result = (PBRDeferredResult)0;
	const uint3 mask = PBR_ReflectionBytes( gReflectionMask.Load( int3( p, 0 ) ) );
	[branch] if ( ( mask.z & PBR_MASK_VALID ) == 0u )
	{
		result.transmission = 1.0;
		return result;
	}
	const PBRReceiverAttributes g = PBR_UnpackReceiverAttributes( gReceiver.Load( int3( p, 0 ) ), mask );

	const float depth = gSceneDepth.Load( int3( p, 0 ) );
	const float3 relative = PBRDeferred_Relative( pixelCenter, depth );
	const float3 P = cDeferredEye.xyz + relative;
	const float3 N = PBR_UnpackNormal( gNormals.Load( int3( p, 0 ) ) );
	const float4 spec = gSpecular.Load( int3( p, 0 ) );
	const float4 albedo = gAlbedo.Load( int3( p, 0 ) );

	// The surface the G-buffer holds: isotropic, no subsurface, no backlight tint (other materials are lit forward).
	PBRSurface s = (PBRSurface)0;
	s.N = N;
	s.V = normalize( -relative );
	s.T = float3( 1.0, 0.0, 0.0 );
	s.B = float3( 0.0, 1.0, 0.0 );
	s.F0 = spec.rgb;
	s.diffuseShare = PBR_UnpackDiffuseShare( albedo.a );
	s.diffuseColor = albedo.rgb * s.diffuseShare * ( 1.0 - PBR_Max3( s.F0 ) );
	s.roughness = clamp( spec.a, PBR_MIN_ROUGHNESS, 1.0 );
	const float alpha = s.roughness * s.roughness;
	s.a2 = alpha * alpha;
	s.alphaTB = float2( alpha, alpha );
	s.NdotV = max( dot( N, s.V ), 1e-4 );
	s.ao = 1.0;
	s.angular = ( g.flags & PBR_RECEIVER_HALF_LAMBERT ) != 0u ? 1 : 0;
	s.back = g.back;
	s.subsurfaceTint = 1.0;
	s.backlightTint = 1.0;
	// $nodiffusebumplighting: the gather shades the vertex normal. Projected lights and the environment keep the normal
	// map (the loop takes sBump for both).
	PBRSurface sBump = s;
	[flatten] if ( ( g.flags & PBR_RECEIVER_FLAT_DIFFUSE ) != 0u )
	{
		s.N = g.vertexNormal;
		s.NdotV = max( dot( s.N, s.V ), 1e-4 );
	}

	ShadowMapReceiver shadow = (ShadowMapReceiver)0;
	shadow.positionWS = P;
	shadow.vertexNormalWS = g.vertexNormal;
	shadow.screenPos = pixelCenter;
	shadow.bakedSunVisibility = g.sunVisibility;
	shadow.bakedSunDilated = g.sunDilated;
	ShadowDither_Begin( pixelCenter, cViewForward.w );

	PBRLightLoopInputs loop = (PBRLightLoopInputs)0;
	loop.s = s;
	loop.sBump = sBump;
	loop.positionWS = P;
	loop.shadow = shadow;
	loop.relative = relative;
	loop.depth = depth;
	loop.receiver = g;
	loop.receiverClass = ( g.flags & PBR_RECEIVER_IS_MODEL ) != 0u ? PBR_RECEIVER_MODEL : PBR_RECEIVER_WORLD;
	loop.noLambert = 0.0;       // a material with $flashlightnolambert is not deferred
	loop.diffuseExponent = 0.0; // a material with $diffuseexp is not deferred
	[branch] if ( PBR_HasReflection( mask ) )
	{
		loop.environment = gEnvironment.Load( int3( p, 0 ) ).rgb;
		loop.reflectionMask = PBR_UnpackReflectionMask( mask );
	}
	loop.tile = uint2( max( ( pixelCenter - cShadowViewport.xy ) * ( 1.0 / PBR_LIGHT_TILE_PIXELS ), 0.0 ) );
	loop.sampling = ( uint( cDeferredControl.y != 0.0 ) ) | ( uint( cDeferredControl.z != 0.0 ) << 1u );
	const PBRLightLoopResult lit = PBR_LightLoop( loop );

	const float viewDepth = dot( P - cEyePosition.xyz, cViewForward.xyz );
	const PBRFog fog = PBR_EvaluateFog( PIXELFOGTYPE, viewDepth, cEyePosition.xyz, P, g.flags );
	const float scale = LINEAR_LIGHT_SCALE * fog.transmission;
	result.light = lit.lit * scale + fog.colour * ( 1.0 - fog.transmission );
	result.specular = lit.specular.radiance * scale;
	result.specularDistance = PBR_SpecularDistance( lit.specular );
	result.transmission = fog.transmission;
#if OUTPUT_MODE == 1
	result.ssrTransmission = fog.transmission;
	[branch] if ( cDeferredEye.w != 0.0 )
	{
		// Classify once while the light loop's response is live. Attenuate only the correction
		// handed to SSR, not scene lighting or the material's visibility to other rays.
		float3 response = lit.environmentResponse * fog.transmission;
		float replace = SSR_ReplacementWeight( sBump.roughness, sBump.NdotV, sBump.F0, response,
			loop.environment * response * LINEAR_LIGHT_SCALE );
		// A bright direct highlight can need occlusion even if its environment term is negligible.
		float direct = smoothstep( 0.003, 0.015, PBR_Max3( result.specular ) );
		float occlude = PBR_HasReflection( mask ) ? max( replace, direct ) : 0.0;
		result.ssrTransmission *= replace;
		result.specular *= occlude;
		if ( occlude == 0.0 )
			result.specularDistance = 0.0;
	}
#endif
	result.candidates = lit.candidates;
	result.shaded = lit.shaded;
	result.shadowSamples = lit.shadowSamples;
	return result;
}

#endif
