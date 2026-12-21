// What pbr_deferred_ps51 hands the SSR kernels per pixel: its direct specular S, that specular's light distance D and
// the fogged environment replacement share T. Adaptive SSR fades S and T independently; zero skips the receiver.
// S and D are nonnegative: keep the half exponent and nine mantissa bits.
// Each UNORM16 lane carries one rounded 14-bit code plus two bits of the original 8-bit transmission.
#ifndef PBR_SSR_HANDOVER_HLSLI
#define PBR_SSR_HANDOVER_HLSLI

static const float PBR_HANDOVER_MAX = 65504.0; // largest finite half float

float4 PBR_PackSsrHandover( float3 specular, float lightDistance, float transmission )
{
	const uint4 halfBits = f32tof16( clamp( float4( specular, lightDistance ), 0.0, PBR_HANDOVER_MAX ) );
	const uint4 values = min( ( halfBits + 1u ) >> 1u, 0x3dffu );
	const uint t = uint( saturate( transmission ) * 255.0 + 0.5 );
	return float4( values | ( ( ( t >> uint4( 0, 2, 4, 6 ) ) & 3u ) << 14u ) ) / 65535.0;
}

void PBR_UnpackSsrHandover( float4 texel, out float3 specular, out float lightDistance, out float transmission )
{
	const uint4 word = uint4( texel * 65535.0 + 0.5 );
	const uint4 high = word >> 14u;
	const float4 values = f16tof32( ( word & 0x3fffu ) << 1u );
	specular = values.rgb;
	lightDistance = values.w;
	transmission = float( high.x | ( high.y << 2u ) | ( high.z << 4u ) | ( high.w << 6u ) ) / 255.0;
}

#endif
