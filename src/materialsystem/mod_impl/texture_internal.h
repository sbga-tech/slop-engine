// Share texture descriptors and owner-only storage across texture, target and LUT code.
#pragma once

#include "mod_core.h"
#include "texture_layout.h"
#include "tier1/utlstring.h"
#include "tier1/utlvector.h"

namespace materialsystem_mod
{
struct TextureAccess
{
	using State = CTexture::State;

	static State &Data( ITexture &texture ) { return *static_cast<CTexture &>( texture ).m_State; }

	static const State &Data( const ITexture &texture ) { return *static_cast<const CTexture &>( texture ).m_State; }
};

struct MaterialTransaction
{
	MaterialTransaction() { BeginMaterialTransaction(); }

	~MaterialTransaction() { EndMaterialTransaction(); }

	MaterialTransaction( const MaterialTransaction & ) = delete;
	MaterialTransaction &operator=( const MaterialTransaction & ) = delete;
};

struct TextureResource
{
	uint32 type;
	int offset, size;
};

struct TargetRequest
{
	int width = 0, height = 0;
	RenderTargetSizeMode_t size = RT_SIZE_DEFAULT;
	ImageFormat format = IMAGE_FORMAT_UNKNOWN;
	MaterialRenderTargetDepth_t depth = MATERIAL_RT_DEPTH_SHARED;
	uint32 textureFlags = 0, targetFlags = 0;
	uint32 gpuFlags = 0;
	bool explicitRT = false;
};

enum SceneAttachment : uint8
{
	SceneColor,
	SceneDepth,
	SceneStencil,
	SceneAttachmentCount
};

// Runtime-only texture state. The public TEXTUREFLAGS_* values are the VTF file format's, so runtime state has its
// own field.
enum TextureRuntimeFlags_t : uint32
{
	kTextureStagingMemory = 1 << 2,
	kTextureImmediateCleanup = 1 << 3,
	kTextureIgnorePicmip = 1 << 4,
};

// Mips a streamed texture loads below its finest allowed mip, as L4D2's coarse VTF streaming did.
constexpr int kStreamingStartMipmap = 3;

struct CTexture::State
{
	// Registry and descriptors are mutated only on main at quiescence, with the immediate owner acquired.
	// Handles can be read on replay; packet references are atomic.
	enum class Source : uint8
	{
		File,
		Procedural,
		Bits,
		Target,
		Lightmap
	};
	CUtlString m_Name, m_Group;
	CInterlockedInt m_Refs{ 0 };
	// Streaming ticks (tenths of a second) of the last bind, and of the last bind inside a streaming pin. The backend
	// writes them on the recording owner (CreateStreamedTexture); main reads them.
	volatile int32 m_BindStamps[2]{};
	Source m_Source = Source::File;
	TextureExtent m_Mapping, m_Actual;
	ImageFormat m_Format = IMAGE_FORMAT_RGBA8888, m_SourceFormat = IMAGE_FORMAT_RGBA8888;
	int m_Frames = 1, m_Mips = 1, m_AuthoredMips = 1, m_AuthoredFaces = 1;
	int m_MipBias = 0, m_LODOverride = 0, m_DimensionLimit = -1;
	// Exclusion registry limit for this texture (script or ForceExcludeOverride); 2019's m_nDesiredDimensionLimit.
	int m_ExcludedDimensionLimit = -1;
	// 2019's temp-exclude state: SET counts as excluded even when its limit matches the normal one.
	bool m_TempExcluded = false;
	int m_TempDimensionLimit = -1; // 2019's m_nDesiredTempDimensionLimit.
	uint32 m_Flags = 0, m_CreationFlags = 0, m_RuntimeFlags = 0;
	uint64 m_Revision = 0;
	bool m_Complain = true, m_LoadFailed = false, m_ForcedError = false, m_Warned = false;
	bool m_Standard = false, m_DepthOnly = false;
	Vector m_Reflectivity{ 0.5f, 0.5f, 0.5f };
	CUtlVector<ShaderAPITextureHandle_t> m_Handles;
	ShaderAPITextureHandle_t m_DepthHandle = SHADER_RENDERTARGET_NONE;
	TargetRequest m_Target;
	SceneAttachment m_SceneAttachment = SceneAttachmentCount;
	ITextureRegenerator *m_Regenerator = nullptr;
	CUtlVector<byte> m_SourceBits;
	int m_LowWidth = 0, m_LowHeight = 0;
	CUtlVector<byte> m_LowRGB, m_ResourceBytes;
	CUtlVector<TextureResource> m_Resources;
	int m_LightmapPage = -1;
	// Streamed file textures (texture_streaming.cpp). Main owns these; m_MipBias is the resident top the producer
	// has committed to the queue. m_StreamTop is the finest mip settings allow, m_CoarseTop the coarsest it keeps.
	bool m_Streamed = false;
	int m_StreamTop = 0, m_CoarseTop = 0, m_PendingTop = -1;
	CInterlockedInt m_StreamFailed{ 0 }; // Set by replay when the backend could not apply a residency change.
	VtfStreamLayout_t m_Layout{};
};

using TextureState = TextureAccess::State;

void NormalizeTextureName( const char *name, char *normalized, int capacity );
void TextureFilename( const CTexture &texture, char *filename, int capacity );
CTexture *FindTextureObject( const char *name );
CTexture &NewTextureObject( const char *name, const char *group, const char *unnamedPrefix );
CUtlVector<CTexture *> &TextureObjects();
CTexture &MakeProceduralTexture( const char *name, const char *group, TextureExtent size, ImageFormat format,
    uint32 flags );
void RetireTexture( CTexture &texture );
void ReleaseTextureStorage( TextureState &state );
void WarnTexture( TextureState &state, const char *message );
uint32 TextureAlphaFlags( ImageFormat format );

shaderapidx12::IMatSysBackendDX12 &TextureBackend();
void ReadNativeTextureExtent( TextureState &state );
void SetTextureSampler( const TextureState &state, ShaderAPITextureHandle_t handle );
bool DownloadTextureNow( CTexture &texture, Rect_t *rect, uint32 flags );
bool QueueProceduralSubrect( CTexture &texture, const Rect_t &rect );
bool UploadFileTexture( CTexture &texture, const CVtfReader &reader );

// Texture streaming (texture_streaming.cpp). Main thread unless noted.
bool TextureStreamingEnabled();
// Whether a parsed file texture streams, and the coarsest and finest file mips it would keep.
bool SelectStreamedRange( const TextureState &state, const CVtfReader &reader, int &coarseTop );
bool UploadStreamedTexture( CTexture &texture, const CVtfReader &reader, int coarseTop );
void TrackStreaming( CTexture &texture );
void ForgetStreaming( CTexture &texture );
void SetTextureStreamingPinDepth( bool pinned ); // Recording owner.
void ShutdownTextureStreaming();
void UpdateStreamedTextures(); // From UpdateTextureStreaming, once per frame after the queued frame began.
bool AllocateTargetStorage( CTexture &texture, bool allocate = true );
void ResolveTemporaryTarget( ITexture &texture );
void ShutdownTextureUpload();

void CacheStandardRenderTargets();
void ForgetStandardRenderTargets();
ITexture *StandardRenderTarget( StandardTextureId_t id );
ITexture *ActiveColorCorrectionTexture( int slot );
void ReplayColorCorrectionUpload( ColorCorrectionHandle_t handle, const void *colors );
} // namespace materialsystem_mod
