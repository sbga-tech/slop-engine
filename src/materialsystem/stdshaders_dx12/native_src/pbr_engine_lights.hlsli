// Draw-local lights of the ordinary (non-enhanced) route: the engine's per-draw cLightInfo (up to four; the fourth is
// packed into the .w channels). Enhanced receivers take all their lights from the ABI 7 records instead.
#ifndef PBR_ENGINE_LIGHTS_HLSLI
#define PBR_ENGINE_LIGHTS_HLSLI
#if !ENHANCED
float3 PBR_LightColor( int i )
{
	return i == 3 ? float3( cLightInfo[0].color.w, cLightInfo[0].pos.w, cLightInfo[1].color.w ) : cLightInfo[i].color.rgb;
}
float3 PBR_LightPosition( int i )
{
	return i == 3 ? float3( cLightInfo[1].pos.w, cLightInfo[2].color.w, cLightInfo[2].pos.w ) : cLightInfo[i].pos.xyz;
}
float3 PBR_LocalLights( PBRSurface s, float3 P, int count, float4 lightAtten, inout PBRSpecularSum specularSum )
{
	float3 result = 0.0;
	// A loop: unrolled, the four slots carry four copies of the Burley + GGX lobes for draws that mostly have none.
	[loop] for ( int i = 0; i < min( count, 4 ); ++i )
	{
		float3 toLight = PBR_LightPosition( i ) - P;
		float attenuation = i == 0 ? lightAtten.x : i == 1 ? lightAtten.y : i == 2 ? lightAtten.z : lightAtten.w;
		float3 specular;
		result += PBR_DirectSplit( s, normalize( toLight ), PBR_LightColor( i ) * attenuation, 1.0, true, specular );
		PBR_AddSpecular( specularSum, specular, length( toLight ) );
	}
	return result;
}
#endif
#endif
