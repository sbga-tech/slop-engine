//========= Copyright Valve Corporation, All rights reserved. ============//
#include "highres_lightmaps_dx12.h"
#include "shaderapi_dx12.h"
#include "shaderdevice_dx12.h"
#include "shaderapi/ishaderutil.h"
#include "shaderapi/ipbrmaterialmode_dx12.h"
#include "filesystem.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialsystem.h"
#include "../mod_impl/imatgpu_dx12.h"
#include "zip_utils.h"
#define ZSTD_STATIC_LINKING_ONLY // stable output buffer; linked to the in-tree zstddeclib.c
#include "thirdparty/zstd/zstd.h"
#undef ZSTD_STATIC_LINKING_ONLY
#include "hprobe_bsp.h"
#include "hlight_runtime_path.h"
#include "cdll_int.h"
#include "cubemap_lump_override.h"
#include "eiface.h"
#include "tier0/icommandline.h"
#include "tier0/platform.h"
#include "tier1/lzmaDecoder.h"
#include "tier1/utlbuffer.h"
#include "tier1/strtools.h"
#include "tier2/tier2.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>
#include <mutex>
#include <string>
#include <system_error>
#include <thread>
#include <new>

namespace shaderapidx12
{
namespace
{
using Microsoft::WRL::ComPtr;
const uint32 kNoPage = 0xffffffffu;
// HLSL reports {flag, reason, page+1, cellX, cellY, face+1, UVbits[2], detail}.
constexpr uint32 kFailureWords = 9;
constexpr uint32 kFailureBytes = kFailureWords * sizeof( uint32 );
constexpr uint32 kDrawRing = 4096, kDumpDraws = 16, kDumpPairs = 8;

// One highres receiver draw. The failure UAV names a native page and a command-list window, never a draw: these are the candidates.
struct DrawNote
{
	const char *vertexShader, *pixelShader;
	uint64 fence, meshToken;
	uint32 page, firstIndex, indexCount;
};

// What a minidump of a rejected map needs, as plain data in the breaking frame (the mapped readback memory is not in a dump).
struct FailureDump
{
	uint32 record[kFailureWords]; // {flag, reason, page+1, cellX, cellY, face+1, UVbits[2], detail} exactly as the shader wrote it
	float uv[2];
	uint64 fence, windowAfterFence, mapGeneration;
	uint32 drawCount, pairCount; // draws of the window on the failing page; entries valid in draws[] = min(drawCount, kDumpDraws)
	char message[512];

	struct
	{
		char vertexShader[48], pixelShader[48];
		uint32 draws;
	} pairs[kDumpPairs]; // distinct shader pairs of those draws

	struct
	{
		char vertexShader[48], pixelShader[48];
		uint64 meshToken;
		uint32 firstIndex, indexCount;
	} draws[kDumpDraws]; // newest first
};

// The single place a validation report breaks: under a debugger, or with -dx12highresbreak so that the unhandled breakpoint
// reaches the process crash handler and writes a minidump. `dump` holds the decoded record and the failing page's draws
// between the previous clean readback and the failing one; the break stays live through the volatile read. Otherwise the
// report is only logged and highres lighting continues (a release build must not die on a validation report).
__declspec( noinline ) void BreakOnHighresFailure( const char *message, const uint32 *record, uint64 fence, uint64 windowAfterFence,
    uint64 mapGeneration, const DrawNote *ring, uint64 ringCount )
{
	FailureDump dump = {};
	memcpy( dump.record, record, sizeof( dump.record ) );
	memcpy( dump.uv, record + 6, sizeof( dump.uv ) );
	dump.fence = fence;
	dump.windowAfterFence = windowAfterFence;
	dump.mapGeneration = mapGeneration;
	V_strncpy( dump.message, message, sizeof( dump.message ) );
	const char *pairNames[kDumpPairs][2] = {};
	for ( uint64 back = 0; back < kDrawRing && back < ringCount; ++back )
	{
		const DrawNote &note = ring[( ringCount - 1 - back ) % kDrawRing];
		if ( note.fence <= windowAfterFence || note.fence > fence || note.page + 1 != record[2] )
			continue;
		if ( dump.drawCount < kDumpDraws )
		{
			auto &out = dump.draws[dump.drawCount];
			V_strncpy( out.vertexShader, note.vertexShader, sizeof( out.vertexShader ) );
			V_strncpy( out.pixelShader, note.pixelShader, sizeof( out.pixelShader ) );
			out.meshToken = note.meshToken;
			out.firstIndex = note.firstIndex;
			out.indexCount = note.indexCount;
			Warning( "Highres candidate draw %llu: fence=%llu page=%u mesh=%llx first=%u count=%u VS=%s PS=%s\n",
			    ringCount - back, note.fence, note.page + 1, note.meshToken, note.firstIndex, note.indexCount, out.vertexShader, out.pixelShader );
		}
		++dump.drawCount;
		uint32 pair = 0;
		while ( pair < dump.pairCount && ( pairNames[pair][0] != note.vertexShader || pairNames[pair][1] != note.pixelShader ) )
			++pair;
		if ( pair == dump.pairCount && pair < kDumpPairs )
		{
			pairNames[pair][0] = note.vertexShader;
			pairNames[pair][1] = note.pixelShader;
			++dump.pairCount;
			V_strncpy( dump.pairs[pair].vertexShader, note.vertexShader, sizeof( dump.pairs[pair].vertexShader ) );
			V_strncpy( dump.pairs[pair].pixelShader, note.pixelShader, sizeof( dump.pairs[pair].pixelShader ) );
		}
		if ( pair < kDumpPairs )
			++dump.pairs[pair].draws;
	}
	const volatile FailureDump *keep = &dump;
	if ( Plat_IsInDebugSession() || ( CommandLine() && CommandLine()->FindParm( "-dx12highresbreak" ) ) )
		DebuggerBreak();
	(void)keep->drawCount;
}

struct BspFile
{
	IFileSystem *fs;
	FileHandle_t file = FILESYSTEM_INVALID_HANDLE;
	uint64 bytes = 0;

	BspFile( IFileSystem *f, const char *path, const char *pathId = "MOD" ) : fs( f )
	{
		if ( fs )
		{
			file = fs->Open( path, "rb", pathId );
			if ( file != FILESYSTEM_INVALID_HANDLE )
				bytes = fs->Size( file );
		}
	}

	~BspFile()
	{
		if ( file != FILESYSTEM_INVALID_HANDLE )
			fs->Close( file );
	}

	static bool Read( void *p, uint32 offset, uint32 count, void *out )
	{
		auto &f = *static_cast<BspFile *>( p );
		if ( f.file == FILESYSTEM_INVALID_HANDLE || offset > INT_MAX || count > INT_MAX || uint64( offset ) + count > f.bytes )
			return false;
		f.fs->Seek( f.file, offset, FILESYSTEM_SEEK_HEAD );
		return f.fs->Read( out, count, f.file ) == int( count );
	}
};

// The map's enhanced lighting file (maps/<name>.light, a BSP-format container of the rshd manifest and the
// .hlight/.hprobe pak). The map's own lumps reach this renderer only through the native bridge identities.
bool LightPath( IFileSystem *fs, const char *map, char ( &path )[260], bool *preview = nullptr )
{
	const auto factory = g_pShaderDeviceMgrDX12 ? g_pShaderDeviceMgrDX12->HostFactory() : nullptr;
	auto *engineClient = factory ? static_cast<IVEngineClient *>(
		factory( VENGINE_CLIENT_INTERFACE_VERSION, nullptr ) ) : nullptr;
	return hlight::RuntimeSidecarPath( fs, map, engineClient && engineClient->IsClientLocalToActiveServer(),
		path, sizeof( path ), preview );
}

bool LightExists( IFileSystem *fs, const char *path )
{
	return fs && fs->FileExists( path, "MOD" );
}

// The renderer keeps the real selected IDs internally. If the map loaded without HDR data or a .light, the
// preview may address its exact LDR bytes under the baker's established HDR stand-in labels.
bool HasLdrStandIns( IFileSystem *fs, const HlightNativeDomain &domain )
{
	char path[260];
	if ( domain.faceLump != LUMP_FACES || domain.lightingLump != LUMP_LIGHTING ||
	    !hlight::SidecarPath( domain.mapName, path, sizeof( path ) ) )
		return false;
	V_SetExtension( path, ".bsp", sizeof( path ) );
	BspFile bsp( fs, path, "GAME" );
	BSPHeader_t header;
	if ( !BspFile::Read( &bsp, 0, sizeof( header ), &header ) || header.ident != IDBSPHEADER ||
	    header.m_nVersion < 19 || header.m_nVersion > 21 )
		return false;
	const auto length = [&]( int id )
	{
		const lump_t &lump = header.lumps[id];
		return header.m_nVersion == 21 ? lump.filelen : lump.fileofs;
	};
	return length( LUMP_LIGHTING ) > 0 && !length( LUMP_LIGHTING_HDR ) && !length( LUMP_FACES_HDR );
}

// A material remap belongs to the live world, not the candidate lighting file. Remember the original identities
// only when the whole startup override matches the effective data reported by the engine.
cubemap_override::Directory LiveCubemapOverride( BspFile &bsp, const ShadowMapBspLumpInfo ( &lumps )[HEADER_LUMPS],
    const HlightNativeDomain &domain )
{
	cubemap_override::Directory directory;
	if ( !cubemap_override::ReadDirectory( BspFile::Read, &bsp, lumps, directory ) )
		return {};
	for ( uint32 i = 0; i < directory.count; ++i )
	{
		const auto &record = directory.lumps[i];
		if ( ( record.id == LUMP_FACES || record.id == LUMP_FACES_HDR ) && record.id != domain.faceLump )
			continue;
		const auto &native = domain.identities[record.id];
		if ( !domain.identityPresent[record.id] || native.version != record.version ||
		    native.bytes != record.bytes || native.crc32 != record.crc32 )
			return {};
	}
	return directory;
}


// One central-directory entry. Content identity is (method, CRC, sizes); dataOffset is absolute within the BSP and
// follows the engine pack-file and CZipFile rule: local header + central-directory name/extra lengths.
struct PakMember
{
	uint32 method = 0, crc32 = 0, compressedBytes = 0, uncompressedBytes = 0, dataOffset = 0;
	bool found = false;

	bool operator==( const PakMember &o ) const
	{
		return found == o.found && method == o.method && crc32 == o.crc32 &&
		    compressedBytes == o.compressedBytes && uncompressedBytes == o.uncompressedBytes;
	}
};

// Finds the manifest-named .hlight and its paired .hprobe with one central-directory read; member payloads are not
// touched. Names compare case-insensitively like CZipFile/packfile lookups. A repeated name is an ambiguous pak.
bool LocateAssets( BspFile &bsp, const ShadowMapBspLumpInfo &pak, const char *assetPath, char ( &probePath )[260], PakMember ( &out )[2] )
{
	out[0] = out[1] = {};
	if ( !hprobe::ProbeAssetPath( assetPath, probePath, sizeof( probePath ) ) )
		probePath[0] = 0;
	ZIP_EndOfCentralDirRecord end{};
	bool compatible = true;
	if ( !hlight::LocatePakDirectory( BspFile::Read, &bsp, pak, end, compatible ) )
		return false;
	std::vector<uint8> directory( end.centralDirectorySize );
	if ( !directory.empty() && !BspFile::Read( &bsp, pak.fileofs + end.startOfCentralDirOffset, end.centralDirectorySize, directory.data() ) )
		return false;
	const char *const names[2] = { assetPath, probePath };
	const size_t nameBytes[2] = { size_t( V_strlen( assetPath ) ), size_t( V_strlen( probePath ) ) };
	size_t cursor = 0;
	for ( uint32 i = 0; i < end.nCentralDirectoryEntries_Total; ++i )
	{
		ZIP_FileHeader entry;
		if ( sizeof( entry ) > directory.size() - cursor )
			return false;
		memcpy( &entry, directory.data() + cursor, sizeof( entry ) );
		cursor += sizeof( entry );
		if ( entry.signature != PKID( 1, 2 ) || entry.diskNumberStart )
			return false;
		const size_t span = size_t( entry.fileNameLength ) + ( compatible ? size_t( entry.extraFieldLength ) + entry.fileCommentLength : 0 );
		if ( span > directory.size() - cursor )
			return false;
		const char *name = reinterpret_cast<const char *>( directory.data() + cursor );
		for ( uint32 n = 0; n < 2; ++n )
		{
			if ( !nameBytes[n] || nameBytes[n] != entry.fileNameLength || V_strnicmp( name, names[n], int( nameBytes[n] ) ) )
				continue;
			if ( out[n].found )
				return false;
			const uint64 data = uint64( entry.relativeOffsetOfLocalHeader ) + sizeof( ZIP_LocalFileHeader ) + entry.fileNameLength + entry.extraFieldLength;
			if ( data > pak.filelen || entry.compressedSize > pak.filelen - data )
				return false;
			out[n].method = entry.compressionMethod;
			out[n].crc32 = entry.crc32;
			out[n].compressedBytes = entry.compressedSize;
			out[n].uncompressedBytes = entry.uncompressedSize;
			out[n].dataOffset = uint32( pak.fileofs + data );
			out[n].found = true;
		}
		cursor += span;
	}
	return true;
}

// ZIP method 93: one sized Zstandard frame. Keep only a small read buffer alongside the final
// allocation, even for very large bakes. Decode on the asset loader, never on brick uploads.
constexpr uint32 kZipZstd = 93;

bool ReadZstdMember( BspFile &bsp, const PakMember &member, std::unique_ptr<uint8[]> &out )
{
	std::unique_ptr<ZSTD_DCtx, decltype( &ZSTD_freeDCtx )> ctx( ZSTD_createDCtx(), ZSTD_freeDCtx );
	if ( !ctx || ZSTD_isError( ZSTD_DCtx_setParameter( ctx.get(), ZSTD_d_stableOutBuffer, 1 ) ) )
		return false;
	const uint32 capacity = std::min( member.compressedBytes, 1u << 20 );
	std::unique_ptr<uint8[]> buffer( new uint8[capacity] );
	ZSTD_outBuffer output{};
	uint32 offset = 0;
	while ( offset < member.compressedBytes )
	{
		const uint32 bytes = std::min( capacity, member.compressedBytes - offset );
		if ( !BspFile::Read( &bsp, member.dataOffset + offset, bytes, buffer.get() ) )
			return false;
		if ( !offset )
		{
			if ( ZSTD_getFrameContentSize( buffer.get(), bytes ) != member.uncompressedBytes )
				return false;
			out.reset( new uint8[member.uncompressedBytes] );
			output = { out.get(), member.uncompressedBytes, 0 };
		}
		offset += bytes;
		ZSTD_inBuffer input{ buffer.get(), bytes, 0 };
		while ( input.pos < input.size )
		{
			const size_t pending = ZSTD_decompressStream( ctx.get(), &output, &input );
			if ( ZSTD_isError( pending ) )
				return false;
			if ( !pending )
				return input.pos == input.size && offset == member.compressedBytes && output.pos == output.size;
		}
	}
	return false; // truncated frame
}

// Reads a stored or Source-LZMA member straight into its exactly sized owned buffer: no pak copy, no second
// full-size decode buffer. new[] alignment satisfies the 4-byte view contracts.
bool ReadPakMember( BspFile &bsp, const PakMember &member, std::unique_ptr<uint8[]> &out )
{
	out.reset();
	if ( !member.found || !member.uncompressedBytes || member.uncompressedBytes > hlight::kMaxFileBytes )
		return false;
	if ( member.method == kZipZstd )
		return ReadZstdMember( bsp, member, out );
	out.reset( new uint8[member.uncompressedBytes] );
	if ( member.method == IZip::eCompressionType_None )
		return member.compressedBytes == member.uncompressedBytes && BspFile::Read( &bsp, member.dataOffset, member.compressedBytes, out.get() );
	if ( member.method != IZip::eCompressionType_LZMA )
		return false;
	std::unique_ptr<uint8[]> packed( new uint8[member.compressedBytes] );
	if ( !BspFile::Read( &bsp, member.dataOffset, member.compressedBytes, packed.get() ) )
		return false;
	CLZMAStream stream;
	stream.InitZIPHeader( member.compressedBytes, member.uncompressedBytes );
	unsigned int consumed = 0, written = 0;
	return stream.Read( packed.get(), member.compressedBytes, out.get(), member.uncompressedBytes, consumed, written ) &&
	    consumed == member.compressedBytes && written == member.uncompressedBytes;
}

// Immutable once built: the manifest-named .hlight and its optional paired .hprobe, read and validated. Views point
// into the owned buffers; a map adopts a bundle only when its pak members carry the same content identity.
struct MapAssets
{
	PakMember members[2]; // .hlight, .hprobe (found=false when absent)
	std::unique_ptr<uint8[]> hlightBytes, probeBytes;
	hlight::FileViewV7 file{};
	hprobe::FileView probeFile{};
	hprobe::GridStorage probeStorage;
	bool valid = false, probeValid = false;
	char error[512] = {}, probeReason[sizeof( DX12HighresMapStatus::probeError )] = {};

	bool Matches( const PakMember ( &m )[2] ) const { return members[0] == m[0] && members[1] == m[1]; }
};

std::shared_ptr<const MapAssets> BuildAssets( BspFile &bsp, const PakMember ( &members )[2], const char *probePath )
{
	auto assets = std::make_shared<MapAssets>();
	assets->members[0] = members[0];
	assets->members[1] = members[1];
	if ( !ReadPakMember( bsp, members[0], assets->hlightBytes ) )
	{
		assets->hlightBytes.reset();
		V_strncpy( assets->error, "Highres lightmaps: manifest-named BSP pak asset missing", sizeof( assets->error ) );
		return assets;
	}
	if ( !hlight::ValidateFile( assets->hlightBytes.get(), members[0].uncompressedBytes, assets->file, assets->error, sizeof( assets->error ) ) )
	{
		assets->hlightBytes.reset();
		return assets;
	}
	assets->valid = true;
	if ( !*probePath )
		V_strncpy( assets->probeReason, "the lightmap asset path is not an .hlight", sizeof( assets->probeReason ) );
	else if ( !ReadPakMember( bsp, members[1], assets->probeBytes ) )
		V_snprintf( assets->probeReason, sizeof( assets->probeReason ), "%s is missing from the .light pak; rebake with -restir_shadowmaps", probePath );
	else
		assets->probeValid = hprobe::ValidateFile( assets->probeBytes.get(), members[1].uncompressedBytes,
		                         assets->probeFile, assets->probeReason, sizeof( assets->probeReason ), assets->probeStorage ) &&
		    hprobe::ValidatePair( assets->probeFile, assets->file, assets->probeReason, sizeof( assets->probeReason ) );
	if ( !assets->probeValid )
	{
		assets->probeBytes.reset();
		assets->probeFile = {};
	}
	return assets;
}

// Worker body: the same reads and validation OnNativeDomain would run, started at the map's first native lump. Any
// non-enhanced, unreadable or already-held map yields nothing; OnNativeDomain then decides synchronously as before.
std::shared_ptr<const MapAssets> PrefetchAssets( IFileSystem *fs, const char *mapPath, std::shared_ptr<const MapAssets> held )
{
	try
	{
		COM_TimestampedLog( "Highres lightmaps: asset prefetch - start" );
		BspFile bsp( fs, mapPath );
		ShadowMapBspLumpInfo lumps[HEADER_LUMPS];
		uint32 offset, bytes, version, flags;
		bool compressed;
		if ( !ShadowMap_ReadBspDirectory( BspFile::Read, &bsp, lumps, offset, bytes, version, compressed, flags ) ||
		    version != hlight::kManifestVersion || !bytes || bytes > hlight::kMaxFileBytes )
			return nullptr;
		std::vector<uint8> manifest( bytes );
		hlight::ManifestViewV7 view{};
		char error[512];
		if ( !BspFile::Read( &bsp, offset, bytes, manifest.data() ) ||
		    !hlight::ValidateManifest( manifest.data(), bytes, flags, view, error, sizeof( error ) ) ||
		    ( !view.mode[SHADOWMAP_MODE_LDR].runtime && !view.mode[SHADOWMAP_MODE_HDR].runtime ) )
			return nullptr;
		const auto &pak = lumps[LUMP_PAKFILE];
		PakMember members[2];
		char probePath[260];
		if ( pak.uncompressedSize || !pak.filelen || pak.filelen > hlight::kMaxFileBytes ||
		    !LocateAssets( bsp, pak, view.header->assetPath, probePath, members ) || !members[0].found ||
		    ( held && held->Matches( members ) ) )
			return nullptr;
		held.reset();
		auto assets = BuildAssets( bsp, members, probePath );
		COM_TimestampedLog( "Highres lightmaps: asset prefetch - end" );
		return assets;
	}
	catch ( const std::bad_alloc & )
	{
		return nullptr;
	}
}

struct Texture
{
	ComPtr<ID3D12Resource> resource;
	D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COPY_DEST;
	uint32 width = 0, height = 0, layers = 1;
};

struct NativePage
{
	ShaderAPITextureHandle_t handle = (ShaderAPITextureHandle_t)-1;
	uint64 serial = 0;
	Texture ids, dynamic;
	uint32 nativeWidth = 0, nativeHeight = 0; // Geometry UV domain; independent of cropped companion extents.
	std::vector<uint32> owners;
	ComPtr<ID3D12DescriptorHeap> descriptors;
	DescriptorRangeDX12 table{};
	uint64 tableFence = 0;
	uint32 dirtyHead = kNoPage;
	uint64 retainedFence = 0, constantsFence = 0, constantsView = 0;
	float constantsModel[12] = {};
	D3D12_GPU_VIRTUAL_ADDRESS constantsAddress = 0;
};

struct DynamicFace
{
	std::vector<float> rgb; // Packed RGB planes, allocated only after an actual nonzero native dynamic contribution.
	uint32 nextDirty = kNoPage;
	bool queued = false;
};

// The shader packs the array index into the low two bits of each tile address.
constexpr int kAtlasGroupCount = 4;
struct AtlasGroup
{
	DXGI_FORMAT format;
	uint32 width, height, layers;
};
using AtlasLayout = CUtlVectorFixedGrowable<AtlasGroup, kAtlasGroupCount>;

// Cropping to the tiles actually used by native materials can give even identically sized v7 pages
// different extents. Combine the same-format pair that requires the least extra padding each time.
void FitAtlasGroups( AtlasLayout &layout, std::vector<uint32> &pageGroup, std::vector<uint32> &pageSlice )
{
	while ( layout.Count() > kAtlasGroupCount )
	{
		uint64 bestBytes = UINT64_MAX;
		int keep = -1, drop = -1;
		for ( int i = 0; i < layout.Count(); ++i )
		{
			const auto &a = layout[i];
			for ( int j = i + 1; j < layout.Count(); ++j )
			{
				const auto &b = layout[j];
				if ( a.format != b.format )
					continue;
				const uint64 area = uint64( std::max( a.width, b.width ) ) * std::max( a.height, b.height );
				const uint64 padding = ( area - a.width * a.height ) * a.layers +
				    ( area - b.width * b.height ) * b.layers;
				const uint64 bytes = padding * hlight::PagePixelBytes( a.format );
				if ( bytes < bestBytes )
				{
					bestBytes = bytes;
					keep = i;
					drop = j;
				}
			}
		}
		// v7 validates just two formats, so more than four groups always contain a compatible pair.
		Assert( keep >= 0 && drop > keep );
		auto &dst = layout[keep];
		const auto &src = layout[drop];
		for ( size_t p = 0; p < pageGroup.size(); ++p )
		{
			if ( pageGroup[p] == uint32( drop ) )
			{
				pageGroup[p] = keep;
				pageSlice[p] += dst.layers;
			}
			else if ( pageGroup[p] == uint32( layout.Count() - 1 ) )
				pageGroup[p] = drop; // FastRemove moves the last group here.
		}
		dst.width = std::max( dst.width, src.width );
		dst.height = std::max( dst.height, src.height );
		dst.layers += src.layers;
		layout.FastRemove( drop );
	}
}

struct HlightAtlasResources
{
	std::vector<NativePage> pages;
	NativePage neutral; // Explicit native white/unlit standard textures; never a fabricated face.

	struct SpecialPage
	{
		ShaderAPITextureHandle_t handle = 0;
		uint64 serial = 0;
	};

	SpecialPage specialPages[2];
	std::vector<HlightFaceGpuDX12> faces;
	std::vector<HlightTileGpuDX12> tiles;
	Texture groups[kAtlasGroupCount];
	Texture sunGroups[kAtlasGroupCount];
	uint32 separateSunRoute = 0;
	DXGI_FORMAT groupFormats[kAtlasGroupCount] = {};
	Texture zeroDynamic; // Shared 1x1 exact zero; native pages materialize a companion only when needed.
	std::vector<uint32> pageGroup, pageSlice;
	ComPtr<ID3D12Resource> faceBuffer, tileBuffer, failureBuffer;
	D3D12_RESOURCE_STATES faceState = D3D12_RESOURCE_STATE_COPY_DEST, tileState = D3D12_RESOURCE_STATE_COPY_DEST;
	D3D12_RESOURCE_STATES failureState = D3D12_RESOURCE_STATE_COPY_DEST;
	bool metadataUploaded = false, failureUsed = false;
	std::vector<uint8> scratch;
};


struct ViewStyles
{
	uint64 generation, serial;
	std::array<float, 64> values;
};

using DrawConstants = dx12native::DX12HighresDrawConstants;
COMPILE_TIME_ASSERT( sizeof( DrawConstants ) == 320 );
COMPILE_TIME_ASSERT( hlight::kModelBakedPoseKnown == 1 ); // owner.w reserves bit 0 for pose
const uint32 kGpuBakedIdentity = 32;                      // GPU-only face bit: skips three redundant identity matrix loads.
const uint32 kGpuInlinePlanes = 64; // Single-style faces can carry their atlas addresses in the unused style rows.
const float kIdentityModel[12] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0 };

uint32 PowerOfTwoExtent( uint32 used )
{
	uint32 side = 1;
	while ( side < used )
		side <<= 1;
	return side;
}

uint32 ExtentLog2( uint32 side )
{
	uint32 exponent = 0;
	while ( ( 1u << exponent ) < side )
		++exponent;
	return exponent;
}

// Positive binary16 and the unsigned 11/10-bit floats share the same exponent bias.
// Round the discarded mantissa bits to nearest-even, carrying through the exponent
// (also correct for subnormals). Saturate rather than producing infinity at the top.
template <unsigned shift>
uint32 PackLightComponent( uint16 bits )
{
	const uint32 rounded = ( bits + ( ( 1u << ( shift - 1 ) ) - 1 ) + ( ( bits >> shift ) & 1u ) ) >> shift;
	return std::min( rounded, 0x7bffu >> shift );
}

uint8 PackSunVisibility( uint16 bits )
{
	if ( bits >= 0x3c00 )
		return 255;
	const unsigned exponent = bits >> 10;
	if ( exponent < 6 )
		return 0; // Below half an R8 step, including all half subnormals.
	const unsigned shift = 25 - exponent;
	return uint8( ( ( ( 1024u + ( bits & 1023u ) ) * 255u ) + ( 1u << ( shift - 1 ) ) ) >> shift );
}

bool SupportsAtlasSampling( ID3D12Device *device, DXGI_FORMAT format )
{
	D3D12_FEATURE_DATA_FORMAT_SUPPORT support = { format };
	const unsigned required = D3D12_FORMAT_SUPPORT1_TEXTURE2D | D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE;
	return SUCCEEDED( device->CheckFeatureSupport( D3D12_FEATURE_FORMAT_SUPPORT, &support, sizeof( support ) ) ) &&
	    ( support.Support1 & required ) == required;
}

void Transition( CCommandRecorderDX12 *list, ID3D12Resource *resource, D3D12_RESOURCE_STATES &state, D3D12_RESOURCE_STATES next )
{
	if ( state == next )
		return;
	D3D12_RESOURCE_BARRIER barrier{};
	barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	barrier.Transition.pResource = resource;
	barrier.Transition.StateBefore = state;
	barrier.Transition.StateAfter = next;
	barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
	list->ResourceBarrier( 1, &barrier );
	state = next;
}

bool Buffer( ID3D12Device *device, uint64 bytes, D3D12_HEAP_TYPE heapType, D3D12_RESOURCE_FLAGS flags,
    D3D12_RESOURCE_STATES state, ComPtr<ID3D12Resource> &out )
{
	D3D12_HEAP_PROPERTIES heap{};
	heap.Type = heapType;
	D3D12_RESOURCE_DESC desc{};
	desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
	desc.Width = std::max<uint64>( bytes, 256 );
	desc.Height = 1;
	desc.DepthOrArraySize = 1;
	desc.MipLevels = 1;
	desc.SampleDesc.Count = 1;
	desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
	desc.Flags = flags;
	return SUCCEEDED( CreateCommittedResourceDX12( device, &heap, D3D12_HEAP_FLAG_NONE, &desc, state, nullptr, IID_PPV_ARGS( &out ), "highres lightmap", "Highres buffer" ) );
}

bool MakeTexture( ID3D12Device *device, Texture &out, uint32 width, uint32 height, uint32 layers, DXGI_FORMAT format )
{
	D3D12_HEAP_PROPERTIES heap{};
	heap.Type = D3D12_HEAP_TYPE_DEFAULT;
	D3D12_RESOURCE_DESC desc{};
	desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	desc.Width = width;
	desc.Height = height;
	desc.DepthOrArraySize = UINT16( layers );
	desc.MipLevels = 1;
	desc.Format = format;
	desc.SampleDesc.Count = 1;
	if ( !layers || layers > D3D12_REQ_TEXTURE2D_ARRAY_AXIS_DIMENSION || !width || !height ||
	    FAILED( CreateCommittedResourceDX12( device, &heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS( &out.resource ), "highres lightmap", "Highres texture array" ) ) )
		return false;
	out.width = width;
	out.height = height;
	out.layers = layers;
	return true;
}

bool Heap( ID3D12Device *device, ComPtr<ID3D12DescriptorHeap> &out, uint32 count )
{
	D3D12_DESCRIPTOR_HEAP_DESC desc{};
	desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
	desc.NumDescriptors = count;
	return SUCCEEDED( device->CreateDescriptorHeap( &desc, IID_PPV_ARGS( &out ) ) );
}

D3D12_CPU_DESCRIPTOR_HANDLE Slot( ID3D12Device *device, ID3D12DescriptorHeap *heap, uint32 index )
{
	auto h = heap->GetCPUDescriptorHandleForHeapStart();
	h.ptr += SIZE_T( index ) * device->GetDescriptorHandleIncrementSize( D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV );
	return h;
}

void TextureView( ID3D12Device *device, ID3D12Resource *resource, DXGI_FORMAT format, bool array, uint32 layers, D3D12_CPU_DESCRIPTOR_HANDLE dst )
{
	D3D12_SHADER_RESOURCE_VIEW_DESC desc{};
	desc.Format = format;
	desc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	if ( array )
	{
		desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DARRAY;
		desc.Texture2DArray.MipLevels = 1;
		desc.Texture2DArray.ArraySize = std::max( 1u, layers );
	}
	else
	{
		desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
		desc.Texture2D.MipLevels = 1;
	}
	device->CreateShaderResourceView( resource, &desc, dst );
}

void BufferView( ID3D12Device *device, ID3D12Resource *resource, uint32 count, uint32 stride, D3D12_CPU_DESCRIPTOR_HANDLE dst )
{
	D3D12_SHADER_RESOURCE_VIEW_DESC desc{};
	desc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	desc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
	desc.Buffer.NumElements = std::max( 1u, count );
	desc.Buffer.StructureByteStride = stride;
	device->CreateShaderResourceView( resource, &desc, dst );
}

// Adaptive ambient probes: one-mip 3D textures in the order of the t0..t9 space-4 table (R32_UINT indirection,
// R11G11B10_FLOAT DC, six RGBA8_SNORM band textures, R8_UNORM validity, axial or sector free distances). The format
// literals of hprobe_bsp.h are DXGI_FORMAT values.
COMPILE_TIME_ASSERT( hprobe::kR11G11B10Float == uint32( DXGI_FORMAT_R11G11B10_FLOAT ) && hprobe::kRGBA8Snorm == uint32( DXGI_FORMAT_R8G8B8A8_SNORM ) &&
    hprobe::kR8Unorm == uint32( DXGI_FORMAT_R8_UNORM ) && hprobe::kR32Uint == uint32( DXGI_FORMAT_R32_UINT ) );
COMPILE_TIME_ASSERT( hprobe::kR32G32B32A32Uint == uint32( DXGI_FORMAT_R32G32B32A32_UINT ) );
COMPILE_TIME_ASSERT( DX12_PROBE_T_VALIDITY - DX12_PROBE_T_BANDS_FIRST == hprobe::kBands );
const DXGI_FORMAT kProbeFormats[DX12_PROBE_TABLE_COUNT] = { DXGI_FORMAT_R32_UINT, DXGI_FORMAT_R11G11B10_FLOAT,
    DXGI_FORMAT_R8G8B8A8_SNORM, DXGI_FORMAT_R8G8B8A8_SNORM, DXGI_FORMAT_R8G8B8A8_SNORM,
    DXGI_FORMAT_R8G8B8A8_SNORM, DXGI_FORMAT_R8G8B8A8_SNORM, DXGI_FORMAT_R8G8B8A8_SNORM, DXGI_FORMAT_R8_UNORM,
    DXGI_FORMAT_R32_UINT };

DXGI_FORMAT ProbeFormat( const hprobe::GridDisk &grid, uint32 i )
{
	return i == DX12_PROBE_T_FREE_DISTANCE ? DXGI_FORMAT( grid.freeDistanceFormat ) : kProbeFormats[i];
}

uint32 ProbeTexelBytes( const hprobe::GridDisk &grid, uint32 i )
{
	if ( i == DX12_PROBE_T_VALIDITY )
		return 1;
	return ProbeFormat( grid, i ) == DXGI_FORMAT_R32G32B32A32_UINT ? 16 : 4;
}

const char *const kProbeNames[DX12_PROBE_TABLE_COUNT] = { "indirection", "dc", "band1", "band2", "band3", "band4", "band5", "band6", "validity", "freeDistance" };
// Probe streaming (Impl::StreamProbes): the camera neighbourhood scanned for wanted bricks (24 bricks = 2304 units at
// spacing 24), the bricks uploaded per submission (about 1 MiB of staging over the nine atlas tables) and the smallest
// useful atlas.
const int32 kProbeStreamRadiusBricks = 24;
const size_t kProbeStreamBricksPerSubmission = 256;
const uint32 kProbeStreamMinBricks = 512;

struct Texture3D
{
	ComPtr<ID3D12Resource> resource;
	D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COPY_DEST;
	uint32 width = 0, height = 0, depth = 0;
};

D3D12_RESOURCE_DESC Texture3DDesc( uint32 width, uint32 height, uint32 depth, DXGI_FORMAT format )
{
	D3D12_RESOURCE_DESC desc{};
	desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE3D;
	desc.Width = width;
	desc.Height = height;
	desc.DepthOrArraySize = UINT16( depth );
	desc.MipLevels = 1;
	desc.Format = format;
	desc.SampleDesc.Count = 1;
	return desc;
}

bool MakeTexture3D( ID3D12Device *device, Texture3D &out, uint32 width, uint32 height, uint32 depth, DXGI_FORMAT format )
{
	D3D12_HEAP_PROPERTIES heap{};
	heap.Type = D3D12_HEAP_TYPE_DEFAULT;
	const D3D12_RESOURCE_DESC desc = Texture3DDesc( width, height, depth, format );
	if ( FAILED( CreateCommittedResourceDX12( device, &heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS( &out.resource ), "probe grid", "Probe volume" ) ) )
		return false;
	out.width = width;
	out.height = height;
	out.depth = depth;
	return true;
}

// resource == nullptr creates the typed null view the fallback table binds.
void Texture3DView( ID3D12Device *device, ID3D12Resource *resource, DXGI_FORMAT format, D3D12_CPU_DESCRIPTOR_HANDLE dst )
{
	D3D12_SHADER_RESOURCE_VIEW_DESC desc{};
	desc.Format = format;
	desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D;
	desc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	desc.Texture3D.MipLevels = 1;
	device->CreateShaderResourceView( resource, &desc, dst );
}

uint64 CommittedBytes( ID3D12Device *device, ID3D12Resource *resource )
{
	if ( !resource )
		return 0;
	const auto desc = resource->GetDesc();
	return device->GetResourceAllocationInfo( 0, 1, &desc ).SizeInBytes;
}
} // namespace

// Guards the native-domain state. Unlocking publishes the two flags every draw reads (EnhancedMap, Rejected), so the
// recording thread tests them without taking the lock.
struct HighresStateMutex
{
	std::recursive_mutex inner;
	const bool &enhanced;
	const DX12HighresMapStatus &status;
	std::atomic<bool> enhancedPublished{ false }, rejectedPublished{ false };
	std::atomic<uint64> statePublished{ 0 }; // nativeMapGeneration << 2 | state, one word so a reader never sees a torn pair

	HighresStateMutex( const bool &enhancedRequired, const DX12HighresMapStatus &mapStatus ) : enhanced( enhancedRequired ), status( mapStatus ) {}
};

struct HighresStateLock
{
	HighresStateMutex &mutex;

	explicit HighresStateLock( HighresStateMutex &m ) : mutex( m ) { mutex.inner.lock(); }

	~HighresStateLock()
	{
		mutex.enhancedPublished.store( mutex.enhanced, std::memory_order_relaxed );
		mutex.rejectedPublished.store( mutex.status.state == DX12_HIGHRES_REJECTED, std::memory_order_relaxed );
		mutex.statePublished.store( ( mutex.status.nativeMapGeneration << 2 ) | uint64( mutex.status.state ), std::memory_order_relaxed );
		mutex.inner.unlock();
	}

	HighresStateLock( const HighresStateLock & ) = delete;
	HighresStateLock &operator=( const HighresStateLock & ) = delete;
};

struct CHighresLightmapsDX12::Impl : HlightAtlasResources
{
	HighresStateMutex mutex{ enhancedRequired, status };
	CShaderDeviceDX12 *device = nullptr;
	CShaderAPIDX12 *api = nullptr;
	DX12HighresMapStatus status{};
	char error[512] = {};
	std::shared_ptr<const HlightNativeDomain> domain;
	cubemap_override::Directory liveCubemaps{};
	bool ldrStandIns = false;
	std::shared_ptr<const HlightNativeAtlas> atlas;
	// Validated pak assets of the admitted (or last admitted) map; retained across retire so a reload of identical pak
	// content skips the decode. prefetch writes prefetched; both are touched by this thread only after JoinPrefetch.
	std::shared_ptr<const MapAssets> assets, prefetched;
	std::thread prefetch;

	void JoinPrefetch()
	{
		if ( prefetch.joinable() )
			prefetch.join();
	}

	hlight::FileViewV7 file{};
	const hlight::ModeViewV7 *mode = nullptr;
	bool enhancedRequired = false;
	bool bridgeAttempted = false;
	bool receiverSnapshots = false; // receiver state the precached materials were last refreshed under
	std::vector<DynamicFace> dynamics;

	struct Readback
	{
		uint64 fence, generation, layoutGeneration;
		ComPtr<ID3D12Resource> resource;
	};

	std::vector<Readback> readbacks;
	ComPtr<ID3D12Resource> spareReadback;
	std::vector<ViewStyles> views;
	uint64 nextViewSerial = 1, commonRetainedFence = 0, polledFence = ~uint64( 0 );
	// The current load's .light lump patch (SidecarLumpPatch), read once per map name.
	char patchMap[260] = {};
	bool patchValid = false;
	HlightSidecarPatch patch;
	// Render-thread debug data, independent of the streaming atlas. Only a cluster change replaces the instance SRV.
	struct DebugProbe
	{
		Vector center;
		uint32 dc;
		uint32 bands[hprobe::kBands];
	};

	static_assert( sizeof( DebugProbe ) == 40, "probe_debug.hlsli structured buffer stride" );
	CUtlVector<CUtlVector<DebugProbe>> debugClusters;
	CUtlVector<uint8> debugPvs;
	bool debugMissing = false;
	int debugCluster = -2;
	uint32 debugCount = 0;
	ComPtr<ID3D12Resource> debugInstances;
	ComPtr<ID3D12RootSignature> debugRoot;
	ComPtr<ID3D12PipelineState> debugPipeline;
	DXGI_FORMAT debugColor = DXGI_FORMAT_UNKNOWN, debugDepth = DXGI_FORMAT_UNKNOWN;
	int debugSamples = 0, debugQuality = 0;
	ComPtr<ID3D12Resource> debugZ;
	ComPtr<ID3D12DescriptorHeap> debugDsv;
	D3D12_RESOURCE_STATES debugZState = D3D12_RESOURCE_STATE_COPY_DEST;
	int debugWidth = 0, debugHeight = 0;

	// Adaptive ambient probes (maps/<name>.hprobe beside the .hlight in the pak): the selected mode's CPU asset lives with the
	// map; the ten textures become resident on the first PBR probe consumer draw and are dropped with the device.
	hprobe::FileView probeFile{};
	const hprobe::ModeView *probeMode = nullptr;
	Texture3D probeTextures[DX12_PROBE_TABLE_COUNT];
	ComPtr<ID3D12DescriptorHeap> probeViews, probeNullViews;
	bool probeResident = false;
	DescriptorRangeDX12 probeTable{};
	uint64 probeTableFence = 0, probeRetainedFence = 0, probeConstantsFence = 0;
	D3D12_GPU_VIRTUAL_ADDRESS probeConstantsAddress = 0;
	// Atlas bricks of the GPU textures: the asset's layout, or the capacity-limited streaming atlas.
	uint32 probeGpuAtlas[3] = {};
	// Streaming (the whole grid does not fit the adapter budget): the indirection keeps the full brick extent and maps each
	// brick to its GPU atlas slot or hlight::kMissing (Probe_Decode then uses the engine ambient cube). Each submission
	// uploads a bounded number of the bricks nearest the camera into slots whose bricks are no longer wanted.
	bool probeStreaming = false;
	int32 probeCluster = -2;
	uint32 probeAlignment = 1;
	CUtlVector<uint8> probePvs, probeVisibility;       // per-slot box visibility cached for this cluster
	std::vector<uint32> probeCellOf;                   // asset slot -> indirection cell
	std::vector<uint32> probeGpuSlotOf;                // asset slot -> GPU slot or kMissing
	std::vector<uint32> probeDiskOf;                   // GPU slot -> asset slot or kMissing
	std::vector<uint32> probeWanted;                   // asset slot -> epoch of the last wanted set that contained it
	std::vector<std::pair<uint32, uint32>> probeOrder; // wanted set: (squared brick distance, asset slot), nearest first
	std::vector<std::pair<uint32, uint32>> probeMoves;
	std::vector<uint8> probeStaging, probeIndirectionStaging;
	uint32 probeEpoch = 0, probeOrderNext = 0, probeEvictCursor = 0;
	uint32 probeRadiusCount = 0, probeWantedCount = 0;
	bool probeWantedLogPending = false;
	// The streaming indirection covers the camera neighbourhood only (boxDim bricks around the camera); the shader's
	// range check uses the same extent, so a brick outside the box is exactly a brick that is not wanted.
	uint32 probeBoxDims[3] = {};
	int32 probeBoxLo[3] = { INT_MIN, INT_MIN, INT_MIN };
	std::vector<uint32> probeBoxSlots; // box cell -> asset slot (or missing), cached on box moves
	bool probeIndirectionDirty = true;
	int32 probeCameraBrick[3] = { INT_MIN, INT_MIN, INT_MIN };
	uint64 probeStreamFence = 0;
	// Recent highres receiver draws, oldest overwritten first; a rejection is attributed to those of its window (BreakOnHighresFailure).
	std::array<DrawNote, kDrawRing> draws = {};
	uint64 drawCount = 0, cleanFence = 0; // cleanFence: the newest readback that carried no failure
	bool failureLogged = false;           // the shader latches its first failure, so each map reports once

	void NoteDraw( const DrawIdentity &draw, uint64 fence, uint32 page )
	{
		draws[drawCount++ % kDrawRing] = { draw.vertexShader, draw.pixelShader, fence, draw.meshToken, page, draw.firstIndex, draw.indexCount };
	}

	// Anything wrong with the .light, a runtime step or the native bridge only drops the enhanced lighting: the map keeps
	// its native lighting.
	void Fail( const char *reason )
	{
		// A map already on its own lighting (no enhanced asset) has nothing left to drop.
		if ( status.state == DX12_HIGHRES_ORDINARY && !enhancedRequired && !mode )
			return;
		Disable( reason && *reason ? reason : "Highres lightmaps: native boundary failed" );
	}

	// The native engine bridge broke its contract: its receiver draws stop until the client drops the map's enhanced
	// lighting (DisableMap), which reports the reason. A map already on its own lighting has nothing to stop.
	void Reject( const char *reason )
	{
		if ( !mode || status.state == DX12_HIGHRES_REJECTED )
			return;
		V_strncpy( error, reason && *reason ? reason : "Highres lightmaps: native boundary failed", sizeof( error ) );
		status.state = DX12_HIGHRES_REJECTED;
	}

	void Disable( const char *reason )
	{
		if ( reason != error )
			V_strncpy( error, reason && *reason ? reason : "Highres lightmaps: enhanced sidecar is incompatible with native materials", sizeof( error ) );
		Warning( "Highres lightmaps: enhanced lighting disabled; continuing with the map's own lighting: %s\n", error );
		ClearGpu();
		ClearProbes();
		atlas.reset();
		dynamics.clear();
		mode = nullptr;
		enhancedRequired = false;
		status.state = DX12_HIGHRES_ORDINARY;
		status.layoutGeneration = 0;
		status.pageCount = 0;
		if ( domain )
		{
			status.faceLump = domain->faceLump;
			status.lightingLump = domain->lightingLump;
		}
	}

	void Detach()
	{
		if ( !api )
			return;
		for ( auto &page : pages )
		{
			auto *texture = api->FindTexture( page.handle );
			if ( texture && texture->allocationSerial == page.serial )
			{
				texture->highresPage = kNoPage;
				texture->highresLayoutGeneration = 0;
			}
		}
	}

	void ClearGpu()
	{
		Detach();
		pages.clear();
		faces.clear();
		tiles.clear();
		neutral = {};
		zeroDynamic = {};
		for ( auto &special : specialPages )
			special = {};
		for ( auto &dynamic : dynamics )
		{
			dynamic.queued = false;
			dynamic.nextDirty = kNoPage;
		}
		for ( auto &group : groups )
			group = {};
		for ( auto &group : sunGroups )
			group = {};
		separateSunRoute = 0;
		faceBuffer.Reset();
		tileBuffer.Reset();
		failureBuffer.Reset();
		spareReadback.Reset();
		metadataUploaded = failureUsed = failureLogged = false;
		commonRetainedFence = 0;
		drawCount = cleanFence = 0;
		faceState = tileState = failureState = D3D12_RESOURCE_STATE_COPY_DEST;
		status.gpuBytes = 0;
	}

	const char *BuildAtlas();
	bool LoadAssets( IFileSystem *fs, const char *path, std::shared_ptr<const MapAssets> held,
	    std::shared_ptr<const MapAssets> prefetchedAssets, HlightSidecarPatch *reloadPatch );

	void PublishAtlas()
	{
		// Atlas resources and any recorded uploads are complete; only now replace associations on the live handles.
		for ( uint32 p = 0; p < pages.size(); ++p )
		{
			auto *texture = api->FindTexture( pages[p].handle );
			texture->highresPage = p;
			texture->highresLayoutGeneration = atlas->layoutGeneration;
		}
		for ( uint32 f = 0; f < dynamics.size(); ++f )
		{
			auto &dynamic = dynamics[f];
			const int32 page = atlas->placements[f].page;
			if ( page < 0 || dynamic.rgb.empty() || !( mode->faces[f].flags & hlight::kFaceHasLighting ) )
				continue;
			dynamic.nextDirty = pages[page].dirtyHead;
			dynamic.queued = true;
			pages[page].dirtyHead = f; // Recreate GPU companions from the still-live CPU dynamic contributions.
		}
		status.layoutGeneration = atlas->layoutGeneration;
		status.pageCount = uint32( pages.size() );
		status.state = DX12_HIGHRES_READY;
	}


	static IVEngineServer *ProbeBsp()
	{
		static CreateInterfaceFn factory = Sys_GetFactory( "engine" );
		static auto *bsp = factory ? static_cast<IVEngineServer *>( factory( INTERFACEVERSION_VENGINESERVER,
		                                 nullptr ) ) :
		                             nullptr;
		return bsp;
	}

	void IndexDebugProbes( IVEngineServer &bsp )
	{
		const auto &g = *probeMode->grid;
		const uint64 texels = hprobe::AtlasTexels( g );
		debugPvs.SetCount( bsp.GetPVSForCluster( 0, 0, nullptr ) );
		debugClusters.SetCount( debugPvs.Count() * 8 );

		// Sweep finest-grid planes. A coarse leaf contributes only at multiples of its spacing,
		// including its high face. One plane of stamps deduplicates same- and mixed-level edges.
		const uint32 nx = g.brickDims[0], ny = g.brickDims[1], cells = hprobe::kBrickCells;
		const uint32 width = nx * cells + 1;
		CUtlVector<uint16> stamps;
		stamps.SetCount( width * ( ny * cells + 1 ) );
		stamps.FillWithValue( 0 );
		for ( uint32 bz = 0; bz < g.brickDims[2]; ++bz )
			for ( uint32 dz = 0; dz <= cells; ++dz )
				for ( uint32 by = 0; by < ny; ++by )
					for ( uint32 bx = 0; bx < nx; ++bx )
					{
						const uint32 entry = probeMode->indirection[bx + nx * ( by + ny * bz )];
						if ( entry == hlight::kMissing )
							continue;
						const uint32 slot = hprobe::BrickSlot( entry ), side = 1u << hprobe::BrickLevel( entry );
						const uint32 localZ = bz % side * cells + dz;
						if ( bx % side || by % side || localZ % side || ( dz == cells && localZ < cells * side ) )
							continue;
						const uint32 lz = localZ / side;
						for ( uint32 ly = 0; ly < hprobe::kBrickProbes; ++ly )
						{
							const uint32 base = hprobe::TexelIndex( g, slot, 0, ly, lz );
							for ( uint32 lx = 0; lx < hprobe::kBrickProbes; ++lx )
							{
								if ( !probeMode->validity[base + lx] )
									continue;
								const uint32 x = bx * cells + lx * side, y = by * cells + ly * side;
								const uint32 z = bz * cells + dz;
								uint16 &stamp = stamps[x + width * y];
								if ( stamp == z + 1 )
									continue;
								stamp = uint16( z + 1 );
								const Vector pos( g.origin[0] + float( x ) * g.spacing,
								    g.origin[1] + float( y ) * g.spacing, g.origin[2] + float( z ) * g.spacing );
								const int cluster = bsp.GetClusterForOrigin( pos );
								if ( cluster >= 0 && cluster < debugClusters.Count() )
								{
									auto &points = debugClusters[cluster];
									DebugProbe &probe = points[points.AddToTail()];
									probe.center = pos;
									probe.dc = probeMode->dc[base + lx];
									for ( uint32 b = 0; b < hprobe::kBands; ++b )
									{
										const uint64 texel = b * texels + base + lx;
										memcpy( &probe.bands[b], probeMode->bands + 4 * texel, 4 );
									}
								}
							}
						}
					}
	}

	void SelectDebugProbes( IVEngineServer &bsp, int cluster )
	{
		if ( !debugClusters.Count() )
			IndexDebugProbes( bsp );
		debugCluster = cluster;
		debugCount = 0;
		debugInstances.Reset();
		bsp.GetPVSForCluster( cluster, debugPvs.Count(), debugPvs.Base() );
		auto visible = [this]( int i )
		{
			return debugPvs[i >> 3] & ( 1 << ( i & 7 ) );
		};
		FOR_EACH_VEC( debugClusters, i )
		{
			if ( visible( i ) )
				debugCount += debugClusters[i].Count();
		}
		if ( !debugCount ||
		    !Buffer( device->NativeDevice(), sizeof( DebugProbe ) * debugCount, D3D12_HEAP_TYPE_DEFAULT,
		        D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST, debugInstances ) )
			return;
		D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COPY_DEST;
		size_t offset = 0;
		FOR_EACH_VEC( debugClusters, i )
		{
			const auto &points = debugClusters[i];
			if ( visible( i ) && points.Count() )
			{
				const size_t bytes = points.Count() * sizeof( DebugProbe );
				if ( !UploadBuffer( debugInstances.Get(), state, points.Base(), bytes, offset, false ) )
				{
					debugInstances.Reset();
					return;
				}
				offset += bytes;
			}
		}
		Transition( device->CommandList(), debugInstances.Get(), state, kProbeReadState );
	}

	// Seed a private writable depth buffer with the opaque scene. Probes occlude one another without
	// substituting fictitious scene depths for temporal reconstruction or other post effects.
	bool CopyDebugDepth( const RenderTargetBindingDX12 &target )
	{
		if ( !debugZ || debugWidth != target.width || debugHeight != target.height ||
		    debugSamples != target.sampleCount || debugQuality != target.sampleQuality )
		{
			auto *native = device->NativeDevice();
			D3D12_HEAP_PROPERTIES heap{};
			heap.Type = D3D12_HEAP_TYPE_DEFAULT;
			const auto desc = device->SceneDepth()->GetDesc();
			debugZState = D3D12_RESOURCE_STATE_COPY_DEST;
			D3D12_DESCRIPTOR_HEAP_DESC dsvHeap{};
			dsvHeap.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
			dsvHeap.NumDescriptors = 1;
			if ( FAILED( native->CreateDescriptorHeap( &dsvHeap, IID_PPV_ARGS( &debugDsv ) ) ) ||
			    FAILED( CreateCommittedResourceDX12( native, &heap, D3D12_HEAP_FLAG_NONE, &desc, debugZState, nullptr,
			        IID_PPV_ARGS( &debugZ ), "probe grid", "Probe debug depth" ) ) )
				return false;
			D3D12_DEPTH_STENCIL_VIEW_DESC dsv{};
			dsv.Format = device->SceneDepthFormat();
			dsv.ViewDimension = target.sampleCount > 1 ? D3D12_DSV_DIMENSION_TEXTURE2DMS : D3D12_DSV_DIMENSION_TEXTURE2D;
			native->CreateDepthStencilView( debugZ.Get(), &dsv, debugDsv->GetCPUDescriptorHandleForHeapStart() );
			debugWidth = target.width;
			debugHeight = target.height;
		}
		auto *list = device->CommandList();
		device->RetainResource( debugZ.Get() );
		device->RetainResource( debugDsv.Get() );
		device->TransitionSceneDepth( D3D12_RESOURCE_STATE_COPY_SOURCE );
		Transition( list, debugZ.Get(), debugZState, D3D12_RESOURCE_STATE_COPY_DEST );
		list->CopyResource( debugZ.Get(), device->SceneDepth() );
		device->TransitionSceneDepth( D3D12_RESOURCE_STATE_DEPTH_WRITE );
		Transition( list, debugZ.Get(), debugZState, D3D12_RESOURCE_STATE_DEPTH_WRITE );
		return true;
	}

	bool PrepareDebugPipeline( const RenderTargetBindingDX12 &target )
	{
		if ( debugPipeline && debugColor == target.colorFormat && debugDepth == target.depthFormat &&
		    debugSamples == target.sampleCount && debugQuality == target.sampleQuality )
			return true;
		auto *native = device->NativeDevice();
		if ( !debugRoot )
		{
			D3D12_ROOT_PARAMETER parameters[3]{};
			parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
			parameters[0].Constants = { 2, 1, 20 };
			parameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
			parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
			parameters[1].Descriptor = { 0, 0 };
			parameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
			parameters[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
			parameters[2].Constants = { 1, 1, 12 };
			parameters[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
			D3D12_ROOT_SIGNATURE_DESC root{};
			root.NumParameters = ARRAYSIZE( parameters );
			root.pParameters = parameters;
			ComPtr<ID3DBlob> blob;
			if ( FAILED( D3D12SerializeRootSignature( &root, D3D_ROOT_SIGNATURE_VERSION_1, &blob, nullptr ) ) ||
			    FAILED( native->CreateRootSignature( 0, blob->GetBufferPointer(), blob->GetBufferSize(),
			        IID_PPV_ARGS( &debugRoot ) ) ) )
				return false;
		}
		const auto *vs = api->ResolveNamedShader( "probe_debug_vs51", false, 0, 0 );
		const auto *ps = api->ResolveNamedShader( "probe_debug_ps51", true, 0, 0 );
		if ( !vs || !ps )
			return false;
		D3D12_GRAPHICS_PIPELINE_STATE_DESC desc{};
		desc.pRootSignature = debugRoot.Get();
		desc.VS = vs->Bytecode();
		desc.PS = ps->Bytecode();
		desc.SampleMask = UINT_MAX;
		desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
		desc.NumRenderTargets = 1;
		desc.RTVFormats[0] = debugColor = target.colorFormat;
		desc.DSVFormat = debugDepth = target.depthFormat;
		desc.SampleDesc.Count = debugSamples = target.sampleCount;
		desc.SampleDesc.Quality = debugQuality = target.sampleQuality;
		desc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_RED |
		    D3D12_COLOR_WRITE_ENABLE_GREEN | D3D12_COLOR_WRITE_ENABLE_BLUE;
		desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
		desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
		desc.RasterizerState.DepthClipEnable = TRUE;
		desc.DepthStencilState.DepthEnable = TRUE;
		desc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
		desc.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
		return SUCCEEDED( native->CreateGraphicsPipelineState( &desc, IID_PPV_ARGS( &debugPipeline ) ) );
	}

	void ClearProbeGpu( bool keepDebugPipeline = false )
	{
		debugInstances.Reset();
		if ( !keepDebugPipeline )
		{
			debugZ.Reset();
			debugDsv.Reset();
			debugRoot.Reset();
			debugPipeline.Reset();
		}
		debugCluster = -2;
		for ( auto &texture : probeTextures )
			texture = {};
		probeViews.Reset();
		probeNullViews.Reset();
		probeResident = false;
		probeTable = {};
		probeTableFence = probeRetainedFence = probeConstantsFence = 0;
		probeConstantsAddress = 0;
		probeStreaming = false;
		probeAlignment = 1;
		probeCluster = -2;
		probePvs.Purge();
		probeVisibility.Purge();
		probeCellOf.clear();
		probeGpuSlotOf.clear();
		probeDiskOf.clear();
		probeWanted.clear();
		probeOrder.clear();
		probeEpoch = probeOrderNext = probeEvictCursor = 0;
		probeRadiusCount = probeWantedCount = 0;
		probeWantedLogPending = false;
		for ( uint32 axis = 0; axis < 3; ++axis )
		{
			probeBoxDims[axis] = 0;
			probeBoxLo[axis] = INT_MIN;
		}
		probeBoxSlots.clear();
		probeIndirectionDirty = true;
		probeStreamFence = 0;
		probeCameraBrick[0] = probeCameraBrick[1] = probeCameraBrick[2] = INT_MIN;
		status.probeBytes = 0;
		if ( probeMode )
			status.probeError[0] = 0; // a validated asset's only runtime failure is residency, retried on the next device
	}

	void ClearProbes( bool keepDebugPipeline = false )
	{
		ClearProbeGpu( keepDebugPipeline );
		debugClusters.Purge();
		debugPvs.Purge();
		debugMissing = false;
		probeMode = nullptr;
		probeFile = {};
	}

	void Poll()
	{
		if ( !device )
			return;
		const uint64 completed = device->CompletedFenceValue();
		if ( completed == polledFence )
			return;
		polledFence = completed;
		for ( size_t i = 0; i < readbacks.size(); )
		{
			auto &r = readbacks[i];
			if ( r.fence > completed )
			{
				++i;
				continue;
			}
			if ( !atlas || r.layoutGeneration != atlas->layoutGeneration )
			{
				readbacks.erase( readbacks.begin() + i );
				continue;
			}
			uint32 *value = nullptr;
			D3D12_RANGE read{ 0, kFailureBytes };
			if ( FAILED( r.resource->Map( 0, &read, reinterpret_cast<void **>( &value ) ) ) )
				Fail( "Highres lightmaps: GPU validation readback failed" );
			else
			{
				if ( value[0] )
				{
					if ( !failureLogged )
					{
						failureLogged = true;
						const char *reasons[] = { "unknown", "coordinate bounds", "owner ID", "tile index", "tile page group", "lightstyle" };
						float uv[2];
						memcpy( uv, value + 6, sizeof( uv ) );
						char reason[512];
						V_snprintf( reason, sizeof( reason ),
						    "Highres lightmaps: shader sampled an unowned native lightmap cell "
						    "(reason=%s page=%u cell=%d,%d face=%u UV=%.9g,%.9g detail=%u); highres lighting continues",
						    value[1] < ARRAYSIZE( reasons ) ? reasons[value[1]] : reasons[0], value[2],
						    static_cast<int32>( value[3] ), static_cast<int32>( value[4] ), value[5], uv[0], uv[1], value[8] );
						Warning( "%s\n", reason );
						BreakOnHighresFailure( reason, value, r.fence, cleanFence, r.generation, draws.data(), drawCount );
					}
				}
				else
					cleanFence = r.fence;
				D3D12_RANGE written{ 0, 0 };
				r.resource->Unmap( 0, &written );
				// Recycle only after both the copy fence and the CPU validation
				// read are complete. Other in-flight generations remain distinct.
				if ( !spareReadback )
					spareReadback = std::move( r.resource );
			}
			readbacks.erase( readbacks.begin() + i );
		}
	}

	bool CopyFailure()
	{
		if ( !failureUsed || !failureBuffer || !device->CommandList() )
			return true;
		const uint64 fence = device->NextFenceValue();
		Readback r{};
		r.fence = fence;
		r.generation = domain->mapGeneration;
		r.layoutGeneration = atlas->layoutGeneration;
		const bool reuse = !readbacks.empty() && readbacks.back().fence == fence &&
		    readbacks.back().layoutGeneration == r.layoutGeneration;
		if ( reuse )
			r.resource = readbacks.back().resource;
		else if ( spareReadback )
			r.resource = std::move( spareReadback );
		else if ( !Buffer( device->NativeDevice(), 256, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST, r.resource ) )
			return false;
		api->m_Pipeline.RetainExternalResource( r.resource.Get(), fence );
		api->m_Pipeline.RetainExternalResource( failureBuffer.Get(), fence );
		Transition( device->CommandList(), failureBuffer.Get(), failureState, D3D12_RESOURCE_STATE_COPY_SOURCE );
		device->CommandList()->CopyBufferRegion( r.resource.Get(), 0, failureBuffer.Get(), 0, kFailureBytes );
		Transition( device->CommandList(), failureBuffer.Get(), failureState, D3D12_RESOURCE_STATE_UNORDERED_ACCESS );
		if ( !reuse )
		{
			try
			{
				readbacks.push_back( std::move( r ) );
			}
			catch ( const std::bad_alloc & )
			{
				return false;
			}
		}
		failureUsed = false;
		return true;
	}

	// Small row chunks avoid a second whole-atlas allocation. UploadStructured provides
	// fence-owned upload storage; the native texture and its old contents remain owned.
	bool Upload( Texture &texture, uint32 slice, uint32 x, uint32 y, uint32 width, uint32 height,
	    DXGI_FORMAT format, uint32 pixelBytes, const uint8 *source, size_t sourcePitch, bool splitRGBA16 = false )
	{
		const uint32 pitch = ( width * pixelBytes + 255u ) & ~255u;
		const uint64 fence = device->NextFenceValue();
		auto *list = device->CommandList();
		if ( !list )
			return false;
		api->m_Pipeline.RetainExternalResource( texture.resource.Get(), fence );
		Transition( list, texture.resource.Get(), texture.state, D3D12_RESOURCE_STATE_COPY_DEST );
		for ( uint32 row = 0; row < height; row += 128 )
		{
			const uint32 rows = std::min( 128u, height - row );
			const size_t bytes = ( size_t( pitch ) * rows + 511 ) & ~size_t( 511 );
			if ( bytes > scratch.size() )
				return false;
			if ( !source )
				memset( scratch.data(), 0, bytes );
			else
				for ( uint32 r = 0; r < rows; ++r )
				{
					uint8 *dst = scratch.data() + size_t( r ) * pitch;
					const uint8 *src = source + size_t( row + r ) * sourcePitch;
					const uint16 *rgba = reinterpret_cast<const uint16 *>( src );
					if ( !splitRGBA16 )
						memcpy( dst, src, size_t( width ) * pixelBytes );
					else if ( format == DXGI_FORMAT_R8_UNORM )
					{
						for ( uint32 i = 0; i < width; ++i, rgba += 4 )
							dst[i] = PackSunVisibility( rgba[3] );
					}
					else
					{
						uint32 *rgb = reinterpret_cast<uint32 *>( dst );
						for ( uint32 i = 0; i < width; ++i, rgba += 4 )
							rgb[i] = PackLightComponent<4>( rgba[0] ) | ( PackLightComponent<4>( rgba[1] ) << 11 ) | ( PackLightComponent<5>( rgba[2] ) << 22 );
					}
				}
			ID3D12Resource *upload = nullptr;
			uint64 offset = 0;
			if ( !api->m_Pipeline.UploadStructured( scratch.data(), bytes, 512, fence, &upload, &offset ) )
				return false;
			D3D12_TEXTURE_COPY_LOCATION src{}, dst{};
			src.pResource = upload;
			src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
			src.PlacedFootprint.Offset = offset;
			src.PlacedFootprint.Footprint = { format, width, rows, 1, pitch };
			dst.pResource = texture.resource.Get();
			dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
			dst.SubresourceIndex = slice;
			list->CopyTextureRegion( &dst, x, y + row, 0, &src, nullptr );
		}
		return true;
	}

	bool UploadBuffer( ID3D12Resource *buffer, D3D12_RESOURCE_STATES &state, const void *data, size_t bytes,
	    size_t destinationOffset = 0, bool finalize = true )
	{
		if ( !bytes )
			return true;
		const uint64 fence = device->NextFenceValue();
		api->m_Pipeline.RetainExternalResource( buffer, fence );
		Transition( device->CommandList(), buffer, state, D3D12_RESOURCE_STATE_COPY_DEST );
		// Keep dense map payloads out of a single oversized transient upload allocation.
		for ( size_t copied = 0; copied < bytes; )
		{
			const size_t chunk = std::min<size_t>( bytes - copied, 8u * 1024u * 1024u );
			ID3D12Resource *upload = nullptr;
			uint64 offset = 0;
			if ( !api->m_Pipeline.UploadStructured( static_cast<const uint8 *>( data ) + copied, chunk, 1, fence, &upload, &offset ) )
				return false;
			device->CommandList()->CopyBufferRegion( buffer, destinationOffset + copied, upload, offset, chunk );
			copied += chunk;
		}
		if ( finalize )
			Transition( device->CommandList(), buffer, state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE );
		return true;
	}

	// Probe volumes are read by pixel shaders (models) and vertex shaders (per-sprite detail gather).
	static constexpr D3D12_RESOURCE_STATES kProbeReadState =
	    D3D12_RESOURCE_STATES( D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE );

	// One-mip 3D upload in slice groups of at most 8 MiB: rows are padded to the 256-byte pitch, a slice is pitch * height.
	bool Upload3D( Texture3D &texture, DXGI_FORMAT format, uint32 pixelBytes, const uint8 *source )
	{
		auto *list = device->CommandList();
		const uint64 fence = device->NextFenceValue();
		const uint32 pitch = ( texture.width * pixelBytes + 255u ) & ~255u;
		const size_t slice = size_t( pitch ) * texture.height;
		const uint32 group = uint32( std::max<size_t>( 1, ( size_t( 8 ) << 20 ) / slice ) );
		api->m_Pipeline.RetainExternalResource( texture.resource.Get(), fence );
		Transition( list, texture.resource.Get(), texture.state, D3D12_RESOURCE_STATE_COPY_DEST );
		std::vector<uint8> staging( ( slice * std::min( group, texture.depth ) + 511 ) & ~size_t( 511 ) );
		for ( uint32 z = 0; z < texture.depth; z += group )
		{
			const uint32 slices = std::min( group, texture.depth - z );
			const size_t bytes = ( slice * slices + 511 ) & ~size_t( 511 );
			memset( staging.data(), 0, bytes );
			for ( uint32 d = 0; d < slices; ++d )
				for ( uint32 y = 0; y < texture.height; ++y )
					memcpy( staging.data() + d * slice + size_t( y ) * pitch, source + ( size_t( z + d ) * texture.height + y ) * texture.width * pixelBytes, size_t( texture.width ) * pixelBytes );
			ID3D12Resource *upload = nullptr;
			uint64 offset = 0;
			if ( !api->m_Pipeline.UploadStructured( staging.data(), bytes, 512, fence, &upload, &offset ) )
				return false;
			D3D12_TEXTURE_COPY_LOCATION src{}, dst{};
			src.pResource = upload;
			src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
			src.PlacedFootprint.Offset = offset;
			src.PlacedFootprint.Footprint = { format, texture.width, texture.height, slices, pitch };
			dst.pResource = texture.resource.Get();
			dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
			dst.SubresourceIndex = 0;
			list->CopyTextureRegion( &dst, 0, 0, z, &src, nullptr );
		}
		Transition( list, texture.resource.Get(), texture.state, kProbeReadState );
		return true;
	}

	// Selects the optional probe grid paired with the admitted .hlight for the selected mode. Failure only records the
	// reason in the status: PBR model receivers then bind the engine ambient cube and nothing else changes.
	void SelectProbes()
	{
		if ( assets->probeValid )
		{
			probeFile = assets->probeFile;
			if ( ( probeMode = hprobe::FindMode( probeFile, mode->record->faceLump, mode->record->lightingLump ) ) )
			{
				status.probeBrickCount = probeMode->record->brickCount;
				return;
			}
			probeFile = {};
		}
		V_strncpy( status.probeError, assets->probeValid ? "the asset has no grid for the selected lighting mode" : assets->probeReason, sizeof( status.probeError ) );
	}

	// The asset arrays of each probe texture in DX12_PROBE_T_* order (indirection, DC, six bands, validity, free distance).
	void ProbeSources( const uint8 *( &sources )[DX12_PROBE_TABLE_COUNT] ) const
	{
		const uint64 texels = hprobe::AtlasTexels( *probeMode->grid );
		sources[DX12_PROBE_T_INDIRECTION] = reinterpret_cast<const uint8 *>( probeMode->indirection );
		sources[DX12_PROBE_T_DC] = reinterpret_cast<const uint8 *>( probeMode->dc );
		for ( uint32 b = 0; b < hprobe::kBands; ++b )
			sources[DX12_PROBE_T_BANDS_FIRST + b] = reinterpret_cast<const uint8 *>( probeMode->bands ) + uint64( b ) * texels * 4;
		sources[DX12_PROBE_T_VALIDITY] = probeMode->validity;
		sources[DX12_PROBE_T_FREE_DISTANCE] = reinterpret_cast<const uint8 *>( probeMode->freeDistance );
	}

	// Upload small grids whole. Large grids stream through a bounded camera-local atlas. On small adapters the
	// first probe draw precedes creation of several view targets, so today's free space is not all available.
	// A failure latches the reason (cleared with the device) and leaves every probe draw on the fallback table.
	bool MakeProbesResident()
	{
		const hprobe::GridDisk &g = *probeMode->grid;
		ID3D12Device *d3d = device->NativeDevice();
		// The indirection extent: the full brick grid, or the camera neighbourhood of the streaming path.
		uint32 indirectionDims[3] = { g.brickDims[0], g.brickDims[1], g.brickDims[2] };
		const auto textureBytes = [&]( uint32 i, const uint32 atlas[3], const uint32 ind[3] )
		{
			// The indirection has the brick extent; every other texture is the padded 5x5x5-per-brick atlas.
			const bool indirection = i == DX12_PROBE_T_INDIRECTION;
			uint32 e[3];
			for ( uint32 axis = 0; axis < 3; ++axis )
				e[axis] = indirection ? ind[axis] : atlas[axis] * hprobe::kBrickProbes;
			const D3D12_RESOURCE_DESC desc = Texture3DDesc( e[0], e[1], e[2], ProbeFormat( g, i ) );
			return uint64( d3d->GetResourceAllocationInfo( 0, 1, &desc ).SizeInBytes );
		};
		const auto gridBytes = [&]( const uint32 atlas[3], const uint32 ind[3] )
		{
			uint64 sum = 0;
			for ( uint32 i = 0; i < DX12_PROBE_TABLE_COUNT; ++i )
				sum += textureBytes( i, atlas, ind );
			return sum;
		};
		// Driver allocation rounds each 3D texture to its own granularity, so the asset's wide, shallow atlas shape
		// wastes a large share of the streamed bytes and that waste scales with the header fields. Pick the shape of
		// the requested capacity that commits the fewest bytes; the shader mapping only needs it through cProbeAtlasBricks.
		const auto chooseAtlas = [&]( uint32 slots, uint32 out[3] )
		{
			static const uint32 axes[] = { 4, 8, 12, 16, 20, 24, 32, 40, 48, 64, 80, 96, 128, 160, 192, 256 };
			static const uint32 layers[] = { 1, 2, 3, 4, 6, 8, 12, 16 };
			uint64 best = ~uint64( 0 );
			for ( uint32 az : layers )
				for ( uint32 ax : axes )
				{
					const uint32 perLayer = ax * az, ay = ( slots + perLayer - 1 ) / perLayer;
					if ( ay > hprobe::kMaxAtlasBricksPerAxis || ax * ay * az < slots )
						continue;
					const uint32 atlas[3] = { ax, ay, az };
					uint64 bytes = 0;
					for ( uint32 i = 1; i < DX12_PROBE_TABLE_COUNT; ++i )
						bytes += textureBytes( i, atlas, indirectionDims );
					if ( bytes < best )
					{
						best = bytes;
						memcpy( out, atlas, sizeof( atlas ) );
					}
				}
		};
		uint32 atlasBricks[3] = { g.atlasBricks[0], g.atlasBricks[1], g.atlasBricks[2] };
		const uint64 required = gridBytes( atlasBricks, indirectionDims );
		uint64_t usage = 0, budget = 0;
		const bool known = device->QueryLocalVideoMemory( usage, budget );
		uint32 capacity = g.brickCount;
		char failureText[192] = {};
		const char *failure = nullptr;
		const uint64 smallBudget = uint64( 2 ) << 30;
		const uint64 lateViewBytes = uint64( 288 ) << 20; // 260-272 MiB after probe admission on the 1080p low tier.
		const uint64 target = budget / 8 * 7;
		const uint64 headroom = target > usage ? target - usage : 0;
		const bool fitSmallAdapter = known && budget <= smallBudget && device->PerformanceTier() == SHADERAPIDX12_ADAPTER_TIER_LOW &&
		    !( CommandLine() && ( CommandLine()->CheckParm( "-dx12novramfit" ) || CommandLine()->CheckParm( "-dx12vramfullprobes" ) ) );
		const uint64 available = fitSmallAdapter ?
		    std::max( uint64( 32 ) << 20, headroom > lateViewBytes ? headroom - lateViewBytes : 0 ) :
		    std::max( uint64( 32 ) << 20, headroom );
		const bool forceStream = CommandLine() && CommandLine()->CheckParm( "-dx12streamprobes" );
		if ( forceStream || ( known && ( ( fitSmallAdapter && required > available ) || usage + required > budget / 4 * 3 ) ) )
		{
			const uint64 pool = forceStream ? uint64( 32 ) << 20 : std::min( uint64( 256 ) << 20, available );
			// The shader needs no box-origin adjustment when the window is aligned to the coarsest leaf.
			// Pad the last window with missing cells if an asset ends mid-alignment.
			probeAlignment = probeFile.header->version == hprobe::kUniformVersion ? 1 : 8;
			for ( uint32 axis = 0; axis < 3; ++axis )
				indirectionDims[axis] = std::min( g.brickDims[axis], 2 * uint32( kProbeStreamRadiusBricks ) + probeAlignment );
			const uint32 bytes = hprobe::kBytesPerProbe - 4 + ProbeTexelBytes( g, DX12_PROBE_T_FREE_DISTANCE );
			capacity = uint32( std::min<uint64>( g.brickCount, pool / ( uint64( 125 ) * bytes ) ) );
			for ( ;; )
			{
				if ( capacity )
					chooseAtlas( capacity, atlasBricks );
				if ( !capacity || gridBytes( atlasBricks, indirectionDims ) <= pool )
					break;
				capacity = capacity / 10 * 9;
			}
			if ( capacity )
				capacity = std::min( g.brickCount, atlasBricks[0] * atlasBricks[1] * atlasBricks[2] );
			if ( capacity < std::min( kProbeStreamMinBricks, g.brickCount ) )
			{
				V_snprintf( failureText, sizeof( failureText ), "%.0f MiB grid does not fit the adapter budget and its %.0f MiB indirection leaves no streaming pool (%.0f of %.0f MiB in use)",
				    required / 1048576.0, textureBytes( DX12_PROBE_T_INDIRECTION, atlasBricks, indirectionDims ) / 1048576.0,
				    usage / 1048576.0, budget / 1048576.0 );
				failure = failureText;
			}
			probeStreaming = true;
			Msg( "Highres lightmaps: ambient probe layout new capacity=%u atlas=%ux%ux%u indirection=%ux%ux%u\n",
			    capacity, atlasBricks[0], atlasBricks[1], atlasBricks[2], indirectionDims[0], indirectionDims[1], indirectionDims[2] );
		}

		if ( !failure && !Heap( d3d, probeViews, DX12_PROBE_TABLE_COUNT ) )
			failure = "descriptor allocation failed";
		for ( uint32 i = 0; !failure && i < DX12_PROBE_TABLE_COUNT; ++i )
		{
			const bool indirection = i == DX12_PROBE_T_INDIRECTION;
			uint32 e[3];
			for ( uint32 axis = 0; axis < 3; ++axis )
				e[axis] = indirection ? indirectionDims[axis] : atlasBricks[axis] * hprobe::kBrickProbes;
			if ( !MakeTexture3D( d3d, probeTextures[i], e[0], e[1], e[2], ProbeFormat( g, i ) ) )
				failure = "texture allocation failed";
			else
				Texture3DView( d3d, probeTextures[i].resource.Get(), ProbeFormat( g, i ), Slot( d3d, probeViews.Get(), i ) );
		}
		const uint8 *sources[DX12_PROBE_TABLE_COUNT];
		ProbeSources( sources );
		if ( !failure && !probeStreaming )
		{
			for ( uint32 i = 0; !failure && i < DX12_PROBE_TABLE_COUNT; ++i )
				if ( !Upload3D( probeTextures[i], ProbeFormat( g, i ), ProbeTexelBytes( g, i ), sources[i] ) )
					failure = "upload failed";
		}
		else if ( !failure )
		{
			// Every brick starts unloaded; the atlas textures are filled slot by slot. The indirection covers only the
			// camera neighbourhood of the streaming path.
			memcpy( probeBoxDims, indirectionDims, sizeof( probeBoxDims ) );
			probeBoxLo[0] = probeBoxLo[1] = probeBoxLo[2] = INT_MIN;
			probeIndirectionDirty = true;
			probeBoxSlots.assign( size_t( probeBoxDims[0] ) * probeBoxDims[1] * probeBoxDims[2], hlight::kMissing );
			const uint32 boxPitch = ( probeBoxDims[0] * 4 + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1 ) & ~uint32( D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1 );
			probeIndirectionStaging.assign( ( size_t( boxPitch ) * probeBoxDims[1] * probeBoxDims[2] + D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT - 1 ) &
			        ~size_t( D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT - 1 ),
			    0 );
			const uint64 cells = uint64( indirectionDims[0] ) * indirectionDims[1] * indirectionDims[2];
			const std::vector<uint32> missing( size_t( cells ), hlight::kMissing );
			if ( !Upload3D( probeTextures[DX12_PROBE_T_INDIRECTION], kProbeFormats[DX12_PROBE_T_INDIRECTION], 4, reinterpret_cast<const uint8 *>( missing.data() ) ) )
				failure = "upload failed";
			auto *list = device->CommandList();
			for ( uint32 i = 0; !failure && i < DX12_PROBE_TABLE_COUNT; ++i )
				if ( i != DX12_PROBE_T_INDIRECTION )
					Transition( list, probeTextures[i].resource.Get(), probeTextures[i].state, kProbeReadState );
			const uint64 gridCells = uint64( g.brickDims[0] ) * g.brickDims[1] * g.brickDims[2];
			probeCellOf.assign( g.brickCount, hlight::kMissing );
			for ( uint64 cell = 0; cell < gridCells; ++cell )
			{
				const uint32 entry = probeMode->indirection[cell];
				if ( entry != hlight::kMissing && probeCellOf[hprobe::BrickSlot( entry )] == hlight::kMissing )
					probeCellOf[hprobe::BrickSlot( entry )] = uint32( cell );
			}
			if ( auto *bsp = ProbeBsp() )
				probePvs.SetCount( bsp->GetPVSForCluster( 0, 0, nullptr ) );
			probeVisibility.SetCount( g.brickCount );
			probeVisibility.FillWithValue( 0 );
			probeOrder.reserve( std::min( uint64( g.brickCount ), cells ) );
			probeGpuSlotOf.assign( g.brickCount, hlight::kMissing );
			probeDiskOf.assign( capacity, hlight::kMissing );
			probeWanted.assign( g.brickCount, 0 );
		}
		if ( failure )
		{
			ClearProbeGpu();
			V_snprintf( status.probeError, sizeof( status.probeError ), "GPU residency: %s", failure );
			Warning( "Highres lightmaps: ambient probe grid unavailable (%s); PBR models use the engine ambient cube\n", status.probeError );
			return false;
		}
		memcpy( probeGpuAtlas, atlasBricks, sizeof( probeGpuAtlas ) );
		for ( uint32 i = 0; i < DX12_PROBE_TABLE_COUNT; ++i )
		{
			const auto &texture = probeTextures[i];
			const uint64 bytes = CommittedBytes( d3d, texture.resource.Get() );
			status.probeBytes += bytes;
			Msg( "Highres lightmaps: ambient probe resource %s %ux%ux%u fmt=%u bytes=%llu\n",
			    kProbeNames[i], texture.width, texture.height, texture.depth, uint32( ProbeFormat( g, i ) ),
			    static_cast<unsigned long long>( bytes ) );
		}
		uint64 residentUsage = 0, residentBudget = 0;
		const bool residentMemoryKnown = device->QueryLocalVideoMemory( residentUsage, residentBudget );
		Msg( "Highres lightmaps: ambient probe residency resident=1 streaming=%u bricks=%u/%u probeBytes=%llu vramUsage=%llu vramBudget=%llu indirectionBytes=%llu atlasBytes=%llu\n",
		    probeStreaming ? 1u : 0u, probeStreaming ? uint32( probeDiskOf.size() ) : g.brickCount, g.brickCount,
		    static_cast<unsigned long long>( status.probeBytes ),
		    static_cast<unsigned long long>( residentMemoryKnown ? residentUsage : 0 ),
		    static_cast<unsigned long long>( residentMemoryKnown ? residentBudget : 0 ),
		    static_cast<unsigned long long>( CommittedBytes( d3d, probeTextures[DX12_PROBE_T_INDIRECTION].resource.Get() ) ),
		    static_cast<unsigned long long>( status.probeBytes - CommittedBytes( d3d, probeTextures[DX12_PROBE_T_INDIRECTION].resource.Get() ) ) );
		if ( probeStreaming )
			Msg( "Highres lightmaps: ambient probe grid streams %u of %u bricks near the camera (%.0f MiB resident; the whole grid needs %.0f MiB, %.0f of %.0f MiB in use)\n",
			    capacity, g.brickCount, status.probeBytes / 1048576.0, required / 1048576.0, usage / 1048576.0, budget / 1048576.0 );
		probeResident = true;
		return true;
	}

	// Streaming residency, once per submission on the first probe consumer draw: when the camera enters another brick the
	// wanted set becomes the valid bricks within kProbeStreamRadiusBricks, nearest first, up to the atlas capacity; then up
	// to kProbeStreamBricksPerSubmission missing wanted bricks are copied into slots whose bricks are no longer wanted.
	// The indirection covers only the camera box and is rebuilt whole when the box moves or a slot changes. The copies
	// precede every probe draw of the submission, and the queue orders them after the draws of earlier submissions that
	// sampled the evicted slots.
	void StreamProbes( uint64 fence )
	{
		if ( probeStreamFence == fence )
			return;
		probeStreamFence = fence;
		const hprobe::GridDisk &g = *probeMode->grid;
		float eye[3];
		api->GetWorldSpaceCameraPosition( eye );
		const float brickSize = g.spacing * float( hprobe::kBrickCells );
		int32 camera[3];
		for ( uint32 axis = 0; axis < 3; ++axis )
			camera[axis] = int32( floorf( ( eye[axis] - g.origin[axis] ) / brickSize ) );
		const auto logResidency = [&]( const char *kind )
		{
			uint32 resident = 0, farthestSquared = 0;
			for ( uint32 owner : probeDiskOf )
				if ( owner != hlight::kMissing )
				{
					++resident;
					const uint32 cell = probeCellOf[owner];
					const int32 dx = int32( cell % g.brickDims[0] ) - camera[0];
					const int32 dy = int32( ( cell / g.brickDims[0] ) % g.brickDims[1] ) - camera[1];
					const int32 dz = int32( cell / ( g.brickDims[0] * g.brickDims[1] ) ) - camera[2];
					farthestSquared = std::max( farthestSquared, uint32( dx * dx + dy * dy + dz * dz ) );
				}
			const float farthest = sqrtf( float( farthestSquared ) );
			Msg( "Highres lightmaps: ambient probe %s brick %d %d %d radius=%u wanted=%u resident=%u capacity=%u farthestResidentBricks=%.1f farthestResidentUnits=%.0f\n",
			    kind, camera[0], camera[1], camera[2], probeRadiusCount, probeWantedCount, resident, uint32( probeDiskOf.size() ),
			    farthest, farthest * brickSize );
		};
		auto *bsp = ProbeBsp();
		const int cluster = probePvs.Count() ? bsp->GetClusterForOrigin( Vector( eye[0], eye[1], eye[2] ) ) : -1;
		if ( cluster != probeCluster || memcmp( camera, probeCameraBrick, sizeof( camera ) ) )
		{
			if ( cluster != probeCluster )
			{
				probeCluster = cluster;
				probeVisibility.FillWithValue( 0 );
				if ( cluster >= 0 )
					bsp->GetPVSForCluster( cluster, probePvs.Count(), probePvs.Base() );
			}
			memcpy( probeCameraBrick, camera, sizeof( camera ) );
			int32 boxLo[3];
			for ( uint32 axis = 0; axis < 3; ++axis )
			{
				const int32 mask = int32( probeAlignment ) - 1;
				const int32 last = ( int32( g.brickDims[axis] - probeBoxDims[axis] ) + mask ) & ~mask;
				boxLo[axis] = std::max( 0, std::min( ( camera[axis] - kProbeStreamRadiusBricks ) & ~mask, last ) );
			}
			if ( memcmp( boxLo, probeBoxLo, sizeof( boxLo ) ) )
			{
				memcpy( probeBoxLo, boxLo, sizeof( boxLo ) );
				const uint32 bx = probeBoxDims[0], by = probeBoxDims[1], bz = probeBoxDims[2];
				probeBoxSlots.resize( size_t( bx ) * by * bz );
				for ( uint32 z = 0; z < bz; ++z )
					for ( uint32 y = 0; y < by; ++y )
						for ( uint32 x = 0; x < bx; ++x )
						{
							const uint64 cell = uint64( probeBoxLo[0] ) + uint64( g.brickDims[0] ) * ( uint64( probeBoxLo[1] ) + uint64( g.brickDims[1] ) * uint64( probeBoxLo[2] ) ) +
							    uint64( x ) + uint64( g.brickDims[0] ) * ( uint64( y ) + uint64( g.brickDims[1] ) * uint64( z ) );
							const bool inside = x + boxLo[0] < g.brickDims[0] && y + boxLo[1] < g.brickDims[1] &&
							    z + boxLo[2] < g.brickDims[2];
							probeBoxSlots[( size_t( z ) * by + y ) * bx + x] = inside ? probeMode->indirection[cell] : hlight::kMissing;
						}
				probeIndirectionDirty = true;
				probeConstantsFence = 0; // cProbeOrigin and cProbeBricks follow the box
			}
			probeOrder.clear();
			probeOrderNext = 0;
			++probeEpoch;
			int32 lo[3], hi[3];
			for ( uint32 axis = 0; axis < 3; ++axis )
			{
				lo[axis] = std::max( 0, camera[axis] - kProbeStreamRadiusBricks );
				hi[axis] = std::min( int32( g.brickDims[axis] ) - 1, camera[axis] + kProbeStreamRadiusBricks );
			}
			for ( int32 z = lo[2]; z <= hi[2]; ++z )
				for ( int32 y = lo[1]; y <= hi[1]; ++y )
					for ( int32 x = lo[0]; x <= hi[0]; ++x )
					{
						const uint32 entry = probeMode->indirection[x + g.brickDims[0] * ( y + g.brickDims[1] * z )];
						if ( entry == hlight::kMissing )
							continue;
						// Only the lowest cell of the intersection contributes, even for a partial coarse leaf.
						const int32 side = 1 << hprobe::BrickLevel( entry );
						if ( ( x > lo[0] && x % side ) || ( y > lo[1] && y % side ) || ( z > lo[2] && z % side ) )
							continue;
						const uint32 slot = hprobe::BrickSlot( entry );
						const int32 origin[3] = { x - x % side, y - y % side, z - z % side };
						uint32 priority = 0;
						for ( int a = 0; a < 3; ++a )
						{
							const int delta = std::max( 0, std::max( origin[a] - camera[a], camera[a] - origin[a] - side + 1 ) );
							priority += delta * delta;
						}
						if ( cluster >= 0 && priority > 1 )
						{
							uint8 &visibility = probeVisibility[slot];
							if ( !visibility )
							{
								Vector mins, maxs;
								for ( int a = 0; a < 3; ++a )
								{
									mins[a] = g.origin[a] + origin[a] * brickSize;
									maxs[a] = mins[a] + side * brickSize;
								}
								visibility = bsp->CheckBoxInPVS( mins, maxs, probePvs.Base(), probePvs.Count() ) ? 1 : 2;
							}
							if ( visibility == 2 )
								priority |= 0x80000000u; // non-PVS prefetch only after visible leaves
						}
						probeOrder.emplace_back( priority, slot );
					}
			probeRadiusCount = uint32( probeOrder.size() );
			if ( probeOrder.size() > probeDiskOf.size() )
			{
				std::nth_element( probeOrder.begin(), probeOrder.begin() + probeDiskOf.size(), probeOrder.end() );
				probeOrder.resize( probeDiskOf.size() );
			}
			probeWantedCount = uint32( probeOrder.size() );
			std::sort( probeOrder.begin(), probeOrder.end() );
			for ( const auto &wanted : probeOrder )
				probeWanted[wanted.second] = probeEpoch;
			probeWantedLogPending = true;
			logResidency( "camera" );
		}
		probeMoves.clear();
		while ( probeOrderNext < probeOrder.size() && probeMoves.size() < kProbeStreamBricksPerSubmission )
		{
			const uint32 disk = probeOrder[probeOrderNext++].second;
			if ( probeGpuSlotOf[disk] != hlight::kMissing )
				continue;
			// The wanted set never exceeds the capacity, so a slot holding an unwanted (or no) brick always exists.
			uint32 gpu = hlight::kMissing;
			for ( size_t n = 0; n < probeDiskOf.size() && gpu == hlight::kMissing; ++n )
			{
				const uint32 candidate = probeEvictCursor;
				probeEvictCursor = uint32( ( probeEvictCursor + 1 ) % probeDiskOf.size() );
				const uint32 owner = probeDiskOf[candidate];
				if ( owner == hlight::kMissing || probeWanted[owner] != probeEpoch )
					gpu = candidate;
			}
			if ( gpu == hlight::kMissing )
				break;
			const uint32 old = probeDiskOf[gpu];
			if ( old != hlight::kMissing )
				probeGpuSlotOf[old] = hlight::kMissing;
			probeDiskOf[gpu] = disk;
			probeGpuSlotOf[disk] = gpu;
			probeMoves.emplace_back( disk, gpu );
		}
		if ( probeWantedLogPending && probeOrderNext >= probeOrder.size() )
		{
			// Once per camera-brick change, after the wanted set has settled: how much of the radius the atlas holds.
			probeWantedLogPending = false;
			logResidency( "settled" );
		}
		if ( probeMoves.empty() && !probeIndirectionDirty )
			return;

		auto *list = device->CommandList();
		for ( auto &texture : probeTextures )
		{
			api->m_Pipeline.RetainExternalResource( texture.resource.Get(), fence );
			Transition( list, texture.resource.Get(), texture.state, D3D12_RESOURCE_STATE_COPY_DEST );
		}
		const uint8 *sources[DX12_PROBE_TABLE_COUNT];
		ProbeSources( sources );
		// Each table's moved bricks sit side by side in one placed footprint (width 5 per brick, at most 1280 texels)
		// and each copy selects its brick with a source box. UploadStructured takes whole multiples of its stride, so
		// the staging is padded to the placement alignment.
		constexpr uint32 kSide = hprobe::kBrickProbes;
		const auto pitch = []( size_t bytes )
		{
			return uint32( ( bytes + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1 ) & ~size_t( D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1 ) );
		};
		const auto placed = []( size_t bytes )
		{
			return ( bytes + D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT - 1 ) & ~size_t( D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT - 1 );
		};
		const uint32 width = uint32( probeMoves.size() ) * kSide;
		bool ok = true;
		// A box move whose wanted bricks are all resident rebuilds only the indirection: there is no brick to upload.
		for ( uint32 i = 0; ok && width && i < DX12_PROBE_TABLE_COUNT; ++i )
		{
			if ( i == DX12_PROBE_T_INDIRECTION )
				continue;
			const uint32 bytes = ProbeTexelBytes( g, i ), rowPitch = pitch( size_t( width ) * bytes );
			probeStaging.assign( placed( size_t( rowPitch ) * kSide * kSide ), 0 );
			const size_t atlasPitch = size_t( g.atlasBricks[0] ) * kSide * bytes;
			const size_t atlasSlice = atlasPitch * g.atlasBricks[1] * kSide;
			for ( size_t k = 0; k < probeMoves.size(); ++k )
			{
				const uint8 *brick = sources[i] + size_t( hprobe::TexelIndex( g, probeMoves[k].first, 0, 0, 0 ) ) * bytes;
				for ( uint32 z = 0; z < kSide; ++z )
					for ( uint32 y = 0; y < kSide; ++y )
						memcpy( probeStaging.data() + ( size_t( z ) * kSide + y ) * rowPitch + k * kSide * bytes,
						    brick + z * atlasSlice + y * atlasPitch, kSide * bytes );
			}
			ID3D12Resource *upload = nullptr;
			uint64 offset = 0;
			if ( !api->m_Pipeline.UploadStructured( probeStaging.data(), probeStaging.size(), D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT, fence, &upload, &offset ) )
			{
				ok = false;
				break;
			}
			D3D12_TEXTURE_COPY_LOCATION src{}, dst{};
			src.pResource = upload;
			src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
			src.PlacedFootprint.Offset = offset;
			src.PlacedFootprint.Footprint = { ProbeFormat( g, i ), width, kSide, kSide, rowPitch };
			dst.pResource = probeTextures[i].resource.Get();
			dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
			dst.SubresourceIndex = 0;
			for ( size_t k = 0; k < probeMoves.size(); ++k )
			{
				const uint32 slot = probeMoves[k].second;
				const D3D12_BOX box = { uint32( k ) * kSide, 0, 0, uint32( k + 1 ) * kSide, kSide, kSide };
				list->CopyTextureRegion( &dst, ( slot % probeGpuAtlas[0] ) * kSide, ( ( slot / probeGpuAtlas[0] ) % probeGpuAtlas[1] ) * kSide,
				    ( slot / ( probeGpuAtlas[0] * probeGpuAtlas[1] ) ) * kSide, &src, &box );
			}
		}
		if ( ok )
		{
			// The box indirection is rebuilt whole after the moves: one 3D copy of the camera neighbourhood, mapping each
			// asset slot to its probeGpuSlotOf slot (or missing). It is small (radius 24 = 49^3 cells at most) and only
			// rebuilt on submissions that move bricks, never per frame.
			const uint32 bx = probeBoxDims[0], by = probeBoxDims[1], bz = probeBoxDims[2];
			const uint32 rowPitch = pitch( size_t( bx ) * 4 );
			probeIndirectionStaging.assign( placed( size_t( rowPitch ) * by * bz ), 0 );
			for ( uint32 z = 0; z < bz; ++z )
				for ( uint32 y = 0; y < by; ++y )
					for ( uint32 x = 0; x < bx; ++x )
					{
						const uint32 slot = probeBoxSlots[( size_t( z ) * by + y ) * bx + x];
						const uint32 gpu = slot == hlight::kMissing ? hlight::kMissing : probeGpuSlotOf[hprobe::BrickSlot( slot )];
						const uint32 value = gpu == hlight::kMissing ? gpu : hprobe::BrickEntry( gpu, hprobe::BrickLevel( slot ) );
						memcpy( probeIndirectionStaging.data() + ( size_t( z ) * by + y ) * rowPitch + size_t( x ) * 4, &value, 4 );
					}
			ID3D12Resource *upload = nullptr;
			uint64 offset = 0;
			ok = api->m_Pipeline.UploadStructured( probeIndirectionStaging.data(), probeIndirectionStaging.size(), D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT, fence, &upload, &offset );
			D3D12_TEXTURE_COPY_LOCATION src{}, dst{};
			src.pResource = upload;
			src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
			src.PlacedFootprint.Offset = offset;
			src.PlacedFootprint.Footprint = { kProbeFormats[DX12_PROBE_T_INDIRECTION], bx, by, bz, rowPitch };
			dst.pResource = probeTextures[DX12_PROBE_T_INDIRECTION].resource.Get();
			dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
			dst.SubresourceIndex = 0;
			if ( ok )
				list->CopyTextureRegion( &dst, 0, 0, 0, &src, nullptr );
			if ( ok )
				probeIndirectionDirty = false;
		}
		for ( auto &texture : probeTextures )
			Transition( list, texture.resource.Get(), texture.state, kProbeReadState );
		if ( !ok )
		{
			// The CPU maps already describe this submission's moves; without their uploads the grid cannot be trusted.
			ClearProbeGpu();
			V_strncpy( status.probeError, "GPU residency: probe streaming upload failed", sizeof( status.probeError ) );
			Warning( "Highres lightmaps: ambient probe grid unavailable (%s); PBR models use the engine ambient cube\n", status.probeError );
		}
	}

	bool InitializeUploads()
	{
		if ( metadataUploaded )
			return true;
		if ( !UploadBuffer( faceBuffer.Get(), faceState, faces.data(), faces.size() * sizeof( faces[0] ) ) ||
		    !UploadBuffer( tileBuffer.Get(), tileState, tiles.data(), tiles.size() * sizeof( tiles[0] ) ) )
			return false;
		for ( uint32 p = 0; p < mode->record->pageCount; ++p )
		{
			if ( pageGroup[p] == kNoPage )
				continue; // no native bumped receiver uses this optional page
			const auto &record = mode->pages[p];
			auto &group = groups[pageGroup[p]];
			const uint32 copyWidth = std::min( record.width, group.width ), copyHeight = std::min( record.height, group.height );
			const uint32 srcBytes = hlight::PagePixelBytes( record.format );
			const uint8 *src = file.base + record.pixelsOffset;
			const size_t stride = size_t( record.width ) * srcBytes;
			const DXGI_FORMAT format = groupFormats[pageGroup[p]];
			auto &sun = sunGroups[pageGroup[p]];
			if ( !Upload( group, pageSlice[p], 0, 0, copyWidth, copyHeight, format, hlight::PagePixelBytes( format ), src, stride, sun.resource != nullptr ) )
				return false;
			if ( sun.resource && !Upload( sun, pageSlice[p], 0, 0, copyWidth, copyHeight, DXGI_FORMAT_R8_UNORM, 1, src, stride, true ) )
				return false;
		}
		for ( auto &group : groups )
			if ( group.resource )
				Transition( device->CommandList(), group.resource.Get(), group.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE );
		for ( auto &group : sunGroups )
			if ( group.resource )
				Transition( device->CommandList(), group.resource.Get(), group.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE );
		for ( auto &page : pages )
		{
			if ( !Upload( page.ids, 0, 0, 0, page.ids.width, page.ids.height, DXGI_FORMAT_R32_UINT, 4, reinterpret_cast<const uint8 *>( page.owners.data() ), size_t( page.ids.width ) * 4 ) )
				return false;
			Transition( device->CommandList(), page.ids.resource.Get(), page.ids.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE );
		}
		if ( !Upload( zeroDynamic, 0, 0, 0, 1, 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 16, nullptr, 0 ) )
			return false;
		Transition( device->CommandList(), zeroDynamic.resource.Get(), zeroDynamic.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE );
		uint32 zero[kFailureBytes / sizeof( uint32 )] = {};
		ID3D12Resource *upload = nullptr;
		uint64 offset = 0;
		const uint64 fence = device->NextFenceValue();
		if ( !api->m_Pipeline.UploadStructured( zero, sizeof( zero ), sizeof( uint32 ), fence, &upload, &offset ) )
			return false;
		api->m_Pipeline.RetainExternalResource( failureBuffer.Get(), fence );
		device->CommandList()->CopyBufferRegion( failureBuffer.Get(), 0, upload, offset, sizeof( zero ) );
		Transition( device->CommandList(), failureBuffer.Get(), failureState, D3D12_RESOURCE_STATE_UNORDERED_ACCESS );
		metadataUploaded = true;
		return true;
	}

	bool UploadDynamics( uint32 pageIndex )
	{
		auto &page = pages[pageIndex];
		if ( page.dirtyHead == kNoPage )
			return true;
		if ( !page.dynamic.resource )
		{
			ID3D12Device *nativeDevice = device->NativeDevice();
			if ( !MakeTexture( nativeDevice, page.dynamic, page.ids.width, page.ids.height, 1, DXGI_FORMAT_R32G32B32A32_FLOAT ) ||
			    !Upload( page.dynamic, 0, 0, 0, page.dynamic.width, page.dynamic.height, DXGI_FORMAT_R32G32B32A32_FLOAT, 16, nullptr, 0 ) )
				return false;
			status.gpuBytes += CommittedBytes( nativeDevice, page.dynamic.resource.Get() );
			TextureView( nativeDevice, page.dynamic.resource.Get(), DXGI_FORMAT_R32G32B32A32_FLOAT, false, 1, Slot( nativeDevice, page.descriptors.Get(), 3 ) );
			page.tableFence = page.constantsFence = page.retainedFence = 0;
		}
		while ( page.dirtyHead != kNoPage )
		{
			const uint32 f = page.dirtyHead;
			auto &dynamic = dynamics[f];
			const auto &placement = atlas->placements[f];
			const auto &face = domain->faces[f];
			const uint32 width = face.extents[0] + 1, height = face.extents[1] + 1;
			// The engine packs planes edge to edge without a border; the shader samples only this face's texel centres.
			const uint32 pitch = ( width * 16 + 255 ) & ~255u;
			// The capture can execute only the base plane even on a bumped allocation.
			// Uncaptured tail planes have never been written and stay zero.
			const size_t samples = size_t( width ) * height * 3;
			const uint32 capturedPlanes = uint32( dynamic.rgb.size() / samples );
			for ( uint32 plane = 0; plane < std::min( placement.planeCount, capturedPlanes ); ++plane )
			{
				const float *rgb = dynamic.rgb.data() + size_t( plane ) * samples;
				for ( uint32 row = 0; row < height; row += 128 )
				{
					const uint32 rows = std::min( 128u, height - row );
					const size_t bytes = ( size_t( pitch ) * rows + 511 ) & ~size_t( 511 );
					if ( bytes > scratch.size() )
						return false;
					memset( scratch.data(), 0, bytes );
					for ( uint32 y = 0; y < rows; ++y )
						for ( uint32 x = 0; x < width; ++x )
						{
							float *dst = reinterpret_cast<float *>( scratch.data() + size_t( y ) * pitch + x * 16 );
							memcpy( dst, rgb + ( size_t( row + y ) * width + x ) * 3, 12 );
						}
					ID3D12Resource *upload = nullptr;
					uint64 offset = 0;
					const uint64 fence = device->NextFenceValue();
					if ( !api->m_Pipeline.UploadStructured( scratch.data(), bytes, 512, fence, &upload, &offset ) )
						return false;
					api->m_Pipeline.RetainExternalResource( page.dynamic.resource.Get(), fence );
					Transition( device->CommandList(), page.dynamic.resource.Get(), page.dynamic.state, D3D12_RESOURCE_STATE_COPY_DEST );
					D3D12_TEXTURE_COPY_LOCATION src{}, dst{};
					src.pResource = upload;
					src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
					src.PlacedFootprint.Offset = offset;
					src.PlacedFootprint.Footprint = { DXGI_FORMAT_R32G32B32A32_FLOAT, width, rows, 1, pitch };
					dst.pResource = page.dynamic.resource.Get();
					dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
					device->CommandList()->CopyTextureRegion( &dst, placement.origin[0] + plane * width, placement.origin[1] + row, 0, &src, nullptr );
				}
			}
			page.dirtyHead = dynamic.nextDirty;
			dynamic.nextDirty = kNoPage;
			dynamic.queued = false;
		}
		Transition( device->CommandList(), page.dynamic.resource.Get(), page.dynamic.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE );
		return true;
	}
};

CHighresLightmapsDX12::CHighresLightmapsDX12() : m_Impl( new Impl ) {}

CHighresLightmapsDX12::~CHighresLightmapsDX12()
{
	Shutdown();
	delete m_Impl;
}

void CHighresLightmapsDX12::Initialize( CShaderDeviceDX12 *device, CShaderAPIDX12 *api )
{
	HighresStateLock lock( m_Impl->mutex );
	m_Impl->device = device;
	m_Impl->api = api;
	if ( !m_Impl->bridgeAttempted )
	{
		m_Impl->bridgeAttempted = true;
		HlightEngineBridge::Initialize( g_pMaterialSystem, api->m_pMaterialHost, this );
	}
}

void CHighresLightmapsDX12::ReleaseDevice()
{
	Impl &s = *m_Impl;
	HighresStateLock lock( s.mutex );
	s.Poll(); // Caller has submitted/drained the old GPU device before releasing resources.
	s.ClearGpu();
	s.ClearProbeGpu();
	s.views.clear();
	s.readbacks.clear();
	s.polledFence = ~uint64( 0 );
	if ( s.mode && s.status.state != DX12_HIGHRES_REJECTED )
		s.status.state = DX12_HIGHRES_PENDING;
	s.status.layoutGeneration = 0;
	s.status.pageCount = 0;
	s.device = nullptr;
	s.api = nullptr; // Native domains/assets/dynamic spans remain owned through restoration.
}

void CHighresLightmapsDX12::Shutdown()
{
	HlightEngineBridge::Shutdown();
	HighresStateLock lock( m_Impl->mutex );
	m_Impl->JoinPrefetch();
	m_Impl->prefetched.reset();
	m_Impl->assets.reset();
	m_Impl->ClearGpu();
	m_Impl->ClearProbes();
	m_Impl->domain.reset();
	m_Impl->atlas.reset();
	m_Impl->dynamics.clear();
	m_Impl->views.clear();
	m_Impl->readbacks.clear();
	m_Impl->mode = nullptr;
	m_Impl->file = {};
	m_Impl->status = {};
	m_Impl->error[0] = 0;
	m_Impl->device = nullptr;
	m_Impl->api = nullptr;
	m_Impl->enhancedRequired = false;
	m_Impl->bridgeAttempted = false;
}

void CHighresLightmapsDX12::OnNativeMapLoad( const char *mapName )
{
	Impl &s = *m_Impl;
	HighresStateLock lock( s.mutex );
	s.patchMap[0] = 0; // a rebaked .light of the same map is re-read
	s.JoinPrefetch();
	s.prefetched.reset();
	char path[260];
	IFileSystem *fs = g_pShaderDeviceMgrDX12 ? g_pShaderDeviceMgrDX12->HostFileSystem() : nullptr;
	if ( !LightPath( fs, mapName, path ) || !LightExists( fs, path ) )
		return;
	// Decoding and validating hundreds of MB overlaps the engine's collision/model loading on the main thread.
	try
	{
		s.prefetch = std::thread( [&s, fs, held = s.assets, mapPath = std::string( path )]() mutable
		    {
			    s.prefetched = PrefetchAssets( fs, mapPath.c_str(), std::move( held ) );
		    } );
	}
	catch ( const std::system_error & )
	{
	} // No worker: OnNativeDomain reads synchronously.
}

bool CHighresLightmapsDX12::SidecarLumpPatch( const char *mapName, HlightSidecarPatch &out )
{
	Impl &s = *m_Impl;
	HighresStateLock lock( s.mutex );
	if ( !mapName || V_stricmp( mapName, s.patchMap ) )
	{
		V_strncpy( s.patchMap, mapName ? mapName : "", sizeof( s.patchMap ) );
		s.patchValid = false;
		s.patch = {};
		IFileSystem *fs = g_pShaderDeviceMgrDX12 ? g_pShaderDeviceMgrDX12->HostFileSystem() : nullptr;
		char path[260];
		if ( mapName && LightPath( fs, mapName, path ) && LightExists( fs, path ) )
		{
			BspFile light( fs, path );
			ShadowMapBspLumpInfo lumps[HEADER_LUMPS];
			uint32 offset, bytes, version, flags;
			bool compressed;
			std::vector<uint8> manifest;
			hlight::ManifestViewV7 view{};
			char error[256];
			if ( ShadowMap_ReadBspDirectory( BspFile::Read, &light, lumps, offset, bytes, version, compressed, flags ) && !compressed &&
			    version == hlight::kManifestVersion && bytes && bytes <= hlight::kMaxFileBytes )
			{
				manifest.resize( bytes );
				if ( BspFile::Read( &light, offset, bytes, manifest.data() ) &&
				    hlight::ValidateManifest( manifest.data(), bytes, flags, view, error, sizeof( error ) ) )
				{
					const hlight::ManifestModeViewV7 &mode = view.mode[SHADOWMAP_MODE_HDR];
					s.patch.worldlightsCRC32 = mode.record->worldlightsCRC32;
					s.patch.removedWorldlights.assign( mode.removedWorldlights, mode.removedWorldlights + mode.removedWorldlightCount );
					s.patchValid = true;
				}
			}
		}
	}
	if ( s.patchValid )
		out = s.patch;
	return s.patchValid;
}

bool CHighresLightmapsDX12::Impl::LoadAssets( IFileSystem *fs, const char *path,
    std::shared_ptr<const MapAssets> held, std::shared_ptr<const MapAssets> prefetchedAssets,
    HlightSidecarPatch *reloadPatch )
{
	const auto fail = [&]( const char *reason )
	{
		V_strncpy( error, reason, sizeof( error ) );
		return false;
	};
	BspFile bsp( fs, path );
	ShadowMapBspLumpInfo lumps[HEADER_LUMPS];
	uint32 offset, bytes, version, flags;
	bool compressed;
	if ( !ShadowMap_ReadBspDirectory( BspFile::Read, &bsp, lumps, offset, bytes, version, compressed, flags ) || compressed )
		return fail( "Highres lightmaps: unreadable .light directory" );
	if ( !reloadPatch )
		liveCubemaps = LiveCubemapOverride( bsp, lumps, *domain );
	if ( version != hlight::kManifestVersion )
		return fail( "Highres lightmaps: outdated .light; rebake with -restir_shadowmaps" );
	if ( !bytes || bytes > hlight::kMaxFileBytes )
		return fail( "Highres lightmaps: invalid manifest range" );
	std::vector<uint8> manifest( bytes );
	if ( !BspFile::Read( &bsp, offset, bytes, manifest.data() ) )
		return fail( "Highres lightmaps: cannot read manifest" );
	hlight::ManifestViewV7 manifestView{};
	if ( !hlight::ValidateManifest( manifest.data(), bytes, flags, manifestView, error, sizeof( error ) ) )
		return false;
	// kManifestPreview means the offline no-GI mode, not the editor's .preview.light filename.
	if ( reloadPatch && ( manifestView.header->reserved & hlight::kManifestPreview ) )
		return fail( "Highres lightmaps: cannot load a no-GI bake as an editor preview" );
	const bool ldrAliases = reloadPatch && ldrStandIns;
	if ( !hlight::AssetPair( domain->faceLump, domain->lightingLump ) && !ldrAliases )
		return fail( "Highres lightmaps: HDR asset cannot bind to the selected native lighting" );

	const auto &manifestMode = manifestView.mode[SHADOWMAP_MODE_HDR];
	const auto &record = *manifestMode.record;
	const auto NativeLump = [&]( uint32 id ) { return ldrAliases ? ShadowMap_LdrStandInSource( id ) : id; };
	const uint32 worldlights = NativeLump( record.worldlightsLump );
	const auto &identity = domain->identities[worldlights];
	if ( !domain->identityPresent[worldlights] || identity.crc32 != record.worldlightsCRC32 )
		return fail( "Highres lightmaps: effective worldlight fingerprint missing or mismatched" );
	if ( reloadPatch )
	{
		const size_t stride = identity.version == LUMP_WORLDLIGHTS_VERSION ? sizeof( dworldlight_t ) :
		    sizeof( dworldlight_version0_t );
		if ( ( identity.version != 0 && identity.version != LUMP_WORLDLIGHTS_VERSION ) || identity.bytes % stride ||
		    ( manifestMode.removedWorldlightCount &&
		        manifestMode.removedWorldlights[manifestMode.removedWorldlightCount - 1] >= identity.bytes / stride ) )
			return fail( "Highres lightmaps: manifest worldlight removal exceeds the live source array" );
	}
	const auto &pak = lumps[LUMP_PAKFILE];
	if ( pak.uncompressedSize || !pak.filelen || pak.filelen > hlight::kMaxFileBytes )
		return fail( "Highres lightmaps: invalid .light pak range" );
	PakMember members[2];
	char probePath[260];
	if ( !LocateAssets( bsp, pak, manifestView.header->assetPath, probePath, members ) )
		return fail( "Highres lightmaps: unreadable .light pak directory" );
	if ( !members[0].found )
		return fail( "Highres lightmaps: manifest-named .light pak asset missing" );

	// Preview reload validates the new bytes, not just the identity advertised by its pak directory.
	if ( held && held->Matches( members ) )
		assets = std::move( held );
	else if ( prefetchedAssets && prefetchedAssets->Matches( members ) )
		assets = std::move( prefetchedAssets );
	else
	{
		held.reset();
		prefetchedAssets.reset();
		assets = BuildAssets( bsp, members, probePath );
	}
	if ( !assets->valid )
		return fail( assets->error );
	if ( !hlight::ValidateManifestAsset( assets->file, manifestView, error, sizeof( error ) ) )
		return false;
	const auto &selected = assets->file.mode[0];
	if ( selected.record->faceCount != domain->faces.size() )
		return fail( "Highres lightmaps: effective face/lighting domain mismatch" );
	for ( uint32 i = 0; i < selected.record->identityCount; ++i )
	{
		const auto &id = selected.identities[i];
		const uint32 lump = NativeLump( id.lump );
		if ( !domain->identityPresent[lump] )
		{
			V_snprintf( error, sizeof( error ), "Highres lightmaps: effective lump %u identity missing", lump );
			return false;
		}
		const auto &native = domain->identities[lump];
		if ( native.version == id.version && native.bytes == id.bytes && native.crc32 == id.crc32 )
			continue;
		const auto *original = liveCubemaps.Find( lump );
		if ( !original || original->version != id.version || original->originalBytes != id.bytes ||
		    original->originalCRC32 != id.crc32 )
		{
			V_snprintf( error, sizeof( error ), "Highres lightmaps: effective lump %u fingerprint mismatch", lump );
			return false;
		}
	}
	for ( uint32 f = 0; f < domain->faces.size(); ++f )
	{
		const auto &native = domain->faces[f];
		const auto &face = selected.faces[f];
		bool matchingExtents = true, matchingMins = true;
		for ( uint32 axis = 0; axis < 2; ++axis )
		{
			// The file canonicalizes the native -1 unlit sentinel to a one-sample
			// zero-extent domain. Actual eligibility is checked against the atlas.
			const uint32 extent = !face.styleCount && native.extents[axis] == hlight::kMissing ? 0 : native.extents[axis];
			matchingExtents = matchingExtents && face.nativeExtents[axis] == extent;
			// dface_t stores 32-bit luxel mins; the engine keeps them as int16, so a face whose
			// lightmap vectors place it beyond +-32767 luxels arrives wrapped. Its native UVs
			// come from that wrapped value, which is the one the replacement follows.
			matchingMins = matchingMins && int16( face.nativeMins[axis] ) == native.mins[axis];
		}
		if ( face.faceOrdinal != f || !matchingMins || !matchingExtents ||
		    ( face.styleCount && ( ( face.flags ^ native.flags ) & hlight::kFaceDisplacement ) ) )
		{
			V_snprintf( error, sizeof( error ), "Highres lightmaps: immutable metadata mismatch at face %u "
			    "(.light ordinal %u mins %d,%d extents %u,%u styles %u flags 0x%x; map mins %d,%d extents %d,%d flags 0x%x)",
			    f, face.faceOrdinal, face.nativeMins[0], face.nativeMins[1], face.nativeExtents[0],
			    face.nativeExtents[1], face.styleCount, face.flags,
			    native.mins[0], native.mins[1], int32( native.extents[0] ), int32( native.extents[1] ), native.flags );
			return false;
		}
		// Every native style must be one of the asset's authored styles. Their order may differ: a .light can sit
		// beside a BSP compiled by another VRAD, and only the asset's style list drives the high-resolution page.
		for ( uint32 n = 0; face.styleCount && n < 4 && native.styles[n] != 255; ++n )
		{
			uint32 authored = 0;
			while ( authored < face.styleCount && face.styles[authored] != native.styles[n] )
				++authored;
			if ( authored == face.styleCount )
			{
				return fail( "Highres lightmaps: native style missing from the asset" );
			}
		}
	}
	if ( reloadPatch )
	{
		if ( !assets->probeValid )
			return fail( assets->probeReason );
		if ( !hprobe::FindMode( assets->probeFile, record.faceLump, record.lightingLump ) )
			return fail( "Highres lightmaps: preview probes lack the selected lighting mode" );
		reloadPatch->worldlightsCRC32 = identity.crc32;
		reloadPatch->removedWorldlights.assign( manifestMode.removedWorldlights,
		    manifestMode.removedWorldlights + manifestMode.removedWorldlightCount );
	}
	file = assets->file;
	mode = &file.mode[0];
	status.density = file.header->density;
	status.assetBytes = assets->members[0].uncompressedBytes;
	status.faceCount = mode->record->faceCount;
	// An admitted LDR stand-in feeds the exact HDR-authored runtime domain without changing the BSP or renderer HDR mode.
	status.faceLump = record.faceLump;
	status.lightingLump = record.lightingLump;
	return true;
}

bool CHighresLightmapsDX12::OnNativeDomain( std::shared_ptr<const HlightNativeDomain> domain )
{
	Impl &s = *m_Impl;
	HighresStateLock lock( s.mutex );
	try
	{
		std::shared_ptr<const MapAssets> held = std::move( s.assets );
		s.ClearGpu();
		s.ClearProbes();
		s.atlas.reset();
		s.dynamics.clear();
		s.mode = nullptr;
		s.file = {};
		s.status = {};
		s.error[0] = 0;
		s.enhancedRequired = false;
		s.liveCubemaps = {};
		s.domain = std::move( domain );
		IFileSystem *fs = g_pShaderDeviceMgrDX12 ? g_pShaderDeviceMgrDX12->HostFileSystem() : nullptr;
		char path[260];
		if ( !s.domain || !s.domain->mapGeneration || !LightPath( fs, s.domain->mapName, path ) )
			return false;
		s.status.nativeMapGeneration = s.domain->mapGeneration;
		s.status.faceLump = s.domain->faceLump;
		s.status.lightingLump = s.domain->lightingLump;
		s.ldrStandIns = HasLdrStandIns( fs, *s.domain );
		if ( !LightExists( fs, path ) )
			return false; // Keep the native domain so a preview can later use it.
		s.JoinPrefetch();
		std::shared_ptr<const MapAssets> prefetched = std::move( s.prefetched );
		s.enhancedRequired = true;
		s.status.state = DX12_HIGHRES_PENDING;
		COM_TimestampedLog( "Highres lightmaps: assets and native domain - start" );
		if ( !s.LoadAssets( fs, path, std::move( held ), std::move( prefetched ), nullptr ) )
		{
			s.assets.reset();
			s.Fail( s.error );
			return false;
		}
		s.dynamics.resize( s.domain->faces.size() );
		s.SelectProbes();
		COM_TimestampedLog( "Highres lightmaps: assets and native domain - end" );
		return true;
	}
	catch ( const std::bad_alloc & )
	{
		s.Fail( "Highres lightmaps: insufficient owned CPU memory" );
		return false;
	}
}

void CHighresLightmapsDX12::OnNativeLevelInit( IMaterialSystem *pMaterials )
{
	Impl &s = *m_Impl;
	{
		HighresStateLock lock( s.mutex );
		if ( s.device )
			s.device->RequestMapMemoryReport();
		// Same predicate the material DLL snapshots with (DX12ShadowmapSnapshot::Select). The engine cached this load's
		// materials before the domain existed (ordinary); materials kept from a receiver map carry receiver snapshots.
		const bool receiver = s.status.state == DX12_HIGHRES_PENDING || s.status.state == DX12_HIGHRES_READY ||
		    s.status.state == DX12_HIGHRES_REJECTED || ( s.device && s.device->Lighting().ReceiverFeatureGeneration() );
		if ( !pMaterials || !s.device || ( !receiver && !s.receiverSnapshots ) )
		{
			if ( s.api )
				s.api->WarmLevelShaderCombos();
			return;
		}
		s.receiverSnapshots = receiver;
	}
	// Re-snapshot without reparsing VMTs, before R_LevelInit builds world meshes from the materials' vertex formats.
	// Snapshots are routed by the committed PBR mode, so commit it first (FRAME_START then has nothing pending).
	COM_TimestampedLog( "Highres lightmaps: material snapshots - start" );
	QueryPbrMaterialModeDX12()->Commit();
	auto *pMaterialsDX12 =
	    static_cast<IMaterialSystemDX12 *>( pMaterials->QueryInterface( MATERIALSYSTEM_DX12_INTERFACE_VERSION ) );
	for ( MaterialHandle_t h = pMaterials->FirstMaterial(); h != pMaterials->InvalidMaterial();
	    h = pMaterials->NextMaterial( h ) )
	{
		IMaterial *material = pMaterials->GetMaterial( h );
		// Only cached materials carry snapshots; an uncached one (another map's, its pak gone) snapshots on its next
		// precache, and the error material must not be re-snapshotted.
		if ( pMaterialsDX12->IsMaterialPrecached( material ) && !material->IsErrorMaterial() )
			material->RefreshPreservingMaterialVars();
	}
	COM_TimestampedLog( "Highres lightmaps: material snapshots - end" );
	if ( s.api )
		s.api->WarmLevelShaderCombos();
}

const char *CHighresLightmapsDX12::Impl::BuildAtlas()
{
	Impl &s = *this;
	if ( !s.atlas || s.atlas->domain != s.domain || !s.atlas->layoutGeneration ||
	    s.atlas->placements.size() != s.domain->faces.size() || s.atlas->models.size() != s.mode->record->modelCount )
		return "Highres lightmaps: incomplete finalized native atlas";
	ID3D12Device *d3d = s.device ? s.device->NativeDevice() : nullptr;
	if ( !d3d || !s.api )
	{
		return "Highres lightmaps: DX12 device unavailable";
	}
	// Only the signed stock profile needs to bind a role to discover its handle.
	IShaderUtil *stockUtil = !s.atlas->allocationGeneration && g_pShaderDeviceMgrDX12 ?
	    g_pShaderDeviceMgrDX12->HostShaderUtil() :
	    nullptr;
	if ( !s.atlas->allocationGeneration && !stockUtil )
	{
		return "Highres lightmaps: stock standard texture resolver unavailable";
	}
	const StandardTextureId_t specialRoles[] = { TEXTURE_LIGHTMAP_FULLBRIGHT, TEXTURE_LIGHTMAP_BUMPED_FULLBRIGHT };
	for ( uint32 role = 0; role < 2; ++role )
	{
		ShaderAPITextureHandle_t handle = s.atlas->white[role];
		if ( stockUtil )
		{
			const ShaderAPITextureHandle_t saved = s.api->m_BoundTextures[SHADER_SAMPLER15];
			s.api->BindTexture( SHADER_SAMPLER15, INVALID_SHADERAPI_TEXTURE_HANDLE );
			stockUtil->BindStandardTexture( SHADER_SAMPLER15, specialRoles[role] );
			handle = s.api->m_BoundTextures[SHADER_SAMPLER15];
			s.api->BindTexture( SHADER_SAMPLER15, saved );
		}
		const auto *texture = s.api->FindTexture( handle );
		if ( !texture || !texture->resource || !texture->allocationSerial )
		{
			return "Highres lightmaps: unresolved native fullbright role";
		}
		for ( const auto &page : s.atlas->pages )
			if ( page.handle == handle )
			{
				return "Highres lightmaps: native fullbright role aliases an atlas page";
			}
		s.specialPages[role] = { handle, texture->allocationSerial };
	}
	s.pages.resize( s.atlas->pages.size() );
	size_t scratchBytes = 512;
	if ( !MakeTexture( d3d, s.zeroDynamic, 1, 1, 1, DXGI_FORMAT_R32G32B32A32_FLOAT ) )
	{
		return "Highres lightmaps: zero companion residency failed";
	}
	for ( uint32 p = 0; p < s.pages.size(); ++p )
	{
		const auto &native = s.atlas->pages[p];
		auto &page = s.pages[p];
		auto *texture = s.api->FindTexture( native.handle );
		if ( !texture || !texture->resource || !texture->allocationSerial || texture->width != int( native.width ) || texture->height != int( native.height ) || texture->depth != 1 || native.width > 16384 || native.height > 16384 || !native.width || !native.height )
		{
			return "Highres lightmaps: stale native lightmap allocation";
		}
		for ( uint32 previous = 0; previous < p; ++previous )
			if ( s.pages[previous].handle == native.handle )
			{
				return "Highres lightmaps: duplicate native page handle";
			}
		// Owner lookup uses full native UV dimensions in cHlightRoute. Keep the R32 owner texture full-size;
		// cropping it would let valid native coordinates read beyond the SRV and fail closed with sun=0.
		const uint32 width = native.width, height = native.height;
		page.handle = native.handle;
		page.serial = texture->allocationSerial;
		page.nativeWidth = native.width;
		page.nativeHeight = native.height;
		page.owners.assign( size_t( width ) * height, 0 );
		if ( !MakeTexture( d3d, page.ids, width, height, 1, DXGI_FORMAT_R32_UINT ) || !Heap( d3d, page.descriptors, HIGHRES_ATLAS_SRV_COUNT ) )
		{
			return "Highres lightmaps: native companion residency failed";
		}
		scratchBytes = std::max( scratchBytes, size_t( width ) * 16 * 128 + 512 );
	}
	s.faces.resize( s.domain->faces.size() );
	// Validate full padded bumped allocations, not merely the owner/base rectangle.
	std::vector<std::vector<uint8>> occupied( s.pages.size() );
	for ( uint32 p = 0; p < s.pages.size(); ++p )
		occupied[p].assign( s.pages[p].owners.size(), 0 );
	for ( uint32 f = 0; f < s.faces.size(); ++f )
	{
		const auto &face = s.mode->faces[f];
		const auto &native = s.domain->faces[f];
		const auto &place = s.atlas->placements[f];
		auto &gpu = s.faces[f];
		const auto &model = s.mode->models[face.modelIndex];
		const auto &range = s.atlas->models[face.modelIndex];
		if ( range.firstFace != model.firstFace || range.faceCount != model.faceCount )
		{
			return "Highres lightmaps: model face-range mismatch";
		}
		gpu.owner[0] = place.origin[0] | ( place.origin[1] << 16 );
		gpu.owner[1] = ( native.extents[0] & 0xffffu ) | ( ( native.extents[1] & 0xffffu ) << 16 );
		gpu.owner[2] = face.flags;
		gpu.owner[3] = model.flags;
		if ( !memcmp( model.bakedModelToWorld, kIdentityModel, sizeof( kIdentityModel ) ) )
			gpu.owner[2] |= kGpuBakedIdentity;
		gpu.styles = face.styles[0] | ( face.styles[1] << 8 ) | ( face.styles[2] << 16 ) | ( face.styles[3] << 24 );
		memcpy( gpu.tiles, face.tiles, sizeof( gpu.tiles ) );
		memcpy( gpu.bakedModelToWorld, model.bakedModelToWorld, sizeof( gpu.bakedModelToWorld ) );
		if ( place.page < 0 )
		{
			if ( place.planeCount )
			{
				return "Highres lightmaps: native special page has an allocation";
			}
			continue;
		}
		const bool baked = ( face.flags & hlight::kFaceHasLighting ) != 0;
		if ( uint32( place.page ) >= s.pages.size() || ( place.planeCount != 1 && place.planeCount != 4 ) )
		{
			return "Highres lightmaps: invalid native face placement";
		}
		if ( !baked && native.styles[0] != 255 )
		{
			return "Highres lightmaps: native lit face has no baked lightmap";
		}
		if ( baked && ( place.planeCount == 1 || !( face.flags & hlight::kFaceBumped ) ) )
		{
			// Flat native allocations use the base plane. For legacy assets with no baked
			// directional tiles, a bumped allocation uses the same base irradiance in
			// every direction. Sun and selected-light visibility always use their own data.
			for ( uint32 style = 0; style < face.styleCount; ++style )
				for ( uint32 plane = 1; plane < hlight::kPlaneSlots; ++plane )
					gpu.tiles[style * hlight::kPlaneSlots + plane] = gpu.tiles[style * hlight::kPlaneSlots];
		}
		auto &page = s.pages[place.page];
		// The engine packs the planes edge to edge with no border: the base plane is the face's owner.
		const uint32 w = native.extents[0] + 1, h = native.extents[1] + 1, x = place.origin[0], y = place.origin[1];
		if ( uint64( x ) + uint64( w ) * place.planeCount > page.ids.width || uint64( y ) + h > page.ids.height )
		{
			return "Highres lightmaps: native allocation out of bounds";
		}
		for ( uint32 row = y; row < y + h; ++row )
			for ( uint32 column = x; column < x + w * place.planeCount; ++column )
			{
				const size_t cell = size_t( row ) * page.ids.width + column;
				if ( occupied[place.page][cell] )
				{
					return "Highres lightmaps: overlapping native allocations";
				}
				occupied[place.page][cell] = 1;
				if ( column < x + w )
					page.owners[cell] = f + 1;
			}
	}
	AtlasLayout layout;
	s.pageGroup.assign( s.mode->record->pageCount, kNoPage );
	s.pageSlice.resize( s.mode->record->pageCount );
	// The validated page ranges partition the tile table. Skip unused directional pages entirely.
	for ( uint32 p = 0; p < s.mode->record->pageCount; ++p )
	{
		const auto &page = s.mode->pages[p];
		uint32 width = 0, height = 0;
		for ( uint32 t = page.firstTile; t < page.firstTile + page.tileCount; ++t )
		{
			const auto &tile = s.mode->tiles[t];
			if ( page.format == hlight::kR11G11B10Float && s.atlas->placements[tile.faceOrdinal].planeCount != 4 )
				continue;
			width = std::max( width, tile.x + tile.width + 1 );
			height = std::max( height, tile.y + tile.height + 1 );
		}
		if ( !width )
			continue;
		width = PowerOfTwoExtent( width );
		height = PowerOfTwoExtent( height );
		const DXGI_FORMAT format = DXGI_FORMAT( page.format );
		int group = 0;
		for ( ; group < layout.Count(); ++group )
		{
			const auto &g = layout[group];
			if ( g.format == format && g.width == width && g.height == height )
				break;
		}
		if ( group == layout.Count() )
			layout.AddToTail( AtlasGroup{ format, width, height, 0 } );
		s.pageGroup[p] = group;
		s.pageSlice[p] = layout[group].layers++;
	}
	FitAtlasGroups( layout, s.pageGroup, s.pageSlice );
	auto &formats = s.groupFormats;
	std::fill( std::begin( formats ), std::end( formats ), DXGI_FORMAT_R16G16B16A16_FLOAT );
	const bool compactAtlas = s.device->PerformanceTier() == SHADERAPIDX12_ADAPTER_TIER_LOW &&
	    !CommandLine()->FindParm( "-dx12novramfit" ) && !CommandLine()->FindParm( "-dx12vramfullatlas" ) &&
	    SupportsAtlasSampling( d3d, DXGI_FORMAT_R11G11B10_FLOAT ) &&
	    SupportsAtlasSampling( d3d, DXGI_FORMAT_R8_UNORM );
	int64 atlasBytesSaved = 0;
	uint32 widthLog[kAtlasGroupCount] = {}, heightLog[kAtlasGroupCount] = {};
	for ( int g = 0; g < layout.Count(); ++g )
	{
		const auto &group = layout[g];
		formats[g] = group.format;
		if ( compactAtlas && formats[g] == DXGI_FORMAT_R16G16B16A16_FLOAT )
		{
			if ( !MakeTexture( d3d, s.sunGroups[g], group.width, group.height, group.layers, DXGI_FORMAT_R8_UNORM ) )
				return "Highres lightmaps: sun atlas residency failed";
			formats[g] = DXGI_FORMAT_R11G11B10_FLOAT;
			s.separateSunRoute |= 16u << g;
		}
		if ( !MakeTexture( d3d, s.groups[g], group.width, group.height, group.layers, formats[g] ) )
			return "Highres lightmaps: HDR atlas residency failed";
		if ( s.sunGroups[g].resource )
		{
			D3D12_RESOURCE_DESC original = s.groups[g].resource->GetDesc();
			original.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
			atlasBytesSaved += int64( d3d->GetResourceAllocationInfo( 0, 1, &original ).SizeInBytes );
			atlasBytesSaved -= int64( CommittedBytes( d3d, s.groups[g].resource.Get() ) +
			    CommittedBytes( d3d, s.sunGroups[g].resource.Get() ) );
		}
		widthLog[g] = ExtentLog2( group.width );
		heightLog[g] = ExtentLog2( group.height );
		const size_t rowPitch = ( size_t( group.width ) * hlight::PagePixelBytes( formats[g] ) + 255 ) & ~size_t( 255 );
		scratchBytes = std::max( scratchBytes, rowPitch * 128 + 512 );
	}
	if ( s.separateSunRoute )
		Msg( "Highres lightmaps: compact color + sun atlas, %.2f MiB saved\n", atlasBytesSaved / 1048576.0 );
	s.tiles.resize( s.mode->record->tileCount );
	for ( uint32 t = 0; t < s.tiles.size(); ++t )
	{
		const auto &tile = s.mode->tiles[t];
		auto &gpu = s.tiles[t];
		const uint32 group = s.pageGroup[tile.page];
		if ( group == kNoPage )
			continue; // No published GPU face references this optional tile.
		gpu.address = group | ( s.pageSlice[tile.page] << 2 ) | ( widthLog[group] << 16 ) | ( heightLog[group] << 20 );
		gpu.origin = tile.x | ( tile.y << 16 );
		gpu.extent = tile.width | ( tile.height << 16 );
	}
	// Avoid a second dependent buffer lookup per plane. Keep the original indices in row zero:
	// legacy shaders and the general styled path both stop at the first 255 style byte.
	for ( auto &face : s.faces )
	{
		if ( !( face.owner[2] & hlight::kFaceHasLighting ) || ( face.styles & 0xffffu ) != 0xff00u ||
			face.tiles[0] >= s.tiles.size() )
			continue;
		const uint32 extent = s.tiles[face.tiles[0]].extent;
		bool complete = true;
		for ( uint32 plane = 0; plane < hlight::kPlaneSlots; ++plane )
		{
			const uint32 index = face.tiles[plane];
			if ( index >= s.tiles.size() || s.tiles[index].extent != extent )
			{
				complete = false;
				break;
			}
			const auto &tile = s.tiles[index];
			face.tiles[4 + plane] = tile.address;
			face.tiles[8 + plane] = tile.origin;
		}
		if ( complete )
		{
			face.tiles[12] = extent;
			face.owner[2] |= kGpuInlinePlanes;
		}
	}
	if ( !Buffer( d3d, s.faces.size() * sizeof( s.faces[0] ), D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST, s.faceBuffer ) ||
	    !Buffer( d3d, s.tiles.size() * sizeof( s.tiles[0] ), D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST, s.tileBuffer ) ||
	    !Buffer( d3d, 256, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_DEST, s.failureBuffer ) )
	{
		return "Highres lightmaps: metadata residency failed";
	}
	s.scratch.resize( scratchBytes );
	s.status.gpuBytes = CommittedBytes( d3d, s.faceBuffer.Get() ) + CommittedBytes( d3d, s.tileBuffer.Get() ) + CommittedBytes( d3d, s.failureBuffer.Get() );
	s.status.gpuBytes += CommittedBytes( d3d, s.zeroDynamic.resource.Get() );
	for ( const auto &page : s.pages )
		s.status.gpuBytes += CommittedBytes( d3d, page.ids.resource.Get() ) + CommittedBytes( d3d, page.dynamic.resource.Get() );
	for ( const auto &group : s.groups )
		s.status.gpuBytes += CommittedBytes( d3d, group.resource.Get() );
	for ( const auto &group : s.sunGroups )
		s.status.gpuBytes += CommittedBytes( d3d, group.resource.Get() );
	for ( uint32 p = 0; p < s.pages.size(); ++p )
	{
		auto &page = s.pages[p];
		TextureView( d3d, page.ids.resource.Get(), DXGI_FORMAT_R32_UINT, false, 1, Slot( d3d, page.descriptors.Get(), 0 ) );
		BufferView( d3d, s.faceBuffer.Get(), uint32( s.faces.size() ), sizeof( HlightFaceGpuDX12 ), Slot( d3d, page.descriptors.Get(), 1 ) );
		BufferView( d3d, s.tileBuffer.Get(), uint32( s.tiles.size() ), sizeof( HlightTileGpuDX12 ), Slot( d3d, page.descriptors.Get(), 2 ) );
		TextureView( d3d, s.zeroDynamic.resource.Get(), DXGI_FORMAT_R32G32B32A32_FLOAT, false, 1, Slot( d3d, page.descriptors.Get(), 3 ) );
		for ( uint32 g = 0; g < 4; ++g )
			TextureView( d3d, s.groups[g].resource.Get(), formats[g], true, s.groups[g].layers, Slot( d3d, page.descriptors.Get(), 4 + g ) );
		for ( uint32 g = 0; g < 4; ++g )
			TextureView( d3d, s.sunGroups[g].resource.Get(), DXGI_FORMAT_R8_UNORM, true, s.sunGroups[g].layers, Slot( d3d, page.descriptors.Get(), 8 + g ) );
	}
	if ( !Heap( d3d, s.neutral.descriptors, HIGHRES_ATLAS_SRV_COUNT ) )
	{
		return "Highres lightmaps: neutral descriptor allocation failed";
	}
	s.neutral.ids.width = s.neutral.ids.height = 1;
	TextureView( d3d, nullptr, DXGI_FORMAT_R32_UINT, false, 1, Slot( d3d, s.neutral.descriptors.Get(), 0 ) );
	BufferView( d3d, nullptr, 1, sizeof( HlightFaceGpuDX12 ), Slot( d3d, s.neutral.descriptors.Get(), 1 ) );
	BufferView( d3d, nullptr, 1, sizeof( HlightTileGpuDX12 ), Slot( d3d, s.neutral.descriptors.Get(), 2 ) );
	TextureView( d3d, nullptr, DXGI_FORMAT_R32G32B32A32_FLOAT, false, 1, Slot( d3d, s.neutral.descriptors.Get(), 3 ) );
	for ( uint32 g = 0; g < 4; ++g )
		TextureView( d3d, nullptr, DXGI_FORMAT_R16G16B16A16_FLOAT, true, 1, Slot( d3d, s.neutral.descriptors.Get(), 4 + g ) );
	for ( uint32 g = 0; g < 4; ++g )
		TextureView( d3d, nullptr, DXGI_FORMAT_R8_UNORM, true, 1, Slot( d3d, s.neutral.descriptors.Get(), 8 + g ) );
	// The immutable atlas is complete. Queue its fence-owned copies in
	// the loading transaction, not behind the first receiver's draw.
	if ( s.device->IsRecordingOwner() && s.device->CommandList() && !s.InitializeUploads() )
	{
		return "Highres lightmaps: native upload failed";
	}
	return nullptr;
}

void CHighresLightmapsDX12::OnNativeAtlas( std::shared_ptr<const HlightNativeAtlas> atlas )
{
	Impl &s = *m_Impl;
	HighresStateLock lock( s.mutex );
	if ( !s.mode || s.status.state == DX12_HIGHRES_REJECTED )
		return;
	try
	{
		if ( s.device && s.device->CommandList() && !s.CopyFailure() )
		{
			s.Fail( "Highres lightmaps: atlas replacement validation retirement failed" );
			return;
		}
		COM_TimestampedLog( "Highres lightmaps: native atlas - start" );
		s.ClearGpu();
		s.atlas = std::move( atlas );
		s.status.state = DX12_HIGHRES_PENDING;
		if ( const char *reason = s.BuildAtlas() )
		{
			s.Fail( reason );
			return;
		}
		s.PublishAtlas();
		COM_TimestampedLog( "Highres lightmaps: native atlas - end" );
	}
	catch ( const std::bad_alloc & )
	{
		s.Fail( "Highres lightmaps: insufficient atlas CPU memory" );
	}
}

bool CHighresLightmapsDX12::ReloadLighting( std::shared_ptr<const HlightNativeAtlas> atlas,
    HlightSidecarPatch &patch, char *error, int errorBytes )
{
	Impl &s = *m_Impl;
	HighresStateLock lock( s.mutex );
	const auto fail = [&]( const char *reason )
	{
		if ( error && errorBytes > 0 )
			V_strncpy( error, reason, errorBytes );
		return false;
	};
	if ( !atlas || atlas->domain != s.domain || !s.device || !s.api || !s.views.empty() )
		return fail( "Highres lightmaps: preview reload requires a live map between render views" );
	IFileSystem *fs = g_pShaderDeviceMgrDX12 ? g_pShaderDeviceMgrDX12->HostFileSystem() : nullptr;
	char path[260];
	bool preview = false;
	if ( !LightPath( fs, s.domain->mapName, path, &preview ) || !preview || !LightExists( fs, path ) )
		return fail( "Highres lightmaps: cannot resolve the current map's editor preview .light" );

	// Keep CPU light styles/dynamics and all live GPU bindings untouched until the new metadata and allocations pass.
	auto candidate = std::make_unique<Impl>();
	candidate->device = s.device;
	candidate->api = s.api;
	candidate->domain = s.domain;
	candidate->atlas = std::move( atlas );
	candidate->status.nativeMapGeneration = s.domain->mapGeneration;
	candidate->liveCubemaps = s.liveCubemaps;
	candidate->ldrStandIns = s.ldrStandIns;
	if ( !candidate->LoadAssets( fs, path, nullptr, nullptr, &patch ) )
		return fail( candidate->error );
	if ( !s.device->Lighting().ValidateEnhancedShaders( error, errorBytes ) )
		return false;
	if ( s.dynamics.empty() )
		candidate->dynamics.resize( s.domain->faces.size() );
	if ( const char *reason = candidate->BuildAtlas() )
		return fail( reason );

	// Recorded copies and draws retain their resources through the submission fence, including failed candidate copies.
	// Only the live map's CPU ownership and native page associations change here.
	s.ClearGpu();
	s.ClearProbes( true ); // Keep the unchanged debug root and pipeline alive across in-flight frames.
	static_cast<HlightAtlasResources &>( s ) = std::move( static_cast<HlightAtlasResources &>( *candidate ) );
	s.assets = std::move( candidate->assets );
	s.atlas = std::move( candidate->atlas );
	s.file = candidate->file;
	s.mode = &s.file.mode[0];
	s.status = candidate->status;
	s.enhancedRequired = true;
	s.error[0] = 0;
	if ( s.dynamics.empty() )
		s.dynamics = std::move( candidate->dynamics );
	s.SelectProbes(); // Same first-consumer residency and streaming policy as an initially loaded .hprobe.
	s.PublishAtlas();
	s.receiverSnapshots = true; // The client re-snapshots first adoption before drawing resumes.
	s.device->Lighting().AdoptHighresMap( s.domain->mapGeneration );
	if ( error && errorBytes > 0 )
		error[0] = 0;
	return true;
}

void CHighresLightmapsDX12::OnNativeDynamic( uint64 generation, uint32 face, uint32 mask, uint32 width, uint32 height, const float *const rgb[4] )
{
	Impl &s = *m_Impl;
	HighresStateLock lock( s.mutex );
	if ( !s.domain || generation != s.domain->mapGeneration || !s.mode || s.status.state == DX12_HIGHRES_REJECTED )
		return;
	if ( face >= s.dynamics.size() || width != s.domain->faces[face].extents[0] + 1 || height != s.domain->faces[face].extents[1] + 1 )
	{
		s.Fail( "Highres lightmaps: dynamic face identity mismatch" );
		return;
	}
	// Explicitly unlit owners use the untouched native samples, including any
	// executed legacy dynamics. They have no owned RGB planes to update.
	if ( !( s.mode->faces[face].flags & hlight::kFaceHasLighting ) )
		return;
	auto &dynamic = s.dynamics[face];
	const size_t samples = size_t( width ) * height * 3;
	// Capture executed native planes, not the authored tile count. Storage only grows
	// so that a subsequent base-only build can zero directional planes previously uploaded.
	const uint32 planes = ( mask & 14u ) || dynamic.rgb.size() == samples * 4 ? 4 : 1;
	if ( ( mask & ~15u ) || ( !dynamic.rgb.empty() && dynamic.rgb.size() != samples && dynamic.rgb.size() != samples * 4 ) )
	{
		s.Fail( "Highres lightmaps: invalid dynamic plane mask or storage" );
		return;
	}
	bool nonzero = false;
	for ( uint32 plane = 0; plane < planes; ++plane )
		if ( mask & ( 1u << plane ) )
		{
			if ( !rgb || !rgb[plane] )
			{
				s.Fail( "Highres lightmaps: missing executed dynamic span" );
				return;
			}
			for ( size_t i = 0; i < samples; ++i )
			{
				if ( !std::isfinite( rgb[plane][i] ) )
				{
					s.Fail( "Highres lightmaps: nonfinite executed dynamic RGB" );
					return;
				}
				nonzero = nonzero || rgb[plane][i] != 0.f;
			}
		}
	if ( dynamic.rgb.size() != samples * planes )
	{
		if ( dynamic.rgb.empty() && !nonzero )
			return;
		try
		{
			dynamic.rgb.resize( samples * planes );
		}
		catch ( const std::bad_alloc & )
		{
			s.Fail( "Highres lightmaps: insufficient dynamic CPU memory" );
			return;
		}
	}
	for ( uint32 plane = 0; plane < planes; ++plane )
	{
		float *out = dynamic.rgb.data() + plane * samples;
		if ( !( mask & ( 1u << plane ) ) )
			memset( out, 0, samples * sizeof( float ) );
		else
			memcpy( out, rgb[plane], samples * sizeof( float ) ); // preserve signed deltas; spans expire on return
	}
	if ( s.atlas && !dynamic.queued && face < s.atlas->placements.size() )
	{
		const int32 page = s.atlas->placements[face].page;
		if ( page >= 0 && uint32( page ) < s.pages.size() )
		{
			dynamic.nextDirty = s.pages[page].dirtyHead;
			dynamic.queued = true;
			s.pages[page].dirtyHead = face;
		}
	}
}

void CHighresLightmapsDX12::OnNativeRetire( uint64 generation )
{
	Impl &s = *m_Impl;
	HighresStateLock lock( s.mutex );
	if ( !s.domain || generation != s.domain->mapGeneration )
		return;
	s.JoinPrefetch();
	s.prefetched.reset();
	if ( s.api )
		s.api->ReleaseLevelShaderPins();
	if ( s.device && s.device->CommandList() && !s.CopyFailure() )
		s.Fail( "Highres lightmaps: cannot retire GPU validation" );
	s.ClearGpu();
	s.ClearProbes();
	s.domain.reset();
	s.atlas.reset();
	s.dynamics.clear();
	s.mode = nullptr;
	s.file = {};
	s.status = {};
	s.error[0] = 0;
	s.enhancedRequired = false;
	s.views.clear();
}

void CHighresLightmapsDX12::OnNativeResourceRelease( uint64 generation )
{
	Impl &s = *m_Impl;
	HighresStateLock lock( s.mutex );
	if ( !s.domain || generation != s.domain->mapGeneration || !s.mode )
		return;
	if ( s.device && s.device->CommandList() && !s.CopyFailure() )
		s.Fail( "Highres lightmaps: resource release validation retirement failed" );
	const bool rejected = s.status.state == DX12_HIGHRES_REJECTED;
	s.ClearGpu();
	if ( !rejected )
		s.status.state = DX12_HIGHRES_PENDING;
	s.status.layoutGeneration = 0;
	s.status.pageCount = 0;
}

void CHighresLightmapsDX12::OnNativeFailure( const char *reason )
{
	HighresStateLock lock( m_Impl->mutex );
	m_Impl->Reject( reason );
}

void CHighresLightmapsDX12::DisableMap( const char *reason )
{
	HighresStateLock lock( m_Impl->mutex );
	m_Impl->Fail( reason );
}

bool CHighresLightmapsDX12::EnhancedMap() const
{
	return m_Impl->mutex.enhancedPublished.load( std::memory_order_relaxed );
}

bool CHighresLightmapsDX12::Rejected() const
{
	return m_Impl->mutex.rejectedPublished.load( std::memory_order_relaxed );
}

DX12HighresMapState CHighresLightmapsDX12::PublishedState( uint64 *nativeMapGeneration ) const
{
	const uint64 packed = m_Impl->mutex.statePublished.load( std::memory_order_relaxed );
	if ( nativeMapGeneration )
		*nativeMapGeneration = packed >> 2;
	return DX12HighresMapState( packed & 3 );
}

void CHighresLightmapsDX12::GetStatus( DX12HighresMapStatus &out, char *error, int bytes )
{
	HighresStateLock lock( m_Impl->mutex );
	m_Impl->Poll();
	out = m_Impl->status;
	if ( error && bytes > 0 )
		V_strncpy( error, m_Impl->error, bytes );
}

bool CHighresLightmapsDX12::RequireMap( const char *map, DX12HighresMapStatus &out, char *error, int bytes )
{
	Impl &s = *m_Impl;
	HighresStateLock lock( s.mutex );
	IFileSystem *fs = g_pShaderDeviceMgrDX12 ? g_pShaderDeviceMgrDX12->HostFileSystem() : nullptr;
	char path[260];
	char requested[260], loaded[260];
	const bool sameMap = s.domain && hlight::SidecarPath( map, requested, sizeof( requested ) ) &&
	    hlight::SidecarPath( s.domain->mapName, loaded, sizeof( loaded ) ) && !V_stricmp( requested, loaded );
	if ( !LightPath( fs, map, path ) )
		s.Fail( "Highres lightmaps: invalid requested map name" );
	else if ( !sameMap )
	{
		// Inspect only admission metadata. Never synthesize a domain or attach late.
		if ( LightExists( fs, path ) )
		{
			s.enhancedRequired = true;
			s.Fail( HlightEngineBridge::Supported() ? "Highres lightmaps: native startup metadata unavailable; reload map" : HlightEngineBridge::CompatibilityError() );
		}
		else
		{
			if ( !s.domain )
			{
				s.enhancedRequired = false;
				s.status = {};
				s.error[0] = 0;
			}
			out = {};
			if ( error && bytes > 0 )
				error[0] = 0;
			return true;
		}
	}
	GetStatus( out, error, bytes );
	return out.state == DX12_HIGHRES_ORDINARY || out.state == DX12_HIGHRES_READY ||
	    ( out.state == DX12_HIGHRES_PENDING && s.mode && sameMap );
}

void CHighresLightmapsDX12::BeginClientLevelShutdown()
{
	HlightEngineBridge::BeginClientLevelShutdown();
}

void CHighresLightmapsDX12::EndClientLevelShutdown()
{
	HlightEngineBridge::EndClientLevelShutdown();
}

bool CHighresLightmapsDX12::BeginClientResourceReadmission()
{
	return HlightEngineBridge::BeginClientResourceReadmission();
}

void CHighresLightmapsDX12::EndClientResourceReadmission()
{
	HlightEngineBridge::EndClientResourceReadmission();
}

void CHighresLightmapsDX12::ForgetTexture( ShaderAPITextureHandle_t handle, uint64 serial )
{
	Impl &s = *m_Impl;
	HighresStateLock lock( s.mutex );
	auto *texture = s.api ? s.api->FindTexture( handle ) : nullptr;
	if ( !texture || texture->allocationSerial != serial )
		return;
	bool associatedSpecial = false;
	for ( auto &special : s.specialPages )
		if ( special.handle == handle && special.serial == serial )
		{
			special = {};
			associatedSpecial = true;
		}
	if ( texture->highresPage == kNoPage && !associatedSpecial )
		return;
	texture->highresPage = kNoPage;
	texture->highresLayoutGeneration = 0;
	// Only an associated native lightmap or explicit fullbright allocation begins replacement.
	if ( s.mode && s.status.state == DX12_HIGHRES_READY )
	{
		s.status.state = DX12_HIGHRES_PENDING;
		s.status.layoutGeneration = 0;
	}
}

void CHighresLightmapsDX12::BeginView( uint64 generation, const float styles[64] )
{
	Impl &s = *m_Impl;
	HighresStateLock lock( s.mutex );
	ViewStyles view{};
	view.generation = generation;
	view.serial = s.nextViewSerial++;
	if ( s.mode && ( s.status.state != DX12_HIGHRES_READY || !s.domain || generation != s.domain->mapGeneration || !styles ) )
		s.Fail( "Highres lightmaps: view outside ready native generation" );
	if ( styles )
		for ( uint32 i = 0; i < 64; ++i )
		{
			if ( !std::isfinite( styles[i] ) || styles[i] < 0 )
				s.Fail( "Highres lightmaps: invalid lightstyle snapshot" );
			view.values[i] = styles[i];
		}
	try
	{
		s.views.push_back( view );
	}
	catch ( const std::bad_alloc & )
	{
		s.Fail( "Highres lightmaps: nested view storage allocation failed" );
	}
}

void CHighresLightmapsDX12::EndView()
{
	Impl &s = *m_Impl;
	HighresStateLock lock( s.mutex );
	if ( s.mode && !s.CopyFailure() )
		s.Fail( "Highres lightmaps: GPU validation readback allocation failed" );
	if ( !s.views.empty() )
		s.views.pop_back();
	else if ( s.mode )
		s.Fail( "Highres lightmaps: unbalanced nested view" );
}

bool CHighresLightmapsDX12::PrepareDraw( uint32 samplerMask, const float modelToWorld[12], const DrawIdentity &draw, CPipelineCacheDX12::BindingInputDX12 &input )
{
	Impl &s = *m_Impl;
	HighresStateLock lock( s.mutex );
	s.Poll();
	if ( !s.mode || !samplerMask )
		return true;
	if ( s.status.state != DX12_HIGHRES_READY || !s.atlas || !s.device->CommandList() || s.views.empty() || s.views.back().generation != s.domain->mapGeneration )
	{
		char reason[256];
		V_snprintf( reason, sizeof( reason ), "Highres lightmaps: receiver outside native/view scope (state=%u atlas=%u list=%u views=%u native=%llu view=%llu)",
		    unsigned( s.status.state ), unsigned( bool( s.atlas ) ), unsigned( s.device->CommandList() != nullptr ), unsigned( s.views.size() ),
		    static_cast<unsigned long long>( s.domain ? s.domain->mapGeneration : 0 ),
		    static_cast<unsigned long long>( s.views.empty() ? 0 : s.views.back().generation ) );
		s.Fail( reason );
		return false;
	}
	uint32 pageIndex = kNoPage;
	bool neutral = false;
	for ( uint32 sampler = 0; sampler < 16; ++sampler )
		if ( samplerMask & ( 1u << sampler ) )
		{
			const ShaderAPITextureHandle_t handle = s.api->m_BoundTextures[sampler];
			const auto *texture = s.api->FindTexture( handle );
			bool white = false;
			if ( texture )
				for ( const auto &special : s.specialPages )
					white |= handle == special.handle && texture->allocationSerial == special.serial && special.serial != 0;
			if ( white )
			{
				if ( !texture || !texture->resource || pageIndex != kNoPage )
				{
					s.Fail( "Highres lightmaps: invalid or mixed native special page roles" );
					return false;
				}
				neutral = true;
				continue;
			}
			if ( neutral || !texture || texture->highresPage >= s.pages.size() || texture->highresLayoutGeneration != s.atlas->layoutGeneration ||
			    texture->allocationSerial != s.pages[texture->highresPage].serial || texture->id != s.pages[texture->highresPage].handle ||
			    ( pageIndex != kNoPage && pageIndex != texture->highresPage ) )
			{
				s.Fail( "Highres lightmaps: missing original native sampler association" );
				return false;
			}
			pageIndex = texture->highresPage;
		}
	if ( ( !neutral && pageIndex == kNoPage ) || samplerMask & 0xffff0000u || !modelToWorld )
	{
		s.Fail( "Highres lightmaps: invalid native sampler-role metadata" );
		return false;
	}
	auto &page = neutral ? s.neutral : s.pages[pageIndex];
	auto &pipeline = s.api->m_Pipeline;
	const uint64 fence = s.device->NextFenceValue();
	if ( !neutral )
		s.NoteDraw( draw, fence, pageIndex );
	if ( !s.InitializeUploads() || ( !neutral && !s.UploadDynamics( pageIndex ) ) )
	{
		s.Fail( "Highres lightmaps: native upload failed" );
		return false;
	}
	// DrawBuffers reserved this table with the draw's others; a page table of an older heap is taken again.
	if ( page.tableFence != fence || page.table.generation != pipeline.ResourceHeapGeneration() )
	{
		page.table = pipeline.AllocateTransientResources( HIGHRES_ATLAS_SRV_COUNT, fence );
		if ( page.table.count != HIGHRES_ATLAS_SRV_COUNT )
		{
			s.Fail( "Highres lightmaps: descriptor table allocation failed" );
			return false;
		}
		s.device->NativeDevice()->CopyDescriptorsSimple( HIGHRES_ATLAS_SRV_COUNT, page.table.cpu, page.descriptors->GetCPUDescriptorHandleForHeapStart(), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV );
		page.tableFence = fence;
	}
	if ( !neutral && page.retainedFence != fence )
	{
		pipeline.RetainExternalResource( page.ids.resource.Get(), fence );
		if ( page.dynamic.resource )
			pipeline.RetainExternalResource( page.dynamic.resource.Get(), fence );
		page.retainedFence = fence;
	}
	if ( s.commonRetainedFence != fence )
	{
		pipeline.RetainExternalResource( s.faceBuffer.Get(), fence );
		pipeline.RetainExternalResource( s.tileBuffer.Get(), fence );
		pipeline.RetainExternalResource( s.failureBuffer.Get(), fence );
		pipeline.RetainExternalResource( s.zeroDynamic.resource.Get(), fence );
		for ( auto &group : s.groups )
			if ( group.resource )
				pipeline.RetainExternalResource( group.resource.Get(), fence );
		for ( auto &group : s.sunGroups )
			if ( group.resource )
				pipeline.RetainExternalResource( group.resource.Get(), fence );
		s.commonRetainedFence = fence;
	}
	if ( page.constantsFence != fence || page.constantsView != s.views.back().serial ||
	    memcmp( page.constantsModel, modelToWorld, sizeof( page.constantsModel ) ) )
	{
		DrawConstants constants{};
		constants.cHlightRoute[0] = neutral ? 0 : page.dynamic.resource ? 3 :
		                                                                  1;
		if ( !neutral )
			constants.cHlightRoute[0] |= s.separateSunRoute;
		constants.cHlightRoute[1] = neutral ? 1 : page.nativeWidth;
		constants.cHlightRoute[2] = neutral ? 1 : page.nativeHeight;
		constants.cHlightRoute[3] = neutral ? 0 : pageIndex + 1;
		memcpy( constants.cHlightModelToWorld, modelToWorld, sizeof( constants.cHlightModelToWorld ) );
		// A translated, unrotated brush goes through SetupMatrixOrgAngles in the
		// engine. Its cos(0) approximation leaves the diagonal a few ULPs off
		// one. Canonicalize only the pose key, not the geometry transform: keep
		// translation and every nonzero rotation exact for moved receivers.
		auto &pose = constants.cHlightModelToWorld;
		if ( !pose[0][1] && !pose[0][2] && !pose[1][0] && !pose[1][2] && !pose[2][0] && !pose[2][1] &&
		    fabsf( pose[0][0] - 1 ) <= 4 * FLT_EPSILON && fabsf( pose[1][1] - 1 ) <= 4 * FLT_EPSILON && fabsf( pose[2][2] - 1 ) <= 4 * FLT_EPSILON )
			pose[0][0] = pose[1][1] = pose[2][2] = 1;
		memcpy( constants.cHlightStyles, s.views.back().values.data(), sizeof( constants.cHlightStyles ) );
		if ( !pipeline.UploadTransient( &constants, sizeof( constants ), 512, 256, fence, page.constantsAddress ) )
		{
			s.Fail( "Highres lightmaps: draw constants residency failed" );
			return false;
		}
		page.constantsFence = fence;
		page.constantsView = s.views.back().serial;
		memcpy( page.constantsModel, modelToWorld, sizeof( page.constantsModel ) );
	}
	input.highresConstants = page.constantsAddress;
	input.highresAbi = true;
	input.highresTable = page.table;
	input.highresFailure = s.failureBuffer->GetGPUVirtualAddress();
	s.failureUsed = true;
	return true;
}

void CHighresLightmapsDX12::DrawProbeDebug( const Vector &eye, const VMatrix &worldToClip )
{
	Impl &s = *m_Impl;
	if ( !s.probeMode )
	{
		if ( !s.debugMissing )
			Msg( "r_probe_debug: no baked ambient probes loaded; enable Enhanced Lighting on a map with a .light.\n" );
		s.debugMissing = true;
		return;
	}
	auto *bsp = Impl::ProbeBsp();
	if ( !bsp )
		return;
	const int cluster = bsp->GetClusterForOrigin( eye );
	if ( cluster != s.debugCluster )
	{
		s.device->BeginGpuPIXEvent( "Probe PVS upload" );
		s.SelectDebugProbes( *bsp, cluster );
		s.device->EndGpuPIXEvent();
	}
	if ( !s.debugInstances )
		return;
	RenderTargetBindingDX12 target;
	ShaderViewport_t view;
	if ( !s.api->GetViewports( &view, 1 ) || !s.api->PrepareRenderTargets( target ) ||
	    target.depth != s.device->SceneDepth() || !s.CopyDebugDepth( target ) || !s.PrepareDebugPipeline( target ) )
		return;

	// The first two rows give the projected billboard axes. Offset clip Z and W along the camera forward
	// vector (row 3) in the pixel shader to test the spherical front surface without writing scene depth.
	constexpr float radius = 2.f;
	float constants[20];
	memcpy( constants, worldToClip.Base(), sizeof( VMatrix ) );
	for ( int i = 0; i < 4; ++i )
		constants[16 + i] = radius * Vector( worldToClip[i][0], worldToClip[i][1], worldToClip[i][2] ).Length();
	static ConVarRef mode( "r_probe_debug" );
	float surface[3][4]{};
	for ( int i = 0; i < 3; ++i )
	{
		const int row = i == 2 ? 3 : i;
		for ( int j = 0; j < 3; ++j )
			surface[i][j] = worldToClip[row][j] * radius / constants[16 + row];
	}
	surface[0][3] = s.api->GetToneMappingScaleLinear().x;
	surface[1][3] = mode.GetInt() == 2 ? 1.f : 0.f;
	D3D12_VIEWPORT viewport{ float( view.m_nTopLeftX ), float( view.m_nTopLeftY ), float( view.m_nWidth ),
	    float( view.m_nHeight ), 0, 1 };
	D3D12_RECT rect{ view.m_nTopLeftX, view.m_nTopLeftY, view.m_nTopLeftX + view.m_nWidth,
	    view.m_nTopLeftY + view.m_nHeight };
	auto *list = s.device->CommandList();
	s.device->RetainResource( s.debugInstances.Get() );
	s.device->RetainResource( s.debugPipeline.Get() );
	list->RSSetViewports( 1, &viewport );
	list->RSSetScissorRects( 1, &rect );
	const auto dsv = s.debugDsv->GetCPUDescriptorHandleForHeapStart();
	list->OMSetRenderTargets( 1, &target.rtv, FALSE, &dsv );
	list->SetGraphicsRootSignature( s.debugRoot.Get() );
	list->SetGraphicsRoot32BitConstants( 0, 20, constants, 0 );
	list->SetGraphicsRoot32BitConstants( 2, 12, surface, 0 );
	list->SetPipelineState( s.debugPipeline.Get() );
	list->SetGraphicsRootShaderResourceView( 1, s.debugInstances->GetGPUVirtualAddress() );
	list->IASetPrimitiveTopology( D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST );
	// Flatten the batch: tiny independent strip instances serialize the input assembler on Pascal.
	list->DrawInstanced( 3 * s.debugCount, 1, 0, 0 );
	s.api->m_Pipeline.InvalidateGraphicsBindings();
}

bool CHighresLightmapsDX12::PrepareProbeDraw( CPipelineCacheDX12::BindingInputDX12 &input )
{
	Impl &s = *m_Impl;
	HighresStateLock lock( s.mutex );
	auto &pipeline = s.api->m_Pipeline;
	ID3D12Device *device = s.device->NativeDevice();
	const uint64 fence = s.device->NextFenceValue();
	if ( s.probeMode && !s.probeResident && !s.status.probeError[0] )
		s.MakeProbesResident();
	if ( s.probeResident && s.probeStreaming )
		s.StreamProbes( fence );
	const bool grid = s.probeResident;
	ComPtr<ID3D12DescriptorHeap> &views = grid ? s.probeViews : s.probeNullViews;
	if ( !views && Heap( device, views, DX12_PROBE_TABLE_COUNT ) )
		for ( uint32 i = 0; i < DX12_PROBE_TABLE_COUNT; ++i )
			Texture3DView( device, nullptr, kProbeFormats[i], Slot( device, views.Get(), i ) );
	if ( !views )
		return false;
	if ( s.probeTableFence != fence || s.probeTable.generation != pipeline.ResourceHeapGeneration() )
	{
		s.probeTable = pipeline.AllocateTransientResources( DX12_PROBE_TABLE_COUNT, fence );
		if ( s.probeTable.count != DX12_PROBE_TABLE_COUNT )
			return false;
		device->CopyDescriptorsSimple( DX12_PROBE_TABLE_COUNT, s.probeTable.cpu, views->GetCPUDescriptorHandleForHeapStart(), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV );
		s.probeTableFence = fence;
	}
	if ( grid && s.probeRetainedFence != fence )
	{
		for ( const auto &texture : s.probeTextures )
			pipeline.RetainExternalResource( texture.resource.Get(), fence );
		s.probeRetainedFence = fence;
	}
	if ( s.probeConstantsFence != fence )
	{
		DX12ProbeConstantsV1 constants{}; // all zero: cProbeBricks.w = 0 disables the grid
		if ( grid )
		{
			const hprobe::GridDisk &g = *s.probeMode->grid;
			for ( uint32 axis = 0; axis < 3; ++axis )
			{
				constants.cProbeOrigin[axis] = s.probeStreaming ?
				    g.origin[axis] + float( s.probeBoxLo[axis] ) * float( hprobe::kBrickCells ) * g.spacing :
				    g.origin[axis];
				constants.cProbeBricks[axis] = s.probeStreaming ? s.probeBoxDims[axis] : g.brickDims[axis];
				constants.cProbeAtlas[axis] = 1.f / float( s.probeGpuAtlas[axis] * hprobe::kBrickProbes );
				constants.cProbeAtlasBricks[axis] = s.probeGpuAtlas[axis];
			}
			constants.cProbeOrigin[3] = 1.f / g.spacing;
			constants.cProbeBricks[3] = 1;
			constants.cProbeAtlas[3] = 0.25f * g.spacing;
			constants.cProbeAtlasBricks[3] = g.freeDistanceFormat == hprobe::kR32G32B32A32Uint;
		}
		if ( !pipeline.UploadTransient( &constants, sizeof( constants ), 256, 256, fence, s.probeConstantsAddress ) )
			return false;
		s.probeConstantsFence = fence;
	}
	input.probeAbi = true;
	input.probeTable = s.probeTable;
	input.probeConstants = s.probeConstantsAddress;
	return true;
}
} // namespace shaderapidx12
