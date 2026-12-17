// Loads desktop VTF metadata and exposes tightly packed texture data for upload.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "bitmap/imageformat.h"

namespace materialsystem_mod
{
constexpr uint32_t VtfResourceTag( char a, char b, char c )
{
	return static_cast<uint32_t>( a ) | ( static_cast<uint32_t>( b ) << 8 ) | ( static_cast<uint32_t>( c ) << 16 );
}

enum VtfResourceTag_t : uint32_t
{
	VTF_RESOURCE_THUMBNAIL = 0x01,
	VTF_RESOURCE_PARTICLE_SHEET = 0x10,
	VTF_RESOURCE_HOTSPOT = 0x2b,
	VTF_RESOURCE_IMAGE = 0x30,
	VTF_RESOURCE_AXC = VtfResourceTag( 'A', 'X', 'C' ),
	VTF_RESOURCE_CRC = VtfResourceTag( 'C', 'R', 'C' ),
	VTF_RESOURCE_KVD = VtfResourceTag( 'K', 'V', 'D' ),
	VTF_RESOURCE_LOD = VtfResourceTag( 'L', 'O', 'D' ),
	VTF_RESOURCE_PCC = VtfResourceTag( 'P', 'C', 'C' ),
	VTF_RESOURCE_TS0 = VtfResourceTag( 'T', 'S', '0' ),
};

struct VtfBytes_t
{
	const unsigned char *m_pData = nullptr;
	size_t m_nSize = 0;
};

struct VtfResource_t
{
	uint32_t m_nTag = 0;
	unsigned int m_nFlags = 0;
	// Original chunk offset (including any size prefix), or offset of the inline directory value.
	size_t m_nFileOffset = 0;
	// The original payload (no size prefix), or the four inline bytes in the directory.
	VtfBytes_t m_Data;

	bool ReadUInt32( uint32_t &nValue ) const;
};

struct VtfInfo_t
{
	int m_nVersionMinor = 0;
	int m_nWidth = 0;
	int m_nHeight = 0;
	int m_nDepth = 0;
	int m_nFrameCount = 0;
	int m_nFirstFrame = 0;
	int m_nFaceCount = 0;
	int m_nMipCount = 0;
	uint32_t m_nFlags = 0;
	float m_Reflectivity[3]{};
	float m_flBumpScale = 0.0f;
	ImageFormat m_Format = IMAGE_FORMAT_UNKNOWN;
	ImageFormat m_ThumbnailFormat = IMAGE_FORMAT_UNKNOWN;
	int m_nThumbnailWidth = 0;
	int m_nThumbnailHeight = 0;
	int m_nCompressionLevel = 0;
	int m_nCompressionMethod = 0;
};

enum VtfCodec_t
{
	VTF_CODEC_RAW,
	VTF_CODEC_DEFLATE,
	VTF_CODEC_ZSTD,
};

// File range and decoded size of one mip of a single-image (one frame, one face) VTF.
struct VtfStreamMip_t
{
	uint32_t m_nFileOffset;
	uint32_t m_nEncodedBytes;
	uint32_t m_nDecodedBytes;
};

// Enough of a single-image VTF to read and decode any mip later without the header. Mips are stored smallest
// first, so mips [a, b) occupy one contiguous file range from mip b - 1 to the end of mip a.
struct VtfStreamLayout_t
{
	int m_nCodec;
	int m_nMipCount;
	VtfStreamMip_t m_Mips[16];
};

// ParseHeader's result when the header or a non-image resource lies past the bytes supplied.
extern const char *const kVtfNeedMoreBytes;

// Decodes one encoded mip chunk of a stream layout. False on a corrupt chunk.
bool DecodeVtfChunk( int nCodec, const void *pSrc, size_t nSrc, void *pDst, size_t nDst );

class CVtfReader
{
public:
	CVtfReader() = default;
	~CVtfReader();
	CVtfReader( const CVtfReader & ) = delete;
	CVtfReader &operator=( const CVtfReader & ) = delete;

	// Keep pData alive until Reset, the next Load, or destruction. Returns null on success or a static
	// diagnostic on failure. A failed load leaves no texture; the texture manager owns reporting and fallback.
	const char *Load( const void *pData, size_t nSize );
	// Parses the header and resources from the first nSize bytes of a file of nFileSize bytes; image data may be
	// absent. On kVtfNeedMoreBytes, HeaderBytes() is the prefix to read before parsing again.
	const char *ParseHeader( const void *pData, size_t nSize, size_t nFileSize );
	// After ParseHeader: decodes mips nFirstMip and smaller; the buffer must hold PrefixBytes( nFirstMip ).
	const char *DecodeFrom( int nFirstMip );
	size_t HeaderBytes() const { return m_nHeaderBytes; }
	size_t PrefixBytes( int nFirstMip ) const;
	// False for animated, cube or 7-face images and files above 2 GiB.
	bool GetStreamLayout( VtfStreamLayout_t &layout ) const;
	void Reset();

	const VtfInfo_t &GetInfo() const { return m_Info; }

	VtfBytes_t GetThumbnail() const { return m_Thumbnail; }

	// Mip zero is full size. Each view includes all depth slices of that mip/frame/face. Mips finer than the
	// decoded range are empty.
	VtfBytes_t GetImage( int nMip, int nFrame, int nFace ) const;

	int GetResourceCount() const { return m_nResourceCount; }

	const VtfResource_t *GetResource( int nIndex ) const;
	const VtfResource_t *FindVtfResource( uint32_t nTag ) const;

private:
	static constexpr int kMaxMipCount = 16;      // 16-bit dimensions
	static constexpr int kMaxResourceCount = 32; // PC VTF resource dictionary limit

	struct Mip_t
	{
		size_t m_nOffset; // decoded, from the smallest mip
		size_t m_nImageBytes;
		size_t m_nEncodedOffset; // from the image chunk's start; every frame/face of the mip
		size_t m_nEncodedBytes;
	};

	const char *Parse();
	const char *ParseResources( size_t nHeaderSize );
	const char *ParseCompression( VtfBytes_t axc, int nImagesPerMip );

	VtfInfo_t m_Info;
	VtfBytes_t m_Thumbnail;
	VtfBytes_t m_File;
	size_t m_nFileSize = 0;
	size_t m_nImageOffset = 0, m_nImageSpan = 0;
	size_t m_nHeaderBytes = 0;
	const unsigned char *m_pChunkLengths = nullptr;
	int m_nCodec = VTF_CODEC_RAW;
	int m_nFirstMip = 0;
	const unsigned char *m_pImage = nullptr;
	unsigned char *m_pDecoded = nullptr;
	Mip_t m_Mips[kMaxMipCount];
	VtfResource_t m_Resources[kMaxResourceCount];
	int m_nResourceCount = 0;
};
} // namespace materialsystem_mod
