// Client-owned attachments and state for the opaque and deferred sky passes.
#pragma once

class IMaterial;
class IMaterialSystem;
class IMatRenderContext;
class IMatRenderContextDX12;
class ITexture;

// Attachments of the opaque PBR G-buffer (native_src/pbr_outputs.hlsli, pbr_attributes.hlsli). Valid pixels carry
// stencil bit 0x80.
struct GBufferTargetsDX12
{
	ITexture *normal, *specular, *albedo;
	// Deferred lighting inputs: the environment radiance and reflection mask the writer sampled, and its receiver word.
	ITexture *environment, *reflectionMask, *receiver;
	// SSR reconstructs E and K from the environment and reflection word; it never reads the receiver texture.
	// directSpecular: the deferred pass's handover of its direct specular, light distance and fog transmission
	// (pbr_ssr_handover.hlsli), set only in frames that capture for SSR.
	ITexture *directSpecular;
};

void SceneDX12_Init( IMaterialSystem *system );
void SceneDX12_Shutdown();
IMatRenderContextDX12 *SceneDX12_Context( IMatRenderContext *context );
bool SceneDX12_DepthPrepassEnabled();

// Native fullscreen triangle in the current viewport. Materials supply clip-space positions.
void SceneDX12_DrawFullscreen( IMatRenderContext *context, IMaterial *material );
void SceneDX12_BeginSkybox( IMatRenderContext *context, IMatRenderContextDX12 *native );
void SceneDX12_EndSkybox( IMatRenderContext *context, IMatRenderContextDX12 *native );
void SceneDX12_ResetGBuffer();
void SceneDX12_ReleaseSSRTargets();
const GBufferTargetsDX12 &SceneDX12_GetGBufferTargets();
// Attaches the G-buffer to the scene pass and forces its validity stencil. deferred: eligible PBR materials draw their
// G-buffer writer and leave their realtime light to the deferred pass. clearAlbedo: a consumer reads the albedo's
// validity alpha outside the valid stencil (bounce, ray reconstruction).
bool SceneDX12_BeginGBuffer( IMatRenderContext *context, IMatRenderContextDX12 *native,
    bool ssr, bool deferred, bool clearAlbedo, bool viewModel = false );
// Consume the pending opaque pixels before world overlays, retaining the SSR visibility blend.
void SceneDX12_BeginForwardDecals( IMatRenderContext *context, IMatRenderContextDX12 *native );
void SceneDX12_EndGBuffer( IMatRenderContext *context, IMatRenderContextDX12 *native );
// deferred: the forced stencil also carries the pending-light bit of a deferred pass.
void SceneDX12_SetGBufferStencil( IMatRenderContextDX12 *native, bool enable, bool valid, bool deferred = false );
// Passes only the G-buffer pixels the deferred lighting draw has not lit yet, and marks them lit.
void SceneDX12_TakePendingLightStencil( IMatRenderContextDX12 *native, bool enable );
