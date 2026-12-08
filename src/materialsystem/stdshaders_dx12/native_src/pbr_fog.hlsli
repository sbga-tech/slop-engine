// Fog of the deferred pass and of the SSR composite (L4D2_LIGHTING_REDESIGN.md 6.4 steps 6-7): the transmission the
// pass multiplies its radiance by and the colour the pixel's scene radiance is blended toward. Everything comes from
// the pass's fog constants (DX12PSEngine): a draw never carries its own fog state, so one computation serves the whole
// opaque pass.
//
// C0's answers (LightContracts/HLIGHT_V7_LAYOUT.md section 7, item 3):
//  - The fog type is uniform per view: PIXELFOGTYPE is scene state, set once before the opaque draws.
//  - Vertex (raster) fog replaces pixel fog for every draw when the scene fog is linear and r_pixelfog is 0. It is not
//    per-pixel state in the G-buffer; the deferred pass reproduces the writer's oFog factor from the reconstructed
//    view depth and the raster fog constants, which carry the same start/end/inverse-range/density the vertex shader's
//    RangeFog used.
//  - A material with $nofog carries PBR_RECEIVER_NO_FOG (transmission 1). A material that writes sRGB directly
//    ($linearwrite) would need a different fog colour and is routed forward (pbr_helper.cpp DeferredEligible).
#ifndef PBR_FOG_HLSLI
#define PBR_FOG_HLSLI
#include "common_ps_fxc.h"
#include "pbr_attributes.hlsli"

struct PBRFog
{
	float transmission; // fraction of the pixel's own radiance that survives
	float3 colour;      // the fog colour the rest is replaced with
};

// viewDepth is the native projected Z (dot( world - eye, view forward )), the value the writers pass to
// CalcPixelFogFactor as flProjPosZ. flags are the receiver flags.
PBRFog PBR_EvaluateFog( int fogType, float viewDepth, float3 eyePos, float3 worldPos, uint flags )
{
	PBRFog fog;
	[branch] if ( ( flags & PBR_RECEIVER_NO_FOG ) != 0u )
	{
		fog.transmission = 1.0;
		fog.colour = 0.0;
		return fog;
	}
	// Vertex (raster) fog: saturate( RangeFog( projPos ) ) with cFogParams == ( end * invRange, 1, 1 - density,
	// invRange ). DX12RasterFog then blends by that factor toward cRasterFogColor.
	[branch] if ( cRasterFogColor.w != 0.0 )
	{
		fog.transmission = saturate( max( 1.0 - cRasterFogParams.w, ( cRasterFogParams.y - viewDepth ) * cRasterFogParams.z ) );
		fog.colour = cRasterFogColor.rgb;
		return fog;
	}
	// Pixel fog: FinalOutput's BlendPixelFog for the pass's type, squared factor for the range types.
	const float factor = CalcPixelFogFactor( fogType, cPixelFogParams, eyePos, worldPos, viewDepth );
	if ( fogType == PIXEL_FOG_TYPE_RANGE || fogType == PIXEL_FOG_TYPE_RANGE_RADIAL )
	{
		const float clamped = saturate( factor );
		fog.transmission = 1.0 - clamped * clamped;
	}
	else if ( fogType == PIXEL_FOG_TYPE_HEIGHT )
		fog.transmission = 1.0 - saturate( factor );
	else
		fog.transmission = 1.0;
	fog.colour = cLinearFogColor.rgb;
	return fog;
}

#endif
