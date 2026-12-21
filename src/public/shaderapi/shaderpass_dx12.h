// Shared types for the DX12 material render-context and shader extensions.
#pragma once

#include "materialsystem/imaterialsystem.h"
#include "shaderapi/scene_constants_dx12.h"
#include "tier1/utlstringtoken.h"
#include <dxgiformat.h>

struct ID3D12Device;
struct ID3D12GraphicsCommandList;
struct ID3D12Resource;
class IComputeBuffer;

struct TextureViewDX12
{
	uint32 firstMip = 0;
	uint32 mipCount = 0; // SRV: zero means all remaining; UAV always selects one mip.
	DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN; // Infer the native view format when not overridden.
	uint8 plane = 0; // D24S8: R24_UNORM_X8_TYPELESS is plane 0; X24_TYPELESS_G8_UINT is plane 1.
	bool srgb = false;
	int frame = 0;
};

struct ComputeBufferView
{
	IComputeBuffer *buffer;
	uint32 firstElement;
	uint32 elementCount;
};

enum class DepthAccessDX12 : uint8
{
	ReadWrite,
	ReadOnlyDepth,
	ReadOnlyStencil,
	ReadOnlyDepthStencil,
};

// Stencil states cross the module boundary in this payload, so they carry the DX12 host's numbering rather than the
// shaderapi enums: 2019's public ishaderapi.h and our internal ishadershadow.h give the same operations different
// enumerator values (and some client files see the public header). 0 = NEVER..ALWAYS, 0 = KEEP..DECREMENT_WRAP;
// shaderapidx12 converts them to D3D12 by adding one.
enum class StencilCompareDX12 : uint8
{
	Never = 0,
	Less,
	Equal,
	LessEqual,
	Greater,
	NotEqual,
	GreaterEqual,
	Always,
};

enum class StencilOpDX12 : uint8
{
	Keep = 0,
	Zero,
	Replace,
	IncrementClamp,
	DecrementClamp,
	Invert,
	IncrementWrap,
	DecrementWrap,
};

struct StencilStateDX12
{
	bool enable = false;
	StencilCompareDX12 comparison = StencilCompareDX12::Always;
	StencilOpDX12 fail = StencilOpDX12::Keep;
	StencilOpDX12 depthFail = StencilOpDX12::Keep;
	StencilOpDX12 pass = StencilOpDX12::Keep;
	uint8 reference = 0;
	uint8 testMask = 0xff;
	uint8 writeMask = 0xff;
};

enum class RenderPassDX12 : uint8
{
	Color,
	DepthOnly,
	Motion,
	ForwardDecals, // Lit surface underneath; forward overlays can still attenuate SSR visibility.
	MaterialDecals, // Blend surface attributes over pending opaque receivers before lighting.
};

enum class RenderViewDX12 : uint8
{
	Main,
	Reflection,
	Refraction,
};

struct RenderPassStateDX12
{
	RenderPassDX12 pass = RenderPassDX12::Color;
	RenderViewDX12 view = RenderViewDX12::Main;
	// Zero disables G-buffer output. Otherwise this is the total number of RTV slots (1-8), including slot 0.
	// Set the textures in those slots with the stock SetRenderTargetEx call.
	uint8 gbufferTargetCount = 0;
	// The G-buffer pass feeds the client's deferred lighting pass: eligible PBR materials draw their G-buffer writer
	// (lighting inputs, no realtime light) instead of their forward pass.
	bool deferredLighting = false;
};

struct ExternalTextureDX12
{
	ITexture *texture;
	uint32 state; // D3D12_RESOURCE_STATES required by the provider, also the expected state on return.
};

constexpr uint32 kMaxExternalTexturesDX12 = 16;
constexpr uint32 kMaxExternalPayloadDX12 = 4096;

// Executed on the submission thread. Resources parallel the declared texture array (null entries stay null).
// Record native commands only; do not call the material system or shader API from this callback.
using ExternalCommandFnDX12 = void ( * )( ID3D12GraphicsCommandList *list, ID3D12Device *device,
	ID3D12Resource *const *resources, uint32 resourceCount, const void *payload );
