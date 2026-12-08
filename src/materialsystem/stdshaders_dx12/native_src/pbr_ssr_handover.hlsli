// What pbr_deferred_ps51 hands the SSR kernels per pixel: its direct specular S, that specular's light distance D and
// the pixel's fog transmission T, in the rgb of one RGBA32F target the client clears.
// The pass's blend adds rgb to the destination and keeps alpha (dst.rgb = src.rgb + dst.rgb * T, alpha ZERO/ONE), so
// only rgb arrives, as src + 0. Each channel is an integer below 2^24, which that sum and a 32-bit float keep exactly:
// the low 16 bits are the half-float code of one channel of S, the high 8 bits T (r) and D's half-float code (g, b).
#ifndef PBR_SSR_HANDOVER_HLSLI
#define PBR_SSR_HANDOVER_HLSLI

static const float PBR_HANDOVER_MAX = 65504.0; // largest finite half float

float3 PBR_PackSsrHandover( float3 specular, float lightDistance, float transmission )
{
	const uint3 s = f32tof16( min( specular, PBR_HANDOVER_MAX ) );
	const uint d = f32tof16( min( lightDistance, PBR_HANDOVER_MAX ) );
	const uint t = uint( saturate( transmission ) * 255.0 + 0.5 );
	return float3( s | ( uint3( t, d >> 8u, d & 255u ) << 16u ) );
}

void PBR_UnpackSsrHandover( float3 texel, out float3 specular, out float lightDistance, out float transmission )
{
	const uint3 word = uint3( texel );
	const uint3 high = word >> 16u;
	specular = f16tof32( word & 65535u );
	lightDistance = f16tof32( ( high.y << 8u ) | high.z );
	transmission = float( high.x ) * ( 1.0 / 255.0 );
}

#endif
