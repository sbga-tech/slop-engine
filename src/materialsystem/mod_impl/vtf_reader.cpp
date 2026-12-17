// Reads desktop VTFs without depending on the stock bitmap or VTF libraries.
#include "vtf_reader.h"

#include <algorithm>
#include <limits.h>
#include <memory>
#include <stdlib.h>
#include <string.h>

#include "thirdparty/miniz/miniz.h"
#include "thirdparty/zstd/zstd.h"

namespace materialsystem_mod
{
namespace
{
const char kNeedMoreBytes[] = "VTF header continues past the bytes read";
constexpr uint32_t kFlagAlpha = 0x3000; // One-bit or multi-bit alpha.
constexpr uint32_t kFlagEnvmap = 0x4000;
constexpr uint32_t kInlineResource = 0x02;
constexpr size_t kDictionaryOffset = 80;
constexpr size_t kResourceEntryBytes = 8;
constexpr size_t kMaxImageBytes = INT_MAX; // DX12 upload staging uses an int byte count.
constexpr int kDeflate = 8;
constexpr int kZstd = 93;

// The desktop file is little-endian. File fields can be unaligned.
template <typename T>
T Read( const unsigned char *pData )
{
	T value;
	memcpy( &value, pData, sizeof( value ) );
	return value;
}

struct FormatLayout_t
{
	ImageFormat m_Format = IMAGE_FORMAT_UNKNOWN;
	unsigned int m_nBytes = 0;
	bool m_bBlock = false;

	uint64_t ImageBytes( int nWidth, int nHeight, int nDepth ) const
	{
		if ( m_bBlock )
		{
			nWidth = ( nWidth + 3 ) / 4;
			nHeight = ( nHeight + 3 ) / 4;
		}
		return static_cast<uint64_t>( nWidth ) * nHeight * nDepth * m_nBytes;
	}
};

FormatLayout_t GetDiskFormat( uint32_t nDiskFormat, int nMinor )
{
	// The desktop engines share the first 30 color formats. Below, the two numbering schemes diverge.
	static constexpr FormatLayout_t kCommon[] = {
	    { IMAGE_FORMAT_RGBA8888, 4 },
	    { IMAGE_FORMAT_ABGR8888, 4 },
	    { IMAGE_FORMAT_RGB888, 3 },
	    { IMAGE_FORMAT_BGR888, 3 },
	    { IMAGE_FORMAT_RGB565, 2 },
	    { IMAGE_FORMAT_I8, 1 },
	    { IMAGE_FORMAT_IA88, 2 },
	    { IMAGE_FORMAT_P8, 1 },
	    { IMAGE_FORMAT_A8, 1 },
	    { IMAGE_FORMAT_RGB888_BLUESCREEN, 3 },
	    { IMAGE_FORMAT_BGR888_BLUESCREEN, 3 },
	    { IMAGE_FORMAT_ARGB8888, 4 },
	    { IMAGE_FORMAT_BGRA8888, 4 },
	    { IMAGE_FORMAT_DXT1, 8, true },
	    { IMAGE_FORMAT_DXT3, 16, true },
	    { IMAGE_FORMAT_DXT5, 16, true },
	    { IMAGE_FORMAT_BGRX8888, 4 },
	    { IMAGE_FORMAT_BGR565, 2 },
	    { IMAGE_FORMAT_BGRX5551, 2 },
	    { IMAGE_FORMAT_BGRA4444, 2 },
	    { IMAGE_FORMAT_DXT1_ONEBITALPHA, 8, true },
	    { IMAGE_FORMAT_BGRA5551, 2 },
	    { IMAGE_FORMAT_UV88, 2 },
	    { IMAGE_FORMAT_UVWQ8888, 4 },
	    { IMAGE_FORMAT_RGBA16161616F, 8 },
	    { IMAGE_FORMAT_RGBA16161616, 8 },
	    { IMAGE_FORMAT_UVLX8888, 4 },
	    { IMAGE_FORMAT_R32F, 4 },
	    { IMAGE_FORMAT_RGB323232F, 12 },
	    { IMAGE_FORMAT_RGBA32323232F, 16 },
	};
	if ( nDiskFormat < sizeof( kCommon ) / sizeof( kCommon[0] ) )
		return kCommon[nDiskFormat];

	constexpr FormatLayout_t kBC4{ IMAGE_FORMAT_ATI1N, 8, true };
	constexpr FormatLayout_t kBC5{ IMAGE_FORMAT_ATI2N, 16, true };
	if ( nMinor < 5 )
	{
		switch ( nDiskFormat )
		{
		case 37:
			return kBC5;
		case 38:
			return kBC4;
		case 39:
			return kCommon[IMAGE_FORMAT_DXT1];
		case 40:
			return kCommon[IMAGE_FORMAT_DXT5];
		default:
			return {};
		}
	}

	switch ( nDiskFormat )
	{
	case 30:
		return { IMAGE_FORMAT_RG1616F, 4 };
	case 34:
		return kBC5;
	case 35:
		return kBC4;
	case 36:
		return { IMAGE_FORMAT_RGBA1010102, 4 };
	case 38:
		return { IMAGE_FORMAT_R16F, 2 };
	default:
		break;
	}
	if ( nMinor == 6 )
	{
		switch ( nDiskFormat )
		{
		case 69:
			return { IMAGE_FORMAT_R8, 1 };
		case 70:
			return { IMAGE_FORMAT_BC7, 16, true };
		case 71:
			return { IMAGE_FORMAT_BC6H_SF16, 16, true };
		case 72:
			return { IMAGE_FORMAT_BC6H_UF16, 16, true };
		case 73:
			return kBC5;
		case 74:
			return kBC4;
		default:
			break;
		}
	}
	return {};
}

bool DecodeChunk( int nCodec, const unsigned char *pSrc, size_t nSrc, unsigned char *pDst, size_t nDst,
    ZSTD_DCtx *pZstd )
{
	if ( nCodec == VTF_CODEC_ZSTD )
	{
		const size_t nOut = pZstd ? ZSTD_decompressDCtx( pZstd, pDst, nDst, pSrc, nSrc ) :
		                            ZSTD_decompress( pDst, nDst, pSrc, nSrc );
		return nOut == nDst;
	}
	if ( nCodec == VTF_CODEC_DEFLATE )
	{
		tinfl_decompressor inflater;
		tinfl_init( &inflater );
		size_t nIn = nSrc, nOut = nDst;
		constexpr uint32_t kInflateFlags = TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF;
		const tinfl_status status = tinfl_decompress( &inflater, pSrc, &nIn, pDst, pDst, &nOut, kInflateFlags );
		return status == TINFL_STATUS_DONE && nIn == nSrc && nOut == nDst;
	}
	if ( nSrc != nDst )
		return false;
	memcpy( pDst, pSrc, nDst );
	return true;
}
} // namespace

const char *const kVtfNeedMoreBytes = kNeedMoreBytes;

bool DecodeVtfChunk( int nCodec, const void *pSrc, size_t nSrc, void *pDst, size_t nDst )
{
	return DecodeChunk( nCodec, static_cast<const unsigned char *>( pSrc ), nSrc, static_cast<unsigned char *>( pDst ),
	    nDst, nullptr );
}

bool VtfResource_t::ReadUInt32( uint32_t &nValue ) const
{
	if ( m_Data.m_nSize != sizeof( nValue ) )
		return false;
	nValue = Read<uint32_t>( m_Data.m_pData );
	return true;
}

CVtfReader::~CVtfReader()
{
	free( m_pDecoded );
}

void CVtfReader::Reset()
{
	free( m_pDecoded );
	m_pDecoded = nullptr;
	m_pImage = nullptr;
	m_Info = {};
	m_Thumbnail = {};
	m_nResourceCount = 0;
	m_File = {};
	m_nFileSize = m_nImageOffset = m_nImageSpan = m_nHeaderBytes = 0;
	m_pChunkLengths = nullptr;
	m_nCodec = VTF_CODEC_RAW;
	m_nFirstMip = 0;
}

const char *CVtfReader::Load( const void *pData, size_t nSize )
{
	const char *error = ParseHeader( pData, nSize, nSize );
	if ( !error )
		error = DecodeFrom( 0 );
	if ( error )
		Reset();
	return error;
}

const char *CVtfReader::ParseHeader( const void *pData, size_t nSize, size_t nFileSize )
{
	Reset();
	m_File = { static_cast<const unsigned char *>( pData ), nSize };
	m_nFileSize = nFileSize;
	const char *error = nSize <= nFileSize ? Parse() : "invalid file size";
	if ( error )
	{
		const size_t nNeeded = error == kNeedMoreBytes ? m_nHeaderBytes : 0;
		Reset();
		m_nHeaderBytes = nNeeded;
	}
	return error;
}

size_t CVtfReader::PrefixBytes( int nFirstMip ) const
{
	const Mip_t &mip = m_Mips[std::clamp( nFirstMip, 0, m_Info.m_nMipCount - 1 )];
	return m_nImageOffset + mip.m_nEncodedOffset + mip.m_nEncodedBytes;
}

VtfBytes_t CVtfReader::GetImage( int nMip, int nFrame, int nFace ) const
{
	if ( !m_pImage || nMip < m_nFirstMip || nMip >= m_Info.m_nMipCount || nFrame < 0 ||
	    nFrame >= m_Info.m_nFrameCount || nFace < 0 || nFace >= m_Info.m_nFaceCount )
		return {};
	const Mip_t &mip = m_Mips[nMip];
	const size_t nIndex = nFrame * m_Info.m_nFaceCount + nFace;
	return { m_pImage + mip.m_nOffset + nIndex * mip.m_nImageBytes, mip.m_nImageBytes };
}

bool CVtfReader::GetStreamLayout( VtfStreamLayout_t &layout ) const
{
	if ( m_Info.m_nFrameCount * m_Info.m_nFaceCount != 1 || m_nFileSize > INT_MAX )
		return false;
	layout.m_nCodec = m_nCodec;
	layout.m_nMipCount = m_Info.m_nMipCount;
	for ( int i = 0; i < m_Info.m_nMipCount; ++i )
	{
		const Mip_t &mip = m_Mips[i];
		layout.m_Mips[i] = { static_cast<uint32_t>( m_nImageOffset + mip.m_nEncodedOffset ),
		    static_cast<uint32_t>( mip.m_nEncodedBytes ), static_cast<uint32_t>( mip.m_nImageBytes ) };
	}
	return true;
}

const VtfResource_t *CVtfReader::GetResource( int nIndex ) const
{
	return nIndex >= 0 && nIndex < m_nResourceCount ? &m_Resources[nIndex] : nullptr;
}

const VtfResource_t *CVtfReader::FindVtfResource( uint32_t nTag ) const
{
	for ( int i = 0; i < m_nResourceCount; ++i )
	{
		if ( m_Resources[i].m_nTag == nTag )
			return &m_Resources[i];
	}
	return nullptr;
}

// Offsets are checked against the whole file; payloads other than the image must lie in the bytes read.
const char *CVtfReader::ParseResources( size_t nHeaderSize )
{
	const unsigned char *p = m_File.m_pData;
	const uint32_t nCount = Read<uint32_t>( p + 68 );
	if ( nCount > kMaxResourceCount || nCount > ( nHeaderSize - kDictionaryOffset ) / kResourceEntryBytes )
		return "invalid resource directory or data range";

	for ( uint32_t i = 0; i < nCount; ++i )
	{
		const size_t nEntry = kDictionaryOffset + i * kResourceEntryBytes;
		const uint32_t nTypeAndFlags = Read<uint32_t>( p + nEntry );
		const uint32_t nTag = nTypeAndFlags & 0xffffff;
		const uint32_t nFlags = nTypeAndFlags >> 24;
		if ( FindVtfResource( nTag ) )
			return "invalid resource directory or data range";
		VtfResource_t &resource = m_Resources[m_nResourceCount++];
		resource.m_nTag = nTag;
		resource.m_nFlags = nFlags;
		if ( nFlags & kInlineResource )
		{
			if ( nTag == VTF_RESOURCE_THUMBNAIL || nTag == VTF_RESOURCE_IMAGE || nTag == VTF_RESOURCE_AXC )
				return "invalid resource directory or data range";
			resource.m_nFileOffset = nEntry + 4;
			resource.m_Data = { p + nEntry + 4, 4 };
			continue;
		}
		const size_t nOffset = Read<uint32_t>( p + nEntry + 4 );
		if ( nOffset < nHeaderSize || nOffset > m_nFileSize )
			return "invalid resource directory or data range";
		resource.m_nFileOffset = nOffset;
	}

	// Directory order is by tag, not necessarily by file offset. The two image chunks have no size prefix.
	size_t nNeeded = 0;
	for ( int i = 0; i < m_nResourceCount; ++i )
	{
		VtfResource_t &resource = m_Resources[i];
		if ( resource.m_nFlags & kInlineResource )
			continue;
		const size_t nOffset = resource.m_nFileOffset;
		size_t nEnd = m_nFileSize;
		for ( int j = 0; j < m_nResourceCount; ++j )
		{
			const VtfResource_t &next = m_Resources[j];
			if ( !( next.m_nFlags & kInlineResource ) && next.m_nFileOffset > nOffset && next.m_nFileOffset < nEnd )
				nEnd = next.m_nFileOffset;
		}
		const size_t nSpan = nEnd - nOffset;
		const unsigned char *pChunk = p + nOffset;
		if ( resource.m_nTag == VTF_RESOURCE_IMAGE || resource.m_nTag == VTF_RESOURCE_THUMBNAIL )
		{
			resource.m_Data = { pChunk, nSpan };
			continue;
		}
		if ( nSpan < sizeof( uint32_t ) )
			return "invalid resource directory or data range";
		if ( nOffset + sizeof( uint32_t ) > m_File.m_nSize )
		{
			nNeeded = std::max( nNeeded, nEnd );
			continue;
		}
		const size_t nSize = Read<uint32_t>( pChunk );
		if ( nSize > nSpan - sizeof( uint32_t ) )
			return "invalid resource directory or data range";
		if ( nOffset + sizeof( uint32_t ) + nSize > m_File.m_nSize )
			nNeeded = std::max( nNeeded, nOffset + sizeof( uint32_t ) + nSize );
		resource.m_Data = { pChunk + sizeof( uint32_t ), nSize };
	}
	if ( nNeeded )
	{
		m_nHeaderBytes = nNeeded;
		return kNeedMoreBytes;
	}
	return nullptr;
}

const char *CVtfReader::Parse()
{
	const unsigned char *p = m_File.m_pData;
	if ( !p || m_File.m_nSize < 16 || memcmp( p, "VTF\0", 4 ) != 0 || Read<uint32_t>( p + 4 ) != 7 )
		return "not a desktop VTF 7.x file";
	const uint32_t nMinor = Read<uint32_t>( p + 8 );
	if ( nMinor > 6 )
		return "unsupported VTF version";
	const size_t nHeaderSize = Read<uint32_t>( p + 12 );
	constexpr size_t kMinHeaderByVersion[] = { 63, 63, 65, kDictionaryOffset };
	const size_t nMinHeader = kMinHeaderByVersion[std::min( nMinor, 3u )];
	if ( nHeaderSize < nMinHeader || nHeaderSize > m_nFileSize )
		return "invalid header size";
	if ( nHeaderSize > m_File.m_nSize )
	{
		m_nHeaderBytes = nHeaderSize;
		return kNeedMoreBytes;
	}

	m_Info.m_nVersionMinor = static_cast<int>( nMinor );
	m_Info.m_nWidth = Read<uint16_t>( p + 16 );
	m_Info.m_nHeight = Read<uint16_t>( p + 18 );
	m_Info.m_nFlags = Read<uint32_t>( p + 20 );
	m_Info.m_nFrameCount = Read<uint16_t>( p + 24 );
	m_Info.m_nFirstFrame = Read<uint16_t>( p + 26 );
	memcpy( m_Info.m_Reflectivity, p + 32, sizeof( m_Info.m_Reflectivity ) );
	m_Info.m_flBumpScale = Read<float>( p + 48 );
	const FormatLayout_t format = GetDiskFormat( Read<uint32_t>( p + 52 ), m_Info.m_nVersionMinor );
	if ( format.m_Format == IMAGE_FORMAT_UNKNOWN )
		return "unsupported image format";
	m_Info.m_Format = format.m_Format;
	if ( m_Info.m_Format == IMAGE_FORMAT_DXT1 && ( m_Info.m_nFlags & kFlagAlpha ) )
		m_Info.m_Format = IMAGE_FORMAT_DXT1_ONEBITALPHA;
	m_Info.m_nMipCount = p[56];
	m_Info.m_nDepth = nMinor >= 2 ? Read<uint16_t>( p + 63 ) : 1;
	if ( !m_Info.m_nWidth || !m_Info.m_nHeight || !m_Info.m_nDepth || !m_Info.m_nFrameCount || !m_Info.m_nMipCount ||
	    m_Info.m_nMipCount > kMaxMipCount )
		return "invalid texture dimensions or subresource counts";
	const int nLargest = std::max( { m_Info.m_nWidth, m_Info.m_nHeight, m_Info.m_nDepth } );
	if ( !( nLargest >> ( m_Info.m_nMipCount - 1 ) ) )
		return "too many mip levels for the dimensions";

	size_t nThumbnailBytes = 0;
	if ( p[61] && p[62] )
	{
		const FormatLayout_t thumbnail = GetDiskFormat( Read<uint32_t>( p + 57 ), m_Info.m_nVersionMinor );
		if ( thumbnail.m_Format == IMAGE_FORMAT_UNKNOWN )
			return "unsupported thumbnail format";
		m_Info.m_nThumbnailWidth = p[61];
		m_Info.m_nThumbnailHeight = p[62];
		m_Info.m_ThumbnailFormat = thumbnail.m_Format;
		nThumbnailBytes = static_cast<size_t>( thumbnail.ImageBytes( p[61], p[62], 1 ) );
	}

	size_t nThumbnailOffset = nHeaderSize;
	if ( nMinor < 3 )
	{
		if ( nThumbnailBytes > m_nFileSize - nHeaderSize )
			return "truncated thumbnail";
		m_nImageOffset = nHeaderSize + nThumbnailBytes;
		m_nImageSpan = m_nFileSize - m_nImageOffset;
	}
	else
	{
		if ( const char *error = ParseResources( nHeaderSize ) )
			return error;
		if ( nThumbnailBytes )
		{
			const VtfResource_t *pThumbnail = FindVtfResource( VTF_RESOURCE_THUMBNAIL );
			if ( !pThumbnail || nThumbnailBytes > pThumbnail->m_Data.m_nSize )
				return "missing or truncated thumbnail";
			nThumbnailOffset = pThumbnail->m_nFileOffset;
		}
		const VtfResource_t *pImage = FindVtfResource( VTF_RESOURCE_IMAGE );
		if ( !pImage )
			return "missing image resource";
		m_nImageOffset = pImage->m_nFileOffset;
		m_nImageSpan = pImage->m_Data.m_nSize;
	}
	if ( nThumbnailBytes )
	{
		if ( nThumbnailOffset + nThumbnailBytes > m_File.m_nSize )
		{
			m_nHeaderBytes = nThumbnailOffset + nThumbnailBytes;
			return kNeedMoreBytes;
		}
		m_Thumbnail = { p + nThumbnailOffset, nThumbnailBytes };
	}

	size_t nBytesPerFace = 0;
	for ( int i = m_Info.m_nMipCount - 1; i >= 0; --i )
	{
		const int nWidth = std::max( 1, m_Info.m_nWidth >> i );
		const int nHeight = std::max( 1, m_Info.m_nHeight >> i );
		const int nDepth = std::max( 1, m_Info.m_nDepth >> i );
		const uint64_t nBytes = format.ImageBytes( nWidth, nHeight, nDepth );
		if ( nBytes > kMaxImageBytes / m_Info.m_nFrameCount - nBytesPerFace )
			return "image is too large for texture staging";
		m_Mips[i].m_nImageBytes = static_cast<size_t>( nBytes );
		nBytesPerFace += static_cast<size_t>( nBytes );
	}

	m_Info.m_nFaceCount = 1;
	if ( m_Info.m_nFlags & kFlagEnvmap )
	{
		// Some pre-7.5 tools omit the seventh (spheremap) face. Infer it from the image extent.
		const bool bSpheremap = nMinor >= 1 && nMinor < 5 &&
		    nBytesPerFace <= m_nImageSpan / ( m_Info.m_nFrameCount * 7 );
		m_Info.m_nFaceCount = bSpheremap ? 7 : 6;
	}
	const int nImagesPerMip = m_Info.m_nFrameCount * m_Info.m_nFaceCount;
	if ( nBytesPerFace > kMaxImageBytes / nImagesPerMip )
		return "image is too large for texture staging";
	size_t nTotalBytes = 0;
	for ( int i = m_Info.m_nMipCount - 1; i >= 0; --i )
	{
		Mip_t &mip = m_Mips[i];
		mip.m_nOffset = mip.m_nEncodedOffset = nTotalBytes;
		mip.m_nEncodedBytes = mip.m_nImageBytes * nImagesPerMip;
		nTotalBytes += mip.m_nEncodedBytes;
	}

	const VtfResource_t *pAXC = nMinor == 6 ? FindVtfResource( VTF_RESOURCE_AXC ) : nullptr;
	if ( pAXC )
		return ParseCompression( pAXC->m_Data, nImagesPerMip );
	if ( nTotalBytes > m_nImageSpan )
		return "truncated image data";
	return nullptr;
}

// AXC encodes one stream per frame/face/mip, smallest mip first, with a table of the encoded lengths.
const char *CVtfReader::ParseCompression( VtfBytes_t axc, int nImagesPerMip )
{
	if ( axc.m_nSize < 4 )
		return "truncated AXC header";
	m_Info.m_nCompressionLevel = Read<int16_t>( axc.m_pData );
	m_Info.m_nCompressionMethod = Read<int16_t>( axc.m_pData + 2 );
	if ( m_Info.m_nCompressionMethod <= 0 )
		m_Info.m_nCompressionMethod = kDeflate; // Early AXC writers left the method field zero.
	if ( m_Info.m_nCompressionLevel == 0 )
	{
		const Mip_t &largest = m_Mips[0]; // Stored last.
		return largest.m_nOffset + largest.m_nEncodedBytes > m_nImageSpan ? "truncated image data" : nullptr;
	}
	if ( m_Info.m_nCompressionMethod == kZstd )
		m_nCodec = VTF_CODEC_ZSTD;
	else if ( m_Info.m_nCompressionMethod == kDeflate )
		m_nCodec = VTF_CODEC_DEFLATE;
	else
		return "unsupported AXC compression method";
	const size_t nChunks = static_cast<size_t>( nImagesPerMip ) * m_Info.m_nMipCount;
	if ( nChunks > ( axc.m_nSize - 4 ) / sizeof( uint32_t ) )
		return "truncated AXC chunk table";

	// Bound the encoded ranges before any image storage is allocated.
	m_pChunkLengths = axc.m_pData + 4;
	const unsigned char *pLengths = m_pChunkLengths;
	size_t nEncodedBytes = 0;
	for ( int i = m_Info.m_nMipCount - 1; i >= 0; --i )
	{
		Mip_t &mip = m_Mips[i];
		mip.m_nEncodedOffset = nEncodedBytes;
		for ( int j = 0; j < nImagesPerMip; ++j )
		{
			const size_t nChunk = Read<uint32_t>( pLengths );
			pLengths += sizeof( uint32_t );
			if ( !nChunk || nChunk > m_nImageSpan - nEncodedBytes )
				return "invalid AXC chunk length";
			nEncodedBytes += nChunk;
		}
		mip.m_nEncodedBytes = nEncodedBytes - mip.m_nEncodedOffset;
	}
	return nullptr;
}

const char *CVtfReader::DecodeFrom( int nFirstMip )
{
	nFirstMip = std::clamp( nFirstMip, 0, m_Info.m_nMipCount - 1 );
	if ( PrefixBytes( nFirstMip ) > m_File.m_nSize )
		return "truncated image data";
	const unsigned char *pSrc = m_File.m_pData + m_nImageOffset;
	m_nFirstMip = nFirstMip;
	if ( m_nCodec == VTF_CODEC_RAW )
	{
		m_pImage = pSrc;
		return nullptr;
	}
	const int nImagesPerMip = m_Info.m_nFrameCount * m_Info.m_nFaceCount;
	const Mip_t &first = m_Mips[nFirstMip];
	m_pDecoded = static_cast<unsigned char *>( malloc( first.m_nOffset + first.m_nImageBytes * nImagesPerMip ) );
	if ( !m_pDecoded )
		return "cannot allocate AXC image data";
	std::unique_ptr<ZSTD_DCtx, decltype( &ZSTD_freeDCtx )> zstd(
	    m_nCodec == VTF_CODEC_ZSTD ? ZSTD_createDCtx() : nullptr, ZSTD_freeDCtx );
	if ( m_nCodec == VTF_CODEC_ZSTD && !zstd )
		return "cannot allocate AXC Zstd decompressor";
	const unsigned char *pLengths = m_pChunkLengths;
	unsigned char *pDst = m_pDecoded;
	for ( int i = m_Info.m_nMipCount - 1; i >= nFirstMip; --i )
	{
		const size_t nOutput = m_Mips[i].m_nImageBytes;
		for ( int j = 0; j < nImagesPerMip; ++j )
		{
			const size_t nInput = Read<uint32_t>( pLengths );
			if ( !DecodeChunk( m_nCodec, pSrc, nInput, pDst, nOutput, zstd.get() ) )
				return m_nCodec == VTF_CODEC_ZSTD ? "invalid AXC Zstd stream" : "invalid AXC Deflate stream";
			pLengths += sizeof( uint32_t );
			pSrc += nInput;
			pDst += nOutput;
		}
	}
	m_pImage = m_pDecoded;
	return nullptr;
}
} // namespace materialsystem_mod
