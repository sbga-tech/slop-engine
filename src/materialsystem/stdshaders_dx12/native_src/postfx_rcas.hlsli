// Display-space RCAS shared by the standalone pass and the final Terror grade.
#ifndef POSTFX_RCAS_HLSLI
#define POSTFX_RCAS_HLSLI

float3 PostRcasFilter( float3 b, float3 d, float3 e, float3 f, float3 h, float4 params )
{
	float norm = max( params.y, 1e-4 );
	b /= norm;
	d /= norm;
	e /= norm;
	f /= norm;
	h /= norm;
	const float3 luma = float3( 0.5, 1.0, 0.5 );
	float bL = dot( b, luma ), dL = dot( d, luma ), eL = dot( e, luma ), fL = dot( f, luma ), hL = dot( h, luma );
	float noise = 0.25 * ( bL + dL + fL + hL ) - eL;
	float ringMax = max( max( bL, dL ), max( fL, hL ) );
	float ringMin = min( min( bL, dL ), min( fL, hL ) );
	noise = saturate( abs( noise ) / max( ringMax - ringMin, 1e-4 ) );
	noise = 1.0 - 0.5 * noise;
	float3 minRing = min( min( b, d ), min( f, h ) );
	float3 maxRing = max( max( b, d ), max( f, h ) );
	float3 hitMin = min( minRing, e ) / max( 4.0 * maxRing, 1e-4 );
	float3 hitMax = ( 1.0 - max( maxRing, e ) ) / min( 4.0 * minRing - 4.0, -1e-4 );
	float3 lobeRGB = max( -hitMin, hitMax );
	float lobe = max( -0.1875, min( max( max( lobeRGB.r, lobeRGB.g ), lobeRGB.b ), 0.0 ) ) * exp2( -params.x );
	float3 result = ( lobe * ( b + d + h + f ) + e ) / ( 1.0 + 4.0 * lobe );
	return result * norm;
}

float3 PostDecode( float3 c )
{
	return lerp( c / 12.92, pow( ( c + 0.055 ) / 1.055, 2.4 ), step( 0.04045, c ) );
}

float3 PostEncode( float3 c )
{
	c = saturate( c );
	return lerp( 12.92 * c, 1.055 * pow( c, 1.0 / 2.4 ) - 0.055, step( 0.0031308, c ) );
}

float3 PostRcas( Texture2D<float4> source, SamplerState linearClamp, float2 uv, float4 params, bool encoded )
{
	float2 step = params.zw;
	float3 b = source.SampleLevel( linearClamp, uv + float2( 0, -step.y ), 0 ).rgb;
	float3 d = source.SampleLevel( linearClamp, uv + float2( -step.x, 0 ), 0 ).rgb;
	float3 e = source.SampleLevel( linearClamp, uv, 0 ).rgb;
	float3 f = source.SampleLevel( linearClamp, uv + float2( step.x, 0 ), 0 ).rgb;
	float3 h = source.SampleLevel( linearClamp, uv + float2( 0, step.y ), 0 ).rgb;
	[branch] if ( encoded )
		return PostRcasFilter( PostDecode( b ), PostDecode( d ), PostDecode( e ), PostDecode( f ), PostDecode( h ), params );
	return PostRcasFilter( b, d, e, f, h, params );
}

#endif
