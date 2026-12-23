#include "BaseVSShaderDX12.h"
#include "shadow_depth_resample_ps51.inc"
#include "shadow_depth_restore_ps51.inc"
#include "shadow_depth_restore_vs51.inc"
#include "shadow_history_ps51.inc"
#include "shadow_sky_depth_vs51.inc"
#include "tier0/memdbgon.h"

BEGIN_VS_SHADER_FLAGS( ShadowDepthRestore, "Copy a depth rectangle", SHADER_NOT_EDITABLE )
	BEGIN_SHADER_PARAMS
		SHADER_PARAM( SRCDEPTH, SHADER_PARAM_TYPE_TEXTURE, "", "Source depth page" )
		SHADER_PARAM( TEXELOFFSET, SHADER_PARAM_TYPE_VEC4, "[0 0 0 0]", "Source minus destination texel origin" )
		SHADER_PARAM( WRAP, SHADER_PARAM_TYPE_VEC4, "[0 0 0 0]", "Exclusive chart end XY and ring side" )
	END_SHADER_PARAMS

	SHADER_FALLBACK { return nullptr; }
	SHADER_INIT_PARAMS() {}
	SHADER_INIT {}

	SHADER_DRAW
	{
		SHADOW_STATE
		{
			// There are no RTVs. Keep the PS, which writes SV_Depth.
			pShaderShadow->EnableDepthWrites( true );
			pShaderShadow->DepthFunc( SHADER_DEPTHFUNC_ALWAYS );
			pShaderShadow->EnableCulling( false );
			pShaderShadow->EnableTexture( SHADER_SAMPLER0, true );
			pShaderShadow->VertexShaderVertexFormat( VERTEX_POSITION, 0, nullptr, 0 );
			DECLARE_STATIC_VERTEX_SHADER( shadow_depth_restore_vs51 );
			SET_STATIC_VERTEX_SHADER( shadow_depth_restore_vs51 );
			DECLARE_STATIC_PIXEL_SHADER( shadow_depth_restore_ps51 );
			SET_STATIC_PIXEL_SHADER( shadow_depth_restore_ps51 );
		}
		DYNAMIC_STATE
		{
			BindTexture( SHADER_SAMPLER0, SRCDEPTH );
			float constants[8];
			params[TEXELOFFSET]->GetVecValue( constants, 4 );
			params[WRAP]->GetVecValue( constants + 4, 4 );
			DECLARE_DYNAMIC_VERTEX_SHADER( shadow_depth_restore_vs51 );
			SET_DYNAMIC_VERTEX_SHADER( shadow_depth_restore_vs51 );
			DECLARE_DYNAMIC_PIXEL_SHADER( shadow_depth_restore_ps51 );
			SET_DYNAMIC_PIXEL_SHADER( shadow_depth_restore_ps51 );
			DX12SetPixelShaderConstant( 0, constants, 2 );
		}
		Draw();
	}
END_SHADER

BEGIN_VS_SHADER_FLAGS( ShadowDepthResample, "Fill a sun chart from a coarser one of the same depth range", SHADER_NOT_EDITABLE )
	BEGIN_SHADER_PARAMS
		SHADER_PARAM( SRCDEPTH, SHADER_PARAM_TYPE_TEXTURE, "", "Source depth atlas" )
		SHADER_PARAM( SOURCETEXEL, SHADER_PARAM_TYPE_VEC4, "[1 1 0 0]", "Source texels per texel, source of the origin" )
		SHADER_PARAM( SOURCERECT, SHADER_PARAM_TYPE_VEC4, "[0 0 0 0]", "First and last texel of the source chart" )
		SHADER_PARAM( BIAS, SHADER_PARAM_TYPE_VEC4, "[0 0 0 0]", "Mirror constant and slope depth bias" )
	END_SHADER_PARAMS

	SHADER_FALLBACK { return nullptr; }
	SHADER_INIT_PARAMS() {}
	SHADER_INIT {}

	SHADER_DRAW
	{
		SHADOW_STATE
		{
			// There are no RTVs. Keep the PS, which writes SV_Depth.
			pShaderShadow->EnableDepthWrites( true );
			pShaderShadow->DepthFunc( SHADER_DEPTHFUNC_ALWAYS );
			pShaderShadow->EnableCulling( false );
			pShaderShadow->EnableTexture( SHADER_SAMPLER0, true );
			pShaderShadow->VertexShaderVertexFormat( VERTEX_POSITION, 0, nullptr, 0 );
			DECLARE_STATIC_VERTEX_SHADER( shadow_depth_restore_vs51 );
			SET_STATIC_VERTEX_SHADER( shadow_depth_restore_vs51 );
			DECLARE_STATIC_PIXEL_SHADER( shadow_depth_resample_ps51 );
			SET_STATIC_PIXEL_SHADER( shadow_depth_resample_ps51 );
		}
		DYNAMIC_STATE
		{
			BindTexture( SHADER_SAMPLER0, SRCDEPTH );
			float constants[12];
			params[SOURCETEXEL]->GetVecValue( constants, 4 );
			params[SOURCERECT]->GetVecValue( constants + 4, 4 );
			params[BIAS]->GetVecValue( constants + 8, 4 );
			DECLARE_DYNAMIC_VERTEX_SHADER( shadow_depth_restore_vs51 );
			SET_DYNAMIC_VERTEX_SHADER( shadow_depth_restore_vs51 );
			DECLARE_DYNAMIC_PIXEL_SHADER( shadow_depth_resample_ps51 );
			SET_DYNAMIC_PIXEL_SHADER( shadow_depth_resample_ps51 );
			DX12SetPixelShaderConstant( 0, constants, 3 );
		}
		Draw();
	}
END_SHADER

BEGIN_VS_SHADER_FLAGS( ShadowHistory, "Accumulate static local shadow coverage", SHADER_NOT_EDITABLE )
	BEGIN_SHADER_PARAMS
		SHADER_PARAM( CLEANDEPTH, SHADER_PARAM_TYPE_TEXTURE, "", "Jittered static depth" )
		SHADER_PARAM( HISTORY, SHADER_PARAM_TYPE_TEXTURE, "", "Previous static layers" )
		SHADER_PARAM( CHART, SHADER_PARAM_TYPE_VEC4, "", "Atlas origin, previous sample count and depth separation" )
	END_SHADER_PARAMS

	SHADER_FALLBACK { return nullptr; }
	SHADER_INIT_PARAMS() {}
	SHADER_INIT {}

	SHADER_DRAW
	{
		SHADOW_STATE
		{
			pShaderShadow->EnableDepthTest( false );
			pShaderShadow->EnableDepthWrites( false );
			pShaderShadow->EnableAlphaWrites( true );
			pShaderShadow->EnableCulling( false );
			pShaderShadow->EnableTexture( SHADER_SAMPLER0, true );
			pShaderShadow->EnableTexture( SHADER_SAMPLER1, true );
			pShaderShadow->VertexShaderVertexFormat( VERTEX_POSITION, 0, nullptr, 0 );
			DECLARE_STATIC_VERTEX_SHADER( shadow_depth_restore_vs51 );
			SET_STATIC_VERTEX_SHADER( shadow_depth_restore_vs51 );
			DECLARE_STATIC_PIXEL_SHADER( shadow_history_ps51 );
			SET_STATIC_PIXEL_SHADER( shadow_history_ps51 );
		}
		DYNAMIC_STATE
		{
			BindTexture( SHADER_SAMPLER0, CLEANDEPTH );
			BindTexture( SHADER_SAMPLER1, HISTORY );
			DECLARE_DYNAMIC_VERTEX_SHADER( shadow_depth_restore_vs51 );
			SET_DYNAMIC_VERTEX_SHADER( shadow_depth_restore_vs51 );
			DECLARE_DYNAMIC_PIXEL_SHADER( shadow_history_ps51 );
			SET_DYNAMIC_PIXEL_SHADER( shadow_history_ps51 );
			DX12SetPixelShaderConstant( 0, params[CHART]->GetVecValue(), 1 );
		}
		Draw();
	}
END_SHADER

BEGIN_VS_SHADER_FLAGS( ShadowSkyDepth, "Rasterize the sky entry nearest the ground", SHADER_NOT_EDITABLE )
	BEGIN_SHADER_PARAMS
	END_SHADER_PARAMS

	SHADER_FALLBACK { return nullptr; }
	SHADER_INIT_PARAMS() {}
	SHADER_INIT {}

	SHADER_DRAW
	{
		SHADOW_STATE
		{
			pShaderShadow->EnableDepthWrites( true );
			pShaderShadow->DepthFunc( SHADER_DEPTHFUNC_FARTHER );
			pShaderShadow->EnableColorWrites( false );
			pShaderShadow->EnableAlphaWrites( false );
			pShaderShadow->EnableCulling( false );
			int texcoordSize = 1;
			pShaderShadow->VertexShaderVertexFormat( VERTEX_POSITION, 1, &texcoordSize, 0 );
			DECLARE_STATIC_VERTEX_SHADER( shadow_sky_depth_vs51 );
			SET_STATIC_VERTEX_SHADER( shadow_sky_depth_vs51 );
		}
		DYNAMIC_STATE
		{
			DECLARE_DYNAMIC_VERTEX_SHADER( shadow_sky_depth_vs51 );
			SET_DYNAMIC_VERTEX_SHADER( shadow_sky_depth_vs51 );
		}
		Draw();
	}
END_SHADER
