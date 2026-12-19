// The cubemap sidecar (plan §5.5): engine source in place of source-sdk-l4d2's bsp21 cubemap_build, cubemap_runtime,
// cubemap_sidecar and cubemap_lumps hooks, with their on-disk format unchanged so existing sidecars keep working.
//
// A retail BSP is read-only, so buildcubemaps writes its cubemap VTFs into the pak lump of the map's loose
// maps/<map>.light, the enhanced-lighting sidecar vrad_restir bakes beside the untouched map. The BSP is only read, to
// prove the sidecar belongs to it. A client world load serves those VTFs to the material system and, while it still
// matches the BSP, the baker's cubemap binding: replacement face/texinfo/texdata lumps that point world faces at
// one-key "Patch" materials naming their cubemap.
#include "render_pch.h"
#include "cubemap_sidecar.h"
#include "cubemap_lump_override.h"
#include "hlight_runtime_path.h"
#include "filesystem_engine.h"
#include "server.h"
#include "materialsystem/imaterialsystemmapfiles.h"
#include "tier1/utlbuffer.h"
#include "tier1/utlstring.h"
#include "winlite.h"
#include <algorithm>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

namespace cubemap_sidecar
{
namespace
{
const uint32 kMaxDirectoryBytes = 64 * 1024 * 1024;
const uint32 kMaxCubemapBytes = 64 * 1024 * 1024;
const uint32 kMaxDictionaryBytes = 64 * 1024 * 1024;
const uint32 kIoBytes = 64 * 1024;
const uint32 kZipDescriptor = 1u << 3;
const uint32 kZipEncrypted = ( 1u << 0 ) | ( 1u << 6 ) | ( 1u << 13 );
const uint16 kZipStored = 0;
const uint16 kZipLZMA = 14;
const uint16 kZipZstd = 93;
COMPILE_TIME_ASSERT( sizeof( ZIP_LocalFileHeader ) == 30 && sizeof( ZIP_FileHeader ) == 46 &&
	sizeof( ZIP_EndOfCentralDirRecord ) == 22 );

bool Range( uint32 start, uint32 length, uint32 limit )
{
	return start <= limit && length <= limit - start;
}

// Lower case with forward slashes; no empty, "." or ".." component and no character a Windows path cannot hold.
bool Normalize( const char *path, size_t bytes, char ( &name )[MAX_PATH], bool directory = false )
{
	if ( !path || !bytes || bytes >= sizeof( name ) )
		return false;
	size_t component = 0;
	for ( size_t i = 0; i <= bytes; ++i )
	{
		if ( i == bytes || path[i] == '/' || path[i] == '\\' )
		{
			const size_t n = i - component;
			if ( !n && !( directory && i == bytes ) )
				return false;
			if ( ( n == 1 && path[component] == '.' ) ||
				( n == 2 && path[component] == '.' && path[component + 1] == '.' ) )
				return false;
			name[i] = i == bytes ? '\0' : '/';
			component = i + 1;
			continue;
		}
		const unsigned char c = path[i];
		if ( c < 32 || c == 127 || strchr( "\":*?<>|", c ) )
			return false;
		name[i] = c >= 'A' && c <= 'Z' ? char( c + ( 'a' - 'A' ) ) : char( c );
	}
	return true;
}

// Normalize the BSP name independently of the sidecar selected for it.
bool MapPath( const char *bsp, char ( &map )[MAX_PATH] )
{
	char name[MAX_PATH];
	if ( !bsp || !Normalize( bsp, strlen( bsp ), name ) )
		return false;
	const char *stem = !strncmp( name, "maps/", 5 ) ? name + 5 : name;
	const size_t n = strlen( stem );
	const bool hasExtension = n > 4 && !strcmp( stem + n - 4, ".bsp" );
	const int written = V_snprintf( map, sizeof( map ), "maps/%s%s", stem, hasExtension ? "" : ".bsp" );
	return *stem && written > 9 && written < int( sizeof( map ) );
}

bool Coordinate( const char *&p )
{
	const bool negative = *p == '-';
	if ( negative )
		++p;
	if ( *p < '0' || *p > '9' )
		return false;
	uint64 value = 0;
	do
	{
		value = value * 10 + uint64( *p++ - '0' );
		if ( value > uint64( INT_MAX ) + ( negative ? 1 : 0 ) )
			return false;
	} while ( *p >= '0' && *p <= '9' );
	return true;
}

bool TextureInFolder( const char *path, const char *folder, size_t folderBytes )
{
	if ( strncmp( path, folder, folderBytes ) || path[folderBytes] != '/' )
		return false;
	const char *leaf = path + folderBytes + 1;
	if ( !strcmp( leaf, "cubemapdefault.vtf" ) || !strcmp( leaf, "cubemapdefault.hdr.vtf" ) )
		return true;
	if ( *leaf++ != 'c' || !Coordinate( leaf ) || *leaf++ != '_' || !Coordinate( leaf ) || *leaf++ != '_' ||
		!Coordinate( leaf ) )
		return false;
	return !strcmp( leaf, ".vtf" ) || !strcmp( leaf, ".hdr.vtf" );
}

// A cubemap VTF of the map: materials/maps/<stem>/c<x>_<y>_<z>[.hdr].vtf or cubemapdefault[.hdr].vtf.
bool TextureName( const char *map, const char *path )
{
	if ( strncmp( path, "materials/maps/", 15 ) )
		return false;
	path += 15;
	const char *folder = map + 5; // normalized maps/<relative stem>.bsp
	if ( TextureInFolder( path, folder, strlen( folder ) - 4 ) )
		return true;
	// vbsp names the default cubemaps after the map's base name, including for a map in a subfolder.
	const char *base = strrchr( folder, '/' );
	return base && TextureInFolder( path, base + 1, strlen( base + 1 ) - 4 );
}

bool SameFile( const BY_HANDLE_FILE_INFORMATION &a, const BY_HANDLE_FILE_INFORMATION &b )
{
	return a.dwVolumeSerialNumber == b.dwVolumeSerialNumber && a.nFileIndexHigh == b.nFileIndexHigh &&
		a.nFileIndexLow == b.nFileIndexLow && a.nFileSizeHigh == b.nFileSizeHigh &&
		a.nFileSizeLow == b.nFileSizeLow && !CompareFileTime( &a.ftLastWriteTime, &b.ftLastWriteTime );
}

// The loose sidecar, read through its own handle: it is replaced in place by buildcubemaps, so every reader proves
// with SameFile that it still reads the file its directory came from.
class DiskFile
{
public:
	DiskFile() = default;
	DiskFile( const DiskFile & ) = delete;
	DiskFile &operator=( const DiskFile & ) = delete;
	~DiskFile() { CloseHandleIfOpen(); }

	bool Open( const char *path )
	{
		// Neither follow a .light symlink nor allow writes during the read.
		m_File = CreateFileA( path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
			FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, NULL );
		return m_File != INVALID_HANDLE_VALUE && GetFileType( m_File ) == FILE_TYPE_DISK &&
			GetFileInformationByHandle( m_File, &info ) &&
			!( info.dwFileAttributes & ( FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT ) ) &&
			!info.nFileSizeHigh && info.nFileSizeLow <= INT_MAX;
	}
	bool Create( const char *path )
	{
		m_File = CreateFileA( path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL );
		return m_File != INVALID_HANDLE_VALUE;
	}
	bool CloseHandleIfOpen()
	{
		if ( m_File == INVALID_HANDLE_VALUE )
			return true;
		const bool ok = CloseHandle( m_File ) != FALSE;
		m_File = INVALID_HANDLE_VALUE;
		return ok;
	}
	uint32 Size() const { return info.nFileSizeLow; }
	bool Seek( uint32 offset )
	{
		LARGE_INTEGER pos;
		pos.QuadPart = offset;
		return SetFilePointerEx( m_File, pos, NULL, FILE_BEGIN ) != FALSE;
	}
	bool Read( void *out, uint32 bytes )
	{
		DWORD done = 0;
		return !bytes || ( ReadFile( m_File, out, bytes, &done, NULL ) && done == bytes );
	}
	bool Write( const void *data, uint32 bytes )
	{
		DWORD done = 0;
		return !bytes || ( WriteFile( m_File, data, bytes, &done, NULL ) && done == bytes );
	}
	bool Finish()
	{
		const bool flushed = FlushFileBuffers( m_File ) != FALSE;
		return CloseHandleIfOpen() && flushed;
	}
	static bool ReadAt( void *context, uint32 offset, uint32 bytes, void *out )
	{
		DiskFile &f = *static_cast<DiskFile *>( context );
		return Range( offset, bytes, f.Size() ) && f.Seek( offset ) && f.Read( out, bytes );
	}

	BY_HANDLE_FILE_INFORMATION info = {};

private:
	HANDLE m_File = INVALID_HANDLE_VALUE;
};

// The map's BSP through the engine filesystem; it may live in a pack.
struct MapFile
{
	FileHandle_t file;
	uint32 bytes;

	static bool ReadAt( void *context, uint32 offset, uint32 length, void *out )
	{
		const MapFile &map = *static_cast<const MapFile *>( context );
		if ( map.file == FILESYSTEM_INVALID_HANDLE || !Range( offset, length, map.bytes ) || offset > INT_MAX )
			return false;
		if ( !length )
			return true;
		g_pFileSystem->Seek( map.file, int( offset ), FILESYSTEM_SEEK_HEAD );
		return g_pFileSystem->Read( out, int( length ), map.file ) == int( length );
	}
	// An uncompressed lump of the BSP; the PC engine never loads a compressed one (CMapLoadHelper).
	bool Lump( const ShadowMapBspLumpInfo &lump, CUtlVector<uint8> &out )
	{
		if ( lump.uncompressedSize )
			return false;
		out.SetCount( int( lump.filelen ) );
		return ReadAt( this, lump.fileofs, lump.filelen, out.Base() );
	}
};

bool ValidProperties( const uint8 *props )
{
	uint32 dictionary;
	memcpy( &dictionary, props + 1, sizeof( dictionary ) );
	return props[0] < 225 && dictionary <= kMaxDictionaryBytes;
}

struct Entry
{
	CUtlString name;
	ZIP_FileHeader zip;
	uint32 dataOffset, localEnd;		// relative to the pak
	uint32 centralOffset, centralBytes; // relative to the in-memory directory
};

struct Sidecar
{
	char map[MAX_PATH] = {};  // normalized maps/<stem>.bsp it belongs to
	char path[MAX_PATH] = {}; // absolute loose .light
	BY_HANDLE_FILE_INFORMATION file = {};
	uint32 pakOffset = 0, pakBytes = 0, alignment = 0;
	int bspVersion = 0;
	ZIP_EndOfCentralDirRecord end = {};
	bool compatible = true, valid = false;
	bool preview = false;
	cubemap_override::Directory overrides = {};
	uint32 overrideOffsets[cubemap_override::kMaxLumps] = {};
	CUtlVector<uint8> directory, comment;
	CUtlVector<Entry> entries;
	CUtlVector<int> byName, byLocal;

	void Swap( Sidecar &other )
	{
		std::swap( map, other.map );
		std::swap( path, other.path );
		std::swap( file, other.file );
		std::swap( pakOffset, other.pakOffset );
		std::swap( pakBytes, other.pakBytes );
		std::swap( alignment, other.alignment );
		std::swap( bspVersion, other.bspVersion );
		std::swap( end, other.end );
		std::swap( compatible, other.compatible );
		std::swap( valid, other.valid );
		std::swap( preview, other.preview );
		std::swap( overrides, other.overrides );
		std::swap( overrideOffsets, other.overrideOffsets );
		directory.Swap( other.directory );
		comment.Swap( other.comment );
		entries.Swap( other.entries );
		byName.Swap( other.byName );
		byLocal.Swap( other.byLocal );
	}

	int Find( const char *name ) const
	{
		int lo = 0, hi = byName.Count();
		while ( lo < hi )
		{
			const int mid = lo + ( hi - lo ) / 2;
			const int order = strcmp( entries[byName[mid]].name.Get(), name );
			if ( !order )
				return byName[mid];
			if ( order < 0 )
				lo = mid + 1;
			else
				hi = mid;
		}
		return -1;
	}
};

// The local header of a central entry agrees with it; records where its data and its record end.
bool ReadLocal( DiskFile &file, const Sidecar &s, const char *name, Entry &entry )
{
	const ZIP_FileHeader &zip = entry.zip;
	const uint32 local = zip.relativeOffsetOfLocalHeader;
	const uint32 limit = s.end.startOfCentralDirOffset;
	ZIP_LocalFileHeader header;
	if ( !Range( local, sizeof( header ), limit ) ||
		!DiskFile::ReadAt( &file, s.pakOffset + local, sizeof( header ), &header ) ||
		header.signature != PKID( 3, 4 ) || header.flags != zip.flags ||
		header.compressionMethod != zip.compressionMethod || header.fileNameLength != zip.fileNameLength )
		return false;
	const uint32 fields = uint32( header.fileNameLength ) + header.extraFieldLength;
	if ( !Range( local + sizeof( header ), fields, limit ) )
		return false;
	char localName[MAX_PATH];
	if ( !file.Read( localName, header.fileNameLength ) || memcmp( localName, name, header.fileNameLength ) )
		return false;
	entry.dataOffset = local + sizeof( header ) + fields;
	if ( !Range( entry.dataOffset, zip.compressedSize, limit ) )
		return false;
	entry.localEnd = entry.dataOffset + zip.compressedSize;
	if ( !( zip.flags & kZipDescriptor ) )
		return header.crc32 == zip.crc32 && header.compressedSize == zip.compressedSize &&
			header.uncompressedSize == zip.uncompressedSize;

	// The classic (not ZIP64) data descriptor, with or without its signature.
	uint32 desc[4];
	const uint32 available = MIN( limit - entry.localEnd, uint32( sizeof( desc ) ) );
	if ( available < 12 || !DiskFile::ReadAt( &file, s.pakOffset + entry.localEnd, available, desc ) )
		return false;
	const uint32 skip = available >= 16 && desc[0] == PKID( 7, 8 ) && desc[1] == zip.crc32 &&
		desc[2] == zip.compressedSize && desc[3] == zip.uncompressedSize ? 1 : 0;
	if ( desc[skip] != zip.crc32 || desc[skip + 1] != zip.compressedSize || desc[skip + 2] != zip.uncompressedSize )
		return false;
	entry.localEnd += ( 3 + skip ) * sizeof( uint32 );
	return true;
}

bool AllZero( const uint8 *data, uint32 bytes )
{
	while ( bytes-- )
	{
		if ( *data++ )
			return false;
	}
	return true;
}

// The pak's complete central directory, every local header and the Valve "XZP1 <alignment>" comment.
bool ReadZip( DiskFile &file, const ShadowMapBspLumpInfo &pak, Sidecar &s )
{
	if ( !hlight::LocatePakDirectory( DiskFile::ReadAt, &file, pak, s.end, s.compatible ) )
		return false;
	const ZIP_EndOfCentralDirRecord &end = s.end;
	const uint32 centralEnd = pak.filelen - sizeof( end ) - end.commentLength;
	if ( !end.nCentralDirectoryEntries_Total || end.nCentralDirectoryEntries_Total == 0xffff ||
		end.centralDirectorySize > kMaxDirectoryBytes ||
		end.startOfCentralDirOffset + end.centralDirectorySize != centralEnd )
		return false;
	s.directory.SetCount( int( end.centralDirectorySize ) );
	s.comment.SetCount( end.commentLength );
	if ( !DiskFile::ReadAt( &file, pak.fileofs + end.startOfCentralDirOffset, end.centralDirectorySize,
			s.directory.Base() ) ||
		!DiskFile::ReadAt( &file, pak.fileofs + centralEnd + sizeof( end ), end.commentLength, s.comment.Base() ) )
		return false;
	if ( end.commentLength >= 6 && !V_strnicmp( reinterpret_cast<const char *>( s.comment.Base() ), "XZP", 3 ) &&
		( s.comment[3] == '1' || s.comment[3] == '2' ) )
	{
		if ( s.comment[4] != ' ' )
			return false;
		for ( int i = 5; i < s.comment.Count() && s.comment[i]; ++i )
		{
			if ( s.comment[i] < '0' || s.comment[i] > '9' )
				return false;
			s.alignment = s.alignment * 10 + s.comment[i] - '0';
			if ( s.alignment > 32768 )
				return false;
		}
		if ( s.alignment & ( s.alignment - 1 ) )
			return false;
	}
	uint32 cursor = 0;
	const int count = end.nCentralDirectoryEntries_Total;
	if ( uint64( count ) * sizeof( ZIP_FileHeader ) > end.centralDirectorySize )
		return false;
	s.entries.SetCount( count );
	s.byName.SetCount( count );
	s.byLocal.SetCount( count );
	for ( int i = 0; i < count; ++i )
	{
		Entry &entry = s.entries[i];
		ZIP_FileHeader &zip = entry.zip;
		if ( !Range( cursor, sizeof( zip ), end.centralDirectorySize ) )
			return false;
		memcpy( &zip, s.directory.Base() + cursor, sizeof( zip ) );
		if ( zip.signature != PKID( 1, 2 ) || zip.diskNumberStart || ( zip.flags & kZipEncrypted ) ||
			zip.uncompressedSize > INT_MAX ||
			( zip.compressionMethod == kZipStored && zip.compressedSize != zip.uncompressedSize ) )
			return false;
		entry.centralOffset = cursor;
		entry.centralBytes = sizeof( zip ) + zip.fileNameLength +
			( s.compatible ? uint32( zip.extraFieldLength ) + zip.fileCommentLength : 0 );
		if ( !Range( cursor, entry.centralBytes, end.centralDirectorySize ) )
			return false;
		const char *raw = reinterpret_cast<const char *>( s.directory.Base() + cursor + sizeof( zip ) );
		char name[MAX_PATH];
		if ( !Normalize( raw, zip.fileNameLength, name, true ) || !strcmp( name, PRELOAD_SECTION_NAME ) ||
			!ReadLocal( file, s, raw, entry ) )
			return false;
		entry.name = name;
		s.byName[i] = s.byLocal[i] = i;
		cursor += entry.centralBytes;
	}
	const uint32 tail = end.centralDirectorySize - cursor;
	if ( tail && ( !s.alignment || tail >= s.alignment || !AllZero( s.directory.Base() + cursor, tail ) ) )
		return false;
	std::sort( s.byName.Base(), s.byName.Base() + count,
		[&]( int a, int b ) { return strcmp( s.entries[a].name.Get(), s.entries[b].name.Get() ) < 0; } );
	std::sort( s.byLocal.Base(), s.byLocal.Base() + count, [&]( int a, int b ) {
		return s.entries[a].zip.relativeOffsetOfLocalHeader < s.entries[b].zip.relativeOffsetOfLocalHeader;
	} );
	for ( int i = 1; i < count; ++i )
	{
		if ( !strcmp( s.entries[s.byName[i - 1]].name.Get(), s.entries[s.byName[i]].name.Get() ) ||
			s.entries[s.byLocal[i - 1]].localEnd > s.entries[s.byLocal[i]].zip.relativeOffsetOfLocalHeader )
			return false;
	}
	return true;
}

// Cubemap packing copies lighting verbatim. Check only framing here; the DX12 loader validates the payload.
bool AssetEntry( DiskFile &file, const Sidecar &s, int index )
{
	if ( index < 0 )
		return false;
	const Entry &entry = s.entries[index];
	const uint64 sourceDataOffset = uint64( entry.zip.relativeOffsetOfLocalHeader ) + sizeof( ZIP_LocalFileHeader ) +
		entry.zip.fileNameLength + entry.zip.extraFieldLength;
	if ( !entry.zip.uncompressedSize || sourceDataOffset != entry.dataOffset )
		return false;
	if ( entry.zip.compressionMethod == kZipStored )
		return entry.zip.compressedSize == entry.zip.uncompressedSize;
	if ( entry.zip.compressionMethod == kZipZstd )
	{
		uint32 magic;
		return entry.zip.compressedSize > sizeof( magic ) &&
		    DiskFile::ReadAt( &file, s.pakOffset + entry.dataOffset, sizeof( magic ), &magic ) && magic == 0xFD2FB528u;
	}
	uint8 header[9];
	return entry.zip.compressionMethod == kZipLZMA && entry.zip.compressedSize > sizeof( header ) &&
		DiskFile::ReadAt( &file, s.pakOffset + entry.dataOffset, sizeof( header ), header ) && header[2] == 5 &&
		!header[3] && ValidProperties( header + 4 );
}

// The sidecar's HDR mode was baked from this BSP: its face, lighting and worldlight lumps hash as recorded.
bool MatchesMap( MapFile &map, const hlight::ManifestModeViewV7 &view )
{
	ShadowMapBspLumpInfo lumps[HEADER_LUMPS];
	uint32 offset, bytes, version, flags;
	bool compressed;
	if ( !ShadowMap_ReadBspDirectory( MapFile::ReadAt, &map, lumps, offset, bytes, version, compressed, flags ) )
		return false;
	const hlight::ManifestModeDisk &mode = *view.record;
	const ShadowMapBspLumpInfo &faces = lumps[mode.faceLump], &lighting = lumps[mode.lightingLump];
	const ShadowMapBspLumpInfo &world = lumps[mode.worldlightsLump];
	// Version-1 worldlights (Left 4 Dead 2) are 100-byte records.
	const uint32 worldStride = world.version == 1 ? 100 : sizeof( dworldlight_t );
	if ( faces.version != LUMP_FACES_VERSION || lighting.version != LUMP_LIGHTING_VERSION || faces.uncompressedSize ||
		lighting.uncompressedSize || world.uncompressedSize || !faces.filelen || faces.filelen % sizeof( dface_t ) ||
		faces.filelen / sizeof( dface_t ) > MAX_MAP_FACES || lighting.filelen != mode.lightingBytes ||
		world.filelen % worldStride || world.filelen / worldStride > MAX_MAP_WORLDLIGHTS ||
		( view.removedWorldlightCount &&
			view.removedWorldlights[view.removedWorldlightCount - 1] >= world.filelen / worldStride ) )
		return false;
	const ShadowMapBspLumpInfo *hashed[] = { &faces, &lighting, &world };
	const uint32 expected[] = { mode.facesCRC32, mode.lightingCRC32, mode.worldlightsCRC32 };
	uint8 scratch[16384];
	for ( int i = 0; i < ARRAYSIZE( hashed ); ++i )
	{
		uint32 crc;
		if ( !ShadowMap_CRC32Lump( MapFile::ReadAt, &map, *hashed[i], crc, scratch, sizeof( scratch ) ) ||
			crc != expected[i] )
			return false;
	}
	return true;
}

// The 'rshd' manifest is the only game lump content it may hold and validates against this BSP.
bool Manifest( DiskFile &file, MapFile &map, const ShadowMapBspLumpInfo ( &lumps )[HEADER_LUMPS], uint32 offset,
	uint32 bytes, uint32 version, bool compressed, uint32 flags, char ( &asset )[MAX_PATH] )
{
	const ShadowMapBspLumpInfo &game = lumps[LUMP_GAME_LUMP];
	const ShadowMapBspLumpInfo &mapFlags = lumps[LUMP_MAP_FLAGS];
	const uint32 maxBytes = sizeof( hlight::ManifestDisk ) +
		MAX_MAP_WORLDLIGHTS * ( sizeof( ShadowMapLightDiskV7 ) + sizeof( uint32 ) );
	if ( compressed || game.uncompressedSize || mapFlags.uncompressedSize || mapFlags.filelen < sizeof( flags ) ||
		version != hlight::kManifestVersion || bytes < sizeof( hlight::ManifestDisk ) || bytes > maxBytes )
		return false;
	uint32 count;
	if ( game.filelen < sizeof( count ) || !DiskFile::ReadAt( &file, game.fileofs, sizeof( count ), &count ) ||
		!count || count > 256 )
		return false;
	const uint32 payload = game.fileofs + sizeof( count ) + count * sizeof( dgamelump_t );
	if ( offset < payload || !Range( offset, bytes, game.fileofs + game.filelen ) )
		return false;
	bool seen = false;
	for ( uint32 i = 0; i < count; ++i )
	{
		dgamelump_t entry;
		if ( !DiskFile::ReadAt( &file, game.fileofs + sizeof( count ) + i * sizeof( entry ), sizeof( entry ), &entry ) ||
			entry.fileofs < 0 || entry.filelen < 0 )
			return false;
		if ( entry.filelen && ( uint32( entry.fileofs ) < payload ||
			!Range( entry.fileofs, ( entry.flags & 1 ) ? 1u : uint32( entry.filelen ), game.fileofs + game.filelen ) ) )
			return false;
		if ( entry.id == GAMELUMP_RESTIR_SHADOWMAPS )
		{
			if ( seen )
				return false;
			seen = true;
		}
	}
	CUtlVector<uint8> data;
	data.SetCount( int( bytes ) );
	hlight::ManifestViewV7 view;
	return seen && DiskFile::ReadAt( &file, offset, bytes, data.Base() ) &&
		hlight::ValidateManifest( data.Base(), bytes, flags, view, NULL, 0 ) &&
		Normalize( view.header->assetPath, strlen( view.header->assetPath ), asset ) &&
		MatchesMap( map, view.mode[SHADOWMAP_MODE_HDR] );
}

// Loads the directory of the map's sidecar. A failure never leaves an earlier generation usable.
bool Load( const char *bsp, MapFile &map, Sidecar &s, bool listenServer = false )
{
	Sidecar empty;
	s.Swap( empty );
	char light[MAX_PATH];
	if ( !MapPath( bsp, s.map ) || !hlight::RuntimeSidecarPath( g_pFileSystem, s.map, listenServer,
			light, sizeof( light ), &s.preview ) )
		return false;
	PathTypeQuery_t kind = PATH_IS_NORMAL;
	if ( s.preview )
		V_strncpy( s.path, light, sizeof( s.path ) );
	else if ( !g_pFileSystem->RelativePathToFullPath( light, "MOD", s.path, sizeof( s.path ), FILTER_NONE, &kind ) ||
		kind != PATH_IS_NORMAL || !V_IsAbsolutePath( s.path ) )
		return false;
	DiskFile file;
	BSPHeader_t header;
	ShadowMapBspLumpInfo lumps[HEADER_LUMPS];
	uint32 offset, bytes, version, flags;
	bool compressed;
	if ( !file.Open( s.path ) || !DiskFile::ReadAt( &file, 0, sizeof( header ), &header ) ||
		!ShadowMap_ReadBspDirectory( DiskFile::ReadAt, &file, lumps, offset, bytes, version, compressed, flags ) )
		return false;
	const ShadowMapBspLumpInfo &pak = lumps[LUMP_PAKFILE];
	if ( !pak.filelen || pak.uncompressedSize )
		return false;
	for ( int i = 0; i < HEADER_LUMPS; ++i )
	{
		const ShadowMapBspLumpInfo &l = lumps[i];
		if ( l.filelen && ( l.fileofs < sizeof( header ) || !Range( l.fileofs, l.filelen, file.Size() ) ||
			( i != LUMP_PAKFILE && l.fileofs < pak.fileofs + pak.filelen && pak.fileofs < l.fileofs + l.filelen ) ) )
			return false;
	}
	s.bspVersion = header.m_nVersion;
	s.pakOffset = pak.fileofs;
	s.pakBytes = pak.filelen;
	s.file = file.info;
	char asset[MAX_PATH];
	if ( !ReadZip( file, pak, s ) || !Manifest( file, map, lumps, offset, bytes, version, compressed, flags, asset ) ||
		!AssetEntry( file, s, s.Find( asset ) ) )
		return false;
	memcpy( asset + strlen( asset ) - 7, ".hprobe", 8 ); // ValidateManifest proved the .hlight suffix
	const int probe = s.Find( asset );
	if ( probe >= 0 && !AssetEntry( file, s, probe ) )
		return false;
	// Cubemap pixels and lighting assets do not depend on the optional binding: keep them when it is malformed.
	if ( !cubemap_override::ReadDirectory( DiskFile::ReadAt, &file, lumps, s.overrides ) )
	{
		Warning( "Cubemap sidecar: ignoring the malformed cubemap binding of %s\n", s.path );
		s.overrides = {};
	}
	for ( uint32 i = 0; i < s.overrides.count; ++i )
		s.overrideOffsets[i] = lumps[s.overrides.lumps[i].id].fileofs;
	s.valid = true;
	return true;
}

// Load for a map opened by name (buildcubemaps).
bool LoadByName( const char *bsp, Sidecar &s )
{
	char path[MAX_PATH];
	MapFile map = { FILESYSTEM_INVALID_HANDLE, 0 };
	if ( MapPath( bsp, path ) )
		map.file = g_pFileSystem->Open( path, "rb", "GAME" );
	if ( map.file != FILESYSTEM_INVALID_HANDLE )
		map.bytes = g_pFileSystem->Size( map.file );
	const bool loaded = Load( bsp, map, s );
	if ( map.file != FILESYSTEM_INVALID_HANDLE )
		g_pFileSystem->Close( map.file );
	return loaded;
}

// Where a stored member's bytes lie, captured so the read can run without the directory.
struct MemberRead
{
	char path[MAX_PATH];
	BY_HANDLE_FILE_INFORMATION file;
	uint32 offset, bytes, crc32;
};

bool LocateMember( const Sidecar &s, const char *name, MemberRead &out )
{
	const int index = s.valid ? s.Find( name ) : -1;
	if ( index < 0 )
		return false;
	const ZIP_FileHeader &zip = s.entries[index].zip;
	// Every writer stores cubemaps; anything else stays with the BSP.
	if ( zip.compressionMethod != kZipStored || !zip.uncompressedSize || zip.uncompressedSize > kMaxCubemapBytes )
		return false;
	V_strncpy( out.path, s.path, sizeof( out.path ) );
	out.file = s.file;
	out.offset = s.pakOffset + s.entries[index].dataOffset;
	out.bytes = zip.uncompressedSize;
	out.crc32 = zip.crc32;
	return true;
}

bool ReadMember( const MemberRead &member, CUtlBuffer &out )
{
	DiskFile file;
	if ( !file.Open( member.path ) || !SameFile( file.info, member.file ) )
		return false;
	CUtlVector<uint8> data;
	data.SetCount( int( member.bytes ) );
	if ( !DiskFile::ReadAt( &file, member.offset, member.bytes, data.Base() ) ||
		ShadowMap_CRC32( data.Base(), member.bytes ) != member.crc32 )
		return false;
	out.Put( data.Base(), int( member.bytes ) );
	return true;
}

//-----------------------------------------------------------------------------
// Writing (buildcubemaps)
//-----------------------------------------------------------------------------
struct Member
{
	CUtlString name;
	CUtlVector<uint8> data;
};

struct NewEntry
{
	char name[MAX_PATH];
	const Member *member;
	ZIP_FileHeader zip;
};

uint64 Align( uint64 offset, uint32 alignment )
{
	return alignment ? ( offset + alignment - 1 ) & ~uint64( alignment - 1 ) : offset;
}

bool Copy( DiskFile &source, DiskFile &dest, uint32 start, uint32 bytes )
{
	if ( !bytes )
		return true;
	if ( !Range( start, bytes, source.Size() ) || !source.Seek( start ) )
		return false;
	static uint8 scratch[kIoBytes]; // main thread
	while ( bytes )
	{
		const uint32 n = MIN( bytes, uint32( sizeof( scratch ) ) );
		if ( !source.Read( scratch, n ) || !dest.Write( scratch, n ) )
			return false;
		bytes -= n;
	}
	return true;
}

bool Zero( DiskFile &file, uint32 bytes )
{
	static const uint8 padding[kIoBytes] = {};
	while ( bytes )
	{
		const uint32 n = MIN( bytes, uint32( sizeof( padding ) ) );
		if ( !file.Write( padding, n ) )
			return false;
		bytes -= n;
	}
	return true;
}

bool WriteLocal( DiskFile &out, const NewEntry &entry )
{
	const ZIP_FileHeader &zip = entry.zip;
	ZIP_LocalFileHeader header = {};
	header.signature = PKID( 3, 4 );
	header.versionNeededToExtract = zip.versionNeededToExtract;
	header.crc32 = zip.crc32;
	header.compressedSize = zip.compressedSize;
	header.uncompressedSize = zip.uncompressedSize;
	header.fileNameLength = zip.fileNameLength;
	header.extraFieldLength = zip.extraFieldLength;
	return out.Write( &header, sizeof( header ) ) && out.Write( entry.name, zip.fileNameLength ) &&
		Zero( out, zip.extraFieldLength ) && out.Write( entry.member->data.Base(), zip.compressedSize );
}

// The replacement is written beside the sidecar and moved over it only once complete.
class TemporarySidecar
{
public:
	~TemporarySidecar()
	{
		if ( m_bOwned )
		{
			file.CloseHandleIfOpen();
			DeleteFileA( m_Path );
		}
	}
	bool Create( const char *target )
	{
		static unsigned s_Serial; // main thread
		for ( int attempt = 0; attempt < 16; ++attempt )
		{
			const int length = V_snprintf( m_Path, sizeof( m_Path ), "%s.cubemap-%08lx-%08x.tmp", target,
				GetCurrentProcessId(), ++s_Serial );
			if ( length < 0 || length >= int( sizeof( m_Path ) ) )
				return false;
			if ( file.Create( m_Path ) )
			{
				m_bOwned = true;
				return true;
			}
			const DWORD error = GetLastError();
			if ( error != ERROR_FILE_EXISTS && error != ERROR_ALREADY_EXISTS )
				return false;
		}
		return false;
	}
	bool Replace( const char *target, const BY_HANDLE_FILE_INFORMATION &expected )
	{
		if ( !file.Finish() )
			return false;
		DiskFile current;
		if ( !current.Open( target ) || !SameFile( current.info, expected ) || !current.CloseHandleIfOpen() ||
			!MoveFileExA( m_Path, target, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH ) )
			return false;
		m_bOwned = false;
		return true;
	}

	DiskFile file;

private:
	char m_Path[MAX_PATH + 40];
	bool m_bOwned = false;
};

// Replaces (or adds) the members in the sidecar's pak. Untouched members keep their local offsets, so their central
// records copy byte for byte; a replaced tail (a rebuild replaces every cubemap, which follow the lighting assets) is
// reclaimed, a replaced record in the middle is zeroed. Only the two pak words of the lump table are rewritten.
bool Write( const Sidecar &s, const CUtlVector<Member> &members )
{
	if ( !s.valid || members.Count() <= 0 || members.Count() >= 0xffff )
		return false;
	DiskFile source;
	if ( !source.Open( s.path ) || !SameFile( source.info, s.file ) )
		return false;
	CUtlVector<NewEntry> added;
	added.SetCount( members.Count() );
	CUtlVector<uint8> replaced;
	replaced.SetCount( s.entries.Count() );
	memset( replaced.Base(), 0, replaced.Count() );
	uint32 count = s.entries.Count();
	for ( int i = 0; i < members.Count(); ++i )
	{
		const Member &member = members[i];
		NewEntry &entry = added[i];
		const uint32 size = member.data.Count();
		if ( !size || size > kMaxCubemapBytes || !Normalize( member.name.Get(), member.name.Length(), entry.name ) ||
			!TextureName( s.map, entry.name ) )
			return false;
		const int old = s.Find( entry.name );
		if ( old >= 0 )
		{
			if ( replaced[old] )
				return false;
			replaced[old] = 1;
			--count;
		}
		entry.member = &member;
		entry.zip = {};
		entry.zip.signature = PKID( 1, 2 );
		entry.zip.versionMadeBy = 20;
		entry.zip.versionNeededToExtract = 10;
		entry.zip.compressedSize = entry.zip.uncompressedSize = size;
		entry.zip.fileNameLength = uint16( strlen( entry.name ) );
	}
	std::sort( added.Base(), added.Base() + added.Count(),
		[]( const NewEntry &a, const NewEntry &b ) { return strcmp( a.name, b.name ) < 0; } );
	for ( int i = 1; i < added.Count(); ++i )
	{
		if ( !strcmp( added[i - 1].name, added[i].name ) )
			return false;
	}
	count += added.Count();
	if ( count >= 0xffff )
		return false;

	uint32 retainedEnd = 0;
	uint64 dirBytes = 0;
	for ( int i = 0; i < s.entries.Count(); ++i )
	{
		if ( replaced[i] )
			continue;
		retainedEnd = MAX( retainedEnd, s.entries[i].localEnd );
		dirBytes += s.entries[i].centralBytes;
	}
	uint64 pos = retainedEnd;
	for ( int i = 0; i < added.Count(); ++i )
	{
		ZIP_FileHeader &zip = added[i].zip;
		zip.relativeOffsetOfLocalHeader = uint32( pos );
		const uint64 headerEnd = pos + sizeof( ZIP_LocalFileHeader ) + zip.fileNameLength;
		const uint64 data = Align( headerEnd, s.alignment );
		zip.extraFieldLength = uint16( data - headerEnd );
		pos = data + zip.compressedSize;
		if ( pos > INT_MAX )
			return false;
		dirBytes += sizeof( zip ) + zip.fileNameLength + ( s.compatible ? zip.extraFieldLength : 0 );
	}
	const uint64 dirStart = Align( pos, s.alignment );
	const uint64 dirEnd = Align( dirStart + dirBytes, s.alignment );
	const uint64 pakBytes = dirEnd + sizeof( s.end ) + s.end.commentLength;
	// A pak that is not the last lump is appended anew: game-lump offsets are absolute, nothing after it moves.
	const bool terminal = s.pakOffset + s.pakBytes == source.Size();
	const uint64 pakOffset = terminal ? s.pakOffset : Align( source.Size(), 4 );
	if ( dirEnd - dirStart > kMaxDirectoryBytes || pakOffset + pakBytes > INT_MAX )
		return false;
	ZIP_EndOfCentralDirRecord end = s.end;
	end.nCentralDirectoryEntries_ThisDisk = end.nCentralDirectoryEntries_Total = uint16( count );
	end.startOfCentralDirOffset = uint32( dirStart );
	end.centralDirectorySize = uint32( dirEnd - dirStart );

	TemporarySidecar temp;
	if ( !temp.Create( s.path ) )
		return false;
	DiskFile &out = temp.file;
	const uint32 prefix = terminal ? s.pakOffset : source.Size();
	if ( !Copy( source, out, 0, prefix ) || !Zero( out, uint32( pakOffset - prefix ) ) )
		return false;
	uint32 copied = 0;
	for ( int i = 0; i < s.byLocal.Count(); ++i )
	{
		const int index = s.byLocal[i];
		if ( !replaced[index] )
			continue;
		const Entry &entry = s.entries[index];
		const uint32 start = entry.zip.relativeOffsetOfLocalHeader;
		if ( start >= retainedEnd )
			break;
		if ( !Copy( source, out, s.pakOffset + copied, start - copied ) || !Zero( out, entry.localEnd - start ) )
			return false;
		copied = entry.localEnd;
	}
	if ( !Copy( source, out, s.pakOffset + copied, retainedEnd - copied ) )
		return false;
	for ( int i = 0; i < added.Count(); ++i )
	{
		NewEntry &entry = added[i];
		entry.zip.crc32 = ShadowMap_CRC32( entry.member->data.Base(), entry.zip.compressedSize );
		if ( !WriteLocal( out, entry ) )
			return false;
	}
	if ( !Zero( out, uint32( dirStart - pos ) ) )
		return false;
	for ( int i = 0; i < s.entries.Count(); ++i )
	{
		const Entry &entry = s.entries[i];
		if ( !replaced[i] && !out.Write( s.directory.Base() + entry.centralOffset, entry.centralBytes ) )
			return false;
	}
	for ( int i = 0; i < added.Count(); ++i )
	{
		const NewEntry &entry = added[i];
		if ( !out.Write( &entry.zip, sizeof( entry.zip ) ) || !out.Write( entry.name, entry.zip.fileNameLength ) ||
			( s.compatible && !Zero( out, entry.zip.extraFieldLength ) ) )
			return false;
	}
	if ( !Zero( out, uint32( dirEnd - dirStart - dirBytes ) ) || !out.Write( &end, sizeof( end ) ) ||
		!out.Write( s.comment.Base(), end.commentLength ) )
		return false;

	// Version 21 stores version, fileofs, filelen; versions 19 and 20 fileofs, filelen, version.
	const uint32 lump = offsetof( BSPHeader_t, lumps ) + LUMP_PAKFILE * sizeof( lump_t );
	const uint32 words[] = { uint32( pakOffset ), uint32( pakBytes ) };
	if ( !out.Seek( lump + ( s.bspVersion == 21 ? sizeof( int ) : 0 ) ) || !out.Write( words, sizeof( words ) ) )
		return false;
	// Windows cannot replace a destination that is still open, even one opened with FILE_SHARE_DELETE.
	return source.CloseHandleIfOpen() && temp.Replace( s.path, s.file );
}

//-----------------------------------------------------------------------------
// The cubemap binding
//-----------------------------------------------------------------------------
struct Patch
{
	CUtlString path; // normalized materials/maps/<stem>/restir_cube_<texdata>_<sample>.vmt
	CUtlString text;
};

const char *MaterialName( const uint8 *names, uint32 bytes, int offset )
{
	if ( uint32( offset ) >= bytes )
		return NULL;
	const char *name = reinterpret_cast<const char *>( names + offset );
	return *name && memchr( name, 0, MIN( bytes - offset, uint32( TEXTURE_NAME_LENGTH ) ) ) ? name : NULL;
}

// A decimal index below count without leading zeros.
bool Index( const char *&p, int count, int &value )
{
	if ( *p < '0' || *p > '9' || ( *p == '0' && p[1] >= '0' && p[1] <= '9' ) )
		return false;
	value = 0;
	do
	{
		value = value * 10 + ( *p++ - '0' );
		if ( value >= count )
			return false;
	} while ( *p >= '0' && *p <= '9' );
	return true;
}

template <typename T>
bool SameExcept( const T &a, const T &b, size_t offset, size_t bytes )
{
	const uint8 *p = reinterpret_cast<const uint8 *>( &a );
	const uint8 *q = reinterpret_cast<const uint8 *>( &b );
	const size_t tail = offset + bytes;
	return !memcmp( p, q, offset ) && !memcmp( p + tail, q + tail, sizeof( T ) - tail );
}

// The pak holds exactly the baker's one-key Patch of the original material that names the sample's cubemap, and
// nothing else: no other shader, no include elsewhere. The original path keeps its case.
bool ReadPatch( const Sidecar &s, DiskFile &file, const char *name, const char *original, const char *mapBase,
	const dcubemapsample_t &sample, CUtlVector<Patch> &patches )
{
	char path[MAX_PATH], include[MAX_PATH];
	const int pathBytes = V_snprintf( path, sizeof( path ), "materials/%s.vmt", name );
	if ( pathBytes < 0 || pathBytes >= int( sizeof( path ) ) || !Normalize( original, strlen( original ), include ) )
		return false;
	for ( size_t i = 0; original[i]; ++i )
		include[i] = original[i] == '\\' ? '/' : original[i];
	char expected[2 * MAX_PATH];
	const int bytes = V_snprintf( expected, sizeof( expected ),
		"\"Patch\"\n{\n\t\"include\" \"materials/%s.vmt\"\n\t\"insert\"\n\t{\n\t\t\"$envmap\" \"maps/%s/c%d_%d_%d\"\n\t}\n}\n",
		include, mapBase, sample.origin[0], sample.origin[1], sample.origin[2] );
	if ( bytes <= 0 || bytes >= int( sizeof( expected ) ) )
		return false;
	const int index = s.Find( path );
	if ( index < 0 )
		return false;
	const Entry &entry = s.entries[index];
	char text[sizeof( expected )];
	if ( entry.zip.compressionMethod != kZipStored || entry.zip.uncompressedSize != uint32( bytes ) ||
		!DiskFile::ReadAt( &file, s.pakOffset + entry.dataOffset, bytes, text ) || memcmp( expected, text, bytes ) ||
		ShadowMap_CRC32( text, bytes ) != entry.zip.crc32 )
		return false;
	Patch &patch = patches[patches.AddToTail()];
	patch.path = path;
	patch.text.SetDirect( text, bytes );
	return true;
}

// The binding may only move world faces to clones of their texinfo and texdata, each clone's material the baker's
// Patch of the original naming one of the BSP's cubemap samples. Anything else leaves the BSP's own lumps in use.
const char *Bind( const Sidecar &s, MapFile &map, const bool *externalLumps, CUtlVector<Patch> &patches,
	CUtlVector<BoundLump> &bound )
{
	using namespace cubemap_override;
	const Directory &directory = s.overrides;
	for ( uint32 i = 0; i < directory.count; ++i )
	{
		if ( externalLumps[directory.lumps[i].id] )
			return "an external .lmp replaces a bound lump";
	}
	if ( externalLumps[LUMP_CUBEMAPS] )
		return "an external .lmp replaces the cubemap samples";

	ShadowMapBspLumpInfo original[HEADER_LUMPS];
	uint32 offset, bytes, version, flags;
	bool compressed;
	if ( !ShadowMap_ReadBspDirectory( MapFile::ReadAt, &map, original, offset, bytes, version, compressed, flags ) )
		return "unreadable BSP lump directory";
	if ( ( original[LUMP_FACES].filelen != 0 ) != ( directory.Find( LUMP_FACES ) != NULL ) )
		return "LDR faces bound differently from the BSP";
	DiskFile file;
	if ( !file.Open( s.path ) || !SameFile( file.info, s.file ) )
		return "sidecar changed while loading";

	CUtlVector<uint8> originals[kMaxLumps], replacements[kMaxLumps];
	for ( uint32 i = 0; i < directory.count; ++i )
	{
		const Lump &r = directory.lumps[i];
		const ShadowMapBspLumpInfo &lump = original[r.id];
		if ( lump.version != r.version || lump.filelen != r.originalBytes || !map.Lump( lump, originals[i] ) ||
			ShadowMap_CRC32( originals[i].Base(), r.originalBytes ) != r.originalCRC32 )
			return "a bound lump differs from the BSP's";
		replacements[i].SetCount( int( r.bytes ) );
		if ( !DiskFile::ReadAt( &file, s.overrideOffsets[i], r.bytes, replacements[i].Base() ) ||
			ShadowMap_CRC32( replacements[i].Base(), r.bytes ) != r.crc32 )
			return "corrupt replacement lump";
	}
	const Lump &ti = *directory.Find( LUMP_TEXINFO ), &td = *directory.Find( LUMP_TEXDATA );
	const Lump &st = *directory.Find( LUMP_TEXDATA_STRING_TABLE ), &sd = *directory.Find( LUMP_TEXDATA_STRING_DATA );
	if ( ti.originalBytes % sizeof( texinfo_t ) || ti.bytes % sizeof( texinfo_t ) || ti.bytes == ti.originalBytes ||
		td.originalBytes % sizeof( dtexdata_t ) || td.bytes % sizeof( dtexdata_t ) || td.bytes == td.originalBytes ||
		st.originalBytes % sizeof( int ) || st.bytes % sizeof( int ) || sd.bytes == sd.originalBytes ||
		( td.bytes - td.originalBytes ) / sizeof( dtexdata_t ) != ( st.bytes - st.originalBytes ) / sizeof( int ) )
		return "malformed texture lumps";
	for ( const Lump *r : { &ti, &td, &st, &sd } )
	{
		const int i = int( r - directory.lumps );
		if ( memcmp( originals[i].Base(), replacements[i].Base(), r->originalBytes ) )
			return "texture lumps do not extend the BSP's";
	}

	CUtlVector<uint8> modelLump, sampleLump;
	if ( !map.Lump( original[LUMP_MODELS], modelLump ) || !map.Lump( original[LUMP_CUBEMAPS], sampleLump ) ||
		modelLump.Count() < int( sizeof( dmodel_t ) ) || modelLump.Count() % sizeof( dmodel_t ) ||
		!sampleLump.Count() || sampleLump.Count() % sizeof( dcubemapsample_t ) )
		return "unreadable world model or cubemap samples";
	const dmodel_t *world = reinterpret_cast<const dmodel_t *>( modelLump.Base() );
	const dcubemapsample_t *samples = reinterpret_cast<const dcubemapsample_t *>( sampleLump.Base() );
	const int sampleCount = sampleLump.Count() / int( sizeof( dcubemapsample_t ) );
	if ( world->firstface < 0 || world->numfaces <= 0 )
		return "empty world model";

	const int originalInfo = int( ti.originalBytes / sizeof( texinfo_t ) ), infoCount = int( ti.bytes / sizeof( texinfo_t ) );
	const int originalData = int( td.originalBytes / sizeof( dtexdata_t ) ), dataCount = int( td.bytes / sizeof( dtexdata_t ) );
	const int originalStrings = int( st.originalBytes / sizeof( int ) );
	const texinfo_t *info = reinterpret_cast<const texinfo_t *>( replacements[&ti - directory.lumps].Base() );
	const dtexdata_t *texdata = reinterpret_cast<const dtexdata_t *>( replacements[&td - directory.lumps].Base() );
	const int *names = reinterpret_cast<const int *>( replacements[&st - directory.lumps].Base() );
	const uint8 *strings = replacements[&sd - directory.lumps].Base();
	CUtlVector<uint8> usedInfo;
	usedInfo.SetCount( infoCount - originalInfo );
	memset( usedInfo.Base(), 0, usedInfo.Count() );
	CUtlVector<int> cloneSource;
	cloneSource.SetCount( dataCount - originalData );
	for ( int i = 0; i < cloneSource.Count(); ++i )
		cloneSource[i] = -1;
	const int skipped = SURF_SKY | SURF_SKY2D | SURF_WARP | SURF_TRANS | SURF_NODRAW | SURF_HINT | SURF_SKIP |
		SURF_TRIGGER | SURF_HITBOX;
	for ( uint32 id : { uint32( LUMP_FACES ), uint32( LUMP_FACES_HDR ) } )
	{
		const Lump *r = directory.Find( id );
		if ( !r )
			continue;
		const int count = int( r->bytes / sizeof( dface_t ) );
		if ( r->bytes % sizeof( dface_t ) || !Range( world->firstface, world->numfaces, count ) )
			return "bound faces do not cover the world model";
		const int i = int( r - directory.lumps );
		const dface_t *old = reinterpret_cast<const dface_t *>( originals[i].Base() );
		const dface_t *next = reinterpret_cast<const dface_t *>( replacements[i].Base() );
		for ( int f = 0; f < count; ++f )
		{
			const int a = old[f].texinfo, b = next[f].texinfo;
			if ( a == b )
			{
				if ( memcmp( old + f, next + f, sizeof( dface_t ) ) )
					return "a bound face changed more than its texinfo";
				continue;
			}
			if ( f < world->firstface || f >= world->firstface + world->numfaces || a < 0 || a >= originalInfo ||
				b < originalInfo || b >= infoCount || ( info[a].flags & skipped ) ||
				!SameExcept( old[f], next[f], offsetof( dface_t, texinfo ), sizeof( old[f].texinfo ) ) ||
				!SameExcept( info[a], info[b], offsetof( texinfo_t, texdata ), sizeof( info[a].texdata ) ) )
				return "a bound face is not a world face on a clone of its texinfo";
			const int oldData = info[a].texdata, newData = info[b].texdata;
			if ( oldData < 0 || oldData >= originalData || newData < originalData || newData >= dataCount )
				return "a texinfo clone does not point at a texdata clone";
			int &base = cloneSource[newData - originalData];
			if ( base != -1 && base != oldData )
				return "a texdata clone has two originals";
			base = oldData;
			usedInfo[b - originalInfo] = 1;
		}
	}
	for ( int i = 0; i < usedInfo.Count(); ++i )
	{
		if ( !usedInfo[i] )
			return "an unused texinfo clone";
	}

	char mapBase[MAX_PATH], generated[MAX_PATH];
	V_StripExtension( strrchr( s.map, '/' ) + 1, mapBase, sizeof( mapBase ) );
	const int prefixBytes = V_snprintf( generated, sizeof( generated ), "maps/%s/%s", mapBase, kPatchPrefix );
	if ( prefixBytes <= 0 || prefixBytes >= int( sizeof( generated ) ) )
		return "map name too long";
	// A generated name must not shadow an original texdata's material.
	for ( int i = 0; i < originalData; ++i )
	{
		const int nName = texdata[i].nameStringTableID;
		if ( nName < 0 || nName >= originalStrings )
			return "an original texdata names no string";
		const char *pMaterial = MaterialName( strings, sd.originalBytes, names[nName] );
		char canonical[MAX_PATH];
		if ( pMaterial && Normalize( pMaterial, strlen( pMaterial ), canonical ) &&
			!strncmp( canonical, generated, prefixBytes ) )
			return "an original material shadows a generated one";
	}
	uint32 cursor = sd.originalBytes;
	for ( int i = originalData; i < dataCount; ++i )
	{
		const int base = cloneSource[i - originalData];
		const int stringIndex = originalStrings + i - originalData;
		if ( base < 0 || texdata[i].nameStringTableID != stringIndex || uint32( names[stringIndex] ) != cursor ||
			!SameExcept( texdata[i], texdata[base], offsetof( dtexdata_t, nameStringTableID ),
				sizeof( texdata[i].nameStringTableID ) ) )
			return "a texdata clone differs from its original";
		const int oldName = texdata[base].nameStringTableID;
		if ( oldName < 0 || oldName >= originalStrings )
			return "an original texdata names no string";
		const char *oldMaterial = MaterialName( strings, sd.originalBytes, names[oldName] );
		const char *name = MaterialName( strings, sd.bytes, int( cursor ) );
		if ( !oldMaterial || !name || strncmp( name, generated, prefixBytes ) )
			return "a texdata clone is not a generated cubemap material";
		const char *suffix = name + prefixBytes;
		int oldIndex, sample;
		if ( !Index( suffix, originalData, oldIndex ) || oldIndex != base || *suffix++ != '_' ||
			!Index( suffix, sampleCount, sample ) || *suffix ||
			!ReadPatch( s, file, name, oldMaterial, mapBase, samples[sample], patches ) )
			return "a generated cubemap material is not the baker's patch";
		cursor += uint32( strlen( name ) ) + 1;
	}
	if ( cursor != sd.bytes )
		return "trailing material names";
	std::sort( patches.Base(), patches.Base() + patches.Count(),
		[]( const Patch &a, const Patch &b ) { return strcmp( a.path.Get(), b.path.Get() ) < 0; } );
	for ( int i = 1; i < patches.Count(); ++i )
	{
		if ( patches[i - 1].path == patches[i].path )
			return "duplicate generated cubemap material";
	}
	for ( uint32 i = 0; i < directory.count; ++i )
	{
		const Lump &r = directory.lumps[i];
		const BoundLump lump = { int( r.id ), int( r.version ), int( s.overrideOffsets[i] ), int( r.bytes ) };
		bound.AddToTail( lump );
	}
	return NULL;
}

//-----------------------------------------------------------------------------
// Serving the loaded world's sidecar to the material system
//-----------------------------------------------------------------------------
class CMapFiles final : public IMaterialMapFileSource
{
public:
	bool ReadMapFile( const char *path, CUtlBuffer &buffer ) override
	{
		char name[MAX_PATH];
		if ( !path || !Normalize( path, strlen( path ), name ) || strncmp( name, "materials/maps/", 15 ) )
			return false;
		const char *extension = V_GetFileExtension( name );
		if ( extension && !strcmp( extension, "vmt" ) )
		{
			AUTO_LOCK( m_Lock );
			int lo = 0, hi = m_Patches.Count();
			while ( lo < hi )
			{
				const int mid = lo + ( hi - lo ) / 2;
				const int order = strcmp( m_Patches[mid].path.Get(), name );
				if ( !order )
				{
					buffer.Put( m_Patches[mid].text.Get(), m_Patches[mid].text.Length() );
					return true;
				}
				if ( order < 0 )
					lo = mid + 1;
				else
					hi = mid;
			}
			return false;
		}
		if ( !extension || strcmp( extension, "vtf" ) )
			return false;
		MemberRead member;
		{
			AUTO_LOCK( m_Lock );
			if ( !m_Sidecar.valid || !TextureName( m_Sidecar.map, name ) || !LocateMember( m_Sidecar, name, member ) )
				return false;
		}
		if ( !ReadMember( member, buffer ) )
		{
			Warning( "Cubemap sidecar: %s is unreadable in %s; using the map's own\n", name, member.path );
			return false;
		}
		DevMsg( 2, "Cubemap sidecar: %s from %s\n", name, member.path );
		return true;
	}

	CThreadFastMutex m_Lock; // guards the two below: the main thread swaps them, material loading threads read them
	Sidecar m_Sidecar;
	CUtlVector<Patch> m_Patches; // the loaded world's validated binding, sorted by path
};

CMapFiles s_MapFiles;

// Only textures supplied by either generation can have changed; reload even a previously failed cached texture.
void ReloadCubemapTextures( const Sidecar &source, const Sidecar *newer = nullptr )
{
	if ( !source.valid )
		return;
	for ( const Entry &entry : source.entries )
	{
		const char *path = entry.name.Get();
		if ( !TextureName( source.map, path ) || ( newer && newer->valid && newer->Find( path ) >= 0 ) )
			continue;
		char name[MAX_PATH];
		V_StripExtension( path + 10, name, sizeof( name ) ); // materials/<name>.vtf
		if ( g_pMaterialSystem->IsTextureLoaded( name ) )
			g_pMaterialSystem->FindTexture( name, TEXTURE_GROUP_CUBE_MAP, false )->Download();
	}
}

bool SamePatches( const CUtlVector<Patch> &a, const CUtlVector<Patch> &b )
{
	if ( a.Count() != b.Count() )
		return false;
	for ( int i = 0; i < a.Count(); ++i )
	{
		if ( a[i].path != b[i].path || a[i].text != b[i].text )
			return false;
	}
	return true;
}

struct PackState
{
	Sidecar sidecar;
	CUtlVector<Member> members;
	bool hdr = false, failed = false;
};
PackState s_Pack; // buildcubemaps, main thread

// The world just rebuilt is served from the replacement right away; its binding stays the one it loaded with.
void Refresh( const char *map )
{
	Sidecar next;
	{
		AUTO_LOCK( s_MapFiles.m_Lock );
		if ( !s_MapFiles.m_Sidecar.valid || s_MapFiles.m_Sidecar.preview || strcmp( s_MapFiles.m_Sidecar.map, map ) )
			return;
	}
	LoadByName( map, next );
	AUTO_LOCK( s_MapFiles.m_Lock );
	s_MapFiles.m_Sidecar.Swap( next );
}
} // namespace

bool BeginPack( const char *pMapPath, bool bHDR )
{
	s_Pack.members.Purge();
	s_Pack.hdr = bHDR;
	s_Pack.failed = false;
	if ( LoadByName( pMapPath, s_Pack.sidecar ) )
		return true;
	Warning( "buildcubemaps: %s has no valid .light sidecar to hold its cubemaps; the BSP is never written\n", pMapPath );
	return false;
}

void RejectPack( const char *pReason, const char *pName )
{
	if ( !s_Pack.failed )
		Warning( "buildcubemaps: %s (%s); the sidecar is not changed for this bounce\n", pReason, pName );
	s_Pack.failed = true;
}

static Member *BeginMember( const char *pName, const void *pData, int nBytes )
{
	char name[MAX_PATH];
	if ( s_Pack.failed )
		return NULL;
	if ( !s_Pack.sidecar.valid || !Normalize( pName, strlen( pName ), name ) || !TextureName( s_Pack.sidecar.map, name ) ||
		nBytes < 16 || memcmp( pData, "VTF\0", 4 ) )
	{
		RejectPack( "invalid VTF pack input", pName );
		return NULL;
	}
	for ( const Member &member : s_Pack.members )
	{
		if ( member.name == name )
		{
			RejectPack( "duplicate VTF pack input", pName );
			return NULL;
		}
	}
	Member &member = s_Pack.members[s_Pack.members.AddToTail()];
	member.name = name;
	return &member;
}

void PackFile( const char *pName, const char *pFullPath )
{
	if ( s_Pack.failed )
		return;
	const size_t length = strlen( pName );
	if ( ( length >= 8 && !V_stricmp( pName + length - 8, ".hdr.vtf" ) ) != s_Pack.hdr )
	{
		RejectPack( "unexpected VTEX output name", pName );
		return;
	}
	CUtlBuffer vtf;
	if ( !g_pFileSystem->ReadFile( pFullPath, NULL, vtf ) )
	{
		RejectPack( "cannot read VTEX output", pFullPath );
		return;
	}
	if ( Member *member = BeginMember( pName, vtf.Base(), vtf.TellMaxPut() ) )
		member->data.CopyArray( static_cast<const uint8 *>( vtf.Base() ), vtf.TellMaxPut() );
}

void PackBuffer( const char *pName, const void *pData, int nBytes )
{
	if ( Member *member = BeginMember( pName, pData, nBytes ) )
		member->data.CopyArray( static_cast<const uint8 *>( pData ), nBytes );
}

bool WritePack()
{
	const bool written = !s_Pack.failed && s_Pack.members.Count() && Write( s_Pack.sidecar, s_Pack.members );
	if ( written )
	{
		Msg( "buildcubemaps: wrote %d %s cubemaps to %s (BSP untouched)\n", s_Pack.members.Count(),
			s_Pack.hdr ? "HDR" : "LDR", s_Pack.sidecar.path );
		Refresh( s_Pack.sidecar.map );
		// The material system keeps loaded textures across the map reload buildcubemaps issues: re-read the rebuilt
		// ones now, so the reload shows them.
		for ( const Member &member : s_Pack.members )
		{
			char name[MAX_PATH];
			V_StripExtension( member.name.Get() + 10, name, sizeof( name ) ); // materials/<name>.vtf
			if ( ITexture *texture = g_pMaterialSystem->FindTexture( name, TEXTURE_GROUP_CUBE_MAP, false ) )
			{
				if ( !texture->IsError() )
					texture->Download();
			}
		}
	}
	else if ( !s_Pack.failed )
		Warning( "buildcubemaps: could not replace the cubemaps in %s\n", s_Pack.sidecar.path );
	s_Pack.members.Purge();
	return written;
}

void LoadWorld( const char *pMapPath, FileHandle_t hMap, const bool *externalLumps, CUtlVector<BoundLump> &bound,
	char *pLightPath, int nLightPathBytes )
{
	bound.RemoveAll();
	if ( IMaterialSystemMapFiles *files = static_cast<IMaterialSystemMapFiles *>(
			g_pMaterialSystem->QueryInterface( MATERIALSYSTEM_MAP_FILES_INTERFACE_VERSION ) ) )
		files->SetMapFileSource( &s_MapFiles );

	MapFile map = { hMap, uint32( g_pFileSystem->Size( hMap ) ) };
	Sidecar next;
	CUtlVector<Patch> patches;
	if ( Load( pMapPath, map, next, !sv.IsDedicated() && ( sv.IsLoading() || sv.IsActive() ) ) )
	{
		int cubemaps = 0;
		for ( const Entry &entry : next.entries )
			cubemaps += TextureName( next.map, entry.name.Get() ) ? 1 : 0;
		const char *failure = next.overrides.count ? Bind( next, map, externalLumps, patches, bound ) : NULL;
		if ( failure )
		{
			Warning( "Cubemap sidecar: %s keeps its own cubemap materials: %s\n", pMapPath, failure );
			patches.Purge();
			bound.RemoveAll();
		}
		V_strncpy( pLightPath, next.path, nLightPathBytes );
		Msg( "Cubemap sidecar: %s: %d cubemaps, %d bound cubemap materials from %s\n", pMapPath, cubemaps,
			patches.Count(), next.path );
	}
	bool refresh;
	{
		AUTO_LOCK( s_MapFiles.m_Lock );
		const Sidecar &old = s_MapFiles.m_Sidecar;
		refresh = next.preview || ( old.preview && !strcmp( old.map, next.map ) );
		s_MapFiles.m_Sidecar.Swap( next );
		s_MapFiles.m_Patches.Swap( patches );
	}
	if ( refresh )
	{
		const Sidecar &current = s_MapFiles.m_Sidecar;
		const bool sameMap = !strcmp( next.map, current.map );
		ReloadCubemapTextures( current );
		if ( sameMap )
			ReloadCubemapTextures( next, &current );
		const auto &currentPatches = s_MapFiles.m_Patches;
		if ( sameMap ? !SamePatches( currentPatches, patches ) : currentPatches.Count() != 0 )
		{
			const char *base = V_UnqualifiedFileName( current.map );
			char filter[MAX_PATH];
			V_snprintf( filter, sizeof( filter ), "maps/%.*s/%s",
				V_strlen( base ) - 4, base, cubemap_override::kPatchPrefix );
			g_pMaterialSystem->ReloadMaterials( filter );
		}
	}
}
} // namespace cubemap_sidecar
