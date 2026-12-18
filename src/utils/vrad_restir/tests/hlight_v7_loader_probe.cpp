// Print the fields the DX12 backend loader consumes from a v7 .hlight, its paired v4/v5/v6 .hprobe and the v7 rshd
// manifest. Every validation below is the production call the loader makes, in the loader's order; a rejected
// file prints the validator text and exits 1.
//
// Build from src in an x64 MSVC developer shell (see hlight_v7_loader_test.py):
//   cl /nologo /std:c++17 /EHsc /MT /O2 /fp:precise /DCOMPILER_MSVC /DCOMPILER_MSVC64 /DWIN32 /D_WIN32 /DWIN64
//     /D_WIN64 /DPLATFORM_64BITS /DPROTECTED_THINGS_DISABLE /Ipublic /Ipublic/tier0 /Ipublic/tier1
//     /Iutils/common /Iutils/vrad_restir utils/vrad_restir/tests/hlight_v7_loader_probe.cpp
//     lib/public/x64/tier1.lib lib/public/x64/tier0.lib lib/public/x64/vstdlib.lib lib/public/x64/mathlib.lib
//     /Fehlight_v7_loader_probe.exe
#include "hlight_bsp.h"
#include "hprobe_bsp.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

static bool Load( const char *path, std::vector<uint8> &bytes )
{
	if ( strcmp( path, "-" ) == 0 )
		return true;
	std::ifstream file( path, std::ios::binary );
	if ( !file )
		return false;
	bytes.assign( std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() );
	return true;
}

int main( int argc, char **argv )
{
	if ( argc != 5 )
	{
		std::printf( "usage: probe <hlight> <hprobe|-> <manifest|-> <levelFlags>\n" );
		return 2;
	}
	const uint32 levelFlags = uint32( std::strtoul( argv[4], nullptr, 0 ) );
	std::vector<uint8> bytes;
	if ( !Load( argv[1], bytes ) || bytes.size() < sizeof( hlight::FileHeader ) )
	{
		std::printf( "hlight_error=unreadable\n" );
		return 3;
	}
	char error[512] = {};
	hlight::FileViewV7 file{};
	if ( !hlight::ValidateFile( bytes.data(), uint32( bytes.size() ), file, error, sizeof( error ) ) )
	{
		std::printf( "hlight_error=%s\n", error );
		return 1;
	}
	const hlight::ModeDisk &mode = *file.mode[0].record;
	const hlight::FaceDisk &face = file.mode[0].faces[0];
	const hlight::PageDisk &page = file.mode[0].pages[0];
	const hlight::ModelDisk &model = file.mode[0].models[0];
	uint64 pagePixels = 0;
	for ( uint32 p = 0; p < mode.pageCount; ++p )
		pagePixels += file.mode[0].pages[p].pixelsBytes;
	std::printf( "hlight=1 version=%u density=%u faces=%u models=%u tiles=%u pages=%u pageSide=%u pageFormat=%u "
	             "pixelsOffset=%llu pixelsBytes=%llu allPixelsBytes=%llu faceFlags=%u high=%ux%u modelFlags=%u\n",
	    file.header->version, file.header->density, mode.faceCount, mode.modelCount, mode.tileCount, mode.pageCount,
	    page.width, page.format, static_cast<unsigned long long>( page.pixelsOffset ),
	    static_cast<unsigned long long>( page.pixelsBytes ), static_cast<unsigned long long>( pagePixels ),
	    face.flags, face.highWidth, face.highHeight, model.flags );

	if ( strcmp( argv[2], "-" ) != 0 )
	{
		std::vector<uint8> probe;
		if ( !Load( argv[2], probe ) || probe.size() < sizeof( hprobe::FileHeader ) )
		{
			std::printf( "hprobe_error=unreadable\n" );
			return 3;
		}
		hprobe::FileView grid{};
		hprobe::GridStorage storage;
		if ( !hprobe::ValidateFile( probe.data(), uint32( probe.size() ), grid, error, sizeof( error ), storage ) ||
		    !hprobe::ValidatePair( grid, file, error, sizeof( error ) ) )
		{
			std::printf( "hprobe_error=%s\n", error );
			return 1;
		}
		const hprobe::GridDisk &g = *grid.mode[0].grid;
		std::printf( "hprobe=1 bricks=%u texels=%llu\n", g.brickCount,
		    static_cast<unsigned long long>( hprobe::AtlasTexels( g ) ) );
		const auto &v = grid.mode[0];
		const bool sectors = grid.header->version >= hprobe::kSectorVersion;
		const uint32 *depth = v.freeDistance + 124 * ( sectors ? 4 : 1 );
		std::printf( "first=%u last=%u dc=%u distance=%u band=%d valid=%u\n", v.indirection[0],
		    v.indirection[hprobe::IndirectionCount( g ) - 1], v.dc[124], depth[0], v.bands[496], v.validity[124] );
		if ( sectors )
			std::printf( "sectors=%08x,%08x,%08x\n", depth[0], depth[1], depth[2] );
	}

	if ( strcmp( argv[3], "-" ) != 0 )
	{
		std::vector<uint8> manifest;
		if ( !Load( argv[3], manifest ) || manifest.size() < sizeof( hlight::ManifestDisk ) )
		{
			std::printf( "manifest_error=unreadable\n" );
			return 3;
		}
		hlight::ManifestViewV7 view{};
		if ( !hlight::ValidateManifest( manifest.data(), uint32( manifest.size() ), levelFlags, view, error, sizeof( error ) ) ||
		    !hlight::ValidateManifestAsset( file, view, error, sizeof( error ) ) )
		{
			std::printf( "manifest_error=%s\n", error );
			return 1;
		}
		const hlight::ManifestModeViewV7 &m = view.mode[SHADOWMAP_MODE_HDR];
		std::printf( "manifest=1 lights=%u sun=%d removed=%u preview=%u\n", m.lightCount, m.sunLightIndex,
		    m.removedWorldlightCount, view.header->reserved & hlight::kManifestPreview );
	}
	return 0;
}
