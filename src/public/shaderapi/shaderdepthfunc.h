// Depth comparison shared by our private IShaderShadow and the DX12 render-context extension (imatgpu_dx12.h), which
// the client also includes; the private shader headers stay out of game modules.
#ifndef SHADERAPI_SHADERDEPTHFUNC_H
#define SHADERAPI_SHADERDEPTHFUNC_H

#ifdef _WIN32
#pragma once
#endif

enum ShaderDepthFunc_t
{
	SHADER_DEPTHFUNC_NEVER,
	SHADER_DEPTHFUNC_NEARER,
	SHADER_DEPTHFUNC_EQUAL,
	SHADER_DEPTHFUNC_NEAREROREQUAL,
	SHADER_DEPTHFUNC_FARTHER,
	SHADER_DEPTHFUNC_NOTEQUAL,
	SHADER_DEPTHFUNC_FARTHEROREQUAL,
	SHADER_DEPTHFUNC_ALWAYS
};

#endif // SHADERAPI_SHADERDEPTHFUNC_H
