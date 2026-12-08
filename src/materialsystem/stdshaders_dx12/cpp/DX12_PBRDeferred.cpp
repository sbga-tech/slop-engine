// Deferred PBR lighting pass material: one fullscreen draw over the opaque G-buffer that shades the sun, the view's
// runtime light records and the projected lights, then fogs the pixel (native_src/pbr_deferred_ps51.fxc). The client
// draws it right after the main opaque pass with the stencil test on the pending-light bit.
#include "BaseVSShaderDX12.h"
#include "shaderapi/ishaderdynamicdx12.h"
#include "volumetric_vs51.inc"
#include "pbr_deferred_ps51.inc"
#include "tier0/memdbgon.h"

// Per-pixel runtime light counts for the gate's "lights per pixel": R candidates the tile/bin cull offered, G lights
// that produced a non-zero contribution, B chart comparisons taken. Each channel is count/255 in a 16-bit integer
// target that the client displays after tonemapping and post, so a screenshot reads the count directly and the
// decode is linear (255 means 255 or more).
static ConVar r_pbr_deferred_debug( "r_pbr_deferred_debug", "0", FCVAR_CHEAT,
    "DX12: draw the deferred pass's runtime light counts (R candidates, G shaded, B chart comparisons). Bypasses "
    "tonemapping and post: each screenshot channel value is the count itself (count/255 written to a raw display "
    "target, so 255 means 255 or more)" );
// The sampling split of section 9: time the pass with the chart sampling off, once each and once together.
static ConVar r_pbr_deferred_sun_shadows( "r_pbr_deferred_sun_shadows", "1", FCVAR_CHEAT,
    "DX12: sample the sun's shadow charts in the deferred pass (0 keeps the baked visibility cap)" );
static ConVar r_pbr_deferred_local_shadows( "r_pbr_deferred_local_shadows", "1", FCVAR_CHEAT,
    "DX12: sample the runtime lights' shadow charts in the deferred pass (0 leaves them unshadowed)" );

BEGIN_VS_SHADER( DX12_PBRDeferred, "Deferred PBR lighting pass" )
BEGIN_SHADER_PARAMS
SHADER_PARAM( NORMALS, SHADER_PARAM_TYPE_TEXTURE, "", "Octahedral G-buffer normals" )
SHADER_PARAM( SPECULAR, SHADER_PARAM_TYPE_TEXTURE, "", "F0 and roughness" )
SHADER_PARAM( ALBEDO, SHADER_PARAM_TYPE_TEXTURE, "", "Base colour and diffuse share" )
SHADER_PARAM( SCENEDEPTH, SHADER_PARAM_TYPE_TEXTURE, "", "Scene depth-stencil" )
SHADER_PARAM( ENVIRONMENT, SHADER_PARAM_TYPE_TEXTURE, "", "Prefiltered cube radiance times ENV_MAP_SCALE" )
SHADER_PARAM( REFLECTIONMASK, SHADER_PARAM_TYPE_TEXTURE, "", "Reflection mask" )
SHADER_PARAM( RECEIVER, SHADER_PARAM_TYPE_TEXTURE, "", "Receiver attributes" )
SHADER_PARAM( CLIPTORELATIVE, SHADER_PARAM_TYPE_MATRIX, "", "Jittered clip space to camera-relative world space" )
SHADER_PARAM( VIEWPORT, SHADER_PARAM_TYPE_VEC4, "", "Scene viewport" )
SHADER_PARAM( EYE, SHADER_PARAM_TYPE_VEC4, "", "Camera position the relative space is measured from" )
END_SHADER_PARAMS

SHADER_FALLBACK
{
	return nullptr;
}
SHADER_INIT {}

// PBRMaterialPS c28 receives the fog params (the native DX12PSEngine block is what the kernel reads).
static const int kDeferredFogRegister = 28;

SHADER_DRAW
{
	SHADOW_STATE
	{
		pShaderShadow->EnableDepthTest( false );
		pShaderShadow->EnableDepthWrites( false );
		pShaderShadow->EnableCulling( false );
		// Colour: dst.rgb = light + dst.rgb * T (src factor ONE, dst factor SRC_ALPHA). Alpha: ZERO, ONE leaves the
		// scene alpha untouched (the L4D2 water depth and soft-particle alpha). The direct specular target is cleared
		// by the client and receives its light unscaled (src factor ONE, empty dst).
		pShaderShadow->EnableBlending( true );
		pShaderShadow->BlendFunc( SHADER_BLEND_ONE, SHADER_BLEND_SRC_ALPHA );
		pShaderShadow->EnableBlendingSeparateAlpha( true );
		pShaderShadow->BlendFuncSeparateAlpha( SHADER_BLEND_ZERO, SHADER_BLEND_ONE );
		pShaderShadow->EnableAlphaWrites( true );
		pShaderShadow->EnableSRGBWrite( true );
		pShaderShadow->VertexShaderVertexFormat( VERTEX_POSITION, 1, nullptr, 0 );
		DECLARE_STATIC_VERTEX_SHADER( volumetric_vs51 );
		SET_STATIC_VERTEX_SHADER( volumetric_vs51 );
		DECLARE_STATIC_PIXEL_SHADER( pbr_deferred_ps51 );
		SET_STATIC_PIXEL_SHADER( pbr_deferred_ps51 );
		DefaultFog();
	}
	DYNAMIC_STATE
	{
		static auto *const api = GetShaderDynamicDX12( pShaderAPI );
		static ConVarRef r_shadowmap_filter_quality( "r_shadowmap_filter_quality" );
		static ConVarRef r_pbr_lean_lighting( "r_pbr_lean_lighting" );
		ITexture *depth = params[SCENEDEPTH]->GetTextureValue();
		api->BindPixelTexture( 0, 0, params[NORMALS]->GetTextureValue(), { 0, 1 } );
		api->BindPixelTexture( 1, 0, params[SPECULAR]->GetTextureValue(), { 0, 1 } );
		api->BindPixelTexture( 2, 0, params[ALBEDO]->GetTextureValue(), { 0, 1, DXGI_FORMAT_R8G8B8A8_UNORM_SRGB } );
		api->BindPixelTexture( 3, 0, depth, { 0, 1, DXGI_FORMAT_R24_UNORM_X8_TYPELESS } );
		api->BindPixelTexture( 4, 0, params[ENVIRONMENT]->GetTextureValue(), { 0, 1 } );
		api->BindPixelTexture( 5, 0, params[REFLECTIONMASK]->GetTextureValue(), { 0, 1 } );
		api->BindPixelTexture( 6, 0, params[RECEIVER]->GetTextureValue(), { 0, 1 } );
		// The kernel reads no material: its constants reuse PBRMaterialPS c6..c12 (pbr_deferred.hlsli).
		DX12SetPixelShaderConstant( 6, params[CLIPTORELATIVE]->GetMatrixValue().Base(), 4 );
		DX12SetPixelShaderConstant( 10, params[VIEWPORT]->GetVecValue() );
		DX12SetPixelShaderConstant( 11, params[EYE]->GetVecValue() );
		const float control[4] = { r_pbr_deferred_debug.GetBool() ? 1.0f : 0.0f,
			r_pbr_deferred_sun_shadows.GetBool() ? 0.0f : 1.0f,
			r_pbr_deferred_local_shadows.GetBool() ? 0.0f : 1.0f, 0.0f };
		DX12SetPixelShaderConstant( 12, control );
		// Commit the pass's fog constants for this draw: the pixel type is a dynamic combo, vertex/raster fog is
		// detected from cRasterFogColor.w (pbr_fog.hlsli).
		pShaderAPI->SetPixelShaderFogParams( kDeferredFogRegister );
		DECLARE_DYNAMIC_VERTEX_SHADER( volumetric_vs51 );
		SET_DYNAMIC_VERTEX_SHADER( volumetric_vs51 );
		DECLARE_DYNAMIC_PIXEL_SHADER( pbr_deferred_ps51 );
		SET_DYNAMIC_PIXEL_SHADER_COMBO( PIXELFOGTYPE, pShaderAPI->GetPixelFogCombo1( true ) );
		// 4: the compact variant, matching the G-buffer writers of the same frame (pbr_helper.cpp).
		SET_DYNAMIC_PIXEL_SHADER_COMBO( SHADOWQUALITY,
		    r_pbr_lean_lighting.GetBool() ? 4 : r_shadowmap_filter_quality.GetInt() );
		SET_DYNAMIC_PIXEL_SHADER( pbr_deferred_ps51 );
	}
	Draw();
}
END_SHADER
