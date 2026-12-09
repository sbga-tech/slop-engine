//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: L4D mod render targets are specified by and accessable through this singleton
//
// $NoKeywords: $
//===========================================================================//
#include "cbase.h"
#include "terrorrendertargets.h"
#include "materialsystem/imaterialsystem.h"
#include "rendertexture.h"
#include "motionvectors_dx12.h"
#include "upscaler_dx12.h"
#include "gtao_dx12.h"
#include "pbr_debug_dx12.h"
#include "screenspace_dx12.h"
#include "scene_passes_dx12.h"
#include "postprocess_dx12.h"
#include "framegen_dx12.h"
#include "../../materialsystem/mod_impl/imatgpu_dx12.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------
// Purpose: InitClientRenderTargets, interface called by the engine at material system init in the engine
// Input  : pMaterialSystem - the interface to the material system from the engine (our singleton hasn't been set up yet)
//			pHardwareConfig - the user's hardware config, useful for conditional render targets setup
//-----------------------------------------------------------------------------
// The DX12 feature targets are registered only when the native material system is present.
static IMaterialSystem *s_pRestoreMaterialSystem = NULL;

static void RestoreComputeTargets( int /* nChangeFlags */ )
{
	// The material system has drained the queue and restored the physical framebuffer.
	// The literal motion tiles and compact bloom chains must be sized from that new extent.
	materials->ReEnableRenderTargetAllocation_IRealizeIfICallThisAllTexturesWillBeUnloadedAndLoadTimeWillSufferHorribly();
	materials->BeginRenderTargetAllocation();
	MotionVectorsDX12_ShutdownRenderTarget();
	MotionVectorsDX12_CreateRenderTarget( materials, g_pMaterialSystemHardwareConfig );
	GTAODX12_Shutdown();
	GTAODX12_Init( g_pMaterialSystemHardwareConfig );
	GTAODX12_CreateRenderTargets( materials, g_pMaterialSystemHardwareConfig );
	PostProcessDX12_Shutdown();
	PostProcessDX12_Init( g_pMaterialSystemHardwareConfig );
	PostProcessDX12_CreateRenderTargets( materials, g_pMaterialSystemHardwareConfig );
	materials->EndRenderTargetAllocation();
	materials->FinishRenderTargetAllocation();
}

void CTerrorRenderTargets::InitClientRenderTargets( IMaterialSystem* pMaterialSystem, IMaterialSystemHardwareConfig* pHardwareConfig )
{
	// The client render-target owner is the allocation owner: L4D2 creates every client target here, whatever the
	// engine's own phase is when this callback runs.
	pMaterialSystem->ReEnableRenderTargetAllocation_IRealizeIfICallThisAllTexturesWillBeUnloadedAndLoadTimeWillSufferHorribly();

	// Water effects. No camera texture needed.

	SetupClientRenderTargets( pMaterialSystem, pHardwareConfig, 1024, 0 );

	// DX12 feature targets and providers; each one stays inert without the native material system.
	MotionVectorsDX12_CreateRenderTarget( pMaterialSystem, pHardwareConfig );
	UpscalerDX12_Init( pMaterialSystem, pHardwareConfig );
	FrameGenDX12_Init( pHardwareConfig );
	GTAODX12_Init( pHardwareConfig );
	GTAODX12_CreateRenderTargets( pMaterialSystem, pHardwareConfig );
	PBRDebugDX12_Init( pHardwareConfig );
	PBRDebugDX12_CreateRenderTargets( pMaterialSystem, pHardwareConfig );
	ScreenSpaceDX12_Init( pMaterialSystem, pHardwareConfig );
	SceneDX12_Init( pMaterialSystem );
	PostProcessDX12_Init( pHardwareConfig );
	PostProcessDX12_CreateRenderTargets( pMaterialSystem, pHardwareConfig );
	// The DX12 providers allocate through the native override, which clears the material system's allocation flag.
	// The engine keeps creating its own targets (tablet, grass burn, zone projections) after this callback, so the
	// phase it opened must still be open when they do.
	if ( IMaterialSystemDX12 *pDX12 = static_cast<IMaterialSystemDX12 *>( pMaterialSystem->QueryInterface( MATERIALSYSTEM_DX12_INTERFACE_VERSION ) ) )
	{
		pDX12->OverrideRenderTargetAllocation( true );
		s_pRestoreMaterialSystem = pMaterialSystem;
		s_pRestoreMaterialSystem->AddRestoreFunc( RestoreComputeTargets );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Shutdown client render targets. This gets called during shutdown in the engine
// Input  :  - 
//-----------------------------------------------------------------------------
void CTerrorRenderTargets::ShutdownClientRenderTargets()
{
	// The engine shuts down the client interfaces before it calls this render-target owner.
	if ( s_pRestoreMaterialSystem )
	{
		s_pRestoreMaterialSystem->RemoveRestoreFunc( RestoreComputeTargets );
		s_pRestoreMaterialSystem = NULL;
	}
	PostProcessDX12_Shutdown();
	ScreenSpaceDX12_Shutdown();
	SceneDX12_Shutdown();
	PBRDebugDX12_Shutdown();
	GTAODX12_Shutdown();
	FrameGenDX12_Shutdown();
	UpscalerDX12_Shutdown();
	MotionVectorsDX12_ShutdownRenderTarget();

	// Water effects
	m_WaterReflectionTexture.Shutdown();
	m_WaterRefractionTexture.Shutdown();

	// NOTE: Do not chain! we don't want the camera render target
}


static CTerrorRenderTargets g_TerrorRenderTargets;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CTerrorRenderTargets, IClientRenderTargets, 
	CLIENTRENDERTARGETS_INTERFACE_VERSION, g_TerrorRenderTargets );
CTerrorRenderTargets* g_pTerrorRenderTargets = &g_TerrorRenderTargets;
