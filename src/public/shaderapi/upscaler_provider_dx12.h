// SDK entry points for the client's ordered external-command packets.
#pragma once

#include "shaderapi/shaderpass_dx12.h"

#define UPSCALER_PROVIDER_DX12_INTERFACE_VERSION "UpscalerProviderDX12_001"

namespace UpscalerProviderDX12
{
constexpr uint32 ShaderReadState = 0xc0u;
constexpr uint32 UnorderedAccessState = 0x08u;
// Percentage of the active pre-AA viewport. The model and its guides share this extent.
constexpr uint32 NrResolutionShift = 20, NrMinWidth = 320, NrMinHeight = 180;
inline void NrExtent( uint32 w, uint32 h, uint32 percent, uint32 &nrWidth, uint32 &nrHeight )
{
	// Preserve aspect when raising a small request to the model's supported minimum.
	percent = Min( 100u, Max( percent, Max( ( NrMinWidth * 100 + w - 1 ) / w, ( NrMinHeight * 100 + h - 1 ) / h ) ) );
	nrWidth = w * percent / 100;
	nrHeight = h * percent / 100;
}

enum TemporalTexture : uint32
{
	SceneColor, SceneDepth, TypedDepth, Velocity, TypedVelocity, Output, Diffuse, Specular, NormalRoughness,
	HitDistance, TemporalTextureCount
};

struct Temporal
{
	uint32 width, height, renderWidth, renderHeight;
	float jitter[2], cameraNear, cameraFar, fovY, frameTimeMs;
	bool reset;
	float worldToView[16], viewToClip[16];
};

enum NrTexture : uint32 { Proxy, NrDepth, NrVelocity, Answer, NrTextureCount };
struct Neural
{
	uint32 layer, width, height;
	bool depthInverted, reset;
};

struct EntryPoints
{
	ExternalCommandFnDX12 temporal, neural;
};
}
