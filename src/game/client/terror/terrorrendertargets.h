//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: L4D mod render targets are specified by and accessable through this singleton
//
//
// $Workfile:     $
// $Date:         $
// $NoKeywords: $
//===========================================================================//
#ifndef TERRORRENDERTARGETS_H
#define TERRORRENDERTARGETS_H
#ifdef _WIN32
#pragma once
#endif

#include "baseclientrendertargets.h" // base class, with interfaces called by engine and inherited members to init common render targets

#ifndef TERROR 
#pragma message ( "This file should only be built with terror builds" )
#endif

// externs
class IMaterialSystem;
class IMaterialSystemHardwareConfig;

class CTerrorRenderTargets : public CBaseClientRenderTargets
{
	// no networked vars
	DECLARE_CLASS_GAMEROOT( CTerrorRenderTargets, CBaseClientRenderTargets );
public:
	virtual void InitClientRenderTargets( IMaterialSystem* pMaterialSystem, IMaterialSystemHardwareConfig* pHardwareConfig );
	virtual void ShutdownClientRenderTargets();

	ITexture* GetPortal1Texture( void );
	ITexture* GetPortal2Texture( void );
	ITexture* GetDepthDoublerTexture( void );

	//recursive views require different water textures
	ITexture* GetWaterReflectionTextureForStencilDepth( int iStencilDepth );
	ITexture* GetWaterRefractionTextureForStencilDepth( int iStencilDepth );

private:
	CTextureReference m_Portal1Texture;
	CTextureReference m_Portal2Texture;
	CTextureReference m_DepthDoublerTexture;

	CTextureReference m_WaterRefractionTextures[2];
	CTextureReference m_WaterReflectionTextures[2];

	ITexture* InitPortal1Texture ( IMaterialSystem* pMaterialSystem );
	ITexture* InitPortal2Texture ( IMaterialSystem* pMaterialSystem );
	ITexture* InitDepthDoublerTexture ( IMaterialSystem* pMaterialSystem );

	void InitPortalWaterTextures ( IMaterialSystem* pMaterialSystem );

};

extern CTerrorRenderTargets* g_pTerrorRenderTargets;


#endif // TERRORRENDERTARGETS_H