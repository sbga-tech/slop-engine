// Owns native sky admission/restoration and the opaque PBR guide attachments.
#include "cbase.h"
#include "scene_passes_dx12.h"
#include "screenspace_dx12.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/imesh.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "../../materialsystem/mod_impl/imatgpu_dx12.h"
#include "tier0/strict_warnings.h"
#include "tier0/memdbgon.h"

namespace
{
constexpr uint8 kSkyStencil = 0x40;
constexpr uint8 kValidGBufferStencil = 0x80;
// Set with the validity bit by the G-buffer writers of a deferred pass, cleared by the deferred lighting draw: every
// pixel is lit once however many times the pass is flushed.
constexpr uint8 kPendingLightStencil = 0x20;
constexpr uint32 kGuideFlags = RenderTargetDescDX12::MatchSceneSamples | RenderTargetDescDX12::ClearAlphaZero;

ConVar r_depth_prepass( "r_depth_prepass", "1", FCVAR_ARCHIVE,
	"Draw opaque scene depth first", true, 0, true, 1 );

// Owned by the client render producer; the context queues leased textures and draw material values.
IMaterialSystemDX12 *s_pSceneSystem;
IMaterial *s_pSkyDepth[2];
CTextureReference s_Normal, s_Specular, s_Albedo, s_Environment, s_ReflectionMask, s_Receiver;
// One packed 64-bit record per lit pixel, only while SSR captures.
CTextureReference s_DirectSpecular;
GBufferTargetsDX12 s_Guides;
// The attachments of the open G-buffer pass, by RTV slot.
ITexture *s_Slots[8];

ITexture *CreateGuideTarget( const char *name, ImageFormat format, uint32 flags = 0, bool deferred = false )
{
	return s_pSceneSystem->CreateRenderTarget( { name, 1, 1, RT_SIZE_FULL_FRAME_BUFFER, format,
		MATERIAL_RT_DEPTH_NONE, TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT | TEXTUREFLAGS_POINTSAMPLE,
		deferred ? CREATERENDERTARGETFLAGS_TEMP : 0u, kGuideFlags | flags } );
}

bool EnsureSSRTargets()
{
	if ( s_DirectSpecular.IsValid() )
		return true;

	const MaterialLock_t lock = materials->Lock();
	s_pSceneSystem->OverrideRenderTargetAllocation( true );
	s_DirectSpecular.Init( CreateGuideTarget( "_rt_PbrSsrSpecular", IMAGE_FORMAT_RGBA16161616, 0, true ) );
	s_pSceneSystem->OverrideRenderTargetAllocation( false );
	materials->Unlock( lock );
	return s_DirectSpecular.IsValid();
}

void DrawSkyDepth( IMatRenderContext *context, IMatRenderContextDX12 *native, bool restore )
{
	StencilStateDX12 stencil;
	stencil.enable = true;
	stencil.reference = stencil.testMask = stencil.writeMask = kSkyStencil;
	stencil.comparison = restore ? StencilCompareDX12::Equal : StencilCompareDX12::Always;
	stencil.depthFail = restore ? StencilOpDX12::Keep : StencilOpDX12::Zero;
	stencil.pass = restore ? StencilOpDX12::Zero : StencilOpDX12::Replace;
	native->OverrideStencil( &stencil );

	// The admission sweep touches all depth samples, including the region outside a scaled viewport.
	const auto &scene = native->GetSceneTargets();
	context->PushRenderTargetAndViewport( nullptr, 0, 0, scene.width, scene.height );
	SceneDX12_DrawFullscreen( context, s_pSkyDepth[restore] );
	context->PopRenderTargetAndViewport();
}
}

static void FlushDeferredLighting();

void SceneDX12_Init( IMaterialSystem *system )
{
	s_pSceneSystem = static_cast<IMaterialSystemDX12 *>( system->QueryInterface( MATERIALSYSTEM_DX12_INTERFACE_VERSION ) );
	if ( !s_pSceneSystem )
		return;
	for ( int i = 0; i < ARRAYSIZE( s_pSkyDepth ); ++i )
	{
		KeyValues *definition = new KeyValues( "SkyDepthDX12" );
		definition->SetInt( "$restore", i );
		s_pSkyDepth[i] = system->CreateMaterial( i ? "dx12/sky_restore" : "dx12/sky_admit", definition );
	}
	s_Normal.Init( CreateGuideTarget( "_rt_PbrNormal", IMAGE_FORMAT_RG1616 ) );
	s_Specular.Init( CreateGuideTarget( "_rt_PbrSpecular", IMAGE_FORMAT_RGBA8888 ) );
	s_Albedo.Init( CreateGuideTarget( "_rt_PbrAlbedo", IMAGE_FORMAT_RGBA8888, RenderTargetDescDX12::SRGBWrite, true ) );
	// Deferred lighting is single-sample only. Keep these targets unbacked for guide-only views and MSAA.
	s_Environment.Init( CreateGuideTarget( "_rt_PbrEnvironment", IMAGE_FORMAT_R11G11B10F, 0, true ) );
	s_ReflectionMask.Init( CreateGuideTarget( "_rt_PbrReflectionMask", IMAGE_FORMAT_RGBA8888, 0, true ) );
	s_Receiver.Init( CreateGuideTarget( "_rt_PbrReceiver", IMAGE_FORMAT_RGBA8888, 0, true ) );
	s_pSceneSystem->SetDeferredLightingFlush( FlushDeferredLighting );
}

void SceneDX12_Shutdown()
{
	for ( IMaterial *&material : s_pSkyDepth )
	{
		if ( material )
			material->DecrementReferenceCount();
		material = nullptr;
	}
	s_Normal.Shutdown();
	s_Specular.Shutdown();
	s_Albedo.Shutdown();
	s_Environment.Shutdown();
	s_ReflectionMask.Shutdown();
	s_Receiver.Shutdown();
	SceneDX12_ReleaseSSRTargets();
	s_Guides = {};
	if ( s_pSceneSystem )
		s_pSceneSystem->SetDeferredLightingFlush( nullptr );
	s_pSceneSystem = nullptr;
}

IMatRenderContextDX12 *SceneDX12_Context( IMatRenderContext *context )
{
	return s_pSceneSystem ? s_pSceneSystem->QueryRenderContext( context, MATRENDERCONTEXT_DX12_INTERFACE_VERSION ) : nullptr;
}

bool SceneDX12_DepthPrepassEnabled()
{
	return r_depth_prepass.GetBool();
}

void SceneDX12_DrawFullscreen( IMatRenderContext *context, IMaterial *material )
{
	context->Bind( material );
	IMesh *mesh = context->GetDynamicMesh( false );
	CMeshBuilder builder;
	builder.Begin( mesh, MATERIAL_TRIANGLES, 1 );
	builder.Position3f( -1, 1, 0 );
	builder.AdvanceVertex();
	builder.Position3f( 3, 1, 0 );
	builder.AdvanceVertex();
	builder.Position3f( -1, -3, 0 );
	builder.AdvanceVertex();
	builder.End( false, true );
}

void SceneDX12_BeginSkybox( IMatRenderContext *context, IMatRenderContextDX12 *native )
{
	DrawSkyDepth( context, native, false );
	StencilStateDX12 stencil;
	stencil.enable = true;
	stencil.comparison = StencilCompareDX12::Equal;
	stencil.reference = stencil.testMask = kSkyStencil;
	stencil.writeMask = 0;
	native->OverrideStencil( &stencil );
}

void SceneDX12_EndSkybox( IMatRenderContext *context, IMatRenderContextDX12 *native )
{
	DrawSkyDepth( context, native, true );
	native->OverrideStencil( nullptr );
}

void SceneDX12_ResetGBuffer()
{
	s_Guides = {};
}

void SceneDX12_ReleaseSSRTargets()
{
	s_Guides.directSpecular = nullptr;
	s_DirectSpecular.Shutdown( true );
}

const GBufferTargetsDX12 &SceneDX12_GetGBufferTargets()
{
	return s_Guides;
}

void SceneDX12_SetGBufferStencil( IMatRenderContextDX12 *native, bool enable, bool valid, bool deferred )
{
	StencilStateDX12 stencil;
	stencil.enable = enable;
	stencil.testMask = stencil.writeMask = deferred ? kValidGBufferStencil | kPendingLightStencil : kValidGBufferStencil;
	stencil.reference = valid ? stencil.writeMask : 0;
	stencil.pass = StencilOpDX12::Replace;
	native->OverrideStencil( enable ? &stencil : nullptr );
}

void SceneDX12_TakePendingLightStencil( IMatRenderContextDX12 *native, bool enable )
{
	StencilStateDX12 stencil;
	stencil.enable = enable;
	stencil.comparison = StencilCompareDX12::Equal;
	stencil.reference = stencil.testMask = stencil.writeMask = kPendingLightStencil;
	stencil.pass = StencilOpDX12::Zero;
	native->OverrideStencil( enable ? &stencil : nullptr );
}

// A material can require an early flush in the middle of opaque drawing. World
// decals, in contrast, form a forward-only tail: nothing after them needs lighting.
static void LightPending( IMatRenderContext *context, IMatRenderContextDX12 *native, bool forwardDecals )
{
	auto pass = native->GetPassState();
	const uint8 count = pass.gbufferTargetCount;
	for ( int i = 1; i < count; ++i )
		context->SetRenderTargetEx( i, nullptr );
	pass.gbufferTargetCount = 0;
	pass.deferredLighting = false;
	native->SetPassState( pass );
	ScreenSpaceDX12_DrawDeferredLighting( context );
	for ( int i = 1; i < count; ++i )
		context->SetRenderTargetEx( i, s_Slots[i] );
	if ( forwardDecals )
		pass.pass = RenderPassDX12::ForwardDecals;
	pass.deferredLighting = !forwardDecals;
	pass.gbufferTargetCount = count;
	native->SetPassState( pass );
	SceneDX12_SetGBufferStencil( native, true, true, !forwardDecals );
}

static void FlushDeferredLighting()
{
	CMatRenderContextPtr context( materials );
	LightPending( context, SceneDX12_Context( context ), false );
}

void SceneDX12_BeginForwardDecals( IMatRenderContext *context, IMatRenderContextDX12 *native )
{
	LightPending( context, native, true );
}

bool SceneDX12_BeginGBuffer( IMatRenderContext *context, IMatRenderContextDX12 *native,
    bool ssr, bool deferred, bool clearAlbedo, bool viewModel )
{
	ssr = ssr && deferred && EnsureSSRTargets();
	if ( !viewModel )
		SceneDX12_ResetGBuffer();
	if ( !s_Normal.IsValid() || !s_Specular.IsValid() || !s_Albedo.IsValid() ||
		( deferred && ( !s_Environment.IsValid() || !s_ReflectionMask.IsValid() || !s_Receiver.IsValid() ) ) )
		return false;

	// Forward-only views attach just the three guides. The depth writer owns the validity stencil.
	ITexture **slots = s_Slots;
	memset( s_Slots, 0, sizeof( s_Slots ) );
	s_Guides.normal = slots[1] = s_Normal;
	s_Guides.specular = slots[2] = s_Specular;
	if ( deferred )
	{
		s_Guides.environment = slots[3] = s_Environment;
		s_Guides.reflectionMask = slots[4] = s_ReflectionMask;
		s_Guides.receiver = slots[5] = s_Receiver;
		if ( ssr )
			s_Guides.directSpecular = s_DirectSpecular;
	}
	s_Guides.albedo = slots[7] = s_Albedo;

	// The pending stencil guards lighting; SSR checks the reflection word after the stencil is consumed.
	// Neither pass needs the vertex normal and sun payload cleared.
	ITexture *clear[2];
	int clearCount = 0;
	if ( ssr )
		clear[clearCount++] = s_ReflectionMask;
	if ( clearAlbedo )
		clear[clearCount++] = s_Albedo;
	if ( clearCount )
	{
		context->PushRenderTargetAndViewport( clear[0] );
		for ( int i = 1; i < clearCount; ++i )
			context->SetRenderTargetEx( i, clear[i] );
		context->ClearColor4ub( 0, 0, 0, 0 );
		context->ClearBuffers( true, false, false );
		context->PopRenderTargetAndViewport();
	}
	for ( int i = 1; i < ARRAYSIZE( s_Slots ); ++i )
		context->SetRenderTargetEx( i, slots[i] );
	auto pass = native->GetPassState();
	pass.gbufferTargetCount = ARRAYSIZE( s_Slots );
	pass.deferredLighting = deferred;
	native->SetPassState( pass );
	SceneDX12_SetGBufferStencil( native, true, true, deferred );
	return true;
}

void SceneDX12_EndGBuffer( IMatRenderContext *context, IMatRenderContextDX12 *native )
{
	auto pass = native->GetPassState();
	for ( int i = 1; i < pass.gbufferTargetCount; ++i )
		context->SetRenderTargetEx( i, nullptr );
	pass.gbufferTargetCount = 0;
	if ( pass.pass == RenderPassDX12::ForwardDecals )
		pass.pass = RenderPassDX12::Color;
	pass.deferredLighting = false;
	native->SetPassState( pass );
	SceneDX12_SetGBufferStencil( native, false, false );
}
