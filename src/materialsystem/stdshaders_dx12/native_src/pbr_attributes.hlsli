// Attribute targets of the opaque PBR pass: what the writers (pbr_world_ps51, pbr_model_ps51) store per pixel and the
// deferred pass and the SSR kernels read back. The writers know the material and the baked light, never a light:
// every light is shaded from these targets (L4D2_LIGHTING_REDESIGN.md 6.1).
//
//   slot  mask  target           format       content
//   0     0x01  scene colour     RGBA16F      unfogged pre-lit radiance: emission, baked irradiance, baked highlight
//   1     0x02  normal           RG16_UNORM   PBR_PackNormal( shading normal )
//   2     0x04  specular         RGBA8        F0.rgb, roughness
//   3     0x08  environment      R11G11B10F   prefiltered cube radiance * ENV_MAP_SCALE, no response
//   4     0x10  reflection mask  RGBA8        reflection, material flags, overlay visibility
//   5     0x20  receiver         RGBA8        oct8 vertex normal and sun/backlight data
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

struct PBRReceiverAttributes
{
	float sunVisibility; // baked sun visibility at the pixel
	float sunDilated;    // the same, dilated by about one texel; never below sunVisibility
	float sunNms;        // normal-map self shadow toward the sun; 1 where the writer traces none
	float3 vertexNormal;
	uint flags;          // PBR_RECEIVER_*
	float back;          // PBRSurface::back of a model (white backlight tint): light from behind shows through
};

// Slot 4 is self-contained for SSR. Alpha must remain independently blendable by forward layers.
// The top nibble of blue holds valid, unit response, model, and half-Lambert (model) / flat diffuse (world).
// Neutral masks retain the original byte value and carry world NMS in green. Tinted masks use RGB666
// with a square-root transfer to preserve dark tints. Pack the flags after quantizing, never through sRGB.
static const uint PBR_MASK_VALID = 128u;
static const uint PBR_MASK_UNIT = 64u;
static const uint PBR_MASK_MODEL = 32u;
static const uint PBR_MASK_LOBE = 16u;
static const uint PBR_MASK_TINT = 8u;
static const uint PBR_MASK_WORLD_NMS = 4u;
static const float PBR_REFLECTION_MASK_RANGE = 4.0;

void PBR_PackReceiverAttributes( PBRReceiverAttributes r, float3 mask, out float4 receiver, out float4 reflection )
{
	const bool model = ( r.flags & PBR_RECEIVER_IS_MODEL ) != 0u;
	const uint lobe = model ? PBR_RECEIVER_HALF_LAMBERT : PBR_RECEIVER_FLAT_DIFFUSE;
	uint flags = PBR_MASK_VALID | ( r.flags & PBR_RECEIVER_ENV_UNIT_RESPONSE ) |
		( model ? PBR_MASK_MODEL : 0u ) | ( ( r.flags & lobe ) ? PBR_MASK_LOBE : 0u );
	float3 m = saturate( mask / PBR_REFLECTION_MASK_RANGE );
	// Let the RTV quantize ordinary values directly. Only the conservative upper bound rounds up.
	float2 data = model ? float2( r.back, r.sunNms ) :
		float2( r.sunVisibility, ceil( saturate( r.sunDilated ) * 255.0 ) / 255.0 );
	float2 payload = float2( m.x, model ? 0.0 : r.sunNms );
	[branch] if ( any( m.yz != m.xx ) )
	{
		uint3 tint = uint3( sqrt( m ) * 63.0 + 0.5 );
		payload = float2( tint.r | ( ( tint.b & 3u ) << 6u ), tint.g | ( ( tint.b & 12u ) << 4u ) ) / 255.0;
		flags |= PBR_MASK_TINT | ( tint.b >> 4u );
		// Only a coloured world reflection with active self-shadow needs three values in two bytes.
		// Round dilation up so a nonzero sun bound never turns into a shadow rejection.
		[flatten] if ( !model && r.sunNms < 254.5 / 255.0 )
		{
			flags |= PBR_MASK_WORLD_NMS;
			uint2 sun = uint2( saturate( r.sunVisibility ) * 31.0 + 0.5, ceil( saturate( r.sunDilated ) * 31.0 ) );
			uint self = uint( saturate( r.sunNms ) * 63.0 + 0.5 );
			data = float2( sun | ( uint2( self & 7u, self >> 3u ) << 5u ) ) / 255.0;
		}
	}
	receiver = float4( PBR_PackNormal( r.vertexNormal ), data );
	reflection = float4( payload, float( flags ) / 255.0, 1.0 );
}

uint3 PBR_ReflectionBytes( float4 texel )
{
	return uint3( texel.rgb * 255.0 + 0.5 );
}

bool PBR_HasReflection( uint3 word )
{
	// All forward writers export zero RGB. Green is NMS, not colour, in the neutral layout.
	return ( word.z & PBR_MASK_TINT ) ? ( word.x | word.y | ( word.z & 3u ) ) != 0u : word.x != 0u;
}

float3 PBR_UnpackReflectionMask( uint3 word )
{
	if ( !( word.z & PBR_MASK_TINT ) )
		return float( word.x ) * ( PBR_REFLECTION_MASK_RANGE / 255.0 );
	uint blue = ( word.x >> 6u ) | ( ( word.y >> 6u ) << 2u ) | ( ( word.z & 3u ) << 4u );
	float3 tint = float3( word.xy & 63u, blue ) / 63.0;
	return tint * tint * PBR_REFLECTION_MASK_RANGE;
}

PBRReceiverAttributes PBR_UnpackReceiverAttributes( float4 texel, uint3 word )
{
	PBRReceiverAttributes r;
	const bool model = ( word.z & PBR_MASK_MODEL ) != 0u;
	const uint lobe = model ? PBR_RECEIVER_HALF_LAMBERT : PBR_RECEIVER_FLAT_DIFFUSE;
	r.flags = PBR_RECEIVER_DEFERRED | ( word.z & PBR_MASK_UNIT ) | ( model ? PBR_RECEIVER_IS_MODEL : 0u ) |
		( ( word.z & PBR_MASK_LOBE ) ? lobe : 0u );
	r.vertexNormal = PBR_UnpackNormal( texel.xy );
	r.back = model ? texel.z : 0.0;
	r.sunVisibility = model ? 1.0 : texel.z;
	r.sunDilated = model ? 1.0 : texel.w;
	r.sunNms = model ? texel.w : ( ( word.z & PBR_MASK_TINT ) ? 1.0 : float( word.y ) / 255.0 );
	if ( word.z & PBR_MASK_WORLD_NMS )
	{
		uint2 data = uint2( texel.zw * 255.0 + 0.5 );
		r.sunVisibility = float( data.x & 31u ) / 31.0;
		r.sunDilated = float( data.y & 31u ) / 31.0;
		r.sunNms = float( ( data.x >> 5u ) | ( ( data.y >> 5u ) << 3u ) ) / 63.0;
	}
	return r;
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
