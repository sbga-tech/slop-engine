// Versioned GPU extensions for the mod material system; the stock interfaces are unchanged.
#pragma once

#include "shaderapi/shaderpass_dx12.h"
#include "shaderapi/shaderdepthfunc.h"

#define MATERIALSYSTEM_DX12_INTERFACE_VERSION "MaterialSystemDX12_005"
#define MATRENDERCONTEXT_DX12_INTERFACE_VERSION "MatRenderContextDX12_013"

// Async texture completion callback. 2019 dropped it from the public interface; only our own texture jobs use it.
abstract_class IAsyncTextureOperationReceiver : public IRefCounted
{
public:
	virtual void OnAsyncCreateComplete( ITexture *pTex, void *pExtraArgs ) = 0;
	virtual void OnAsyncFindComplete( ITexture *pTex, void *pExtraArgs ) = 0;
	virtual void OnAsyncMapComplete( ITexture *pTex, void *pExtraArgs, void *pMemory, int nPitch ) = 0;
	virtual void OnAsyncReadbackBegin( ITexture *pDst, ITexture *pSrc, void *pExtraArgs ) = 0;
	virtual int GetRefCount() const = 0;
};

enum class ComputeBufferKindDX12 : uint8
{
	Structured,
	Raw,
};

// Structured: capacity elements of stride bytes (a multiple of 4). Raw: capacity 4-byte words, stride ignored.
struct ComputeBufferDescDX12
{
	uint32 capacity;
	uint32 stride;
	ComputeBufferKindDX12 kind;
};

// Client buffer bound to compute and pixel shaders through views. Every recorded use keeps the GPU storage alive
// until its frame retires, so the last Release may come at any time and from any thread.
class IComputeBuffer : public IRefCounted
{
public:
	// A zero elementCount selects everything from firstElement to the capacity.
	virtual ComputeBufferView View( uint32 firstElement = 0, uint32 elementCount = 0 ) const = 0;
};

struct ConstantBytes
{
	static constexpr uint32 kMaxBytes = 512;
	const void *data;
	uint32 size;
};

struct GroupCount
{
	uint32 x, y, z;
};

struct SceneTargets
{
	ITexture *color, *depth, *stencil;
	uint32 sampleCount, sampleQuality;
	int width, height;
};

// Allocation hint for a stable white color clear, including targets created through the stock context.
constexpr uint32 kRenderTargetClearWhiteDX12 = 1u << 29;

struct RenderTargetDescDX12
{
	enum Flag : uint32
	{
		AllowUAV = 1,
		FullMipChain = 2,
		MatchSceneSamples = 4,
		SRGBWrite = 8,
		ClearAlphaZero = 16,
		ClearDepthZero = 32, // Optimized clear value for depth targets cleared to zero.
	};

	const char *name;
	int width, height;
	RenderTargetSizeMode_t sizeMode;
	ImageFormat format;
	MaterialRenderTargetDepth_t depthMode;
	uint32 textureFlags;
	uint32 renderTargetFlags;
	uint32 flags;
};

class IMatRenderContextDX12
{
public:
	// Borrowed snapshot of this context's current view, not the device's current attachments.
	virtual const SceneTargets &GetSceneTargets() const = 0;
	virtual void BeginSceneView() = 0;
	virtual void EndSceneView() = 0;

	// Captures the current material variables in queued mode. Groups count thread groups, not pixels.
	virtual void Dispatch( IMaterial *material, uint32 x, uint32 y, uint32 z ) = 0;
	virtual void SetPassState( const RenderPassStateDX12 &state ) = 0;
	virtual RenderPassStateDX12 GetPassState() const = 0;
	// Overrides the material depth comparison until disabled. Does not enable depth testing/writes.
	virtual void OverrideDepthFunc( bool enable, ShaderDepthFunc_t func = SHADER_DEPTHFUNC_EQUAL ) = 0;
	// Each atlas page is an ordinary MATERIAL_RT_DEPTH_ONLY ITexture. Null uses the stock attachment.
	// Access applies until reset, including when the attachment is inherited from the stock RT stack.
	virtual void SetDepthAttachment( ITexture *page, DepthAccessDX12 access = DepthAccessDX12::ReadWrite ) = 0;
	// Clears depth, not stencil, on the current DSV. The rectangle is in target texels, not viewport space.
	virtual void ClearDepthRect( const Rect_t &rect, float depth ) = 0;
	// Name tokens are case-insensitive. Null removes the entry. Bind at the ordered draw/dispatch position.
	virtual void SetSceneTexture( CUtlStringToken name, ITexture *texture ) = 0;
	virtual void SetSceneBuffer( CUtlStringToken name, const ComputeBufferView &view ) = 0;
	// Textures are retained and arrays/payload copied before return. The callback executes on native submission.
	virtual void ExternalCommand( ExternalCommandFnDX12 callback, const ExternalTextureDX12 *textures,
	    uint32 textureCount, const void *payload, uint32 payloadSize ) = 0;
	virtual void SetSceneTextureView( CUtlStringToken name, ITexture *texture, const TextureViewDX12 &view ) = 0;
	// Published bytes match the reflected size of a pixel cbuffer in space6. Zero bytes unpublish it.
	virtual void SetSceneConstants( CUtlStringToken name, const void *data, uint32 size ) = 0;
	// Null restores ordinary material/context stencil state.
	virtual void OverrideStencil( const StencilStateDX12 *state ) = 0;
	// Dispatch whose three uint32 group counts are read on the GPU from a CreateBuffer buffer at byteOffset
	// (a multiple of 4), typically written by an earlier dispatch. Zero counts run nothing.
	virtual void DispatchIndirect( IMaterial *material, IComputeBuffer *arguments, uint32 byteOffset ) = 0;
	// Bound material, stream 0 and index buffer, as a triangle list. Five uint32 draw arguments at a
	// four-byte-aligned offset in a CreateBuffer buffer. SV_InstanceID indexes the structured view at t0, space7.
	virtual void DrawIndexedIndirect( IComputeBuffer *arguments, uint32 byteOffset, const ComputeBufferView &instances ) = 0;
	// Textures bound while a pin is open stream to full resolution first and are never shrunk to fit the memory
	// budget. Nests; recorded in order with the draws.
	virtual void SetTextureStreamingPin( bool pinned ) = 0;
};

// Texture streaming state as of the last frame begin. Bytes are decoded mip bytes of streamed textures; video memory
// is DXGI's local segment for this process.
struct TextureStreamingStatsDX12
{
	bool enabled;
	bool poolAuto;  // the pool follows the DXGI budget (mat_texture_stream_budget_mb 0)
	bool poolKnown; // false: no fixed pool and no DXGI budget, so nothing limits streaming
	uint64 poolBytes, residentBytes;
	uint64 videoUsage, videoBudget;
	uint32 textures, full, coarse, partial, pinned, readsInFlight;
	int bias; // mips held back from recently drawn textures while the pool is short
};

class IMaterialSystemDX12
{
public:
	// The returned extension is borrowed from the supplied context.
	virtual IMatRenderContextDX12 *QueryRenderContext( IMatRenderContext *context, const char *version ) = 0;
	virtual ITexture *CreateRenderTarget( const RenderTargetDescDX12 &desc ) = 0;
	// Producer-thread epoch for caches of IMaterialVar pointers on retained materials.
	virtual uint64 GetMaterialVarGeneration() const = 0;
	// While a context's pass state has deferredLighting, flush runs on the producer thread before a translucent
	// material or decal is bound after opaque ones: the client lights the G-buffer pixels drawn so far, so overlays blend
	// over lit colour as they did over a forward-lit surface. The flush may bind and draw; it is not re-entered.
	virtual void SetDeferredLightingFlush( void ( *flush )() ) = 0;

	// Stock context calls the game-side DX12 passes make; 2019's IMaterialSystem has no slot for them.
	virtual void GetRenderTargetFrameBufferDimensions( int &width, int &height ) = 0;
	virtual void OverrideRenderTargetAllocation( bool rtAlloc ) = 0;
	virtual ITexture *CreateNamedTextureFromBitsEx( const char *name, const char *group, int w, int h, int mips,
	    ImageFormat fmt, int srcBufferSize, byte *srcBits, int nFlags ) = 0;
	// FindMaterial with a find context; 2019's IMaterialSystem has no FindMaterialEx and studiorender asks
	// for model materials through it.
	virtual IMaterial *FindMaterialEx( const char *pMaterialName, const char *pTextureGroupName, int nContext,
	    bool complain = true, const char *pComplainPrefix = NULL ) = 0;
	// 2019's IMaterialInternal::IsPrecached: the shader instance is initialized. Refreshing a material that is not
	// precached would precache it.
	virtual bool IsMaterialPrecached( IMaterial *material ) = 0;
	virtual void GetTextureStreamingStats( TextureStreamingStatsDX12 &stats ) = 0;
};
