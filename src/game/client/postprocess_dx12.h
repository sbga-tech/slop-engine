//========= Copyright Valve Corporation, All rights reserved. ============//
#ifndef POSTPROCESS_DX12_H
#define POSTPROCESS_DX12_H
#pragma once

class IMaterialSystem;
class IMaterialSystemHardwareConfig;
class IMatRenderContext;
class ITexture;

struct PostGradeDX12_t
{
	float contrast[4]; // center, edge, vignette start and end
	float finish[4]; // grain, phase, top vignette, enabled
	float controller[4]; // x: blurred vignette strength, w: particle mask valid
	float vomitColor1[4]; // RGB tint and refraction scale
	float vomitColor2[4];
	ITexture *pVomit;
	ITexture *pNoise;
	ITexture *pVignette;
};

struct PostSharpenDX12_t
{
	bool allowFusion = false; // A spatial grade needs the already sharpened texture.
	ITexture *pSource = nullptr;
	float params[4] = {}; // attenuation in stops, linear normalization scale, inverse size
};

bool PostProcessDX12_CanFuseGrade( int x, int y, int w, int h, float flBloomScale );
bool PostProcessDX12_HasDOFInput();
void PostProcessDX12_PrepareDOFInput( IMatRenderContext *ctx, ITexture *full, int x, int y, int w, int h, float nearZ, float farZ );

void PostProcessDX12_Init( IMaterialSystemHardwareConfig *pHardwareConfig );
// Main-thread initialization retains all post materials and primes their variable tokens before queued rendering.
void PostProcessDX12_CreateRenderTargets( IMaterialSystem *pMaterialSystem, IMaterialSystemHardwareConfig *pHardwareConfig );
void PostProcessDX12_Shutdown();
bool PostProcessDX12_Active();
bool PostProcessDX12_BodycamActive();
void PostProcessDX12_SubmitFrameConfig();
// True if the existing frame copy contains the grade input. A private SDR texture or
// fused sharpen is handed to the grade through pSharpenGrade instead.
bool PostProcessDX12_Render( IMatRenderContext *pRenderContext, int x, int y, int w, int h, float flBloomScale,
	bool bColorCorrection, float flHorizontalFov, float flAspectRatio, ITexture *pUpscaled,
	const PostGradeDX12_t *pGrade, ITexture *pFrameCopy, bool bExposureValid, bool bDirectGrade,
	PostSharpenDX12_t *pSharpenGrade );
int PostProcessDX12_Status();

#endif
