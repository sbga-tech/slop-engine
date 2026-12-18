// Private recording-owner bridge from the mod material system to shaderapidx12.
#pragma once

#include "materialsystem/mod_impl/imatgpu_dx12.h"
#include "shaderapi/ishaderapi.h"
#include <d3d12.h>

struct FrameMotionDX12;
struct GeometryReplayDX12;

#define MATSYS_BACKEND_DX12_INTERFACE_VERSION "MatSysBackendDX12_012"

namespace shaderapidx12
{
// Borrowed lowering of a pinned backing generation. Neither these pointers nor descriptor handles belong in packets.
struct ResolvedComputeViewDX12
{
	ID3D12Resource *resource = nullptr;
	D3D12_RESOURCE_STATES *states = nullptr;
	D3D12_RESOURCE_STATES readState =
	    D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
	bool *sampledStateValid = nullptr;
	unsigned char *gpuAuthoritative = nullptr;
	UINT firstSubresource = 0, mipCount = 1, arrayCount = 1, arrayStride = 1;
	bool wholeResource = false;
	D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
	D3D12_UNORDERED_ACCESS_VIEW_DESC uav{};
};

struct ResolvedComputeBindingsDX12
{
	static constexpr uint32 kMaxSRVs = 16, kMaxUAVs = 8;
	const ResolvedComputeViewDX12 *srvs;
	const ResolvedComputeViewDX12 *uavs;
	uint32 srvCount;
	uint32 uavCount;
};

// One compute dispatch: direct group counts, or (arguments set) three uint32 counts the GPU reads from a
// default-heap buffer at argumentOffset bytes.
struct ComputeDispatchDX12
{
	GroupCount groups;
	IComputeBuffer *arguments;
	uint32 argumentOffset;
};

struct SceneComputeViewsDX12
{
	ResolvedComputeViewDX12 color, depth, stencil;
};

// Private texture creation flags for explicit DX12 render targets.
constexpr int kTextureCreateSceneSamples = 1 << 16;
constexpr int kTextureCreateSRGBRenderTarget = 1 << 17;
constexpr int kTextureCreateClearAlphaZero = 1 << 18;
constexpr int kTextureCreateClearDepthZero = 1 << 19;
constexpr int kTextureCreateClearWhite = 1 << 20;
// Private creation flag for streamed file textures: no CPU staging copy, and the resident mip range changes only
// through ApplyStreamedResidency.
constexpr int kTextureCreateStreamed = 1 << 21;

// One decoded mip of a streamed texture, tightly packed in the texture's native format.
struct StreamedMipDX12
{
	const void *bytes;
	uint32 size;
};

class IMatSysBackendDX12
{
public:
	// Physical size is already resolved by the material system. Flags are ordinary TEXTURE_CREATE_* flags.
	virtual ShaderAPITextureHandle_t CreateMaterialRenderTarget( int width, int height, ImageFormat format,
	    int mipLevels, int flags, bool allowUAV, const char *name, const char *group ) = 0;
	virtual void SetGeometryReplay( const GeometryReplayDX12 &replay, StateSnapshot_t snapshot ) = 0;
	virtual void SetGeometryReplayObject( uint32 object ) = 0;
	virtual void PublishFrameMotion( ShaderAPITextureHandle_t vectors, const FrameMotionDX12 &motion ) = 0;

	// Scene views refer to the existing attachments on the recording owner.
	virtual SceneComputeViewsDX12 ResolveSceneComputeViews() = 0;

	// Sampling is mode-owned, stable on the producer until the queue drains for a mode change.
	virtual void GetSceneSampling( uint32 &samples, uint32 &quality ) const = 0;
	virtual bool ReserveMaterialComputeDispatch( uint32 uploadBytes ) = 0;
	virtual bool IsComputeSnapshot( StateSnapshot_t snapshot ) const = 0;
	virtual void DispatchMaterialPass( const ComputeDispatchDX12 &dispatch ) = 0;
	virtual bool ResolveTextureView( ShaderAPITextureHandle_t handle, const TextureViewDX12 &view, bool writable,
	    ResolvedComputeViewDX12 &out ) = 0;
	virtual void SetPassState( const RenderPassStateDX12 &state ) = 0;
	virtual void OverrideDepthFunc( bool enable, ShaderDepthFunc_t func ) = 0;
	virtual void SetDepthAttachment( ShaderAPITextureHandle_t depth, DepthAccessDX12 access ) = 0;
	virtual void ClearDepthRect( const Rect_t &rect, float depth ) = 0;
	virtual void RecordExternalCommand( ExternalCommandFnDX12 callback, const ExternalTextureDX12 *textures,
	    uint32 count, const void *payload, uint32 size ) = 0;
	virtual void OverrideStencil( const StencilStateDX12 *state ) = 0;
	virtual void SceneInputsChanged() = 0;
	virtual void DrawIndexedIndirect( IComputeBuffer *arguments, uint32 byteOffset, const ComputeBufferView &instances ) = 0;

	// Streamed textures are numbered in the file's mips: mip 0 is width x height and the chain has fileMips levels.
	// The resident range is [firstMip, fileMips); mips[i] holds file mip firstMip + i. The format must be native.
	// BindTexture and read-only ResolveTextureView stamp the bind tick in bindStamps[0] and, inside a pin,
	// in bindStamps[1]. The caller keeps the stamps alive until the texture is deleted.
	virtual ShaderAPITextureHandle_t CreateStreamedTexture( int width, int height, int fileMips, ImageFormat format,
	    int flags, int firstMip, const StreamedMipDX12 *mips, volatile int32 *bindStamps, const char *name,
	    const char *group ) = 0;
	// Moves the resident top to firstMip behind the same handle: kept mips are copied on the GPU, finer mips come
	// from mips (file mip firstMip + i, count entries), coarser ones are dropped. The old resource retires by fence.
	// On failure the texture keeps its current range.
	virtual bool ApplyStreamedResidency( ShaderAPITextureHandle_t handle, int firstMip, const StreamedMipDX12 *mips,
	    int count ) = 0;
	// DXGI local-segment usage and budget, and the bytes committed to streamed textures. Any thread.
	virtual bool QueryTextureStreamingMemory( uint64 &usage, uint64 &budget, uint64 &streamed ) = 0;
	// Recording owner: the tick streamed-texture binds stamp, and whether they happen inside a streaming pin.
	virtual void SetTextureStreamingBindState( int tick, bool pinned ) = 0;
};
} // namespace shaderapidx12
