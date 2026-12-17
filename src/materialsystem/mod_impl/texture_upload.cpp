// Load mounted images and stage regenerators and uploads.

#include "texture_internal.h"
#include "mod_queue.h"
#include "filesystem.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "materialsystem/materialsystem_config.h"
#include "shaderapi/IShaderDevice.h"
#include "shaderapi/ishaderapi.h"
#include "../shaderapidx12/matsys_backend_dx12.h"
#include "tier1/utlbuffer.h"

namespace materialsystem_mod
{
namespace
{
// CPU staging images belong to the current recording owner and to the producer, respectively.
IVTFTexture *s_Staging, *s_ProducerStaging;

class CProceduralStaging
{
public:
	explicit CProceduralStaging( IVTFTexture *&scratch )
	    : m_Scratch( scratch ), m_Image( scratch ? scratch : CreateVTFTexture() )
	{
		m_Scratch = nullptr;
	}

	~CProceduralStaging()
	{
		// A nested regenerator can have returned its own scratch image since we borrowed this one.
		if ( m_Scratch )
			DestroyVTFTexture( m_Scratch );
		m_Scratch = m_Image;
	}

	IVTFTexture *Image() const { return m_Image; }

private:
	IVTFTexture *&m_Scratch;
	IVTFTexture *m_Image;
};

int CreationFlags( uint32 flags, uint32 runtimeFlags, bool managed )
{
	int result = managed ? TEXTURE_CREATE_MANAGED : 0;
	if ( flags & TEXTUREFLAGS_ENVMAP )
		result |= TEXTURE_CREATE_CUBEMAP;
	if ( runtimeFlags & kTextureStagingMemory )
		result = ( result & ~TEXTURE_CREATE_MANAGED ) | TEXTURE_CREATE_SYSMEM;
	if ( flags & TEXTUREFLAGS_VERTEXTEXTURE )
		result |= TEXTURE_CREATE_VERTEXTEXTURE;
	if ( flags & TEXTUREFLAGS_POINTSAMPLE )
		result |= TEXTURE_CREATE_UNFILTERABLE_OK;
	if ( flags & TEXTUREFLAGS_SRGB )
		result |= TEXTURE_CREATE_SRGB;
	return result;
}

bool AllocateImages( TextureState &state, int creationFlags )
{
	const TextureExtent size = state.m_Actual;
	const bool filter = !( creationFlags & TEXTURE_CREATE_UNFILTERABLE_OK );
	const ImageFormat native = g_pShaderAPI->GetNearestSupportedFormat( state.m_SourceFormat, filter );
	if ( native != state.m_SourceFormat && state.m_SourceFormat >= IMAGE_FORMAT_R8 )
		return false; // There is no SDK conversion table entry for these formats.

	state.m_Format = native;
	state.m_Handles.SetCount( state.m_Frames );
	state.m_Handles.FillWithValue( INVALID_SHADERAPI_TEXTURE_HANDLE );
	for ( ShaderAPITextureHandle_t &handle : state.m_Handles )
	{
		handle = g_pShaderAPI->CreateTexture( size.width, size.height, size.depth, native, state.m_Mips, 1,
		    creationFlags, state.m_Name.Get(), state.m_Group.Get() );
		if ( !handle )
		{
			ReleaseTextureStorage( state );
			return false;
		}
	}
	return true;
}

int MipSkip( const TextureState &state, const CVtfReader *reader = nullptr )
{
	const TextureExtent top = state.m_Mapping;
	const uint32 flags = state.m_Flags;
	const auto &caps = HardwareCaps();
	int maxWidth = caps.MaxTextureWidth(), maxHeight = caps.MaxTextureHeight();
	int bias = 0;
	if ( !( flags & TEXTUREFLAGS_NOLOD ) &&
	    !( state.m_RuntimeFlags & ( kTextureIgnorePicmip | kTextureStagingMemory ) ) )
	{
		bias = static_cast<int>( g_config.skipMipLevels );
		if ( const auto *resource = reader ? reader->FindVtfResource( VTF_RESOURCE_LOD ) : nullptr )
		{
			const auto bytes = resource->m_Data;
			if ( bytes.m_nSize == sizeof( TextureLODControlSettings_t ) && bytes.m_pData[0] && bytes.m_pData[1] )
			{
				const int width = 1 << Min( 16, static_cast<int>( bytes.m_pData[0] ) );
				const int height = 1 << Min( 16, static_cast<int>( bytes.m_pData[1] ) );
				int skip = 0;
				while ( skip + 1 < state.m_AuthoredMips &&
				    ( ( top.width >> skip ) > width || ( top.height >> skip ) > height ) )
					++skip;
				bias += skip;
			}
		}
	}
	bias = clamp( bias - state.m_LODOverride, 0, state.m_AuthoredMips - 1 );
	if ( state.m_DimensionLimit > 0 )
	{
		maxWidth = Min( maxWidth, state.m_DimensionLimit );
		maxHeight = Min( maxHeight, state.m_DimensionLimit );
	}
	while ( bias + 1 < state.m_AuthoredMips &&
	    ( ( top.width >> bias ) > maxWidth || ( top.height >> bias ) > maxHeight ||
	        ( top.depth >> bias ) > D3D12_REQ_TEXTURE3D_U_V_OR_W_DIMENSION ) )
		++bias;
	return bias;
}

void StoreFileMetadata( TextureState &state, const CVtfReader &reader )
{
	const auto &info = reader.GetInfo();
	state.m_Reflectivity.Init( info.m_Reflectivity[0], info.m_Reflectivity[1], info.m_Reflectivity[2] );
	state.m_Resources.RemoveAll();
	state.m_ResourceBytes.RemoveAll();
	for ( int i = 0; i < reader.GetResourceCount(); ++i )
	{
		const auto &resource = *reader.GetResource( i );
		switch ( resource.m_nTag )
		{
		case VTF_RESOURCE_PARTICLE_SHEET:
		case VTF_RESOURCE_HOTSPOT:
		case VTF_RESOURCE_CRC:
		case VTF_RESOURCE_KVD:
		case VTF_RESOURCE_LOD:
		case VTF_RESOURCE_PCC:
		case VTF_RESOURCE_TS0:
			break;
		default:
			continue;
		}
		if ( !resource.m_Data.m_nSize )
			continue;
		const int size = static_cast<int>( resource.m_Data.m_nSize );
		const int offset = state.m_ResourceBytes.AddMultipleToTail( size, resource.m_Data.m_pData );
		state.m_Resources.AddToTail( { resource.m_nTag | ( resource.m_nFlags << 24 ), offset, size } );
	}

	state.m_LowRGB.RemoveAll();
	state.m_LowWidth = state.m_LowHeight = 0;
	const auto thumbnail = reader.GetThumbnail();
	if ( thumbnail.m_pData && info.m_ThumbnailFormat < IMAGE_FORMAT_R8 )
	{
		const int width = info.m_nThumbnailWidth, height = info.m_nThumbnailHeight;
		state.m_LowRGB.SetCount( width * height * 3 );
		if ( ImageLoader::ConvertImageFormat( thumbnail.m_pData, info.m_ThumbnailFormat, state.m_LowRGB.Base(),
		         IMAGE_FORMAT_RGB888, width, height ) )
		{
			state.m_LowWidth = width;
			state.m_LowHeight = height;
		}
	}
}

bool UploadImage( int mip, int face, TextureExtent size, ImageFormat src, ImageFormat dst, const byte *bytes,
    byte *integerHDR = nullptr )
{
	const size_t slice = TextureLayout( src ).Slice( size );
	for ( int z = 0; z < size.depth; ++z )
	{
		const byte *source = bytes + z * slice;
		if ( integerHDR )
		{
			byte *normalized = integerHDR + slice;
			if ( !ImageLoader::ConvertImageFormat( source, src, integerHDR, IMAGE_FORMAT_RGBA16161616,
			         size.width, size.height ) ||
			    !ImageLoader::ConvertImageFormat( integerHDR, IMAGE_FORMAT_RGBA16161616, normalized, dst,
			        size.width, size.height ) )
				return false;
			source = normalized;
		}
		g_pShaderAPI->TexImage2D( mip, face, dst, z, size.width, size.height, src, false,
		    const_cast<byte *>( source ) );
	}
	return true;
}

bool UploadBits( TextureState &state )
{
	state.m_MipBias = MipSkip( state );
	state.m_Actual = MipExtent( state.m_Mapping, state.m_MipBias );
	state.m_Mips = state.m_AuthoredMips - state.m_MipBias;
	if ( !AllocateImages( state, CreationFlags( state.m_Flags, state.m_RuntimeFlags, false ) ) )
		return false;

	const auto layout = TextureLayout( state.m_SourceFormat );
	const byte *data = state.m_SourceBits.Base();
	for ( int mip = 0; mip < state.m_AuthoredMips; ++mip )
	{
		const TextureExtent size = MipExtent( state.m_Mapping, mip );
		if ( mip >= state.m_MipBias )
		{
			if ( mip == state.m_MipBias )
				g_pShaderAPI->ModifyTexture( state.m_Handles[0] );
			if ( !UploadImage( mip - state.m_MipBias, 0, size, state.m_SourceFormat, state.m_Format, data ) )
				return false;
		}
		data += layout.Bytes( size );
	}
	SetTextureSampler( state, state.m_Handles[0] );
	return true;
}

Rect_t ScaleRect( const Rect_t &rect, int mip, TextureExtent size, int block )
{
	const int scale = 1 << mip;
	const int left = ( rect.x / scale ) / block * block;
	const int top = ( rect.y / scale ) / block * block;
	const int right = Min( size.width, ( ( rect.x + rect.width + scale * block - 1 ) / ( scale * block ) ) * block );
	const int bottom = Min( size.height, ( ( rect.y + rect.height + scale * block - 1 ) / ( scale * block ) ) * block );
	return { left, top, right - left, bottom - top };
}

bool UploadProcedural( CTexture &texture, Rect_t *rect )
{
	auto &state = TextureAccess::Data( texture );
	const int bias = MipSkip( state );
	const TextureExtent size = MipExtent( state.m_Mapping, bias );
	const bool allocate = state.m_Handles.IsEmpty() || bias != state.m_MipBias;
	if ( allocate )
	{
		state.m_MipBias = bias;
		state.m_Actual = size;
		state.m_Mips = state.m_AuthoredMips - bias;
		ReleaseTextureStorage( state );
		if ( !AllocateImages( state, CreationFlags( state.m_Flags, state.m_RuntimeFlags, false ) | TEXTURE_CREATE_DYNAMIC ) )
			return false;
	}
	if ( !state.m_Regenerator )
	{
		if ( allocate )
			SetTextureSampler( state, state.m_Handles[0] );
		return true;
	}
	if ( state.m_SourceFormat >= IMAGE_FORMAT_R8 )
	{
		WarnTexture( state, "regenerators require an SDK staging format" );
		return false;
	}

	CProceduralStaging staging( s_Staging );
	IVTFTexture *vtf = staging.Image();
	const bool initialized = vtf->Init( size.width, size.height, size.depth, state.m_SourceFormat,
	    static_cast<int>( state.m_Flags ), state.m_Frames, state.m_Mips );
	if ( initialized )
	{
		const auto layout = TextureLayout( state.m_SourceFormat );
		const Rect_t full{ 0, 0, size.width, size.height };
		Rect_t region = rect && !allocate ? ScaleRect( *rect, bias, size, layout.block ) : full;
		Rect_t requested = region;
		if ( region.width > 0 && region.height > 0 )
		{
			state.m_Regenerator->RegenerateTextureBits( &texture, vtf, &requested );
			g_pShaderAPI->ModifyTexture( state.m_Handles[0] );
			if ( region.x == 0 && region.y == 0 && region.width == size.width && region.height == size.height )
				g_pShaderAPI->TexImageFromVTF( vtf, 0 );
			else
			{
				for ( int mip = 0; mip < state.m_Mips; ++mip )
				{
					const TextureExtent level = MipExtent( size, mip );
					const Rect_t sub = ScaleRect( region, mip, level, layout.block );
					if ( sub.width <= 0 || sub.height <= 0 )
						continue;
					for ( int face = 0; face < ( texture.IsCubeMap() ? 6 : 1 ); ++face )
					{
						for ( int z = 0; z < level.depth; ++z )
						{
							const size_t row = layout.Row( level.width );
							byte *bits = vtf->ImageData( 0, face, mip ) + z * layout.Slice( level ) +
							    ( sub.y / layout.block ) * row + ( sub.x / layout.block ) * layout.bytes;
							g_pShaderAPI->TexSubImage2D( mip, face, sub.x, sub.y, z, sub.width, sub.height,
							    state.m_SourceFormat, vtf->RowSizeInBytes( mip ), false, bits );
						}
					}
				}
			}
		}
		if ( allocate )
			SetTextureSampler( state, state.m_Handles[0] );
	}
	return initialized;
}
} // namespace

bool QueueProceduralSubrect( CTexture &texture, const Rect_t &rect )
{
	if ( IsRenderOwner() )
		return false;

	const auto &state = TextureAccess::Data( texture );
	// Only an update to existing storage can be asynchronous; creation and multi-subresource downloads
	// keep their current result and upload semantics.
	if ( state.m_Source != TextureState::Source::Procedural || !state.m_Regenerator || state.m_Handles.IsEmpty() ||
	    state.m_Actual.depth != 1 || texture.IsCubeMap() || state.m_Mips != 1 || state.m_Frames != 1 ||
	    state.m_SourceFormat >= IMAGE_FORMAT_R8 || MipSkip( state ) != state.m_MipBias )
		return false;

	const auto layout = TextureLayout( state.m_SourceFormat );
	const TextureExtent size = state.m_Actual;
	const Rect_t region = ScaleRect( rect, state.m_MipBias, size, layout.block );
	if ( region.width <= 0 || region.height <= 0 )
		return true;

	CProceduralStaging staging( s_ProducerStaging );
	IVTFTexture *vtf = staging.Image();
	if ( !vtf->Init( size.width, size.height, 1, state.m_SourceFormat, static_cast<int>( state.m_Flags ), 1, 1 ) )
		return false;
	Rect_t requested = region;
	state.m_Regenerator->RegenerateTextureBits( &texture, vtf, &requested );

	const size_t stride = layout.Row( region.width );
	const int rows = ( region.height + layout.block - 1 ) / layout.block;
	const size_t sourceStride = vtf->RowSizeInBytes( 0 );
	const byte *source = vtf->ImageData( 0, 0, 0 ) +
	    ( region.y / layout.block ) * sourceStride + ( region.x / layout.block ) * layout.bytes;
	auto &slot = ProducerFrame();
	auto *bytes = static_cast<byte *>( AllocateGeometry( slot, rows * stride, 1 ) );
	if ( stride == sourceStride )
		memcpy( bytes, source, rows * stride );
	else
		for ( int row = 0; row < rows; ++row )
			memcpy( bytes + row * stride, source + row * sourceStride, stride );

	RetainPacketTexture( slot, &texture );
	auto *upload = static_cast<packet::TextureUpload *>( AppendPacket(
	    slot, PacketTag::TextureUpload, sizeof( packet::TextureUpload ) ) );
	*upload = { &texture, { region.x, region.y, region.width, region.height }, state.m_SourceFormat,
	    static_cast<int>( stride ), bytes };
	return true;
}

void ReplayTextureUpload( const packet::TextureUpload &upload )
{
	const auto &r = upload.region;
	const auto &handles = TextureAccess::Data( *upload.texture ).m_Handles;
	if ( handles.IsEmpty() )
		return;
	g_pShaderAPI->ModifyTexture( handles[0] );
	g_pShaderAPI->TexSubImage2D( 0, 0, r.x, r.y, 0, r.w, r.h, upload.format, upload.stride, false,
	    const_cast<void *>( upload.bytes ) );
}

void ShutdownTextureUpload()
{
	if ( s_Staging )
	{
		DestroyVTFTexture( s_Staging );
		s_Staging = nullptr;
	}
	if ( s_ProducerStaging )
	{
		DestroyVTFTexture( s_ProducerStaging );
		s_ProducerStaging = nullptr;
	}
}

void ReadNativeTextureExtent( TextureState &state )
{
	shaderapidx12::ResolvedComputeViewDX12 view;
	if ( HasTextureBackend() && TextureBackend().ResolveTextureView( state.m_Handles[0], { 0, 1 }, false, view ) )
	{
		// Existing DX12 low-memory policy can drop authored top mips or shorten legacy bloom targets.
		const auto desc = view.resource->GetDesc();
		state.m_Actual = { static_cast<int>( desc.Width ), static_cast<int>( desc.Height ), state.m_Actual.depth };
		state.m_MipBias += state.m_Mips - desc.MipLevels;
		state.m_Mips = desc.MipLevels;
	}
}

void SetTextureSampler( const TextureState &state, ShaderAPITextureHandle_t handle )
{
	if ( handle <= 0 )
		return;
	g_pShaderAPI->ModifyTexture( handle );
	const uint32 flags = state.m_Flags;
	const auto wrap = [flags]( uint32 clampFlag )
	{
		return ( flags & TEXTUREFLAGS_BORDER ) ? SHADER_TEXWRAPMODE_BORDER :
		    ( flags & clampFlag )              ? SHADER_TEXWRAPMODE_CLAMP :
		                                         SHADER_TEXWRAPMODE_REPEAT;
	};
	g_pShaderAPI->TexWrap( SHADER_TEXCOORD_S, wrap( TEXTUREFLAGS_CLAMPS ) );
	g_pShaderAPI->TexWrap( SHADER_TEXCOORD_T, wrap( TEXTUREFLAGS_CLAMPT ) );
	g_pShaderAPI->TexWrap( SHADER_TEXCOORD_U, wrap( TEXTUREFLAGS_CLAMPU ) );
	const bool point = ( flags & TEXTUREFLAGS_POINTSAMPLE ) || !g_config.bFilterTextures;
	const auto mag = point ? SHADER_TEXFILTERMODE_NEAREST : SHADER_TEXFILTERMODE_LINEAR;
	auto min = mag;
	if ( state.m_Mips > 1 && g_config.bMipMapTextures )
	{
		if ( point )
			min = SHADER_TEXFILTERMODE_NEAREST_MIPMAP_NEAREST;
		else if ( ( flags & TEXTUREFLAGS_ANISOTROPIC ) || g_config.m_nForceAnisotropicLevel > 1 )
			min = SHADER_TEXFILTERMODE_ANISOTROPIC;
		else if ( ( flags & TEXTUREFLAGS_TRILINEAR ) || g_config.m_nForceAnisotropicLevel == 1 )
			min = SHADER_TEXFILTERMODE_LINEAR_MIPMAP_LINEAR;
		else
			min = SHADER_TEXFILTERMODE_LINEAR_MIPMAP_NEAREST;
	}
	g_pShaderAPI->TexMinFilter( min );
	g_pShaderAPI->TexMagFilter( mag );
}

// Header fields every file upload keeps, streamed or whole.
static void StoreFileInfo( TextureState &state, const VtfInfo_t &info )
{
	state.m_Mapping = { info.m_nWidth, info.m_nHeight, info.m_nDepth };
	state.m_Flags = info.m_nFlags | state.m_CreationFlags;
	state.m_Flags &= ~( TEXTUREFLAGS_PROCEDURAL | TEXTUREFLAGS_RENDERTARGET | TEXTUREFLAGS_DEPTHRENDERTARGET );
	state.m_SourceFormat = info.m_Format;
	state.m_Frames = info.m_nFrameCount;
	state.m_AuthoredMips = info.m_nMipCount;
	state.m_AuthoredFaces = info.m_nFaceCount;
}

// Reads the VTF header, then the coarse prefix of a streamed texture or the whole file of any other, and decodes
// what was read. coarseTop is the first resident mip of a streamed texture, or -1.
static const char *ReadFileTexture( TextureState &state, const char *filename, CUtlBuffer &bytes, CVtfReader &reader,
    int &coarseTop )
{
	coarseTop = -1;
	// Map-owned files arrive whole from the engine and load whole.
	if ( ReadMapFile( filename, bytes ) )
		return reader.Load( bytes.Base(), bytes.TellMaxPut() );
	FileHandle_t file = g_pFullFileSystem->Open( filename, "rb" );
	if ( !file )
		return "not found";
	const size_t fileSize = g_pFullFileSystem->Size( file );
	size_t have = 0;
	bool readOk = fileSize <= INT_MAX;
	const auto readTo = [&]( size_t end )
	{
		end = Min( end, fileSize );
		if ( !readOk || end <= have )
			return;
		bytes.EnsureCapacity( static_cast<int>( end ) );
		const int count = static_cast<int>( end - have );
		readOk = g_pFullFileSystem->Read( static_cast<byte *>( bytes.Base() ) + have, count, file ) == count;
		have = end;
	};
	constexpr size_t kHeaderGuess = 16 * 1024;
	readTo( TextureStreamingEnabled() ? kHeaderGuess : fileSize );
	const char *error = readOk ? reader.ParseHeader( bytes.Base(), have, fileSize ) : "read failed";
	while ( error == kVtfNeedMoreBytes && readOk && have < fileSize && reader.HeaderBytes() > have )
	{
		readTo( reader.HeaderBytes() );
		error = readOk ? reader.ParseHeader( bytes.Base(), have, fileSize ) : "read failed";
	}
	if ( !error )
	{
		StoreFileInfo( state, reader.GetInfo() );
		int top = -1;
		const bool streamed = SelectStreamedRange( state, reader, top );
		readTo( streamed ? reader.PrefixBytes( top ) : fileSize );
		// The buffer may have moved; parse the same bytes again.
		error = readOk ? reader.ParseHeader( bytes.Base(), have, fileSize ) : "read failed";
		if ( !error )
			error = reader.DecodeFrom( streamed ? top : 0 );
		if ( !error && streamed )
			coarseTop = top;
	}
	g_pFullFileSystem->Close( file );
	return error == kVtfNeedMoreBytes ? "truncated header" : error;
}

bool SelectStreamedRange( const TextureState &state, const CVtfReader &reader, int &coarseTop )
{
	const VtfInfo_t &info = reader.GetInfo();
	VtfStreamLayout_t layout;
	if ( !TextureStreamingEnabled() || !g_pShaderDevice->IsUsingGraphics() || !HasTextureBackend() ||
	    state.m_DimensionLimit == 0 || info.m_nDepth != 1 ||
	    ( state.m_Flags & ( TEXTUREFLAGS_NOMIP | TEXTUREFLAGS_ENVMAP | TEXTUREFLAGS_VERTEXTEXTURE ) ) ||
	    !reader.GetStreamLayout( layout ) )
		return false;
	// UI and cube maps always load whole. Vertex textures are bound where no bind stamp is taken.
	const char *group = state.m_Group.Get();
	if ( !V_strcmp( group, TEXTURE_GROUP_VGUI ) || !V_strcmp( group, TEXTURE_GROUP_CUBE_MAP ) ||
	    !V_strcmp( group, TEXTURE_GROUP_SKYBOX ) )
		return false;
	// Streamed mips upload unconverted.
	const bool filter = !( state.m_Flags & TEXTUREFLAGS_POINTSAMPLE );
	if ( g_pShaderAPI->GetNearestSupportedFormat( info.m_Format, filter ) != info.m_Format ||
	    ( info.m_Format == IMAGE_FORMAT_RGBA16161616F && HardwareCaps().GetHDRType() == HDR_TYPE_INTEGER ) )
		return false;
	// Keep at least a 64-texel top and two mips resident, so the sampler's mip filtering never changes.
	const int top = MipSkip( state, &reader );
	int floor = top;
	while ( floor + 1 < info.m_nMipCount && Max( info.m_nWidth >> ( floor + 1 ), info.m_nHeight >> ( floor + 1 ) ) >= 64 )
		++floor;
	coarseTop = Min( Min( top + kStreamingStartMipmap, floor ), info.m_nMipCount - 2 );
	return coarseTop > top;
}

bool UploadStreamedTexture( CTexture &texture, const CVtfReader &reader, int coarseTop )
{
	auto &state = TextureAccess::Data( texture );
	const VtfInfo_t &info = reader.GetInfo();
	ReleaseTextureStorage( state );
	state.m_Streamed = false;
	state.m_StreamTop = MipSkip( state, &reader );
	state.m_CoarseTop = coarseTop;
	state.m_PendingTop = -1;
	state.m_StreamFailed = 0;
	reader.GetStreamLayout( state.m_Layout );
	StoreFileMetadata( state, reader );
	shaderapidx12::StreamedMipDX12 mips[16];
	for ( int mip = coarseTop; mip < info.m_nMipCount; ++mip )
	{
		const VtfBytes_t image = reader.GetImage( mip, 0, 0 );
		mips[mip - coarseTop] = { image.m_pData, static_cast<uint32>( image.m_nSize ) };
	}
	const auto handle = TextureBackend().CreateStreamedTexture( info.m_nWidth, info.m_nHeight, info.m_nMipCount,
	    info.m_Format, CreationFlags( state.m_Flags, state.m_RuntimeFlags, true ), coarseTop, mips,
	    state.m_BindStamps, state.m_Name.Get(), state.m_Group.Get() );
	if ( !handle )
	{
		WarnTexture( state, "could not allocate image storage" );
		return false;
	}
	state.m_Format = info.m_Format;
	state.m_Handles.AddToTail( handle );
	state.m_Streamed = true;
	state.m_MipBias = coarseTop;
	state.m_Actual = MipExtent( state.m_Mapping, coarseTop );
	state.m_Mips = info.m_nMipCount - coarseTop;
	SetTextureSampler( state, handle );
	TrackStreaming( texture );
	return true;
}

bool UploadFileTexture( CTexture &texture, const CVtfReader &reader )
{
	auto &state = TextureAccess::Data( texture );
	const VtfInfo_t &info = reader.GetInfo();
	StoreFileInfo( state, info );
	state.m_Streamed = false;
	const bool cube = texture.IsCubeMap();
	const bool mipmapped = !( state.m_Flags & TEXTUREFLAGS_NOMIP ) &&
	    ( !cube || HardwareCaps().SupportsMipmappedCubemaps() );
	const auto range = SelectVtfUpload( info, MipSkip( state ), mipmapped, cube );
	state.m_MipBias = range.firstMip;
	state.m_Actual = MipExtent( state.m_Mapping, state.m_MipBias );
	state.m_Mips = range.mipCount;
	StoreFileMetadata( state, reader );
	if ( !g_pShaderDevice->IsUsingGraphics() )
	{
		state.m_Format = info.m_Format;
		return true; // CPU metadata is available to early materials; SetMode uploads the registered texture later.
	}
	if ( state.m_DimensionLimit == 0 )
		return true; // Whitelisted exclusion: keep metadata, but sample the manager's error image.
	ReleaseTextureStorage( state );
	const uint32 uploadFlags = cube ? state.m_Flags : state.m_Flags & ~TEXTUREFLAGS_ENVMAP;
	if ( !AllocateImages( state, CreationFlags( uploadFlags, state.m_RuntimeFlags, state.m_Frames == 1 ) ) )
	{
		WarnTexture( state, "could not allocate image storage" );
		return false;
	}
	// Integer HDR uses the SDK's fixed-point normalization even when the resident image is still fp16.
	// Keep the decoded asset immutable and reuse two slice buffers across all frames, faces and mips.
	CUtlVector<uint16> integerHDR;
	if ( info.m_Format == IMAGE_FORMAT_RGBA16161616F && state.m_Format == IMAGE_FORMAT_RGBA16161616F &&
	    HardwareCaps().GetHDRType() == HDR_TYPE_INTEGER )
		integerHDR.SetCount( static_cast<int>( TextureLayout( info.m_Format ).Slice( state.m_Actual ) ) );

	ReadNativeTextureExtent( state );
	for ( int frame = 0; frame < state.m_Frames; ++frame )
	{
		const auto handle = state.m_Handles[frame];
		g_pShaderAPI->ModifyTexture( handle );
		bool uploaded = true;
		const auto emit = [&]( int mip, int face, TextureExtent size, VtfBytes_t bytes )
		{
			uploaded = uploaded && UploadImage( mip, face, size, info.m_Format, state.m_Format, bytes.m_pData, reinterpret_cast<byte *>( integerHDR.Base() ) );
		};
		if ( !VisitVtfFrame( reader, range, frame, emit ) || !uploaded )
		{
			ReleaseTextureStorage( state );
			WarnTexture( state, uploaded ? "inconsistent subresource layout" : "integer HDR conversion failed" );
			return false;
		}
		SetTextureSampler( state, handle );
	}
	return true;
}

bool DownloadTextureNow( CTexture &texture, Rect_t *rect, uint32 flags )
{
	auto &state = TextureAccess::Data( texture );
	if ( !g_pShaderAPI || !g_pShaderAPI->CanDownloadTextures() )
		return false;
	const bool deviceReady = g_pShaderDevice->IsUsingGraphics();
	if ( !deviceReady && state.m_Source != TextureState::Source::File )
		return false;

	++state.m_Revision;
	bool ok = false;
	switch ( state.m_Source )
	{
	case TextureState::Source::Target:
		ok = AllocateTargetStorage( texture );
		break;
	case TextureState::Source::Procedural:
		ok = UploadProcedural( texture, rect );
		break;
	case TextureState::Source::Bits:
		ReleaseTextureStorage( state );
		ok = UploadBits( state );
		break;
	case TextureState::Source::File:
	{
		state.m_CreationFlags |= flags;
		char filename[MAX_PATH];
		TextureFilename( texture, filename, sizeof( filename ) );
		CUtlBuffer bytes;
		CVtfReader reader;
		int coarseTop;
		if ( const char *error = ReadFileTexture( state, filename, bytes, reader, coarseTop ) )
			WarnTexture( state, error );
		else
			ok = coarseTop >= 0 ? UploadStreamedTexture( texture, reader, coarseTop ) :
			                      UploadFileTexture( texture, reader );
		break;
	}
	case TextureState::Source::Lightmap:
		return TextureHandle( &texture ) != INVALID_SHADERAPI_TEXTURE_HANDLE;
	}
	if ( !ok )
		ReleaseTextureStorage( state );
	if ( state.m_LoadFailed == ok )
		state.m_LoadFailed = !ok;
	return ok && deviceReady;
}
} // namespace materialsystem_mod
