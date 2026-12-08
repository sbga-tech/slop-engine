//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: shaderlib's view of the material system's shader-system interface.
//
//===========================================================================//

#ifndef SHADERDLL_GLOBAL_H
#define SHADERDLL_GLOBAL_H

#ifdef _WIN32
#pragma once
#endif

#include "shaderapi/shareddefs.h"
#include <stdint.h>

class ITexture;
typedef intp ShaderAPITextureHandle_t;

//-----------------------------------------------------------------------------
// The shader system the material system hands to a shader DLL. Slot order is the
// module contract: materialsystem/mod_impl/mod_abi.h declares the same entries.
//-----------------------------------------------------------------------------
class IShaderSystem
{
public:
	virtual ShaderAPITextureHandle_t GetShaderAPITextureBindHandle( ITexture *texture, int frame,
	    int channel = 0 ) = 0;
	virtual void BindTexture( Sampler_t sampler, ITexture *texture, int frame = 0 ) = 0;
	virtual void BindTexture( Sampler_t first, Sampler_t second, ITexture *texture, int frame = 0 ) = 0;
	virtual void TakeSnapshot() = 0;
	virtual void DrawSnapshot( bool draw = true ) = 0;
	virtual bool IsUsingGraphics() const = 0;
	virtual bool CanUseEditorMaterials() const = 0;
};

//-----------------------------------------------------------------------------
// Global accessor
//-----------------------------------------------------------------------------
inline IShaderSystem *GetShaderSystem()
{
	extern IShaderSystem *g_pSLShaderSystem;
	return g_pSLShaderSystem;
}

#endif // SHADERDLL_GLOBAL_H
