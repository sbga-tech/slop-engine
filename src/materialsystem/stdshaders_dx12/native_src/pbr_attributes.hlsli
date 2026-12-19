// Attribute targets of the opaque PBR pass: what the writers (pbr_world_ps51, pbr_model_ps51) store per pixel and the
// deferred pass and the SSR kernels read back. The writers know the material and the baked light, never a light:
// every light is shaded from these targets (L4D2_LIGHTING_REDESIGN.md 6.1).
//
//   slot  mask  target           format       content
//   0     0x01  scene colour     RGBA16F      unfogged pre-lit radiance: emission, baked irradiance, baked highlight
//   1     0x02  normal           RG16_UNORM   PBR_PackNormal( shading normal )
//   2     0x04  specular         RGBA8        F0.rgb, roughness
//   3     0x08  environment      R11G11B10F   prefiltered cube radiance * ENV_MAP_SCALE, no response
//   4     0x10  reflection mask  RGBA8        PBR_PackReflectionMask
//   5     0x20  receiver         RGBA16_UNORM PBR_PackReceiverAttributes; integers stored exactly (n / 65535)
//   6     0x40  unbound
//   7     0x80  albedo           RGBA8_SRGB   base colour, PBR_PackDiffuseShare
//
// PBR_RTV_MASK bit n is slot n. A writer that is lit forward inside the pass writes zero to slots 3, 4 and 5; a zero
// receiver word is a surface the deferred pass must not light.
#ifndef PBR_ATTRIBUTES_HLSLI
#define PBR_ATTRIBUTES_HLSLI
#include "pbr_oct.hlsli"

#define PBR_SLOT_COLOR 0
#define PBR_SLOT_NORMAL 1
#define PBR_SLOT_SPECULAR 2
#define PBR_SLOT_ENVIRONMENT 3
#define PBR_SLOT_REFLECTION_MASK 4
#define PBR_SLOT_RECEIVER 5
#define PBR_SLOT_ALBEDO 7

#define PBR_RTV_MASK_DEPTH_ONLY 0x00
#define PBR_RTV_MASK_FORWARD 0x01
#define PBR_RTV_MASK_ATTRIBUTES 0xbf

#define PBR_RECEIVER_DEFERRED 1u
#define PBR_RECEIVER_IS_MODEL 2u
#define PBR_RECEIVER_HALF_LAMBERT 4u
// The diffuse and specular gather shade the vertex normal ($nodiffusebumplighting); projected lights keep the
// shading normal.
#define PBR_RECEIVER_FLAT_DIFFUSE 8u
#define PBR_RECEIVER_SPOT_NO_LAMBERT 16u
// $nofog: fog transmission 1.
#define PBR_RECEIVER_NO_FOG 32u
// Legacy Phong envmap: the environment response is the reflection mask alone, without PBR_EnvBRDF.
#define PBR_RECEIVER_ENV_UNIT_RESPONSE 64u
// The material reflects its environment: SSR may replace the cube term.
#define PBR_RECEIVER_REFLECTIVE 128u

struct PBRReceiverAttributes
{
	float sunVisibility; // baked sun visibility at the pixel
	float sunDilated;    // the same, dilated by about one texel; never below sunVisibility
	float sunNms;        // normal-map self shadow toward the sun; 1 where the writer traces none
	float3 vertexNormal;
	uint flags;          // PBR_RECEIVER_*
	float back;          // PBRSurface::back of a model (white backlight tint): light from behind shows through
};

// x = sun visibility (8) | sun dilated (8); y = octahedral vertex normal (8 + 8); z = flags (8) | backlight (8);
// w = sun NMS (8) | 0. The dilated bound rounds up: it gates the sun (nonzero) and must not fall below the scalar
// it bounds.
float4 PBR_PackReceiverAttributes( PBRReceiverAttributes r )
{
	uint2 normal = uint2( PBR_PackNormal( r.vertexNormal ) * 255.0 + 0.5 );
	uint4 word;
	uint dilated = uint( ceil( saturate( r.sunDilated ) * 255.0 ) );
	word.x = uint( saturate( r.sunVisibility ) * 255.0 + 0.5 ) | ( dilated << 8u );
	word.y = normal.x | ( normal.y << 8u );
	word.z = r.flags | ( uint( saturate( r.back ) * 255.0 + 0.5 ) << 8u );
	word.w = uint( saturate( r.sunNms ) * 255.0 + 0.5 );
	return float4( word ) * ( 1.0 / 65535.0 );
}

PBRReceiverAttributes PBR_UnpackReceiverAttributes( float4 texel )
{
	uint4 word = uint4( texel * 65535.0 + 0.5 );
	PBRReceiverAttributes r;
	r.sunVisibility = float( word.x & 255u ) * ( 1.0 / 255.0 );
	r.sunDilated = max( float( word.x >> 8u ) * ( 1.0 / 255.0 ), r.sunVisibility );
	r.vertexNormal = PBR_UnpackNormal( float2( word.y & 255u, word.y >> 8u ) * ( 1.0 / 255.0 ) );
	r.flags = word.z & 255u;
	r.back = float( word.z >> 8u ) * ( 1.0 / 255.0 );
	r.sunNms = float( word.w & 255u ) * ( 1.0 / 255.0 );
	return r;
}

// Reflection mask: g_ReflectionTint * mask * ao * envFresnel, the factors of the environment response other than
// PBR_EnvBRDF. The environment term of a pixel is
//   environment * PBR_UnpackReflectionMask( mask ) * ( ENV_UNIT_RESPONSE ? 1 : PBR_EnvBRDF( F0, roughness, NdotV ) ).
static const float PBR_REFLECTION_MASK_RANGE = 4.0;

float4 PBR_PackReflectionMask( float3 mask )
{
	// A new receiver is fully visible until a forward layer blends over its lighting.
	return float4( saturate( mask * ( 1.0 / PBR_REFLECTION_MASK_RANGE ) ), 1.0 );
}

float3 PBR_UnpackReflectionMask( float4 texel )
{
	return texel.rgb * PBR_REFLECTION_MASK_RANGE;
}

// Albedo alpha: the diffuse share in codes 1..255. Code 0 is a pixel no PBR writer touched, so a pure metal keeps a
// nonzero validity for the bounce and Ray Reconstruction guides.
float PBR_PackDiffuseShare( float diffuseShare )
{
	return ( 1.0 + 254.0 * diffuseShare ) / 255.0;
}

float PBR_UnpackDiffuseShare( float albedoAlpha )
{
	return saturate( ( albedoAlpha * 255.0 - 1.0 ) / 254.0 );
}

#endif
