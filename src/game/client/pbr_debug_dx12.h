//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: DX12 PBR G-buffer debug view (mat_pbr_showgbuffer).
//
//===========================================================================//
#ifndef PBR_DEBUG_DX12_H
#define PBR_DEBUG_DX12_H
#ifdef _WIN32
#pragma once
#endif

class IMaterialSystem;
class IMaterialSystemHardwareConfig;
class ITexture;

void PBRDebugDX12_Init( IMaterialSystemHardwareConfig *pHardwareConfig );
void PBRDebugDX12_CreateRenderTargets( IMaterialSystem *pMaterialSystem, IMaterialSystemHardwareConfig *pHardwareConfig );
void PBRDebugDX12_Shutdown();

// The channel selected by mat_pbr_showgbuffer (0 off, 1 normal, 2 F0, 3 roughness, 4 albedo).
int PBRDebugDX12_GBufferChannel();
void PBRDebugDX12_Dispatch( int channel );

// Raw window of the deferred pass's per-pixel light counts, sized to the scene view. The deferred pass writes its
// counts into it and the client displays it after every tonemapping and post pass, so the screenshot is the count.
ITexture *PBRDebugDX12_EnsureDeferredCounts( int width, int height );
void PBRDebugDX12_DispatchDeferredCounts( int x, int y, int width, int height );

#endif // PBR_DEBUG_DX12_H
