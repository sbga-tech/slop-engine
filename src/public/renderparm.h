//===== Copyright © 1996-2007, Valve Corporation, All rights reserved. ======//
//
// Purpose: defines constants to use for the materialsystem and shaderapi
// SetxxxRenderingParameter functions
//
// $NoKeywords: $
//
//===========================================================================//

#ifndef RENDERPARM_H
#define RENDERPARM_H

#ifndef _WIN32
#pragma once
#endif

enum RenderParamInt_t
{
	INT_RENDERPARM_ENABLE_FIXED_LIGHTING = 0,
	INT_RENDERPARM_MORPH_ACCUMULATOR_X_OFFSET,
	INT_RENDERPARM_MORPH_ACCUMULATOR_Y_OFFSET,
	INT_RENDERPARM_MORPH_ACCUMULATOR_SUBRECT_WIDTH,
	INT_RENDERPARM_MORPH_ACCUMULATOR_SUBRECT_HEIGHT,
	INT_RENDERPARM_MORPH_ACCUMULATOR_4TUPLE_COUNT,

	INT_RENDERPARM_MORPH_WEIGHT_X_OFFSET,
	INT_RENDERPARM_MORPH_WEIGHT_Y_OFFSET,
	INT_RENDERPARM_MORPH_WEIGHT_SUBRECT_WIDTH,
	INT_RENDERPARM_MORPH_WEIGHT_SUBRECT_HEIGHT,

	INT_RENDERPARM_WRITE_DEPTH_TO_DESTALPHA,

	INT_RENDERPARM_BACK_BUFFER_INDEX,

	INT_RENDERPARM_PORTAL_RECURSION_DEPTH,

	// L4D2 water fog is written straight to the destination alpha (the SDK slot, at 12, was taken by portal
	// recursion by 2019).
	INT_RENDERPARM_L4D2_WRITE_WATER_FOG_TO_DESTALPHA = 13,
	// Distortion mode read by warp.cpp; the SDK kept it in the vector enum, where its value collided with
	// INT_RENDERPARM_MORPH_WEIGHT_SUBRECT_HEIGHT.
	INT_RENDERPARM_DISTORTION_TYPE = 14,

	// DX12 temporal upscaler (native AA or a reduced render size, see FLOAT_RENDERPARM_DX12_UPSCALE_RENDER_*); other backends store and ignore these values.
	INT_RENDERPARM_DX12_UPSCALE_MODE = 17, // 0 off, 1 auto, 2 DLSS/DLAA, 3 FSR, 4 XeSS, 5 SMAA T2x, 7 DLSS-RR.
	INT_RENDERPARM_DX12_UPSCALE_DISPATCH, // bit 0 run, bit 1 reset.
	INT_RENDERPARM_DX12_UPSCALE_STATUS,   // backend-owned: 0 off/unevaluated, 1|(kind<<8) active (DLSS 1, FSR 2, XeSS 3, SMAA T2x 4, RR 5),
	                                      // -1 no provider, -2 feature creation failed, -3 MSAA, -4 wrong target/owner,
	                                      // -5 no motion resolve this frame, -6 provider replay error.
	// DLSS-NR layers chained after the temporal AA dispatch (layer N+1 is fed layer N's output).
	INT_RENDERPARM_DX12_NR_CONFIG,        // DX12_NR_CONFIG_* bit fields; 0 layers disables NR.
	INT_RENDERPARM_DX12_NR_STATUS,        // backend-owned: 0 off, N > 0 layers active, -1 unavailable, -2 creation failed,
	                                      // -3 no temporal AA dispatch this frame, -6 replay error.

	// DX12 frame generation, the per-frame part that must stay ordered with the draw stream (shaderapidx12 only; other
	// backends store and ignore). Settings, status and latency markers go through IShaderAPIDX12 (shaderapi/ishaderapidx12.h).
	INT_RENDERPARM_DX12_FRAMEGEN_VIEW,      // 1: this RenderView is the eligible main view (sent before its first 3D draw);
	                                        // a frame without it presents in pass-through, the provider stays selected.
	INT_RENDERPARM_DX12_FRAMEGEN_DISPATCH,  // bit 0 run, bit 1 reset; sent once per main view after the last post-processing pass, before the HUD.
	INT_RENDERPARM_DX12_FRAMEGEN_FRAME,     // client frame id (28 bits, the one the latency markers use) for the frame being rendered; queued before DISPATCH.
	// Backend-written (shaderapidx12 only): current recording frame epoch.
	INT_RENDERPARM_DX12_FRAME_EPOCH = 26,
	MAX_INT_RENDER_PARMS = 29,

	// DX12-only commands through IShaderAPI, not stored render context parameters.
	INT_RENDERPARM_DX12_UPSCALE_CAPS = MAX_INT_RENDER_PARMS,
	INT_RENDERPARM_DX12_UPSCALE_PROBE
};

enum DX12UpscalerCaps_t
{
	DX12_UPSCALE_CAP_DLSS = 1 << 0,
	DX12_UPSCALE_CAP_FSR = 1 << 1,
	DX12_UPSCALE_CAP_XESS = 1 << 2,
	DX12_UPSCALE_CAP_NR = 1 << 3,
	DX12_UPSCALE_CAP_READY = 1 << 4,
	DX12_UPSCALE_CAP_NR_CHECKED = 1 << 5,
	DX12_UPSCALE_CAP_RR = 1 << 6,
	DX12_UPSCALE_CAP_AUTO_XESS = 1 << 7
};

enum { DX12_UPSCALE_STATUS_RR = 1 | ( 5 << 8 ) };

// for INT_RENDERPARM_BACK_BUFFER_INDEX
#define BACK_BUFFER_INDEX_DEFAULT	0
#define BACK_BUFFER_INDEX_HDR		1
#define DX12_UPSCALE_DISPATCH_RUN   1
#define DX12_UPSCALE_DISPATCH_INPUTS 8
#define DX12_FRAMEGEN_DISPATCH_RUN   1
#define DX12_FRAMEGEN_DISPATCH_RESET 2

// The DX12 float block follows 2019's FLOAT_RENDERPARM_DEST_ALPHA_DEPTH_SCALE and FLOAT_RENDERPARM_SPECULAR_POWER.
enum RenderParamFloat_t
{
	FLOAT_RENDERPARM_DEST_ALPHA_DEPTH_SCALE = 0,
	FLOAT_RENDERPARM_SPECULAR_POWER,
	// DX12 native-AA upscaler camera (main CViewSetup, submitted before the dispatch); <= 0 derives from the projection.
	FLOAT_RENDERPARM_DX12_UPSCALE_FOV_Y,	// vertical field of view, radians
	FLOAT_RENDERPARM_DX12_UPSCALE_NEAR,
	FLOAT_RENDERPARM_DX12_UPSCALE_FAR,
	// DLSS-NR model tuning (read when each layer's feature is created; a change rebuilds the chain).
	FLOAT_RENDERPARM_DX12_NR_INTENSITY,
	FLOAT_RENDERPARM_DX12_NR_LOCAL_STRUCTURE,
	FLOAT_RENDERPARM_DX12_NR_LOCAL_TONE,
	FLOAT_RENDERPARM_DX12_NR_SKIN_STRUCTURE,	// -1 follows local structure
	// DX12 temporal upscaler input: the main 3D view's render size in pixels, at the top-left of the scene targets
	// (submitted before every dispatch). <= 0 or >= the scene size is native-resolution AA.
	FLOAT_RENDERPARM_DX12_UPSCALE_RENDER_WIDTH = 13,
	FLOAT_RENDERPARM_DX12_UPSCALE_RENDER_HEIGHT,
	// Material sampler mip bias requested for the current temporal-AA view. The shader API applies it only to
	// eligible mipmapped material textures, and only after a provider has been selected.
	FLOAT_RENDERPARM_DX12_UPSCALE_LOD_BIAS,
	// Frame-stable shader clock published by the L4D2 client at FRAME_RENDER_START (tree sway, water, engine post).
	// It follows the DX12 slots so neither backend reinterprets the other's values.
	FLOAT_RENDERPARM_L4D2_CURRENT_TIME = FLOAT_RENDERPARM_DX12_UPSCALE_LOD_BIAS + 2,
	// L4D2's 2D skybox fog lerp (fogparams_t::m_fl2DSkyboxFogFactor); L4D2 kept it at float slot 0, which is 2019's
	// FLOAT_RENDERPARM_DEST_ALPHA_DEPTH_SCALE. The DX12 sky shaders keep 2019's unfogged sky for now.
	FLOAT_RENDERPARM_L4D2_2D_SKYBOX_FOG_FACTOR,

	MAX_FLOAT_RENDER_PARMS = 20
};

enum UpscalerDX12NrAvailability_t
{
	DX12_NR_READY,
	DX12_NR_NEEDS_TEMPORAL_AA
};

// NR consumes the temporal provider's output. The client aligns scaled guides before evaluation.
inline UpscalerDX12NrAvailability_t DX12NrInputAvailability( bool bTemporalProvider )
{
	if ( !bTemporalProvider )
		return DX12_NR_NEEDS_TEMPORAL_AA;
	return DX12_NR_READY;
}

// INT_RENDERPARM_DX12_NR_CONFIG bit fields.
#define DX12_NR_MAX_LAYERS                8
#define DX12_NR_CONFIG_LAYERS_SHIFT       0	// 4 bits, 0..DX12_NR_MAX_LAYERS
#define DX12_NR_CONFIG_PRESET_SHIFT       4	// 4 bits, 0 default, 1..3 model presets
#define DX12_NR_CONFIG_STYLE_SHIFT        8	// 2 bits, 0 standard, 1 natural, 2 cinematic
#define DX12_NR_CONFIG_AUTO_MASK          (1 << 17)
#define DX12_NR_CONFIG_UI_CORRECTION      (1 << 18)

enum RenderParamTexture_t
{
	TEXTURE_RENDERPARM_AMBIENT_OCCLUSION = 0,
	TEXTURE_RENDERPARM_FOW = 1,

	MAX_TEXTURE_RENDER_PARMS = 2
};

enum RenderParamVector_t
{
	VECTOR_RENDERPARM_GLOBAL_LIGHT_DIRECTION = 0,
	VECTOR_RENDERPARM_GLOBAL_FOW_MINS,
	VECTOR_RENDERPARM_GLOBAL_FOW_MAXS,
	VECTOR_RENDERPARM_WIND_DIRECTION,

	VECTOR_RENDERPARM_L4D2_WATER_FOG_RANGE = 11, // start, end, unused
	// Published every frame by the DX12 post stack (postprocess_dx12.cpp) for materials whose colours are authored
	// for the display rather than the scene: x = the tone curve's peak relative to paper white (0 while the scene
	// is presented without that curve), y = the exposure bias in EV applied before it, z = world paper-white nits
	// over UI paper-white nits while HDR output is active (1 in SDR); 8-bit readback divides by x * z.
	VECTOR_RENDERPARM_DX12_DISPLAY_TRANSFORM = 12,
	// Read-only on DX12: the studio lighting origin shared by all surfaces of this draw.
	VECTOR_RENDERPARM_DX12_MODEL_LIGHTING_ORIGIN = 13,
	VECTOR_RENDERPARM_DX12_UPSCALE_JITTER = 14, // Main raster offset in render pixels, Y down.

	MAX_VECTOR_RENDER_PARMS  = 20
};

// ENABLE_FIXED_LIGHTING modes:
#define ENABLE_FIXED_LIGHTING_NONE 0
#define ENABLE_FIXED_LIGHTING_BASICLIGHT 1
#define ENABLE_FIXED_LIGHTING_OUTPUTMRTS_FOR_DEFERRED_LIGHTING 2
#define ENABLE_FIXED_LIGHTING_OUTPUTNORMAL_AND_DEPTH 3



#endif // RENDERPARM_H
