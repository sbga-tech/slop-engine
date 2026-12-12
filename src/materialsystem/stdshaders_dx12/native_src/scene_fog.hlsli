// Fraction of the opaque pixel already replaced by material fog. Callers supply the
// native projected Z (not device Z) and the same range/height/radial constants.
#ifndef DX12_SCENE_FOG_HLSLI
#define DX12_SCENE_FOG_HLSLI

float SceneFog( float clipZ, float3 worldPos, float3 eye, bool vertexFog, int fogType,
    float4 rasterParams, float4 pixelParams )
{
	if ( vertexFog )
		return 1.0 - saturate( max( 1.0 - saturate( rasterParams.w ), ( rasterParams.y - clipZ ) * rasterParams.z ) );
	float factor = saturate( CalcPixelFogFactor( fogType, pixelParams, eye, worldPos, clipZ ) );
	return fogType == PIXEL_FOG_TYPE_HEIGHT ? factor : factor * factor;
}
#endif
