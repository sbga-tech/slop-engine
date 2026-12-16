// Compute material for compacting visible detail cards before their scene passes.
#include "BaseVSShaderDX12.h"
#include "../shaderapidx12/ishadershadowdx12.h"
#include "shaderapi/ishaderdynamicdx12.h"
#include "shaderapi/ishaderapi.h"
#include "pbr_helper.h"
#include "detail_pbr_vs51.inc"
#include "motion_object_ps51.inc"
#include "tier0/memdbgon.h"

BEGIN_VS_SHADER( DX12_DetailCull, "Cull detail sprite pages" )
BEGIN_SHADER_PARAMS
SHADER_PARAM( CULLPLANE0, SHADER_PARAM_TYPE_VEC4, "", "Inward-facing plane" )
SHADER_PARAM( CULLPLANE1, SHADER_PARAM_TYPE_VEC4, "", "Inward-facing plane" )
SHADER_PARAM( CULLPLANE2, SHADER_PARAM_TYPE_VEC4, "", "Inward-facing plane" )
SHADER_PARAM( CULLPLANE3, SHADER_PARAM_TYPE_VEC4, "", "Inward-facing plane" )
SHADER_PARAM( CULLPLANE4, SHADER_PARAM_TYPE_VEC4, "", "Inward-facing plane" )
SHADER_PARAM( CULLPLANE5, SHADER_PARAM_TYPE_VEC4, "", "Inward-facing plane" )
SHADER_PARAM( CULLEYE, SHADER_PARAM_TYPE_VEC4, "", "View origin" )
SHADER_PARAM( CULLFADE, SHADER_PARAM_TYPE_VEC4, "", "Squared fade start and falloff" )
SHADER_PARAM( CULLCOUNTS, SHADER_PARAM_TYPE_VEC4, "", "Source count and indirect argument offset" )
END_SHADER_PARAMS

SHADER_FALLBACK
{
	return nullptr;
}
SHADER_INIT {}
SHADER_DRAW
{
	SHADOW_STATE
	{
		GetShaderShadowDX12( pShaderShadow )->SetComputeShader( "detail_cull_cs51" );
	}
	DYNAMIC_STATE
	{
		static auto *const api = GetShaderDynamicDX12( pShaderAPI );
		float rows[9][4];
		for ( int i = 0; i < 9; ++i )
			params[CULLPLANE0 + i]->GetVecValue( rows[i], 4 );
		api->SetComputeShaderIndex( 0 );
		api->BindComputeSceneBuffer( 0, MakeStringToken( "DetailPages" ) );
		api->BindComputeSceneBuffer( 1, MakeStringToken( "DetailSources" ) );
		api->BindComputeSceneBuffer( 2, MakeStringToken( "DetailClones" ) );
		api->BindComputeSceneBufferUAV( 0, MakeStringToken( "DetailVisible" ) );
		api->BindComputeSceneBufferUAV( 1, MakeStringToken( "DetailArgs" ) );
		api->SetComputeShaderConstants( rows, sizeof( rows ) );
	}
	Draw();
}
END_SHADER

BEGIN_VS_SHADER( DX12_DetailScatter, "Project detail clones onto matching ground" )
BEGIN_SHADER_PARAMS
SHADER_PARAM( GRID, SHADER_PARAM_TYPE_VEC4, "", "Ground grid origin and dimensions" )
SHADER_PARAM( SETTINGS, SHADER_PARAM_TYPE_VEC4, "", "Clone count and layers per source" )
END_SHADER_PARAMS

SHADER_FALLBACK
{
	return nullptr;
}
SHADER_INIT {}
SHADER_DRAW
{
	SHADOW_STATE
	{
		GetShaderShadowDX12( pShaderShadow )->SetComputeShader( "detail_scatter_cs51" );
	}
	DYNAMIC_STATE
	{
		static auto *const api = GetShaderDynamicDX12( pShaderAPI );
		float rows[2][4];
		params[GRID]->GetVecValue( rows[0], 4 );
		params[SETTINGS]->GetVecValue( rows[1], 4 );
		api->SetComputeShaderIndex( 0 );
		api->BindComputeSceneBuffer( 0, MakeStringToken( "DetailSources" ) );
		api->BindComputeSceneBuffer( 1, MakeStringToken( "DetailTris" ) );
		api->BindComputeSceneBuffer( 2, MakeStringToken( "DetailCells" ) );
		api->BindComputeSceneBuffer( 3, MakeStringToken( "DetailCellTris" ) );
		api->BindComputeSceneBufferUAV( 0, MakeStringToken( "DetailClones" ) );
		api->SetComputeShaderConstants( rows, sizeof( rows ) );
	}
	Draw();
}
END_SHADER

BEGIN_VS_SHADER( DX12_DetailPush, "Integrate the moving grass interaction field" )
BEGIN_SHADER_PARAMS
SHADER_PARAM( PREVIOUS, SHADER_PARAM_TYPE_TEXTURE, "", "Previous bend and velocity" )
SHADER_PARAM( OUTPUT, SHADER_PARAM_TYPE_TEXTURE, "", "Current bend and velocity" )
SHADER_PARAM( WINDOW, SHADER_PARAM_TYPE_VEC4, "", "Window origin, timestep and actor count" )
SHADER_PARAM( HISTORY, SHADER_PARAM_TYPE_VEC4, "", "History shift, validity and clear" )
END_SHADER_PARAMS

SHADER_FALLBACK
{
	return nullptr;
}
SHADER_INIT {}
SHADER_DRAW
{
	SHADOW_STATE
	{
		GetShaderShadowDX12( pShaderShadow )->SetComputeShader( "detail_push_cs51" );
	}
	DYNAMIC_STATE
	{
		static auto *const api = GetShaderDynamicDX12( pShaderAPI );
		float rows[2][4];
		params[WINDOW]->GetVecValue( rows[0], 4 );
		params[HISTORY]->GetVecValue( rows[1], 4 );
		api->SetComputeShaderIndex( 0 );
		api->BindComputeSceneBuffer( 0, MakeStringToken( "DetailPushers" ) );
		api->BindComputeTexture( 1, false, params[PREVIOUS]->GetTextureValue(), { 0, 1 } );
		api->BindComputeTexture( 0, true, params[OUTPUT]->GetTextureValue() );
		api->SetComputeShaderConstants( rows, sizeof( rows ) );
	}
	Draw();
}
END_SHADER

BEGIN_VS_SHADER( DX12_DetailMotion, "Detail card motion on existing scene coverage" )
BEGIN_SHADER_PARAMS
DETAIL_CARD_PARAMS
SHADER_PARAM( PREVIOUSPUSH, SHADER_PARAM_TYPE_VEC4, "", "Previous push window" )
SHADER_PARAM( PREVIOUSFIELD, SHADER_PARAM_TYPE_TEXTURE, "", "Previous displacement field" )
SHADER_PARAM( PREVIOUSCLIP, SHADER_PARAM_TYPE_MATRIX, "", "Previous view projection" )
END_SHADER_PARAMS

SHADER_FALLBACK
{
	return nullptr;
}
SHADER_INIT {}
SHADER_DRAW
{
	SHADOW_STATE
	{
		pShaderShadow->VertexShaderVertexFormat( VERTEX_POSITION, 0, nullptr, 0 );
		pShaderShadow->EnableDepthWrites( false );
		pShaderShadow->DepthFunc( SHADER_DEPTHFUNC_EQUAL );
		pShaderShadow->EnableCulling( false );
		pShaderShadow->EnableAlphaTest( false );
		DECLARE_STATIC_VERTEX_SHADER( detail_pbr_vs51 );
		SET_STATIC_VERTEX_SHADER_COMBO( PASS, 2 );
		SET_STATIC_VERTEX_SHADER( detail_pbr_vs51 );
		DECLARE_STATIC_PIXEL_SHADER( motion_object_ps51 );
		SET_STATIC_PIXEL_SHADER( motion_object_ps51 );
	}
	DYNAMIC_STATE
	{
		BindDetailCardVS( this, pShaderAPI, params, { DETAILEYE, DETAILFADE, DETAILMOTION, DETAILPUSH, DETAILPUSHTEXTURE } );
		DX12SetVertexShaderConstant( VERTEX_SHADER_SHADER_SPECIFIC_CONST_5, params[PREVIOUSPUSH]->GetVecValue() );
		DX12SetVertexShaderConstant( VERTEX_SHADER_SHADER_SPECIFIC_CONST_6, params[PREVIOUSCLIP]->GetMatrixValue().Base(), 4 );
		if ( params[PREVIOUSPUSH]->GetVecValue()[3] != 0 )
			static_cast<IShaderAPI *>( pShaderAPI )->BindVertexTexture( SHADER_VERTEXTEXTURE_SAMPLER1, GetShaderAPITextureBindHandle( PREVIOUSFIELD, -1 ) );
		DECLARE_DYNAMIC_VERTEX_SHADER( detail_pbr_vs51 );
		SET_DYNAMIC_VERTEX_SHADER_COMBO( DOWATERFOG, 0 );
		SET_DYNAMIC_VERTEX_SHADER( detail_pbr_vs51 );
		DECLARE_DYNAMIC_PIXEL_SHADER( motion_object_ps51 );
		SET_DYNAMIC_PIXEL_SHADER( motion_object_ps51 );
	}
	Draw();
}
END_SHADER
