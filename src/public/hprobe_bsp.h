//========= Copyright Valve Corporation, All rights reserved. ============//
// Adaptive baked SH-L2 diffuse irradiance probes, paired to exactly one .hlight asset. The grid is a separate
// pak member (maps/<name>.hprobe); the .hlight format and the native leaf ambient lumps are not touched.
#ifndef HPROBE_BSP_H
#define HPROBE_BSP_H
#ifdef _WIN32
#pragma once
#endif

#include "hlight_bsp.h"
#include <math.h>
#include <string.h>
#include <vector>
#include "tier1/utlvector.h"

namespace hprobe
{
static const uint32 kMagic = 0x42525048u; // HPRB, little endian
// One HDR mode, tight atlas packing with six-axis free distances. v4 keeps the v3 byte layout and pairs with a v7
// .hlight: the probes additionally hold the direct light of every baked point and spot light and the beyond-window
// remainder of every runtime light (ShadowMap_RuntimeWindow).
// v5 stores aligned leaves and a shared dictionary. v4's flat grid is read directly as level zero.
// v6 replaces the six axial ray lengths with conservative depths over 24 directional sectors.
static const uint32 kVersion = 6;
static const uint32 kSectorVersion = 6;
static const uint32 kUniformVersion = 4;
static const uint32 kEndian = 0x01020304u;
static const uint32 kBrickCells = 4;
static const uint32 kBrickProbes = 5; // cells + 1: edge probes are duplicated so trilinear never crosses a brick
static const uint32 kBands = 6; // RGBA8_SNORM textures: two per color channel, bands k = 1..4 and 5..8
static const uint32 kMaxBricksPerAxis = 1024;
static const uint32 kMaxAtlasBricksPerAxis = 256; // atlas side <= 1280 <= the D3D12 3D texture limit
static const uint32 kMaxBricks = 1u << 20;
static const uint32 kMinSpacing = 8;
static const uint32 kMaxSpacing = 512;
static const uint32 kMaxReach = 65536;
// No size budget lives in the format: the baker enforces -restir_ambientgrid_budget, the runtime degrades to the
// engine ambient cube when the grid cannot be made resident. A whole asset is still one signed pak member.
static const uint32 kR11G11B10Float = 26; // DXGI_FORMAT_R11G11B10_FLOAT
static const uint32 kRGBA8Snorm = 31; // DXGI_FORMAT_R8G8B8A8_SNORM
static const uint32 kR8Unorm = 61; // DXGI_FORMAT_R8_UNORM
static const uint32 kR32Uint = 42; // DXGI_FORMAT_R32_UINT
static const uint32 kR32G32B32A32Uint = 3; // DXGI_FORMAT_R32G32B32A32_UINT
static const uint8 kValid = 255;
static const uint32 kBytesPerProbe = 33; // v4/v5: 4 DC + 6*4 bands + 1 validity + 4 axial free distances
// Canonical file order: header, modes, then per mode its grid section. Each section starts at the next
// 16-byte boundary with zero padding. Modes are unique and ordered by (faceLump, lightingLump).
// Real SH basis, k = 0..8: Y0=0.282095, Y1=0.488603 y, Y2=0.488603 z, Y3=0.488603 x, Y4=1.092548 xy,
// Y5=1.092548 yz, Y6=0.315392 (3z^2-1), Y7=1.092548 xz, Y8=0.546274 (x^2-y^2).
// DC = e_0*Y0 per channel; band s_k = clamp(e_k/max(DC,1e-6)*0.25,-1,1); E(n) = DC*(1+4*sum(s_k*Y_k(n))),
// in the engine's linear cube units. DC and bands are premultiplied by validity, so hardware
// filtering across valid/invalid neighbours renormalises by the filtered validity.
#pragma pack(push, 4)
struct FileHeader
{
    uint32 magic, version, headerBytes, endian;
    uint64 fileBytes;
    uint32 hlightCRC32, modeCount; // hlightCRC32 == hlight::FileHeader::crc32 of the paired asset
    uint64 modesOffset;
    uint32 crc32, reserved[5]; // CRC of the complete file with crc32 treated as zero
};
struct ModeDisk
{
    uint32 faceLump, lightingLump, facesCRC32, lightingCRC32; // identity of the paired hlight mode
    uint64 lightingBytes;
    uint64 gridOffset;
    uint32 brickCount;
    uint32 reserved[7];
};
struct GridDisk // first record of the grid section
{
    float origin[3]; // world position of probe (0,0,0) = min corner of indirection brick (0,0,0)
    float spacing; // integer-valued, kMinSpacing..kMaxSpacing
    uint32 brickDims[3]; // indirection extent in bricks
    uint32 brickCount; // allocated bricks == ModeDisk::brickCount
    uint32 atlasBricks[3]; // see AtlasBricks
    uint32 reach; // 0 = unlimited
    uint32 dcFormat, bandFormat, validityFormat, freeDistanceFormat;
};

// v5/v6 grid section: GridDisk, brickCount leaves, then probe records in first-reference order.
// Every leaf covers 2^level aligned indirection cells per axis. Indices run X fastest, missing = invalid.
struct LeafDisk
{
	uint32 address; // x | y << 10 | z << 20 | level << 30
	uint32 probe[125];
};

template <int Words>
struct ProbeRecord
{
	uint32 dc;
	int8 bands[6][4];
	// v6: word = dominant axis, nibble = octant (negative X,Y,Z in bits 0,1,2).
	// L-infinity clearance / spacing, rounded down to fifteenths. 15 denotes an open sector.
	uint32 freeDistance[Words];
};
using ProbeDisk = ProbeRecord<3>;
#pragma pack(pop)
COMPILE_TIME_ASSERT( sizeof( LeafDisk ) == 504 );
COMPILE_TIME_ASSERT( sizeof( ProbeRecord<1> ) == 32 );
COMPILE_TIME_ASSERT( sizeof( ProbeDisk ) == 40 );

inline uint32 BrickLevel( uint32 entry )
{
	return entry >> 20;
}

inline uint32 BrickSlot( uint32 entry )
{
	return entry & ( kMaxBricks - 1 );
}

inline uint32 BrickEntry( uint32 slot, uint32 level )
{
	return slot | ( level << 20 );
}

inline uint64 PackedBytes( uint32 leaves, uint32 probes )
{
	return sizeof( GridDisk ) + uint64( leaves ) * sizeof( LeafDisk ) + uint64( probes ) * sizeof( ProbeDisk );
}

// Owns the expanded textures of dictionary grids. FileView is still a cheap borrowed view.
struct GridStorage
{
	CUtlVector<uint32> indirection, dc, freeDistance;
	CUtlVector<int8> bands;
	CUtlVector<uint8> validity;
};

COMPILE_TIME_ASSERT(sizeof(FileHeader) == 64);
COMPILE_TIME_ASSERT(sizeof(ModeDisk) == 64);
COMPILE_TIME_ASSERT(sizeof(GridDisk) == 64);
COMPILE_TIME_ASSERT(offsetof(FileHeader, crc32) == offsetof(hlight::FileHeader, crc32));

// v4 grid section: GridDisk; uint32 indirection[bx*by*bz] (x fastest; hlight::kMissing or a slot < brickCount, every
// slot referenced once); uint32 dc[texels] (R11G11B10F); int8 bands[6][texels][4]; uint8 validity[texels];
// uint32 freeDistance[texels] (R32_UINT, six conservative 4-bit free-distance nibbles, +x,-x,+y,-y,+z,-z).
// Texels are atlas probes, x fastest. Slot s occupies [a*5, a*5+5) per axis with
// a = (s % abx, (s / abx) % aby, s / (abx*aby)); texels of unallocated slots are zero.
struct ModeView
{
    const ModeDisk *record;
    const GridDisk *grid;
    const uint32 *indirection, *dc, *freeDistance;
    const int8 *bands;
    const uint8 *validity;
};
struct FileView
{
    const FileHeader *header;
    ModeView mode[4];
};
 

inline uint64 IndirectionCount(const GridDisk &g)
{
    return uint64(g.brickDims[0]) * g.brickDims[1] * g.brickDims[2];
}
// n <= 65536: x = min(n, 256), y = ceil(n/x), z = 1. n > 65536: x = 256, z = ceil(n/65536), y = ceil(n/(256*z)),
// so the atlas never pays for a whole unused 256x256 layer. n >= 1.
inline void AtlasBricks(uint32 brickCount, uint32 out[3])
{
    const uint32 layer = kMaxAtlasBricksPerAxis * kMaxAtlasBricksPerAxis;
    if (brickCount <= layer)
    {
        out[0] = brickCount < kMaxAtlasBricksPerAxis ? brickCount : kMaxAtlasBricksPerAxis;
        out[1] = (brickCount + out[0] - 1) / out[0];
        out[2] = 1;
        return;
    }
    out[0] = kMaxAtlasBricksPerAxis;
    out[2] = (brickCount + layer - 1) / layer;
    out[1] = (brickCount + kMaxAtlasBricksPerAxis * out[2] - 1) / (kMaxAtlasBricksPerAxis * out[2]);
}
inline uint64 AtlasTexels(const GridDisk &g)
{
    return uint64(g.atlasBricks[0]) * g.atlasBricks[1] * g.atlasBricks[2] * (kBrickProbes * kBrickProbes * kBrickProbes);
}
inline uint64 GridBytes(const GridDisk &g)
{
	const uint32 stride = g.freeDistanceFormat == kR32G32B32A32Uint ? kBytesPerProbe + 12 : kBytesPerProbe;
	return sizeof( GridDisk ) + 4 * IndirectionCount( g ) + AtlasTexels( g ) * stride;
}

// A shallow 5-texel atlas wastes entire D3D12 tile layers. Prefer 32-brick rows and full XY tiles.
inline void PackedAtlas( uint32 count, uint32 out[3] )
{
	if ( count < 1024 )
	{
		AtlasBricks( count, out );
		return;
	}
	out[0] = count > 262144 ? 128 : 32;
	out[1] = 32;
	const uint32 layer = out[0] * out[1];
	out[2] = ( count + layer - 1 ) / layer;
}
// Index into the atlas arrays of local probe (lx,ly,lz) in 0..4 of an allocated slot.
inline uint32 TexelIndex(const GridDisk &g, uint32 slot, uint32 lx, uint32 ly, uint32 lz)
{
    const uint32 abx = g.atlasBricks[0], aby = g.atlasBricks[1];
    const uint32 width = abx * kBrickProbes, height = aby * kBrickProbes;
    const uint32 x = (slot % abx) * kBrickProbes + lx, y = ((slot / abx) % aby) * kBrickProbes + ly,
        z = (slot / (abx * aby)) * kBrickProbes + lz;
    return x + width * (y + height * z);
}
// R11G11B10_FLOAT has no NaN/Inf: the three exponent fields must not be all ones.
inline bool FinitePackedDC(uint32 packed)
{
    return ((packed >> 6) & 31) != 31 && ((packed >> 17) & 31) != 31 && ((packed >> 27) & 31) != 31;
}

inline bool ValidationError(char *error, int bytes, const char *reason)
{
    if (error && bytes > 0) V_snprintf(error, bytes, "Hprobe: %s", reason);
    return false;
}
inline uint32 FileCRC32(const void *bytes, uint32 count)
{
    return hlight::FileCRC32(bytes, count);
}

template <int Words>
inline bool ExpandGrid( const uint8 *base, uint32 count, uint64 &cursor, const ModeDisk &m, ModeView &v,
    GridStorage &storage, char *error, int errorBytes )
{
	const GridDisk &g = *v.grid;
	using Record = ProbeRecord<Words>;
	// D3D12 has no 96-bit 3D texture format. Only the expanded v6 atlas needs a padding word.
	constexpr int stride = Words == 3 ? 4 : 1;
	const uint64 bytes = count - m.gridOffset;
	const uint64 fixed = PackedBytes( g.brickCount, 0 );
	if ( bytes < fixed || ( bytes - fixed ) % sizeof( Record ) || GridBytes( g ) > ( uint64( 2047 ) << 20 ) ||
	    !hlight::Section( base, count, cursor, m.gridOffset, bytes ) )
		return ValidationError( error, errorBytes, "invalid packed grid size" );
	const uint32 unique = uint32( ( bytes - fixed ) / sizeof( Record ) );
	const auto *leaves = reinterpret_cast<const LeafDisk *>( &g + 1 );
	const auto *probes = reinterpret_cast<const Record *>( leaves + g.brickCount );
	uint32 next = 0;
	for ( uint32 i = 0; i < g.brickCount; ++i )
	{
		const uint32 address = leaves[i].address, side = 1u << ( address >> 30 );
		if ( g.spacing * side > kMaxSpacing )
			return ValidationError( error, errorBytes, "invalid leaf spacing" );
		for ( uint32 a = 0; a < 3; ++a )
		{
			const uint32 lo = ( address >> ( 10 * a ) ) & 1023u;
			if ( ( lo & ( side - 1 ) ) || lo + side > g.brickDims[a] )
				return ValidationError( error, errorBytes, "unaligned or out-of-range leaf" );
		}
		for ( uint32 index : leaves[i].probe )
		{
			if ( index == hlight::kMissing || index < next )
				continue;
			if ( index != next || index >= unique )
				return ValidationError( error, errorBytes, "invalid probe reference" );
			const Record &p = probes[next++];
			if ( !FinitePackedDC( p.dc ) || ( Words == 1 && p.freeDistance[0] >= ( 1u << 24 ) ) ||
			    memchr( p.bands, 128, sizeof( p.bands ) ) )
				return ValidationError( error, errorBytes, "invalid probe texel" );
		}
	}
	if ( next != unique || !unique )
		return ValidationError( error, errorBytes, "empty or unreferenced probe dictionary" );
	storage.indirection.SetCount( int( IndirectionCount( g ) ) );
	storage.indirection.FillWithValue( hlight::kMissing );
	for ( uint32 slot = 0; slot < g.brickCount; ++slot )
	{
		const uint32 a = leaves[slot].address, side = 1u << ( a >> 30 );
		const uint32 nx = g.brickDims[0], ny = g.brickDims[1];
		const uint32 start = ( a & 1023 ) + nx * ( ( ( a >> 10 ) & 1023 ) + ny * ( ( a >> 20 ) & 1023 ) );
		for ( uint32 z = 0; z < side; ++z )
			for ( uint32 y = 0; y < side; ++y )
				for ( uint32 x = 0; x < side; ++x )
				{
					uint32 &entry = storage.indirection[start + x + nx * ( y + ny * z )];
					if ( entry != hlight::kMissing )
						return ValidationError( error, errorBytes, "overlapping probe leaves" );
					entry = BrickEntry( slot, a >> 30 );
				}
	}
	const int texels = int( AtlasTexels( g ) );
	storage.dc.SetCount( texels );
	storage.freeDistance.SetCount( texels * stride );
	storage.validity.SetCount( texels );
	storage.bands.SetCount( texels * kBands * 4 );
	storage.dc.FillWithValue( 0 );
	storage.freeDistance.FillWithValue( 0 );
	storage.validity.FillWithValue( 0 );
	storage.bands.FillWithValue( 0 );
	for ( uint32 slot = 0; slot < g.brickCount; ++slot )
		for ( uint32 j = 0; j < 125; ++j )
		{
			const uint32 index = leaves[slot].probe[j];
			if ( index == hlight::kMissing )
				continue;
			const Record &p = probes[index];
			const uint32 t = TexelIndex( g, slot, j % 5, j / 5 % 5, j / 25 );
			storage.validity[t] = kValid;
			storage.dc[t] = p.dc;
			memcpy( storage.freeDistance.Base() + t * stride, p.freeDistance, sizeof( p.freeDistance ) );
			for ( uint32 b = 0; b < kBands; ++b )
				memcpy( storage.bands.Base() + ( b * texels + t ) * 4, p.bands[b], 4 );
		}
	v.indirection = storage.indirection.Base();
	v.dc = storage.dc.Base();
	v.freeDistance = storage.freeDistance.Base();
	v.bands = storage.bands.Base();
	v.validity = storage.validity.Base();
	return true;
}

inline bool ValidateGrid( const uint8 *base, uint32 count, uint64 &cursor, const ModeDisk &m, ModeView &v,
	char *error, int errorBytes, uint32 version, GridStorage &storage )
{
    const uint64 at = (cursor + 15) & ~uint64(15);
    if (m.gridOffset != at || at + sizeof(GridDisk) > count)
        return ValidationError(error, errorBytes, "noncanonical grid section");
    const GridDisk &g = *reinterpret_cast<const GridDisk *>(base + at);
    uint32 atlas[3] = {};
	if ( g.brickCount && g.brickCount <= kMaxBricks )
	{
		if ( version != kUniformVersion )
			PackedAtlas( g.brickCount, atlas );
		else
			AtlasBricks( g.brickCount, atlas );
	}
	if (!ShadowMap_IsFiniteFloat(g.origin[0]) || !ShadowMap_IsFiniteFloat(g.origin[1]) || !ShadowMap_IsFiniteFloat(g.origin[2]) ||
        !ShadowMap_IsFiniteFloat(g.spacing) || g.spacing != floorf(g.spacing) ||
        g.spacing < float(kMinSpacing) || g.spacing > float(kMaxSpacing) ||
        !g.brickDims[0] || g.brickDims[0] > kMaxBricksPerAxis || !g.brickDims[1] || g.brickDims[1] > kMaxBricksPerAxis ||
        !g.brickDims[2] || g.brickDims[2] > kMaxBricksPerAxis || IndirectionCount(g) > (1u << 30) ||
        !g.brickCount || g.brickCount > kMaxBricks || g.brickCount != m.brickCount || g.brickCount > IndirectionCount(g) ||
        memcmp(g.atlasBricks, atlas, sizeof(atlas)) || g.reach > kMaxReach ||
        g.dcFormat != kR11G11B10Float || g.bandFormat != kRGBA8Snorm || g.validityFormat != kR8Unorm ||
	    g.freeDistanceFormat != ( version >= kSectorVersion ? kR32G32B32A32Uint : kR32Uint ) )
        return ValidationError(error, errorBytes, "invalid grid record");
	v.grid = &g;
	if ( version >= kSectorVersion )
		return ExpandGrid<3>( base, count, cursor, m, v, storage, error, errorBytes );
	if ( version != kUniformVersion )
		return ExpandGrid<1>( base, count, cursor, m, v, storage, error, errorBytes );
	if (!hlight::Section(base, count, cursor, m.gridOffset, GridBytes(g)))
        return ValidationError(error, errorBytes, "grid section range");
    const uint64 cells = IndirectionCount(g), texels = AtlasTexels(g);
    v.indirection = reinterpret_cast<const uint32 *>(base + at + sizeof(GridDisk));
    v.dc = v.indirection + cells;
    v.bands = reinterpret_cast<const int8 *>(v.dc + texels);
    v.validity = reinterpret_cast<const uint8 *>(v.bands) + texels * kBands * 4;
    v.freeDistance = reinterpret_cast<const uint32 *>(v.validity + texels);
    std::vector<uint32> referenced(kMaxBricks / 32, 0u);
    uint32 slots = 0;
    for (uint64 i = 0; i < cells; ++i)
    {
        const uint32 slot = v.indirection[i];
        if (slot == hlight::kMissing) continue;
        if (slot >= g.brickCount || (referenced[slot >> 5] & (1u << (slot & 31))))
            return ValidationError(error, errorBytes, "indirection slot out of range or referenced twice");
        referenced[slot >> 5] |= 1u << (slot & 31); ++slots;
    }
    if (slots != g.brickCount) return ValidationError(error, errorBytes, "unreferenced brick slot");
    const uint32 abx = atlas[0], aby = atlas[1], width = abx * kBrickProbes, height = aby * kBrickProbes;
    const uint32 depth = atlas[2] * kBrickProbes;
    uint32 t = 0;
    for (uint32 z = 0; z < depth; ++z)
        for (uint32 y = 0; y < height; ++y)
            for (uint32 x = 0; x < width; ++x, ++t)
            {
                const uint64 slot = uint64(x / kBrickProbes) + uint64(y / kBrickProbes) * abx + uint64(z / kBrickProbes) * abx * aby;
                bool bandsZero = true, bandsRepresentable = true;
                for (uint32 b = 0; b < kBands; ++b)
                    for (uint32 j = 0; j < 4; ++j)
                    {
                        const int8 band = v.bands[(uint64(b) * texels + t) * 4 + j];
                        bandsZero = bandsZero && !band;
                        bandsRepresentable = bandsRepresentable && band != -128;
                    }
                const bool valid = slot < g.brickCount && v.validity[t] == kValid;
                if (valid ? (!FinitePackedDC(v.dc[t]) || !bandsRepresentable || v.freeDistance[t] >= (1u << 24)) :
                    (v.validity[t] || v.dc[t] || !bandsZero || v.freeDistance[t]))
                    return ValidationError(error, errorBytes, "invalid probe texel");
            }
    return true;
}

// Views borrow the file buffer and expanded storage. Validation is transactional:
// failure clears the view and provides a bounded error.
inline bool ValidateFile( const void *bytes, uint32 count, FileView &out, char *error, int errorBytes,
    GridStorage &storage )
{
    memset(&out, 0, sizeof(out));
    if (error && errorBytes > 0) error[0] = 0;
    if (!bytes || count < sizeof(FileHeader) || count > hlight::kMaxFileBytes || (reinterpret_cast<uintp>(bytes) & 3))
        return ValidationError(error, errorBytes, "invalid file buffer");
    const uint8 *base = static_cast<const uint8 *>(bytes);
    const FileHeader &h = *reinterpret_cast<const FileHeader *>(base);
    if (h.magic != kMagic)
        return ValidationError(error, errorBytes, "header/version/CRC mismatch");
	if ( h.version < kUniformVersion )
		return ValidationError(error, errorBytes, "v3 or older is obsolete; rebake with -restir_shadowmaps");
	if ( h.version > kVersion || h.headerBytes != sizeof( h ) || h.endian != kEndian ||
	    h.fileBytes != count || h.modeCount != 1 || !hlight::ZeroBytes( h.reserved, sizeof( h.reserved ) ) ||
	    h.crc32 != FileCRC32( bytes, count ) )
		return ValidationError(error, errorBytes, "header/version/CRC mismatch");
    FileView candidate; memset(&candidate, 0, sizeof(candidate));
    candidate.header = &h;
    uint64 cursor = sizeof(h);
    if (!hlight::Section(base, count, cursor, h.modesOffset, uint64(h.modeCount) * sizeof(ModeDisk)))
        return ValidationError(error, errorBytes, "noncanonical mode section");
    const ModeDisk *modes = reinterpret_cast<const ModeDisk *>(base + h.modesOffset);
    for (uint32 mi = 0; mi < h.modeCount; ++mi)
    {
        const ModeDisk &m = modes[mi];
        if (!hlight::AssetPair(m.faceLump, m.lightingLump) || m.lightingBytes > hlight::kMaxNativeLightingBytes ||
            !hlight::ZeroBytes(m.reserved, sizeof(m.reserved)))
            return ValidationError(error, errorBytes, "mode identity mismatch");
        ModeView &v = candidate.mode[mi]; v.record = &m;
		if ( !ValidateGrid( base, count, cursor, m, v, error, errorBytes, h.version, storage ) )
			return false;
	}
    if (cursor != count) return ValidationError(error, errorBytes, "trailing bytes");
    out = candidate;
    return true;
}
inline const ModeView *FindMode(const FileView &file, uint32 faceLump, uint32 lightingLump)
{
    if (!file.header) return NULL;
    for (uint32 i = 0; i < file.header->modeCount; ++i)
        if (file.mode[i].record->faceLump == faceLump && file.mode[i].record->lightingLump == lightingLump) return &file.mode[i];
    return NULL;
}

// Both views must have passed their individual validators: a v4/v5/v6 grid with hlight::FileViewV7.
template <class LightmapView>
inline bool ValidatePair(const FileView &probes, const LightmapView &lightmaps, char *error, int errorBytes)
{
    if (!probes.header || !lightmaps.header) return ValidationError(error, errorBytes, "unvalidated probe/lightmap pair");
    bool match = probes.header->hlightCRC32 == lightmaps.header->crc32 && probes.header->modeCount == lightmaps.header->modeCount;
    for (uint32 i = 0; match && i < probes.header->modeCount; ++i)
    {
        const ModeDisk &p = *probes.mode[i].record;
        const auto *l = hlight::FindMode(lightmaps, p.faceLump, p.lightingLump);
        match = l && p.facesCRC32 == l->record->facesCRC32 && p.lightingCRC32 == l->record->lightingCRC32 &&
            p.lightingBytes == l->record->lightingBytes;
    }
    return match || ValidationError(error, errorBytes, "probe asset does not match the lightmap asset");
}
// maps/<name>.hlight -> maps/<name>.hprobe
inline bool ProbeAssetPath(const char *hlightPath, char *out, int bytes)
{
    static const char from[] = ".hlight", to[] = ".hprobe"; // same length
    const int suffix = int(sizeof(from)) - 1;
    const int length = hlightPath ? int(strlen(hlightPath)) : 0;
    if (!out || length <= suffix || length >= bytes || V_stricmp(hlightPath + length - suffix, from)) return false;
    memcpy(out, hlightPath, length - suffix);
    memcpy(out + length - suffix, to, sizeof(to));
    return true;
}
} // namespace hprobe
#endif
