// Shadow material for the engine's shadow decals. engine/shadowmgr.cpp writes the projection distance and the falloff
// parameters per vertex (TEXCOORD0.z, TEXCOORD1) and the client's Shadow proxy sets $maxfalloffamount, so the falloff
// is evaluated in shadow_ps51 rather than read from a CPU-computed vertex alpha. Constants stage into the legacy
// register file of BaseVSShaderDX12.
//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $Header: $
// $NoKeywords: $
//=============================================================================//

#include "BaseVSShaderDX12.h"

#include "shadow_ps51.inc"
#include "shadow_vs51.inc"

BEGIN_VS_SHADER_FLAGS( Shadow, "Help for Shadow", SHADER_NOT_EDITABLE )

	BEGIN_SHADER_PARAMS
		SHADER_PARAM( MAXFALLOFFAMOUNT, SHADER_PARAM_TYPE_FLOAT, "240", "" )
		SHADER_PARAM( BLOBBYSHADOWS, SHADER_PARAM_TYPE_BOOL, "0", "" )
	END_SHADER_PARAMS

	SHADER_INIT_PARAMS()
	{
		/*
		The alpha blending state either must be:

		Src Color * Dst Color + Dst Color * 0	
		(src color = C*A + 1-A)

		or

		// Can't be this, doesn't work with fog
		Src Color * Dst Color + Dst Color * (1-Src Alpha)	
		(src color = C * A, Src Alpha = A)
		*/
		INIT_FLOAT_PARM( MAXFALLOFFAMOUNT, 240.0f );
		if ( !params[BLOBBYSHADOWS]->IsDefined() )
		{
			params[BLOBBYSHADOWS]->SetIntValue( 0 );
		}
	}

	SHADER_FALLBACK
	{
		
		return 0;
	}

	SHADER_INIT
	{
		LoadTexture( BASETEXTURE, TEXTUREFLAGS_SRGB );
	}

	SHADER_DRAW
	{
		SHADOW_STATE
		{
			pShaderShadow->EnableTexture( SHADER_SAMPLER0, true );
			pShaderShadow->EnableSRGBRead( SHADER_SAMPLER0, true );


			// NOTE: This is deliberately this way round (instead of "DST_COLOR, ZERO"),
			//       since these two permutations produce *different* values on 360!!
			//       This was causing undue darkening of the framebuffer by these
			//       shadows, which was highly noticeable in very dark areas:
			EnableAlphaBlending( SHADER_BLEND_ZERO, SHADER_BLEND_SRC_COLOR );


			unsigned int flags = VERTEX_POSITION;
			int numTexCoords = 2;
			int texCoordDims[2] = { 3, 3 };
			pShaderShadow->VertexShaderVertexFormat( flags, numTexCoords, texCoordDims, 0 );

			DECLARE_STATIC_VERTEX_SHADER( shadow_vs51 );
			SET_STATIC_VERTEX_SHADER( shadow_vs51 );

			{
				DECLARE_STATIC_PIXEL_SHADER( shadow_ps51 );
				SET_STATIC_PIXEL_SHADER_COMBO( BLOBBY_SHADOWS, params[BLOBBYSHADOWS]->GetIntValue() != 0 );
				SET_STATIC_PIXEL_SHADER( shadow_ps51 );
			}

			pShaderShadow->EnableSRGBWrite( true );

			// We need to fog to *white* regardless of overbrighting...
			FogToWhite();
		}
		DYNAMIC_STATE
		{
			BindTexture( SHADER_SAMPLER0, BASETEXTURE, FRAME );

			SetVertexShaderTextureTransform( VERTEX_SHADER_SHADER_SPECIFIC_CONST_0, BASETEXTURETRANSFORM );
			SetPixelShaderConstantGammaToLinear( 1, COLOR );

			// Get texture dimensions...
			int nWidth = 16;
			int nHeight = 16;
			ITexture *pTexture = params[BASETEXTURE]->GetTextureValue();
			if (pTexture)
			{
				nWidth = pTexture->GetActualWidth();
				nHeight = pTexture->GetActualHeight();
			}

			Vector4D vecJitter( 1.0 / nWidth, 1.0 / nHeight, 0.0, 0.0 );
			DX12SetVertexShaderConstant( VERTEX_SHADER_SHADER_SPECIFIC_CONST_2, vecJitter.Base() );

			vecJitter.y *= -1.0f;
			DX12SetVertexShaderConstant( VERTEX_SHADER_SHADER_SPECIFIC_CONST_3, vecJitter.Base() );

			MaterialFogMode_t fogType = pShaderAPI->GetSceneFogMode();
			int fogIndex = ( fogType == MATERIAL_FOG_LINEAR_BELOW_FOG_Z ) ? 1 : 0;

			DECLARE_DYNAMIC_VERTEX_SHADER( shadow_vs51 );
			SET_DYNAMIC_VERTEX_SHADER_COMBO( DOWATERFOG,  fogIndex );
			SET_DYNAMIC_VERTEX_SHADER( shadow_vs51 );

			{
				DECLARE_DYNAMIC_PIXEL_SHADER( shadow_ps51 );
				SET_DYNAMIC_PIXEL_SHADER_COMBO( PIXELFOGTYPE, pShaderAPI->GetPixelFogCombo() );
				SET_DYNAMIC_PIXEL_SHADER( shadow_ps51 );
			}

			float eyePos[4];
			pShaderAPI->GetWorldSpaceCameraPosition( eyePos );
			DX12SetPixelShaderConstant( 2, eyePos, 1 );
			pShaderAPI->SetPixelShaderFogParams( 3 );

			const float falloff[4] = { params[MAXFALLOFFAMOUNT]->GetFloatValue() / 255.0f, 0.0f, 0.0f, 0.0f };
			DX12SetPixelShaderConstant( 4, falloff, 1 );
		}
		Draw( );
	}
END_SHADER
