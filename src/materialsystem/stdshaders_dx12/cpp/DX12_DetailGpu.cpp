// Compute material for compacting visible detail cards before their scene passes.
#include "BaseVSShaderDX12.h"
#include "../shaderapidx12/ishadershadowdx12.h"
#include "shaderapi/ishaderdynamicdx12.h"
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
