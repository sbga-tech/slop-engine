// PBR BRDF library for the pbr_* native shaders (PBR-only; included after dx12_preamble.h).
// Source light units: legacy output is albedo * N.L * C, so every lobe here is pre-multiplied by pi
// (GGX D without 1/pi, Lambert/Burley without 1/pi). Radiance, shadow and attenuation are the caller's.
#ifndef PBR_BRDF_HLSLI
#define PBR_BRDF_HLSLI
#include "common_ps_fxc.h"
#include "pbr_material.h"
#include "pbr_oct.hlsli"
#include "pbr_outputs.hlsli"
#include "pbr_attributes.hlsli"
#include "material_debug.h"

#ifndef PBR_DEBUG_MODE
#define PBR_DEBUG_MODE g_PbrNMS.w
#endif

static const float PBR_MIN_ROUGHNESS = 0.045;
// Largest specular lobe value handed to the FP16 scene target: near-mirror materials under a sun
// would otherwise overflow to infinity and poison bloom.
static const float PBR_MAX_SPECULAR = 60000.0;

struct PBRSurface
{
	float3 N;
	float3 V;
	float3 T;            // rotated anisotropy tangent; valid only when anisotropy != 0
	float3 B;
	float3 diffuseColor; // baseColor after the workflow split and the (1 - max3(F0)) energy factor
	float diffuseShare;  // nonmetal fraction (1 in the specular workflow)
	float3 F0;
	float roughness;     // clamped perceptual roughness
	float a2;            // isotropic GGX alpha^2, alpha = roughness^2
	float2 alphaTB;      // anisotropic alphas along T and B
	float anisotropy;    // 0 selects the isotropic lobe
	float NdotV;
	float ao;
	float sss;           // subsurface * exp2(-4 thickness)
	float back;          // backlight * exp2(-4 thickness)
	float3 subsurfaceTint;
	float3 backlightTint;
	uint angular;        // diffuse basis: 0 Lambert, 1 squared half-Lambert
};

float PBR_Pow5( float x )
{
	float x2 = x * x;
	return x2 * x2 * x;
}
float PBR_Max3( float3 v )
{
	return max( v.x, max( v.y, v.z ) );
}
float PBR_Luminance( float3 c )
{
	return dot( c, float3( 0.2126, 0.7152, 0.0722 ) );
}

// Engine ambient cube (PixelShaderAmbientLight): squared-normal weights over the six faces. The model writer's
// fallback for an absent probe brick, and the forward variant's ambient.
float3 PBR_AmbientCube( float3 n )
{
	float3 nSquared = n * n;
	float3 isNegative = n >= 0.0 ? 0.0 : nSquared;
	float3 isPositive = n >= 0.0 ? nSquared : 0.0;
	return isPositive.x * cAmbientCube[0] + isNegative.x * cAmbientCube[1] +
		isPositive.y * cAmbientCube[2] + isNegative.y * cAmbientCube[3] +
		isPositive.z * cAmbientCube[4] + isNegative.z * cAmbientCube[5];
}

// Direct GGX specular gathered for the SSR occlusion payload: the radiance sum S and the specular-luminance-weighted
// mean light distance D = weightedDistance / weight (the sun counts as PBR_SUN_DISTANCE; D is 0 while S is zero).
static const float PBR_SUN_DISTANCE = 60000.0;
struct PBRSpecularSum
{
	float3 radiance;
	float weightedDistance;
	float weight;
};
PBRSpecularSum PBR_NoSpecularSum()
{
	PBRSpecularSum sum;
	sum.radiance = 0.0;
	sum.weightedDistance = 0.0;
	sum.weight = 0.0;
	return sum;
}
void PBR_AddSpecular( inout PBRSpecularSum sum, float3 specular, float lightDistance )
{
	float weight = PBR_Luminance( specular );
	sum.radiance += specular;
	sum.weightedDistance += weight * lightDistance;
	sum.weight += weight;
}
float PBR_SpecularDistance( PBRSpecularSum sum )
{
	return sum.weight > 0.0 ? sum.weightedDistance / sum.weight : 0.0;
}

// Tangent from position/UV derivatives for meshes without a vertex tangent. Call only under a uniform branch.
float3 PBR_DerivativeTangent( float3 N, float3 P, float2 uv )
{
	float3 dp1 = ddx( P ), dp2 = ddy( P );
	float2 duv1 = ddx( uv ), duv2 = ddy( uv );
	return cross( dp2, N ) * duv1.x + cross( N, dp1 ) * duv2.x;
}

// Metalness or specular workflow from g_Surface.w. T is the (unnormalized) world tangent, or zero.
float3 PBR_DecodeNormal( float4 texel )
{
	float3 normal = texel.xyz * 2.0 - 1.0;
#if L4N
	if ( g_L4D2Model.w != 0.0 )
		normal.z = sqrt( saturate( 1.0 - dot( normal.xy, normal.xy ) ) );
#endif
	return normalize( normal );
}

PBRSurface PBR_MakeSurface( float3 N, float3 V, float3 T, float3 baseColor, float metalness, float roughness,
	float ao, float3 specularF0, float thickness, uint angular, float anisotropy = g_Options.w )
{
	PBRSurface s;
	float3 F0 = specularF0;
	float3 diffuse = baseColor;
	if ( g_Surface.w == 0.0 )
	{
#if L4N
		F0 = lerp( g_SpecularColor.rgb, baseColor, metalness );
#else
		F0 = lerp( float3( 0.04, 0.04, 0.04 ), baseColor, metalness );
#endif
		diffuse = baseColor * ( 1.0 - metalness );
		s.diffuseShare = 1.0 - metalness;
	}
	else s.diffuseShare = 1.0;
	s.N = N;
	s.V = V;
	s.F0 = F0;
	s.diffuseColor = diffuse * ( 1.0 - PBR_Max3( F0 ) );
	s.roughness = clamp( roughness, PBR_MIN_ROUGHNESS, 1.0 );
	float alpha = s.roughness * s.roughness;
	s.a2 = alpha * alpha;
	s.NdotV = max( dot( N, V ), 1e-4 );
	s.ao = ao;
#if defined( PBR_DEFERRED )
	// The snapshot gate excludes subsurface, tinted backlight and backlit world materials.
	s.sss = 0.0;
	s.subsurfaceTint = s.backlightTint = 1.0;
#if PBR_WORLD_HIGHRES
	s.back = 0.0;
#else
	s.back = saturate( g_Options.y * exp2( -4.0 * thickness ) );
#endif
#else
	float falloff = exp2( -4.0 * thickness );
	s.sss = saturate( g_Options.x * falloff );
	s.back = saturate( g_Options.y * falloff );
	s.subsurfaceTint = g_SubsurfaceTint.rgb;
	s.backlightTint = g_BacklightTint.rgb;
#endif
	s.angular = angular;
	s.T = float3( 1.0, 0.0, 0.0 );
	s.B = float3( 0.0, 1.0, 0.0 );
	s.alphaTB = float2( alpha, alpha );
	s.anisotropy = 0.0;
	// Anisotropic materials never take the deferred snapshot (pbr_helper.cpp DeferredShading): the G-buffer has no
	// carrier for their frame.
#if !defined( PBR_DEFERRED ) && !defined( PBR_LEAN )
	[branch] if ( anisotropy != 0.0 )
	{
		float3 t = T - N * dot( N, T );
		float lengthSquared = dot( t, t );
		// |T| < 1e-6 is degenerate: stay isotropic.
		[branch] if ( lengthSquared > 1e-12 )
		{
			t *= rsqrt( lengthSquared );
			float3 b = cross( N, t );
			float cosine = g_BacklightTint.w, sine = g_Misc.x;
			s.T = cosine * t + sine * b;
			s.B = cosine * b - sine * t;
			float aspect = sqrt( 1.0 - 0.9 * abs( anisotropy ) );
			float2 tb = float2( alpha / aspect, alpha * aspect );
			s.alphaTB = max( anisotropy < 0.0 ? tb.yx : tb, 0.001 );
			s.anisotropy = anisotropy;
		}
	}
#endif
	return s;
}

// Diffuse angular factor (float3: subsurface tint). front is the surface's own basis (Lambert or squared
// half-Lambert); subsurface softens it toward the squared half-Lambert and tints it, backlight adds the
// back-facing cosine.
// Lighting only uses an uncoloured diffuse receiver even on metals. Keep its normal and light transport.
void PBR_DebugAlbedo( inout PBRSurface s, inout float3 baseColor )
{
	if ( PBR_DEBUG_MODE == MATERIAL_DEBUG_LIGHTING )
	{
		baseColor = MATERIAL_DEBUG_GREY;
		s.diffuseColor = baseColor;
		s.diffuseShare = 1.0;
		s.F0 = 0.0;
		s.ao = 1.0;
	}
}

float3 PBR_DiffuseAngular( PBRSurface s, float NdotL )
{
	float soft = saturate( NdotL * 0.5 + 0.5 );
	soft *= soft;
	float front = s.angular != 0 ? soft : saturate( NdotL );
#if defined( PBR_DEFERRED_HLSLI )
	// Only the white backlight lobe can be stored by a deferred material.
	return front * ( 1.0 - s.back ) + saturate( -NdotL ) * s.back;
#else
	float3 result = front;
	[branch] if ( s.sss != 0.0 || s.back != 0.0 )
	{
		float angular = lerp( front, soft, s.sss );
		float3 value = angular * lerp( float3( 1.0, 1.0, 1.0 ), s.subsurfaceTint, s.sss );
		result = value * ( 1.0 - s.back ) + saturate( -NdotL ) * s.backlightTint * s.back;
	}
	return result;
#endif
}
float3 PBR_DiffuseLambert( PBRSurface s, float3 L )
{
	return s.diffuseColor * PBR_DiffuseAngular( s, dot( s.N, L ) );
}
float3 PBR_DiffuseBurleyHalf( PBRSurface s, float3 L, float3 H )
{
#if defined( PBR_LEAN )
	return PBR_DiffuseLambert( s, L );
#else
	float NdotL = dot( s.N, L );
	float3 angular = PBR_DiffuseAngular( s, NdotL );
	float3 result = 0.0;
	// Zero angular factor (light behind the surface, no backlight): the Fresnel factors multiply nothing.
	[branch] if ( PBR_Max3( angular ) > 0.0 )
	{
		float LdotH = saturate( dot( L, H ) );
		float fd90 = 0.5 + 2.0 * s.roughness * LdotH * LdotH;
		float fdV = 1.0 + ( fd90 - 1.0 ) * PBR_Pow5( 1.0 - s.NdotV );
		float fdL = 1.0 + ( fd90 - 1.0 ) * PBR_Pow5( 1.0 - saturate( NdotL ) );
		result = s.diffuseColor * ( fdV * fdL ) * angular;
	}
	return result;
#endif
}
float3 PBR_DiffuseBurley( PBRSurface s, float3 L )
{
	return PBR_DiffuseBurleyHalf( s, L, normalize( L + s.V ) );
}
// D * Vis * F * N.L, GGX with height-correlated Smith; Burley anisotropic D and Vis when anisotropy != 0.
float3 PBR_SpecularHalf( PBRSurface s, float3 L, float3 H )
{
	// F0 = 0 alone would leave the grazing Fresnel lobe on every direct and baked light.
	if ( PBR_DEBUG_MODE != MATERIAL_DEBUG_NORMAL )
		return 0.0;
	float NdotL = dot( s.N, L );
	float3 result = 0.0;
	[branch] if ( NdotL > 0.0 )
	{
		float NdotH = saturate( dot( s.N, H ) );
		float VdotH = saturate( dot( s.V, H ) );
		float D, Vis;
		[branch] if ( s.anisotropy != 0.0 )
		{
			float3 h = float3( dot( s.T, H ) / s.alphaTB.x, dot( s.B, H ) / s.alphaTB.y, NdotH );
			float d2 = dot( h, h );
			D = 1.0 / ( s.alphaTB.x * s.alphaTB.y * d2 * d2 );
			float lambdaV = NdotL * length( float3( s.alphaTB.x * dot( s.T, s.V ), s.alphaTB.y * dot( s.B, s.V ), s.NdotV ) );
			float lambdaL = s.NdotV * length( float3( s.alphaTB.x * dot( s.T, L ), s.alphaTB.y * dot( s.B, L ), NdotL ) );
			Vis = 0.5 / ( lambdaV + lambdaL );
		}
		else
		{
			float d = NdotH * NdotH * ( s.a2 - 1.0 ) + 1.0;
			D = s.a2 / ( d * d );
			float lambdaV = NdotL * sqrt( s.NdotV * s.NdotV * ( 1.0 - s.a2 ) + s.a2 );
			float lambdaL = s.NdotV * sqrt( NdotL * NdotL * ( 1.0 - s.a2 ) + s.a2 );
			Vis = 0.5 / ( lambdaV + lambdaL );
		}
		float3 F = s.F0 + ( 1.0 - s.F0 ) * PBR_Pow5( 1.0 - VdotH );
		result = min( D * Vis, PBR_MAX_SPECULAR ) * F * NdotL;
		// Phong boost is already encoded in the bounded legacy reflectance F0.
	}
	return result;
}
float3 PBR_Specular( PBRSurface s, float3 L )
{
	return PBR_SpecularHalf( s, L, normalize( L + s.V ) );
}

// One light: diffuse + specular. burley is chosen by the calling light loop (realtime-only lights use the
// Burley lobe, terms that must cancel baked data use Lambert), never by material data. specular receives the
// GGX share of the returned sum (same radiance and shadow) for the SSR occlusion payload.
float3 PBR_DirectSplit( PBRSurface s, float3 L, float3 radiance, float shadow, bool burley, out float3 specular )
{
	float3 diffuse = burley ? PBR_DiffuseBurley( s, L ) : PBR_DiffuseLambert( s, L );
	float3 ggx = PBR_Specular( s, L );
	specular = ggx * radiance * shadow;
	return ( diffuse + ggx ) * radiance * shadow;
}
float3 PBR_Direct( PBRSurface s, float3 L, float3 radiance, float shadow, bool burley )
{
	float3 specular;
	return PBR_DirectSplit( s, L, radiance, shadow, burley, specular );
}

#include "pbr_envbrdf.hlsli"

// The reflection mask and the split-sum response of the environment term for the effective envmap mask. Legacy L4D2
// Phong materials use $envmap as an explicitly authored reflection, not a dielectric IBL whose strength is limited by F0.
// The mask is g_ReflectionTint * effectiveMask * ao * envFresnel: the factors of the response other than EnvBRDF.
float3 PBR_ReflectionMask( PBRSurface s, float3 effectiveMask )
{
	float envFresnel = 1.0;
	if ( g_Misc.z != 0.0 && g_L4D2World.y != 0.0 )
	{
		float value = 1.0 - saturate( s.NdotV );
		value *= value;
		envFresnel = value > 0.5
			? lerp( g_L4D2PhongRanges.y, g_L4D2PhongRanges.z, 2.0 * value - 1.0 )
			: lerp( g_L4D2PhongRanges.x, g_L4D2PhongRanges.y, 2.0 * value );
		envFresnel = lerp( 1.0, envFresnel, saturate( g_L4D2World.y ) );
	}
	return g_ReflectionTint.rgb * effectiveMask * s.ao * envFresnel;
}

// Response a sampled environment radiance is multiplied by: the mask, and PBR_EnvBRDF for a PBR workflow material.
float3 PBR_EnvironmentResponse( PBRSurface s, float3 effectiveMask )
{
	float3 mask = PBR_ReflectionMask( s, effectiveMask );
	return g_Misc.z != 0.0 ? mask : mask * PBR_EnvBRDF( s.F0, s.roughness, s.NdotV );
}

#include "envmap_filter.hlsli"

#if defined( PBR_MODEL_ENVMAP_BLEND )
TextureCube EnvmapBlend1 : register( t14 );
TextureCube EnvmapBlend2 : register( t15 );
#endif

float3 PBR_EnvironmentRadiance( TextureCube cube, SamplerState smp, float3 R, float roughness )
{
	uint width, height, mips;
	cube.GetDimensions( 0, width, height, mips );
	float lod = roughness * ( max( mips, 1u ) - 1u );
	float cubic = ( 1.0 - smoothstep( 0.12, 0.20, roughness ) ) * ( 1.0 - smoothstep( 0.35, 1.0, lod ) );
	return Envmap_SampleSmooth( cube, smp, R, width, lod, cubic ).rgb;
}

// Parallax-corrected reflection direction (box rows map world to the unit cube; g_ReflectionTint.w enables), sampled at
// roughness * (mips - 1), blended across a model's local probe cubes and scaled by ENV_MAP_SCALE: the prefiltered
// radiance of slot 3 (pbr_attributes.hlsli), before any response.
float3 PBR_ReflectionRadiance( TextureCube cube, SamplerState smp, PBRSurface s, float3 P )
{
	float3 R = reflect( -s.V, s.N );
	[branch] if ( g_ReflectionTint.w > 0.0 )
	{
		float3x4 box = float3x4( g_Parallax0, g_Parallax1, g_Parallax2 );
		float3 p = mul( box, float4( P, 1.0 ) );
		float3 d = mul( box, float4( R, 0.0 ) );
		[branch] if ( all( p > 0.0 ) && all( p < 1.0 ) )
		{
			d = abs( d ) < 1e-6 ? ( d >= 0.0 ? 1e-6 : -1e-6 ) : d;
			float3 t = ( step( 0.0, d ) - p ) / d;
			float tMin = min( min( t.x, t.y ), t.z );
			R = ( P + tMin * R ) - g_EnvmapOrigin.xyz;
		}
	}
	float3 radiance = PBR_EnvironmentRadiance( cube, smp, R, s.roughness );
#if defined( PBR_MODEL_ENVMAP_BLEND )
	// A local probe set has no authored parallax box, so its draw weights reuse g_EnvmapOrigin.xyz.
	// Blend decoded radiance before tint/BRDF/SSR and skip unused probes.
	[branch] if( g_EnvmapOrigin.w != 0.0 )
	{
		radiance *= g_EnvmapOrigin.x;
		[branch] if ( g_EnvmapOrigin.y > 0.0 )
			radiance += g_EnvmapOrigin.y * PBR_EnvironmentRadiance( EnvmapBlend1, smp, R, s.roughness );
		[branch] if ( g_EnvmapOrigin.z > 0.0 )
			radiance += g_EnvmapOrigin.z * PBR_EnvironmentRadiance( EnvmapBlend2, smp, R, s.roughness );
	}
#endif
	return radiance * ENV_MAP_SCALE;
}

// Environment term of a forward receiver: the reflection radiance times the response (mask, and EnvBRDF where the
// material is not a legacy Phong envmap).
float3 PBR_Environment( TextureCube cube, SamplerState smp, PBRSurface s, float3 P, float3 mask, out float3 response )
{
	response = PBR_EnvironmentResponse( s, mask );
	return PBR_ReflectionRadiance( cube, smp, s, P ) * response;
}

// One merged specular lobe of the baked light: C * q * PBR_Specular with the roughness floored at 0.25 so the merged
// highlight stays a highlight rather than a mirror of one direction (4.4).
float3 PBR_BakedHighlightLobe( PBRSurface s, float3 L, float3 C, float q )
{
	PBRSurface specular = s;
	specular.roughness = max( specular.roughness, 0.25 );
	float alpha = specular.roughness * specular.roughness;
	specular.a2 = alpha * alpha;
	specular.alphaTB = float2( alpha, alpha );
	specular.anisotropy = 0.0;
	return C * q * PBR_Specular( specular, L );
}

// Baked-light highlight of the world's three bumped-lightmap planes (4.4): Ld is the luminance-weighted resultant of
// the world-space basis vectors basis[], C the irradiance toward it, q 0 for uniform light and 1 for light along one
// orthonormal basis vector.
float3 PBR_BakedHighlight( PBRSurface s, float3 plane0, float3 plane1, float3 plane2,
	float3 basis0, float3 basis1, float3 basis2 )
{
	float3 luminance = float3( PBR_Luminance( plane0 ), PBR_Luminance( plane1 ), PBR_Luminance( plane2 ) );
	float3 resultant = luminance.x * basis0 + luminance.y * basis1 + luminance.z * basis2;
	float lengthSquared = dot( resultant, resultant );
	float sum = luminance.x + luminance.y + luminance.z;
	if ( sum <= 1e-6 || lengthSquared <= 1e-12 )
		return 0.0;
	float3 L = resultant * rsqrt( lengthSquared );
	float3 C = plane0 * saturate( dot( basis0, L ) ) + plane1 * saturate( dot( basis1, L ) ) + plane2 * saturate( dot( basis2, L ) );
	float q = saturate( ( sqrt( lengthSquared ) / sum - 0.577 ) * ( 1.0 / 0.423 ) );
	return PBR_BakedHighlightLobe( s, L, C, q );
}

// Probe version of the same lobe (4.4): Ld from the SH L1 band (bandX/Y/Z are the l = 1 coefficients of the x/y/z
// axes) and q from the L1/DC ratio; one light's L1 lobe is twice its DC. C is the probe's irradiance toward Ld, which
// only the probe header can evaluate (Probe_Irradiance). False when the probe has no directional light.
bool PBR_BakedHighlightSHDirection( float3 dc, float3 bandX, float3 bandY, float3 bandZ, out float3 L, out float q )
{
	const float kRealBasisL1 = 0.488603; // probe_sh basis of pbr_probe.hlsli
	float3 vector = kRealBasisL1 * ( PBR_Luminance( bandX ) * float3( 1.0, 0.0, 0.0 ) +
		PBR_Luminance( bandY ) * float3( 0.0, 1.0, 0.0 ) + PBR_Luminance( bandZ ) * float3( 0.0, 0.0, 1.0 ) );
	float lengthSquared = dot( vector, vector );
	float dcLuminance = PBR_Luminance( dc );
	L = 0.0;
	q = 0.0;
	if ( dcLuminance <= 1e-6 || lengthSquared <= 1e-12 )
		return false;
	L = vector * rsqrt( lengthSquared );
	q = saturate( sqrt( lengthSquared ) / ( 2.0 * dcLuminance ) );
	return true;
}

// Scene colour plus the deferred attributes (pbr_attributes.hlsli): world-space shading normal (PBR_PackNormal,
// octahedral [0,1]), F0.rgb + roughness, base colour + diffuse share, the environment radiance, the reflection mask
// and the receiver word. Only the profile's attached targets are exported. A draw that is not the G-buffer writer of
// a deferred pass writes zero attributes, so the deferred pass skips it; normal/F0 validity is stencil bit 0x80,
// forced on every depth-writing draw in the pass (a PBR writer sets it, anything else clears it).
PBR_PSOut PBR_Output( float4 color, PBRSurface s, float3 baseColor, float3 environmentRadiance, float3 reflectionMask,
	PBRReceiverAttributes receiver )
{
	PBR_PSOut o;
	o.color = color;
#if PBR_RTV_MASK & 0x02
#if defined( PBR_MATERIAL_DECAL )
	o.normal = float4( PBR_PackNormal( s.N ), 0.0, color.a );
#else
	o.normal = PBR_PackNormal( s.N );
#endif
#endif
#if PBR_RTV_MASK & 0x04
	o.spec = float4( s.F0, s.roughness );
#endif
#if PBR_RTV_MASK & 0x80
	// Preserve bounce's base colour and nonzero validity, including for a pure metal.
	o.albedo = float4( baseColor, PBR_PackDiffuseShare( s.diffuseShare ) );
#endif
#if PBR_RTV_MASK & 0x38
	float3 environmentWord = 0.0;
	float4 reflectionWord = 0.0;
	float4 receiverWord = 0.0;
#if defined( PBR_DEFERRED )
	environmentWord = environmentRadiance;
	PBR_PackReceiverAttributes( receiver, reflectionMask, receiverWord, reflectionWord );
#else
	// Forward layers in the G-buffer pass write only the source alpha for the independent blend on slot 4.
	reflectionWord.a = color.a;
#endif
#endif
#if PBR_RTV_MASK & 0x08
	o.environment = environmentWord;
#endif
#if PBR_RTV_MASK & 0x10
	o.reflectionMask = reflectionWord;
#endif
#if PBR_RTV_MASK & 0x20
	o.receiver = receiverWord;
#endif
	return o;
}

#if !defined( PBR_DEFERRED ) && !defined( PBR_DEFERRED_HLSLI ) && PBR_RTV_MASK && !PBR_DEPTH_PREPASS
// Fullbright bypasses the deferred bracket. Retain normal fog, exposure and water depth alpha.
PBR_PSOut PBR_Unlit( PBRSurface s, float3 albedo, float alpha, float3 P, float3 toEye, float projZ, float fog )
{
	if ( g_SpecularColor.w > 0.0 )
		alpha = saturate( ( cPixelFogParams.y - P.z - 2.0 ) * g_SpecularColor.w );
	float factor = CalcPixelFogFactor( PIXELFOGTYPE, cPixelFogParams, P + toEye, P, projZ );
	float4 color = DX12FinishPixel( FinalOutput( float4( albedo, alpha ), factor, PIXELFOGTYPE, TONEMAP_SCALE_LINEAR ), fog );
	return PBR_Output( color, s, albedo, 0.0, 0.0, (PBRReceiverAttributes)0 );
}
#endif

#endif
