// Shader-facing replacement for the 2019 public materialsystem/ishaderapi.h shim.
// The material system and shader DLLs use the move-to-private shader interfaces, not
// public/shaderapi, and IShaderInit is how a shader's init block loads its textures.
#ifndef ISHADERAPI_MS_H
#define ISHADERAPI_MS_H

#ifdef _WIN32
#pragma once
#endif

#include <shaderapi/shareddefs.h>
#include <shaderapi/ishadershadow.h>
#include <shaderapi/ishaderdynamic.h>

class IMaterialVar;

//-----------------------------------------------------------------------------
// Methods that can be called from the SHADER_INIT blocks of shaders
//-----------------------------------------------------------------------------
abstract_class IShaderInit
{
public:
	// Loads up a texture
	virtual void LoadTexture( IMaterialVar *pTextureVar, const char *pTextureGroupName, int nAdditionalCreationFlags = 0 ) = 0;
	virtual void LoadBumpMap( IMaterialVar *pTextureVar, const char *pTextureGroupName ) = 0;
	virtual void LoadCubeMap( IMaterialVar **ppParams, IMaterialVar *pTextureVar, int nAdditionalCreationFlags = 0 ) = 0;
};

#endif // ISHADERAPI_MS_H
