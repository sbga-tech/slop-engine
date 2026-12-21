//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: CBaseShader, the shared base all stdshader implementations derive from.
//
//===========================================================================//

#include "shaderlib/BaseShader.h"
#include "shaderlib/ShaderDLL.h"
#include "tier0/dbg.h"
#include "shaderDLL_Global.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/itexture.h"
#include "materialsystem/materialsystem_config.h"
#include "materialsystem/ishadersystem_declarations.h"
#include "shaderapi/ishaderdynamicdx12.h"
#include "shaderlib/cshader.h"
#include "mathlib/vmatrix.h"
#include "tier1/strtools.h"
#include "convar.h"
#include "tier0/vprof.h"

// NOTE: This must be the last include file in a .cpp file!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------
// Modulation bits. Slot in the material system's snapshot variant array is the bit mask.
//-----------------------------------------------------------------------------
enum
{
	MODULATION_COLOR = 0x01,
	MODULATION_ALPHA = 0x02,
	MODULATION_FLASHLIGHT = 0x04,
	MODULATION_BAKED_LIGHTING = 0x08,
	MODULATION_EDITOR = 0x10,
};


//-----------------------------------------------------------------------------
// Globals
//-----------------------------------------------------------------------------
// Read by the combo macros in shaderlib/cshader.h; off unless a debugger sets it.
bool g_shaderConfigDumpEnable = false;

const char *CBaseShader::s_pTextureGroupName = NULL;
IMaterialVar **CBaseShader::s_ppParams = NULL;
IShaderShadow *CBaseShader::s_pShaderShadow;
IShaderDynamicAPI *CBaseShader::s_pShaderAPI;
IShaderInit *CBaseShader::s_pShaderInit;
int CBaseShader::s_nModulationFlags;
CMeshBuilder *CBaseShader::s_pMeshBuilder;


//-----------------------------------------------------------------------------
// constructor
//-----------------------------------------------------------------------------
CBaseShader::CBaseShader()
{
	GetShaderDLL()->InsertShader( this );
}


//-----------------------------------------------------------------------------
// Shader parameter info
//-----------------------------------------------------------------------------
// Look in BaseShader.h for the enumeration for these.
// Update there if you update here.
static ShaderParamInfo_t s_StandardParams[NUM_SHADER_MATERIAL_VARS] =
{
	{ "$flags",				"flags",			SHADER_PARAM_TYPE_INTEGER,	"0", SHADER_PARAM_NOT_EDITABLE },
	{ "$flags_defined",		"flags_defined",	SHADER_PARAM_TYPE_INTEGER,	"0", SHADER_PARAM_NOT_EDITABLE },
	{ "$flags2",  			"flags2",			SHADER_PARAM_TYPE_INTEGER,	"0", SHADER_PARAM_NOT_EDITABLE },
	{ "$flags_defined2",	"flags2_defined",	SHADER_PARAM_TYPE_INTEGER,	"0", SHADER_PARAM_NOT_EDITABLE },
	{ "$color",		 		"color",			SHADER_PARAM_TYPE_COLOR,	"[1 1 1]", 0 },
	{ "$alpha",	   			"alpha",			SHADER_PARAM_TYPE_FLOAT,	"1.0", 0 },
	{ "$basetexture",  		"Base Texture with lighting built in", SHADER_PARAM_TYPE_TEXTURE, "shadertest/BaseTexture", 0 },
	{ "$frame",	  			"Animation Frame",	SHADER_PARAM_TYPE_INTEGER,	"0", 0 },
	{ "$basetexturetransform", "Base Texture Texcoord Transform",SHADER_PARAM_TYPE_MATRIX,	"center .5 .5 scale 1 1 rotate 0 translate 0 0", 0 },
	{ "$flashlighttexture",  		"flashlight spotlight shape texture", SHADER_PARAM_TYPE_TEXTURE, "effects/flashlight001", SHADER_PARAM_NOT_EDITABLE },
	{ "$flashlighttextureframe",	"Animation Frame for $flashlight",	SHADER_PARAM_TYPE_INTEGER, "0", SHADER_PARAM_NOT_EDITABLE },
	{ "$color2",		 		"color2",			SHADER_PARAM_TYPE_COLOR,	"[1 1 1]", 0 },
	{ "$srgbtint",		 		"tint value to be applied when running on new-style srgb parts",			SHADER_PARAM_TYPE_COLOR,	"[1 1 1]", 0 },
};


//-----------------------------------------------------------------------------
// Gets the standard shader parameters
//-----------------------------------------------------------------------------
int CBaseShader::GetNumParams( ) const
{
	return NUM_SHADER_MATERIAL_VARS;
}

char const *CBaseShader::GetParamName( int nParamIndex ) const
{
	Assert( nParamIndex >= 0 && nParamIndex < NUM_SHADER_MATERIAL_VARS );
	return s_StandardParams[nParamIndex].m_pName;
}

char const *CBaseShader::GetParamHelp( int nParamIndex ) const
{
	Assert( nParamIndex >= 0 && nParamIndex < NUM_SHADER_MATERIAL_VARS );
	return s_StandardParams[nParamIndex].m_pHelp;
}

ShaderParamType_t CBaseShader::GetParamType( int nParamIndex ) const
{
	Assert( nParamIndex >= 0 && nParamIndex < NUM_SHADER_MATERIAL_VARS );
	return s_StandardParams[nParamIndex].m_Type;
}

char const *CBaseShader::GetParamDefault( int nParamIndex ) const
{
	Assert( nParamIndex >= 0 && nParamIndex < NUM_SHADER_MATERIAL_VARS );
	return s_StandardParams[nParamIndex].m_pDefaultValue;
}

int CBaseShader::GetParamFlags( int nParamIndex ) const
{
	Assert( nParamIndex >= 0 && nParamIndex < NUM_SHADER_MATERIAL_VARS );
	return s_StandardParams[nParamIndex].m_nFlags;
}


//-----------------------------------------------------------------------------
// Necessary to snag ahold of some important data for the helper methods
//-----------------------------------------------------------------------------
void CBaseShader::InitShaderParams( IMaterialVar** ppParams, const char *pMaterialName )
{
	// Re-entrancy check
	Assert( !s_ppParams );

	s_ppParams = ppParams;

	OnInitShaderParams( ppParams, pMaterialName );

	s_ppParams = NULL;
}

void CBaseShader::InitShaderInstance( IMaterialVar** ppParams, IShaderInit *pShaderInit, const char *pMaterialName, const char *pTextureGroupName )
{
	// Re-entrancy check
	Assert( !s_ppParams );

	s_ppParams = ppParams;
	s_pShaderInit = pShaderInit;
	s_pTextureGroupName = pTextureGroupName;

	OnInitShaderInstance( ppParams, pShaderInit, pMaterialName );

	s_pTextureGroupName = NULL;
	s_ppParams = NULL;
	s_pShaderInit = NULL;
}

void CBaseShader::DrawElements( IMaterialVar **ppParams, int nModulationFlags,
	IShaderShadow* pShaderShadow, IShaderDynamicAPI* pShaderAPI, VertexCompressionType_t vertexCompression, CBasePerMaterialContextData **pContextDataPtr )
{
	VPROF( "CBaseShader::DrawElements" );
	// Re-entrancy check
	Assert( !s_ppParams );

	s_ppParams = ppParams;
	s_pShaderAPI = pShaderAPI;
	s_pShaderShadow = pShaderShadow;
	s_nModulationFlags = nModulationFlags;

	if ( IsSnapshotting() )
	{
		// Set up the shadow state
		SetInitialShadowState( );
	}

	OnDrawElements( ppParams, pShaderShadow, pShaderAPI, vertexCompression, pContextDataPtr );

	s_nModulationFlags = 0;
	s_ppParams = NULL;
	s_pShaderAPI = NULL;
	s_pShaderShadow = NULL;
}


//-----------------------------------------------------------------------------
// Sets the default shadow state
//-----------------------------------------------------------------------------
void CBaseShader::SetInitialShadowState( )
{
	// Set the default state
	s_pShaderShadow->SetDefaultState();

	// Init the standard states...
	int flags = s_ppParams[FLAGS]->GetIntValue();
	if ( flags & MATERIAL_VAR_IGNOREZ )
	{
		s_pShaderShadow->EnableDepthTest( false );
		s_pShaderShadow->EnableDepthWrites( false );
	}

	if ( flags & MATERIAL_VAR_DECAL )
	{
		s_pShaderShadow->EnablePolyOffset( SHADER_POLYOFFSET_DECAL );
		s_pShaderShadow->EnableDepthWrites( false );
	}

	if ( flags & MATERIAL_VAR_NOCULL )
	{
		s_pShaderShadow->EnableCulling( false );
	}

	if ( flags & MATERIAL_VAR_ZNEARER )
	{
		s_pShaderShadow->DepthFunc( SHADER_DEPTHFUNC_NEARER );
	}

	if ( flags & MATERIAL_VAR_WIREFRAME )
	{
		s_pShaderShadow->PolyMode( SHADER_POLYMODEFACE_FRONT_AND_BACK, SHADER_POLYMODE_LINE );
	}

	// Set alpha to coverage
	if ( flags & MATERIAL_VAR_ALLOWALPHATOCOVERAGE )
	{
		s_pShaderShadow->EnableAlphaToCoverage( true );
	}
}


//-----------------------------------------------------------------------------
// Draws a snapshot
//-----------------------------------------------------------------------------
void CBaseShader::Draw( bool bMakeActualDrawCall )
{
	if ( IsSnapshotting() )
	{
		// Turn off transparency if we're asked to....
		if ( g_pConfig->bNoTransparency &&
			( ( s_ppParams[FLAGS]->GetIntValue() & MATERIAL_VAR_NO_DEBUG_OVERRIDE ) == 0 ) )
		{
			s_pShaderShadow->EnableDepthWrites( true );
			s_pShaderShadow->EnableBlending( false );
		}

		GetShaderSystem()->TakeSnapshot();
	}
	else
	{
		GetShaderSystem()->DrawSnapshot( bMakeActualDrawCall );
	}
}


//-----------------------------------------------------------------------------
// Finds a particular parameter	(works because the lowest parameters match the shader)
//-----------------------------------------------------------------------------
int CBaseShader::FindParamIndex( const char *pName ) const
{
	int numParams = GetNumParams();
	for ( int i = 0; i < numParams; i++ )
	{
		if ( Q_strnicmp( GetParamName( i ), pName, 64 ) == 0 )
		{
			return i;
		}
	}
	return -1;
}


//-----------------------------------------------------------------------------
// Are we using graphics / editor materials?
//-----------------------------------------------------------------------------
bool CBaseShader::IsUsingGraphics()
{
	return GetShaderSystem()->IsUsingGraphics();
}

bool CBaseShader::CanUseEditorMaterials()
{
	return GetShaderSystem()->CanUseEditorMaterials();
}


//-----------------------------------------------------------------------------
// The mesh builder is only valid inside a draw
//-----------------------------------------------------------------------------
CMeshBuilder *CBaseShader::MeshBuilder()
{
	return s_pMeshBuilder;
}


//-----------------------------------------------------------------------------
// Loads a texture
//-----------------------------------------------------------------------------
void CBaseShader::LoadTexture( int nTextureVar, int nAdditionalCreationFlags /* = 0 */ )
{
	if ( ( !s_ppParams ) || ( nTextureVar == -1 ) )
		return;

	IMaterialVar* pNameVar = s_ppParams[nTextureVar];
	if ( pNameVar && pNameVar->IsDefined() )
	{
		s_pShaderInit->LoadTexture( pNameVar, s_pTextureGroupName, nAdditionalCreationFlags );
	}
}


//-----------------------------------------------------------------------------
// Loads a bumpmap
//-----------------------------------------------------------------------------
void CBaseShader::LoadBumpMap( int nTextureVar )
{
	if ( ( !s_ppParams ) || ( nTextureVar == -1 ) )
		return;

	IMaterialVar* pNameVar = s_ppParams[nTextureVar];
	if ( pNameVar && pNameVar->IsDefined() )
	{
		s_pShaderInit->LoadBumpMap( pNameVar, s_pTextureGroupName );
	}
}


//-----------------------------------------------------------------------------
// Loads a cubemap
//-----------------------------------------------------------------------------
void CBaseShader::LoadCubeMap( int nTextureVar, int nAdditionalCreationFlags /* = 0 */ )
{
	if ( ( !s_ppParams ) || ( nTextureVar == -1 ) )
		return;

	IMaterialVar* pNameVar = s_ppParams[nTextureVar];
	if ( pNameVar && pNameVar->IsDefined() )
	{
		s_pShaderInit->LoadCubeMap( s_ppParams, pNameVar, nAdditionalCreationFlags );
	}
}


ShaderAPITextureHandle_t CBaseShader::GetShaderAPITextureBindHandle( int nTextureVar, int nFrameVar, int nTextureChannel )
{
	Assert( !IsSnapshotting() );
	Assert( nTextureVar != -1 );
	Assert( s_ppParams );

	IMaterialVar* pTextureVar = s_ppParams[nTextureVar];
	IMaterialVar* pFrameVar = ( nFrameVar != -1 ) ? s_ppParams[nFrameVar] : NULL;
	int nFrame = pFrameVar ? pFrameVar->GetIntValue() : 0;
	return GetShaderSystem()->GetShaderAPITextureBindHandle( pTextureVar->GetTextureValue(), nFrame, nTextureChannel );
}


//-----------------------------------------------------------------------------
// Four different flavors of BindTexture(), handling the two-sampler
// case as well as ITexture* versus textureVar forms
//-----------------------------------------------------------------------------
void CBaseShader::BindTexture( Sampler_t sampler1, int nTextureVar, int nFrameVar /* = -1 */ )
{
	BindTexture( sampler1, SHADER_SAMPLER_INVALID, nTextureVar, nFrameVar );
}

void CBaseShader::BindTexture( Sampler_t sampler1, Sampler_t sampler2, int nTextureVar, int nFrameVar /* = -1 */ )
{
	Assert( !IsSnapshotting() );
	Assert( nTextureVar != -1 );
	Assert( s_ppParams );

	IMaterialVar* pTextureVar = s_ppParams[nTextureVar];
	IMaterialVar* pFrameVar = ( nFrameVar != -1 ) ? s_ppParams[nFrameVar] : NULL;
	if ( pTextureVar )
	{
		int nFrame = pFrameVar ? pFrameVar->GetIntValue() : 0;

		if ( sampler2 == SHADER_SAMPLER_INVALID )
		{
			GetShaderSystem()->BindTexture( sampler1, pTextureVar->GetTextureValue(), nFrame );
		}
		else
		{
			GetShaderSystem()->BindTexture( sampler1, sampler2, pTextureVar->GetTextureValue(), nFrame );
		}
	}
}

void CBaseShader::BindTexture( Sampler_t sampler1, ITexture *pTexture, int nFrame /* = 0 */ )
{
	BindTexture( sampler1, SHADER_SAMPLER_INVALID, pTexture, nFrame );
}

void CBaseShader::BindTexture( Sampler_t sampler1, Sampler_t sampler2, ITexture *pTexture, int nFrame /* = 0 */ )
{
	Assert( !IsSnapshotting() );

	if ( sampler2 == SHADER_SAMPLER_INVALID )
	{
		GetShaderSystem()->BindTexture( sampler1, pTexture, nFrame );
	}
	else
	{
		GetShaderSystem()->BindTexture( sampler1, sampler2, pTexture, nFrame );
	}
}


//-----------------------------------------------------------------------------
// Texture dimensions and translucency
//-----------------------------------------------------------------------------
void CBaseShader::GetTextureDimensions( float* pOutWidth, float* pOutHeight, int nTextureVar )
{
	Assert( nTextureVar != -1 );
	Assert( s_ppParams );

	IMaterialVar *pTextureVar = s_ppParams[nTextureVar];
	Assert( pTextureVar->GetType() == MATERIAL_VAR_TYPE_TEXTURE );

	ITexture *pTexture = pTextureVar->GetTextureValue();
	if ( pTexture )
	{
		*pOutWidth = ( float )pTexture->GetActualWidth();
		*pOutHeight = ( float )pTexture->GetActualHeight();
	}
	else
	{
		*pOutWidth = *pOutHeight = 0.0f;
	}
}

bool CBaseShader::TextureIsTranslucent( int textureVar, bool isBaseTexture )
{
	if ( textureVar < 0 )
		return false;

	IMaterialVar** params = s_ppParams;
	if ( params[textureVar]->GetType() == MATERIAL_VAR_TYPE_TEXTURE )
	{
		if ( !isBaseTexture )
		{
			return params[textureVar]->GetTextureValue()->IsTranslucent();
		}

		// Override translucency settings if this flag is set.
		if ( IS_FLAG_SET( MATERIAL_VAR_OPAQUETEXTURE ) )
			return false;

		bool bHasSelfIllum				= ( ( CurrentMaterialVarFlags() & MATERIAL_VAR_SELFILLUM ) != 0 );
		bool bHasSelfIllumMask			= ( ( params[FLAGS2]->GetIntValue() & MATERIAL_VAR2_SELFILLUMMASK ) != 0 );
		bool bHasBaseAlphaEnvmapMask	= ( ( CurrentMaterialVarFlags() & MATERIAL_VAR_BASEALPHAENVMAPMASK ) != 0 );
		bool bUsingBaseTextureAlphaForSelfIllum = bHasSelfIllum && !bHasSelfIllumMask;
		// Check if we are using base texture alpha for something other than translucency.
		if ( !bUsingBaseTextureAlphaForSelfIllum && !bHasBaseAlphaEnvmapMask )
		{
			// check if the material is marked as translucent or alpha test.
			if ( ( CurrentMaterialVarFlags() & MATERIAL_VAR_TRANSLUCENT ) ||
				( CurrentMaterialVarFlags() & MATERIAL_VAR_ALPHATEST ) )
			{
				// Make sure the texture has an alpha channel.
				return params[textureVar]->GetTextureValue()->IsTranslucent();
			}
		}
	}

	return false;
}


//-----------------------------------------------------------------------------
// Color modulation
//-----------------------------------------------------------------------------
bool CBaseShader::IsAlphaModulating()
{
	return ( s_nModulationFlags & MODULATION_ALPHA ) != 0;
}

bool CBaseShader::IsColorModulating()
{
	return ( s_nModulationFlags & MODULATION_COLOR ) != 0;
}

float CBaseShader::GetAlpha( IMaterialVar** params /* = NULL */ )
{
	if ( !params )
		params = s_ppParams;
	if ( !params )
		return 1.0f;

	float alpha = params[ALPHA]->GetFloatValue();
	alpha = clamp( alpha, 0.0f, 1.0f );
	return alpha;
}

void CBaseShader::ComputeModulationColor( float* color )
{
	Assert( s_ppParams );
	if ( !s_ppParams )
	{
		color[3] = 1.0f;
		return;
	}

	// 2019 folds the mesh instance's diffuse modulation into the material's before the modulation register is
	// written (meshdx8.cpp:2403-2412); this is the DX12 shaders' modulation register computation.
	Vector4D instanceModulation( 1.0f, 1.0f, 1.0f, 1.0f );
	if ( IShaderDynamicDX12 *pDX12 = GetShaderDynamicDX12( s_pShaderAPI ) )
		pDX12->GetDiffuseModulation( instanceModulation );

	if ( s_ppParams[COLOR]->GetType() == MATERIAL_VAR_TYPE_VECTOR )
	{
		s_ppParams[COLOR]->GetVecValue( color, 3 );
	}
	else
	{
		color[0] = color[1] = color[2] = s_ppParams[COLOR]->GetFloatValue();
	}

	ApplyColor2Factor( color );
	for ( int i = 0; i < 3; ++i )
		color[i] *= instanceModulation[i];

	// bShowDiffuse and fullbright override the colour, as in 2019's command handler; alpha still modulates.
	if ( !g_pConfig->bShowDiffuse )
	{
		color[0] = color[1] = color[2] = 0.0f;
	}

	static ConVarRef mat_fullbright( "mat_fullbright" );
	if ( mat_fullbright.GetInt() == 2 )
	{
		color[0] = color[1] = color[2] = 1.0f;
	}

	color[3] = GetAlpha() * instanceModulation[3];
}

int CBaseShader::ComputeModulationFlags( IMaterialVar** params, IShaderDynamicAPI* pShaderAPI )
{
	s_pShaderAPI = pShaderAPI;

	int mod = 0;

	// Alpha modulation: a non-opaque $alpha.
	if ( params )
	{
		const float alpha = clamp( params[ALPHA]->GetFloatValue(), 0.0f, 1.0f );
		if ( alpha < 1.0f )
			mod |= MODULATION_ALPHA;
	}

	// Color modulation: the effective modulation color is not white.
	if ( params )
	{
		float color[3] = { 1.0f, 1.0f, 1.0f };
		if ( params[COLOR]->GetType() == MATERIAL_VAR_TYPE_VECTOR )
			params[COLOR]->GetVecValue( color, 3 );

		if ( params[COLOR2]->GetType() == MATERIAL_VAR_TYPE_VECTOR )
		{
			float color2[3];
			params[COLOR2]->GetVecValue( color2, 3 );
			color[0] *= color2[0];
			color[1] *= color2[1];
			color[2] *= color2[2];
		}

		if ( g_pHardwareConfig->UsesSRGBCorrectBlending() && params[SRGBTINT]->GetType() == MATERIAL_VAR_TYPE_VECTOR )
		{
			float tint[3];
			params[SRGBTINT]->GetVecValue( tint, 3 );
			color[0] *= tint[0];
			color[1] *= tint[1];
			color[2] *= tint[2];
		}

		if ( color[0] != 1.0f || color[1] != 1.0f || color[2] != 1.0f )
			mod |= MODULATION_COLOR;
	}

	if ( UsingFlashlight( params ) )
		mod |= MODULATION_FLASHLIGHT;

	if ( UsingEditor( params ) )
		mod |= MODULATION_EDITOR;

	// Baked lighting snapshots exist only for vertex-lit materials that asked for them.
	if ( params )
	{
		const int flags2 = params[FLAGS2]->GetIntValue();
		const int baked = MATERIAL_VAR2_LIGHTING_VERTEX_LIT | MATERIAL_VAR2_NEEDS_BAKED_LIGHTING_SNAPSHOTS;
		if ( ( flags2 & baked ) == baked )
			mod |= MODULATION_BAKED_LIGHTING;
	}

	s_pShaderAPI = NULL;
	return mod;
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool CBaseShader::NeedsPowerOfTwoFrameBufferTexture( IMaterialVar **params, bool bCheckSpecificToThisFrame ) const
{
	return CShader_IsFlag2Set( params, MATERIAL_VAR2_NEEDS_POWER_OF_TWO_FRAME_BUFFER_TEXTURE );
}

bool CBaseShader::NeedsFullFrameBufferTexture( IMaterialVar **params, bool bCheckSpecificToThisFrame ) const
{
	return CShader_IsFlag2Set( params, MATERIAL_VAR2_NEEDS_FULL_FRAME_BUFFER_TEXTURE );
}

bool CBaseShader::IsTranslucent( IMaterialVar **params ) const
{
	return IS_FLAG_SET( MATERIAL_VAR_TRANSLUCENT );
}


//-----------------------------------------------------------------------------
// Returns the translucency...
//-----------------------------------------------------------------------------
void CBaseShader::ApplyColor2Factor( float *pColorOut ) const // (*pColorOut) *= COLOR2
{
	if ( s_ppParams[COLOR2]->GetType() == MATERIAL_VAR_TYPE_VECTOR )
	{
		float flColor2[3];
		s_ppParams[COLOR2]->GetVecValue( flColor2, 3 );

		pColorOut[0] *= flColor2[0];
		pColorOut[1] *= flColor2[1];
		pColorOut[2] *= flColor2[2];
	}

	if ( g_pHardwareConfig->UsesSRGBCorrectBlending() )
	{
		if ( s_ppParams[SRGBTINT]->GetType() == MATERIAL_VAR_TYPE_VECTOR )
		{
			float flSRGB[3];
			s_ppParams[SRGBTINT]->GetVecValue( flSRGB, 3 );

			pColorOut[0] *= flSRGB[0];
			pColorOut[1] *= flSRGB[1];
			pColorOut[2] *= flSRGB[2];
		}
	}
}


//-----------------------------------------------------------------------------
// Helper methods for alpha blending
//-----------------------------------------------------------------------------
void CBaseShader::EnableAlphaBlending( ShaderBlendFactor_t src, ShaderBlendFactor_t dst )
{
	Assert( IsSnapshotting() );
	s_pShaderShadow->EnableBlending( true );
	s_pShaderShadow->BlendFunc( src, dst );
	s_pShaderShadow->EnableDepthWrites( false );
}

void CBaseShader::DisableAlphaBlending()
{
	Assert( IsSnapshotting() );
	s_pShaderShadow->EnableBlending( false );
}

void CBaseShader::SetNormalBlendingShadowState( int textureVar, bool isBaseTexture )
{
	Assert( IsSnapshotting() );

	// Either we've got a constant modulation
	bool isTranslucent = IsAlphaModulating();

	// Or we've got a vertex alpha
	isTranslucent = isTranslucent || ( CurrentMaterialVarFlags() & MATERIAL_VAR_VERTEXALPHA );

	// Or we've got a texture alpha
	isTranslucent = isTranslucent || ( TextureIsTranslucent( textureVar, isBaseTexture ) &&
		!( CurrentMaterialVarFlags() & MATERIAL_VAR_ALPHATEST ) );

	if ( isTranslucent )
	{
		EnableAlphaBlending( SHADER_BLEND_SRC_ALPHA, SHADER_BLEND_ONE_MINUS_SRC_ALPHA );
	}
	else
	{
		DisableAlphaBlending();
	}
}

void CBaseShader::SetAdditiveBlendingShadowState( int textureVar, bool isBaseTexture )
{
	Assert( IsSnapshotting() );

	// Either we've got a constant modulation
	bool isTranslucent = IsAlphaModulating();

	// Or we've got a vertex alpha
	isTranslucent = isTranslucent || ( CurrentMaterialVarFlags() & MATERIAL_VAR_VERTEXALPHA );

	// Or we've got a texture alpha
	isTranslucent = isTranslucent || ( TextureIsTranslucent( textureVar, isBaseTexture ) &&
		!( CurrentMaterialVarFlags() & MATERIAL_VAR_ALPHATEST ) );

	if ( isTranslucent )
	{
		EnableAlphaBlending( SHADER_BLEND_SRC_ALPHA, SHADER_BLEND_ONE );
	}
	else
	{
		EnableAlphaBlending( SHADER_BLEND_ONE, SHADER_BLEND_ONE );
	}
}

void CBaseShader::SetDefaultBlendingShadowState( int textureVar, bool isBaseTexture )
{
	if ( CurrentMaterialVarFlags() & MATERIAL_VAR_ADDITIVE )
	{
		SetAdditiveBlendingShadowState( textureVar, isBaseTexture );
	}
	else
	{
		SetNormalBlendingShadowState( textureVar, isBaseTexture );
	}
}

void CBaseShader::SetBlendingShadowState( BlendType_t nMode )
{
	switch ( nMode )
	{
	case BT_NONE:
		DisableAlphaBlending();
		break;

	case BT_BLEND:
		EnableAlphaBlending( SHADER_BLEND_SRC_ALPHA, SHADER_BLEND_ONE_MINUS_SRC_ALPHA );
		break;

	case BT_ADD:
		EnableAlphaBlending( SHADER_BLEND_ONE, SHADER_BLEND_ONE );
		break;

	case BT_BLENDADD:
		EnableAlphaBlending( SHADER_BLEND_SRC_ALPHA, SHADER_BLEND_ONE );
		break;
	}
}


//-----------------------------------------------------------------------------
// Sets lightmap blending mode for single texturing
//-----------------------------------------------------------------------------
void CBaseShader::SingleTextureLightmapBlendMode( )
{
	Assert( IsSnapshotting() );

	s_pShaderShadow->EnableBlending( true );
	s_pShaderShadow->BlendFunc( SHADER_BLEND_DST_COLOR, SHADER_BLEND_SRC_COLOR );
}


//-----------------------------------------------------------------------------
// Helper methods for fog
//-----------------------------------------------------------------------------
// $nofog (also set by the sky and wireframe shaders) wins over the fog colour a shader asks for.
static ShaderFogMode_t PassFogMode( int materialVarFlags, ShaderFogMode_t fogMode )
{
	return ( materialVarFlags & MATERIAL_VAR_NOFOG ) ? SHADER_FOGMODE_DISABLED : fogMode;
}

void CBaseShader::FogToOOOverbright( void )
{
	Assert( IsSnapshotting() );
	s_pShaderShadow->FogMode( PassFogMode( CurrentMaterialVarFlags(), SHADER_FOGMODE_OO_OVERBRIGHT ) );
}

void CBaseShader::FogToWhite( void )
{
	Assert( IsSnapshotting() );
	s_pShaderShadow->FogMode( PassFogMode( CurrentMaterialVarFlags(), SHADER_FOGMODE_WHITE ) );
}

void CBaseShader::FogToBlack( void )
{
	Assert( IsSnapshotting() );
	s_pShaderShadow->FogMode( PassFogMode( CurrentMaterialVarFlags(), SHADER_FOGMODE_BLACK ) );
}

void CBaseShader::FogToGrey( void )
{
	Assert( IsSnapshotting() );
	s_pShaderShadow->FogMode( PassFogMode( CurrentMaterialVarFlags(), SHADER_FOGMODE_GREY ) );
}

void CBaseShader::FogToFogColor( void )
{
	Assert( IsSnapshotting() );
	s_pShaderShadow->FogMode( PassFogMode( CurrentMaterialVarFlags(), SHADER_FOGMODE_FOGCOLOR ) );
}

void CBaseShader::DisableFog( void )
{
	Assert( IsSnapshotting() );
	s_pShaderShadow->FogMode( SHADER_FOGMODE_DISABLED );
}

void CBaseShader::DefaultFog( void )
{
	if ( CurrentMaterialVarFlags() & MATERIAL_VAR_ADDITIVE )
	{
		FogToBlack();
	}
	else
	{
		FogToFogColor();
	}
}


//-----------------------------------------------------------------------------
// Dynamic state queries
//-----------------------------------------------------------------------------
bool CBaseShader::UsingFlashlight( IMaterialVar **params ) const
{
	if ( IsSnapshotting() )
	{
		return CShader_IsFlag2Set( params, MATERIAL_VAR2_USE_FLASHLIGHT );
	}
	return s_pShaderAPI->InFlashlightMode();
}

bool CBaseShader::UsingEditor( IMaterialVar **params ) const
{
	if ( IsSnapshotting() )
	{
		return CShader_IsFlag2Set( params, MATERIAL_VAR2_USE_EDITOR );
	}
	return s_pShaderAPI->InEditorMode();
}

bool CBaseShader::IsHDREnabled( void )
{
	HDRType_t hdr_mode = g_pHardwareConfig->GetHDRType();
	return ( hdr_mode == HDR_TYPE_INTEGER ) || ( hdr_mode == HDR_TYPE_FLOAT );
}
