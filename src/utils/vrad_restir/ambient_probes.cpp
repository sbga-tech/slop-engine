//========= Copyright Valve Corporation, All rights reserved. ============//
// Adaptive SH-L2 ambient probe grid for VRAD ReSTIR (public/hprobe_bsp.h). A probe is the same quantity as a leaf
// ambient cube (cosine-convolved radiance in the engine's linear cube units) with a directional basis, so it folds
// in the same sources: the full-source lightmap gather and material emitters (restir_probe_sh.comp) and the
// INAMBIENTCUBE surface worldlights (as ReSTIR_ComputeLeafAmbientLighting).

#include <algorithm>
#include <DirectXPackedVector.h> // before the Source headers: they define min/max macros
#include "ambient_probes.h"
#include "ambient_cube.h"
#include "restir_vulkan.h"
#include "vrad_restir.h"
#include "bsplib.h"
#include "tier1/utlhashtable.h"
#include <float.h>
#include <math.h>

namespace
{
const int PROBE_CHUNK = 65536;			// probes per GPU batch
const int RAY_CHUNK = 1 << 20;			// worldlight visibility rays per GPU batch
const int RING_DIRECTIONS = 128;
const int SELF_CHECK_PROBES = 256;
enum { PROBE_INVALID, PROBE_VALID, PROBE_DILATED };

const float SH_Y0 = 0.282095f;
const float SH_A[3] = { 3.14159265f, 2.09439510f, 0.78539816f };	// clamped-cosine convolution per band l = 0, 1, 2
const Vector s_Axes[6] = { Vector( 1, 0, 0 ), Vector( -1, 0, 0 ), Vector( 0, 1, 0 ), Vector( 0, -1, 0 ), Vector( 0, 0, 1 ), Vector( 0, 0, -1 ) };

struct ProbeSh
{
	float e[9][3];		// irradiance coefficients per basis function k and channel
};

bool Fail( const char *why )
{
	Warning( "Hlight: %s\n", why );
	return false;
}

int ShBand( int k )
{
	return k == 0 ? 0 : ( k < 4 ? 1 : 2 );
}

void ShBasis( const Vector &d, float y[9] )
{
	y[0] = SH_Y0;
	y[1] = 0.488603f * d.y;
	y[2] = 0.488603f * d.z;
	y[3] = 0.488603f * d.x;
	y[4] = 1.092548f * d.x * d.y;
	y[5] = 1.092548f * d.y * d.z;
	y[6] = 0.315392f * ( 3.0f * d.z * d.z - 1.0f );
	y[7] = 1.092548f * d.x * d.z;
	y[8] = 0.546274f * ( d.x * d.x - d.y * d.y );
}

float Irradiance( const ProbeSh &sh, int channel, const float basis[9] )
{
	float sum = 0.0f;
	for ( int k = 0; k < 9; ++k )
		sum += sh.e[k][channel] * basis[k];
	return sum;
}

ReSTIRGpuRay MakeRay( const Vector &origin, const Vector &delta )
{
	ReSTIRGpuRay ray;
	ray.origin[0] = origin.x;
	ray.origin[1] = origin.y;
	ray.origin[2] = origin.z;
	ray.origin[3] = 0.0f;
	ray.direction[0] = delta.x;
	ray.direction[1] = delta.y;
	ray.direction[2] = delta.z;
	ray.direction[3] = 1.0f;
	return ray;
}

// Each level has its own lattice: distance nibbles are conservative only for that spacing.
struct Brick
{
	uint32 x, y, z, level; // aligned origin in finest brick cells

	uint32 Address() const { return x | ( y << 10 ) | ( z << 20 ) | ( level << 30 ); }

	Brick Child( uint32 i ) const
	{
		const uint32 step = 1u << ( level - 1 );
		return { x + ( i & 1 ) * step, y + ( ( i >> 1 ) & 1 ) * step, z + ( i >> 2 ) * step, level - 1 };
	}
};

struct ProbePlan
{
	const ReSTIROptions &options;
	const ReSTIRScene &scene;
	hprobe::GridDisk grid{};
	CUtlVector<Brick> roots;
	CUtlVector<uint8> open;
	uint32 rootLevel = 0;

	ProbePlan( const ReSTIROptions &o, const ReSTIRScene &s ) : options( o ), scene( s ) {}

	uint32 Cell( uint32 x, uint32 y, uint32 z ) const
	{
		return x + grid.brickDims[0] * ( y + grid.brickDims[1] * z );
	}

	bool IntersectsAir( const Brick &brick ) const
	{
		if ( !open.Count() )
			return true;
		const uint32 side = 1u << brick.level;
		for ( uint32 z = 0; z < side; ++z )
			for ( uint32 y = 0; y < side; ++y )
				if ( memchr( open.Base() + Cell( brick.x, brick.y + y, brick.z + z ), 1, side ) )
					return true;
		return false;
	}
};

struct Leaf
{
	Brick brick;
	int probe[125];
	int center[64];
	int firstChild;
	uint8 childCount;
	bool split;
};

struct Candidate
{
	float score;
	int index;

	bool operator<( const Candidate &other ) const
	{
		return score != other.score ? score < other.score : index > other.index;
	}
};
struct ProbeBuild : ProbePlan
{
	CReSTIRVulkanDevice &device;
	CUtlVector<Leaf> nodes;
	CUtlVector<Candidate> heap;
	CUtlHashtable<uint64, int> probeIds;
	CUtlVector<uint64> keys;
	CUtlVector<Vector> positions;
	CUtlVector<uint8> state, references;
	CUtlVector<uint32> freeDistance;
	CUtlVector<ProbeSh> sh;
	int unique = 0, leaves = 0, validCount = 0, dilatedCount = 0, deringedCount = 0;

	ProbeBuild( const ReSTIROptions &o, const ReSTIRScene &s, CReSTIRVulkanDevice &d )
	    : ProbePlan( o, s ), device( d ) {}

	float Spacing( int probe ) const { return grid.spacing * float( 1u << ( keys[probe] >> 60 ) ); }
};

uint64 AssetBytes( uint32 leaves, uint32 unique )
{
	return sizeof( hprobe::FileHeader ) + sizeof( hprobe::ModeDisk ) + hprobe::PackedBytes( leaves, unique );
}

bool FitsExpanded( hprobe::GridDisk g, uint32 count )
{
	if ( count > hprobe::kMaxBricks )
		return false;
	hprobe::PackedAtlas( count, g.atlasBricks );
	return hprobe::GridBytes( g ) <= ( uint64( 2047 ) << 20 );
}

bool OverBudget( const ProbePlan &b, uint64 bytes )
{
	if ( bytes <= uint64( b.options.ambientGridBudgetMB ) << 20 )
		return false;
	Warning( "Hlight: ambient grid needs %.1f MiB, over the -restir_ambientgrid_budget of %d MiB; raise -restir_ambientgrid, "
		"lower -restir_ambientgrid_reach or raise -restir_ambientgrid_budget\n", double( bytes ) / ( 1 << 20 ), b.options.ambientGridBudgetMB );
	return true;
}

// Inclusion-exclusion corners of the inclusive brick box [lo, hi] in a 3D difference array.
void AddBox( CUtlVector<int> &delta, int sx, int sy, const int lo[3], const int hi[3] )
{
	for ( int corner = 0; corner < 8; ++corner )
	{
		const int x = ( corner & 1 ) ? hi[0] + 1 : lo[0];
		const int y = ( corner & 2 ) ? hi[1] + 1 : lo[1];
		const int z = ( corner & 4 ) ? hi[2] + 1 : lo[2];
		const bool odd = ( ( corner & 1 ) + ( ( corner >> 1 ) & 1 ) + ( ( corner >> 2 ) & 1 ) ) & 1;
		delta[x + sx * ( y + sy * z )] += odd ? -1 : 1;
	}
}

bool PlanGrid( ProbePlan &b )
{
	hprobe::GridDisk &g = b.grid;
	const float brickEdge = float( b.options.ambientGridMax ) * hprobe::kBrickCells;
	g.spacing = float( b.options.ambientGridMin );
	while ( ( b.options.ambientGridMin << b.rootLevel ) < b.options.ambientGridMax )
		++b.rootLevel;
	g.reach = b.options.ambientGridReach;
	g.dcFormat = hprobe::kR11G11B10Float;
	g.bandFormat = hprobe::kRGBA8Snorm;
	g.validityFormat = hprobe::kR8Unorm;
	g.freeDistanceFormat = hprobe::kR32G32B32A32Uint;
	for ( int axis = 0; axis < 3; ++axis )
	{
		g.origin[axis] = floorf( dmodels[0].mins[axis] / brickEdge - 1.0f ) * brickEdge;
		const float bricks = ceilf( ( dmodels[0].maxs[axis] - g.origin[axis] ) / brickEdge ) + 1.0f;
		if ( bricks > float( hprobe::kMaxBricksPerAxis >> b.rootLevel ) )
			return Fail( "ambient grid exceeds 1024 bricks per axis; raise -restir_ambientgrid" );
		g.brickDims[axis] = uint32( bricks ) << b.rootLevel;
	}
	if ( !FitsExpanded( g, 1 ) )
		return Fail( "ambient grid indirection too large; raise -restir_ambientgrid_min" );
	return true;
}

// Intersect growth with the union of open BSP clusters, never just one camera's PVS. The leaf bounds
// are conservative; keep a one-probe halo for biased lookups and maps without visibility data.
void MarkAir( ProbePlan &b )
{
	const auto &g = b.grid;
	if ( !b.options.ambientGridAdaptive || !g.reach )
		return;
	b.open.SetCount( int( hprobe::IndirectionCount( g ) ) );
	b.open.FillWithValue( 0 );
	for ( int i = 0; i < numleafs; ++i )
	{
		const dleaf_t &leaf = dleafs[i];
		if ( ( leaf.contents & CONTENTS_SOLID ) || ( visdatasize && leaf.cluster < 0 ) )
			continue;
		int lo[3], hi[3];
		for ( int a = 0; a < 3; ++a )
		{
			const float edge = g.spacing * hprobe::kBrickCells;
			lo[a] = MAX( 0, int( floorf( ( leaf.mins[a] - g.spacing - g.origin[a] ) / edge ) ) );
			hi[a] = MIN( int( g.brickDims[a] ) - 1, int( floorf( ( leaf.maxs[a] + g.spacing - g.origin[a] ) / edge ) ) );
		}
		if ( hi[0] < lo[0] )
			continue;
		for ( int z = lo[2]; z <= hi[2]; ++z )
			for ( int y = lo[1]; y <= hi[1]; ++y )
				memset( b.open.Base() + b.Cell( lo[0], y, z ), 1, hi[0] - lo[0] + 1 );
	}
}

// Conservative bounds for both the sparse coverage grid and the much tighter refinement region.
bool TriangleBox( const ReSTIRGpuTriangle &triangle, const float origin[3], float edge, const int dims[3],
    float margin, float above, int lo[3], int hi[3] )
{
	if ( !( triangle.flags & ( RESTIR_TRI_WORLDFACE | RESTIR_TRI_STATICPROP ) ) || ( triangle.flags & RESTIR_TRI_SKY ) )
		return false;
	for ( int axis = 0; axis < 3; ++axis )
	{
		const float mins = MIN( MIN( triangle.v0[axis], triangle.v1[axis] ), triangle.v2[axis] );
		const float maxs = MAX( MAX( triangle.v0[axis], triangle.v1[axis] ), triangle.v2[axis] );
		const float pad = axis == 2 ? above : margin;
		lo[axis] = MAX( 0, int( floorf( ( mins - margin - origin[axis] ) / edge ) ) );
		hi[axis] = MIN( dims[axis] - 1, int( floorf( ( maxs + pad - origin[axis] ) / edge ) ) );
		if ( lo[axis] > hi[axis] )
			return false;
	}
	return true;
}

// A 3D difference array rasterizes the union of reach-expanded boxes without walking each box's volume.
bool AllocateBricks( ProbePlan &b )
{
	hprobe::GridDisk &g = b.grid;
	MarkAir( b );
	int dims[3];
	for ( int a = 0; a < 3; ++a )
		dims[a] = int( g.brickDims[a] >> b.rootLevel );
	const int sx = dims[0] + 1, sy = dims[1] + 1, sz = dims[2] + 1;
	const float brickEdge = float( b.options.ambientGridMax ) * hprobe::kBrickCells, reach = float( g.reach );
	CUtlVector<int> covered;
	covered.SetCount( sx * sy * sz );
	memset( covered.Base(), 0, covered.Count() * sizeof( int ) );
	for ( int i = 0; i < b.scene.triangles.Count(); ++i )
	{
		int lo[3], hi[3];
		if ( TriangleBox( b.scene.triangles[i], g.origin, brickEdge, dims, reach, reach, lo, hi ) )
			AddBox( covered, sx, sy, lo, hi );
	}
	for ( int z = 0; z < sz; ++z )
		for ( int y = 0; y < sy; ++y )
			for ( int x = 1; x < sx; ++x )
				covered[x + sx * ( y + sy * z )] += covered[x - 1 + sx * ( y + sy * z )];
	for ( int z = 0; z < sz; ++z )
		for ( int y = 1; y < sy; ++y )
			for ( int x = 0; x < sx; ++x )
				covered[x + sx * ( y + sy * z )] += covered[x + sx * ( y - 1 + sy * z )];
	for ( int z = 1; z < sz; ++z )
		for ( int y = 0; y < sy; ++y )
			for ( int x = 0; x < sx; ++x )
				covered[x + sx * ( y + sy * z )] += covered[x + sx * ( y + sy * ( z - 1 ) )];

	const uint32 side = 1u << b.rootLevel;
	for ( int z = 0; z < dims[2]; ++z )
		for ( int y = 0; y < dims[1]; ++y )
			for ( int x = 0; x < dims[0]; ++x )
			{
				if ( g.reach && !covered[x + sx * ( y + sy * z )] )
					continue;
				const Brick brick = { x * side, y * side, z * side, b.rootLevel };
				if ( b.IntersectsAir( brick ) )
					b.roots.AddToTail( brick );
			}
	const uint32 count = b.roots.Count();
	if ( !count )
		return Fail( "ambient grid covers no lit geometry" );
	if ( !FitsExpanded( g, count ) )
		return Fail( "expanded ambient grid too large; raise -restir_ambientgrid or lower -restir_ambientgrid_reach" );
	// Count each shared corner once, including invalid probes that could become valid during dilation.
	uint32 unique = 0;
	CUtlVector<uint8> occupied;
	occupied.SetCount( sx * sy * sz );
	occupied.FillWithValue( 0 );
	FOR_EACH_VEC( b.roots, i )
	{
		const Brick &r = b.roots[i];
		const int at = r.x / side + sx * ( r.y / side + sy * ( r.z / side ) );
		// Partition a 5^3 brick into its low/high endpoints and 3 interior samples on each axis.
		for ( int z = 0; z < 2; ++z )
			for ( int y = 0; y < 2; ++y )
				for ( int x = 0; x < 2; ++x )
				{
					uint8 &mask = occupied[at + x + sx * ( y + sy * z )];
					for ( int part = 0; part < 8; ++part )
					{
						if ( ( part & ( x | y << 1 | z << 2 ) ) || ( mask & ( 1 << part ) ) )
							continue;
						mask |= uint8( 1 << part );
						unique += ( part & 1 ? 3 : 1 ) * ( part & 2 ? 3 : 1 ) * ( part & 4 ? 3 : 1 );
					}
				}
	}
	if ( OverBudget( b, AssetBytes( count, unique ) ) )
		return false;
	Msg( "Ambient probes: %u roots, spacing %g..%d, reach %u, budget %d MiB, error %.3g\n", count,
	    g.spacing, b.options.ambientGridMax, g.reach, b.options.ambientGridBudgetMB, b.options.ambientGridError );
	return true;
}

// The same half-step test probe becomes an anchor if its parent splits. Store level-local coordinates
// to keep dilation on one lattice, and share every boundary probe between adjacent leaves.
int ProbeAt( ProbeBuild &b, uint32 x, uint32 y, uint32 z, uint32 level )
{
	const uint64 key = x | ( uint64( y ) << 20 ) | ( uint64( z ) << 40 ) | ( uint64( level ) << 60 );
	bool inserted;
	const auto handle = b.probeIds.Insert( key, b.positions.Count(), &inserted );
	if ( inserted )
	{
		b.keys.AddToTail( key );
		b.references.AddToTail( 0 );
		const float step = b.grid.spacing * float( 1u << level );
		const float *o = b.grid.origin;
		b.positions.AddToTail( Vector( o[0] + x * step, o[1] + y * step, o[2] + z * step ) );
	}
	return b.probeIds.Element( handle );
}

void AddLeaf( ProbeBuild &b, const Brick &brick )
{
	Leaf &leaf = b.nodes[b.nodes.AddToTail()];
	leaf.brick = brick;
	leaf.split = false;
	leaf.firstChild = -1;
	leaf.childCount = 0;
	++b.leaves;
	const uint32 level = brick.level;
	const uint32 bx = ( brick.x >> level ) * 4, by = ( brick.y >> level ) * 4, bz = ( brick.z >> level ) * 4;
	for ( uint32 j = 0; j < 125; ++j )
	{
		const int probe = ProbeAt( b, bx + j % 5, by + j / 5 % 5, bz + j / 25, level );
		leaf.probe[j] = probe;
		if ( !b.references[probe]++ )
			++b.unique;
	}
	if ( level )
		for ( uint32 j = 0; j < 64; ++j )
			leaf.center[j] = ProbeAt( b, 2 * ( bx + j % 4 ) + 1, 2 * ( by + j / 4 % 4 ) + 1,
			    2 * ( bz + j / 16 ) + 1, level - 1 );
}

// The BSP point walk chooses the front leaf on an exact split. A grid aligned to a
// floor or wall can therefore be classified as air while lying on the solid face.
// The gather starts a small distance down each ray, past that face for rays aimed
// into the solid, so those rays can pick up light from the far side of the brush.
bool ProbeInOpenSpace( const Vector &point )
{
	// Match the gather ray's minimum distance (RESTIR_DIST_EPSILON).
	const float epsilon = 0.03125f;
	int node = 0;
	bool nearSplit = false;
	while ( node >= 0 )
	{
		const dnode_t &split = dnodes[node];
		const dplane_t &plane = dplanes[split.planenum];
		const float distance = DotProduct( plane.normal, point ) - plane.dist;
		nearSplit |= fabsf( distance ) <= epsilon;
		node = split.children[distance < 0.0f ? 1 : 0];
	}
	const int leaf = -node - 1;
	if ( ( dleafs[leaf].contents & CONTENTS_SOLID ) || ReSTIR_PointInOpaqueLeafBrush( leaf, point ) )
		return false;
	if ( nearSplit )
	{
		for ( int side = 0; side < 6; ++side )
		{
			const int nearby = ReSTIR_PointLeaf( point + s_Axes[side] * epsilon );
			if ( dleafs[nearby].contents & CONTENTS_SOLID )
				return false;
		}
	}
	return true;
}

// Invalid: inside solid or an opaque leaf brush, or a +-axis ray of one spacing starts inside geometry or reaches a
// displacement back face; the BuildLeafCandidates tests of the leaf cube.
bool ComputeValidity( ProbeBuild &b, int begin )
{
	const int count = b.positions.Count();
	b.state.SetCountNonDestructively( count );
	b.freeDistance.SetCountNonDestructively( count );
	memset( b.freeDistance.Base() + begin, 0, ( count - begin ) * sizeof( uint32 ) );
	CUtlVector<ReSTIRGpuRay> rays;
	CUtlVector<ReSTIRGpuHit> hits;
	for ( int first = begin; first < count; first += PROBE_CHUNK )
	{
		const int end = MIN( first + PROBE_CHUNK, count );
		rays.RemoveAll();
		for ( int i = first; i < end; ++i )
		{
			const bool open = ProbeInOpenSpace( b.positions[i] );
			b.state[i] = open ? PROBE_VALID : PROBE_INVALID;
			if ( open )
				for ( int side = 0; side < 6; ++side )
					rays.AddToTail( MakeRay( b.positions[i], s_Axes[side] * b.Spacing( i ) ) );
		}
		if ( rays.Count() && !b.device.TraceRays( rays, RESTIR_RAY_MASK_SHADOW, hits ) )
			return Fail( "ambient probe validity tracing failed" );
		int ray = 0;
		for ( int i = first; i < end; ++i )
		{
			if ( b.state[i] == PROBE_INVALID )
				continue;
			uint32 packed = 0;
			for ( int side = 0; side < 6; ++side, ++ray )
			{
				const ReSTIRGpuHit &hit = hits[ray];
				const float distance = ( hit.t >= 0.0f && hit.t < 1.0f ) ? MAX( 0.0f, MIN( hit.t, 1.0f ) ) * b.Spacing( i ) : b.Spacing( i );
				const uint32 nibble = MIN( 15u, uint32( floorf( distance * 15.0f / b.Spacing( i ) ) ) );
				packed |= nibble << ( side * 4 );
				if ( ReSTIR_AmbientRayBlocked( b.scene, hit, s_Axes[side] * b.Spacing( i ) ) )
					b.state[i] = PROBE_INVALID;
			}
			b.freeDistance[i] = packed;
		}
	}
	return true;
}

bool ProjectCoefficients( ProbeBuild &b, int begin )
{
	b.sh.SetCountNonDestructively( b.positions.Count() );
	memset( b.sh.Base() + begin, 0, ( b.sh.Count() - begin ) * sizeof( ProbeSh ) );
	CUtlVector<int> valid;
	for ( int i = begin; i < b.positions.Count(); ++i )
		if ( b.state[i] != PROBE_INVALID )
			valid.AddToTail( i );
	CUtlVector<ReSTIRGpuAmbientQuery> queries;
	CUtlVector<ReSTIRGpuProbeResult> results;
	for ( int first = 0; first < valid.Count(); first += PROBE_CHUNK )
	{
		queries.SetCount( MIN( PROBE_CHUNK, valid.Count() - first ) );
		for ( int i = 0; i < queries.Count(); ++i )
		{
			const Vector &position = b.positions[valid[first + i]];
			queries[i].position[0] = position.x;
			queries[i].position[1] = position.y;
			queries[i].position[2] = position.z;
			queries[i].position[3] = 0.0f;
		}
		if ( !b.device.ProjectProbes( queries, results ) )
			return Fail( "ambient probe projection failed" );
		for ( int i = 0; i < results.Count(); ++i )
			for ( int k = 0; k < 9; ++k )
				for ( int c = 0; c < 3; ++c )
					b.sh[valid[first + i]].e[k][c] = results[i].coeff[k][c];
		// Each ProjectProbes dispatch has a local counter. Report across all chunks of the base grid.
		if ( !begin ) ReSTIR_EditorProgress( LightBake::Probes, first + queries.Count(), valid.Count() );
	}
	return true;
}

// ambient_cube.cpp surface worldlights, as delta lights: e_k += I * ratio * A_l * Y_k(d).
bool AddSurfaceWorldLights( ProbeBuild &b, int begin )
{
	CUtlVector<int> lights;
	for ( int i = 0; i < *pNumworldlights; ++i )
		if ( ( dworldlights[i].flags & DWL_FLAGS_INAMBIENTCUBE ) && dworldlights[i].type == emit_surface )
			lights.AddToTail( i );
	if ( !lights.Count() )
		return true;
	const int probesPerChunk = MAX( 1, RAY_CHUNK / lights.Count() );
	CUtlVector<ReSTIRGpuRay> rays;
	CUtlVector<ReSTIRGpuHit> hits;
	CUtlVector<int> rayProbe, rayLight;
	CUtlVector<float> rayRatio;
	for ( int first = begin; first < b.positions.Count(); first += probesPerChunk )
	{
		const int end = MIN( first + probesPerChunk, b.positions.Count() );
		rays.RemoveAll();
		rayProbe.RemoveAll();
		rayLight.RemoveAll();
		rayRatio.RemoveAll();
		for ( int i = first; i < end; ++i )
		{
			if ( b.state[i] == PROBE_INVALID )
				continue;
			for ( int l = 0; l < lights.Count(); ++l )
			{
				const dworldlight_t &light = dworldlights[lights[l]];
				const Vector delta = light.origin - b.positions[i];
				if ( delta.LengthSqr() <= 1e-20f )
					continue;
				const float ratio = ReSTIR_AmbientWorldLightRatio( light, b.positions[i] );
				if ( ratio == 0.0f )
					continue;
				rays.AddToTail( MakeRay( b.positions[i], delta ) );
				rayProbe.AddToTail( i );
				rayLight.AddToTail( lights[l] );
				rayRatio.AddToTail( ratio );
			}
		}
		if ( !rays.Count() )
			continue;
		if ( !b.device.TraceRays( rays, RESTIR_RAY_MASK_SHADOW, hits ) )
			return Fail( "ambient probe worldlight visibility tracing failed" );
		for ( int r = 0; r < hits.Count(); ++r )
		{
			if ( hits[r].t >= 0.0f && hits[r].t < 1.0f )
				continue;
			const dworldlight_t &light = dworldlights[rayLight[r]];
			Vector direction = light.origin - b.positions[rayProbe[r]];
			VectorNormalize( direction );
			float basis[9];
			ShBasis( direction, basis );
			ProbeSh &sh = b.sh[rayProbe[r]];
			for ( int k = 0; k < 9; ++k )
				for ( int c = 0; c < 3; ++c )
					sh.e[k][c] += light.intensity[c] * rayRatio[r] * SH_A[ShBand( k )] * basis[k];
		}
	}
	return true;
}

// A probe lit mostly from one side reconstructs negative irradiance on the other, which the shader clamps to black.
// It is windowed (Sloan, Stupid Spherical Harmonics Tricks: band l over 1 + lambda l^2 (l + 1)^2) by the smallest
// lambda that keeps the undershoot within 2% of the peak. Both bands give way, and by an amount that follows the
// probe's light: shrinking l = 2 alone in steps left neighbouring probes a whole band apart (more than twice the light
// on a wall under open sky) and deepened the undershoot of a probe lit from above, which that band holds up.
bool Rings( const ProbeSh &sh, const float basis[RING_DIRECTIONS][9] )
{
	for ( int c = 0; c < 3; ++c )
	{
		float lowest = FLT_MAX, highest = -FLT_MAX;
		for ( int i = 0; i < RING_DIRECTIONS; ++i )
		{
			const float value = Irradiance( sh, c, basis[i] );
			lowest = MIN( lowest, value );
			highest = MAX( highest, value );
		}
		if ( lowest < -0.02f * highest )
			return true;
	}
	return false;
}

void Window( const ProbeSh &in, float lambda, ProbeSh &out )
{
	const float scale[3] = { 1.0f, 1.0f / ( 1.0f + 4.0f * lambda ), 1.0f / ( 1.0f + 36.0f * lambda ) };
	for ( int k = 0; k < 9; ++k )
		for ( int c = 0; c < 3; ++c )
			out.e[k][c] = in.e[k][c] * scale[ShBand( k )];
}

bool Deringed( ProbeSh &sh, const float basis[RING_DIRECTIONS][9] )
{
	if ( !Rings( sh, basis ) )
		return false;
	// lambda = 1 leaves a fifth of l = 1 and 1/37 of l = 2: no light can undershoot with that little.
	const ProbeSh original = sh;
	float clean = 1.0f, ringing = 0.0f;
	for ( int step = 0; step < 12; ++step )
	{
		const float lambda = 0.5f * ( clean + ringing );
		Window( original, lambda, sh );
		( Rings( sh, basis ) ? ringing : clean ) = lambda;
	}
	Window( original, clean, sh );
	return true;
}

void DeringProbes( ProbeBuild &b )
{
	float basis[RING_DIRECTIONS][9];
	for ( int i = 0; i < RING_DIRECTIONS; ++i )
	{
		const float z = 1.0f - ( 2.0f * i + 1.0f ) / RING_DIRECTIONS, radius = sqrtf( 1.0f - z * z ), angle = i * 2.39996323f;	// golden angle
		ShBasis( Vector( radius * cosf( angle ), radius * sinf( angle ), z ), basis[i] );
	}
	for ( int i = 0; i < b.sh.Count(); ++i )
		if ( b.references[i] && b.state[i] != PROBE_INVALID && Deringed( b.sh[i], basis ) )
			++b.deringedCount;
}

// Match hardware filtering: average DC and DC-normalized bands separately.
struct ProbeBlend
{
	ProbeSh value{};
	float sum = 0;

	void Add( const ProbeSh &sh, float weight )
	{
		sum += weight;
		for ( int c = 0; c < 3; ++c )
		{
			value.e[0][c] += weight * sh.e[0][c];
			const float w = weight / MAX( 1e-6f, sh.e[0][c] );
			for ( int k = 1; k < 9; ++k )
				value.e[k][c] += w * sh.e[k][c];
		}
	}

	bool Resolve( ProbeSh &out ) const
	{
		if ( sum < 1e-4f )
			return false;
		for ( int c = 0; c < 3; ++c )
		{
			out.e[0][c] = value.e[0][c] / sum;
			for ( int k = 1; k < 9; ++k )
				out.e[k][c] = value.e[k][c] * ( out.e[0][c] / sum );
		}
		return true;
	}
};

template <class Visit>
void VisitCorners( const ProbeBuild &b, const Leaf &leaf, const Vector &p, Visit visit )
{
	const int x = MIN( int( p.x ), 3 ), y = MIN( int( p.y ), 3 ), z = MIN( int( p.z ), 3 );
	const Vector f = p - Vector( float( x ), float( y ), float( z ) );
	for ( int i = 0; i < 8; ++i )
	{
		const int probe = leaf.probe[x + ( i & 1 ) + 5 * ( y + ( ( i >> 1 ) & 1 ) + 5 * ( z + ( i >> 2 ) ) )];
		if ( b.state[probe] == PROBE_INVALID )
			continue;
		const Vector delta( f.x - ( i & 1 ), f.y - ( ( i >> 1 ) & 1 ), f.z - ( i >> 2 ) );
		const float weight = ( 1 - fabsf( delta.x ) ) * ( 1 - fabsf( delta.y ) ) * ( 1 - fabsf( delta.z ) );
		if ( weight > 0 )
			visit( probe, weight, delta );
	}
}

bool Interpolate( const ProbeBuild &b, const Leaf &leaf, const Vector &p, ProbeSh &out )
{
	ProbeBlend blend;
	VisitCorners( b, leaf, p, [&]( int probe, float weight, const Vector &delta )
	{
		for ( int a = 0; a < 3; ++a )
		{
			const int side = 2 * a + ( delta[a] < 0 );
			if ( fabsf( delta[a] ) * 15 > float( ( b.freeDistance[probe] >> ( 4 * side ) ) & 15 ) )
				return;
		}
		blend.Add( b.sh[probe], weight );
	} );
	return blend.Resolve( out );
}

// Midpoints can all land on the bright side of a thin roof. A blocked lattice edge with dissimilar
// endpoint irradiance is evidence of a boundary even when the midpoint prediction happens to agree.
float BlockedEdgeError( const ProbeBuild &b, const Leaf &leaf )
{
	float peak = 0;
	const int stride[] = { 1, 5, 25 };
	for ( int i = 0; i < 125; ++i )
	{
		const int a = leaf.probe[i];
		if ( b.state[a] != PROBE_VALID )
			continue;
		for ( int axis = 0; axis < 3; ++axis )
		{
			if ( ( i / stride[axis] ) % 5 == 4 )
				continue;
			const int other = leaf.probe[i + stride[axis]];
			if ( b.state[other] != PROBE_VALID )
				continue;
			const int shift = axis * 8;
			if ( ( ( b.freeDistance[a] >> shift ) & ( b.freeDistance[other] >> ( shift + 4 ) ) & 15 ) == 15 )
				continue;
			float diff = 0, energy = 0.001f;
			for ( int c = 0; c < 3; ++c )
			{
				const float u = b.sh[a].e[0][c], v = b.sh[other].e[0][c];
				diff += ( u - v ) * ( u - v );
				energy += MAX( u * u, v * v );
			}
			peak = MAX( peak, diff / energy );
		}
	}
	return sqrtf( peak );
}

// Orthonormal SH: the squared coefficient difference integrates squared directional RGB error.
// Keep narrow transitions in the score, but do not spend the whole budget on one noisy dark sample.
float ReconstructionError( const ProbeBuild &b, const Leaf &leaf )
{
	float sum = 0, peak = 0;
	int samples = 0, validCorners = 0;
	for ( int id : leaf.probe )
		validCorners += b.state[id] == PROBE_VALID;
	for ( int j = 0; j < 64; ++j )
	{
		const int id = leaf.center[j];
		if ( b.state[id] == PROBE_INVALID )
			continue;
		++samples;
		ProbeSh predicted;
		float error = 1;
		const Vector p( j % 4 + 0.5f, j / 4 % 4 + 0.5f, j / 16 + 0.5f );
		if ( Interpolate( b, leaf, p, predicted ) )
		{
			float diff = 0, energy = 0.001f;
			for ( int k = 0; k < 9; ++k )
				for ( int c = 0; c < 3; ++c )
				{
					const float a = b.sh[id].e[k][c], v = predicted.e[k][c];
					diff += ( a - v ) * ( a - v );
					energy += MAX( a * a, v * v );
				}
			error = sqrtf( diff / energy );
		}
		peak = MAX( peak, error );
		sum += error * error;
	}
	// A thin pocket may have anchors but no valid midpoint, or the converse. Air bounds alone
	// cannot establish a lighting discontinuity; do not subdivide empty solid space indefinitely.
	const float edge = BlockedEdgeError( b, leaf );
	if ( !samples )
		return validCorners ? MAX( edge, 0.25f ) : 0.0f;
	const float transition = validCorners < 125 || samples < 64 ? 0.10f : 0.0f;
	return MAX( edge, MAX( transition, 0.65f * sqrtf( sum / samples ) + 0.35f * peak ) );
}

// Refine first so removing air cannot change which streets, ledges or interiors win the budget.
// Then fold empty subtrees back into already traced parents. One mask voxel covers the smallest
// possible parent. Keep a standing character above any surface, plus room for biased lookups.
void CoarsenAir( ProbeBuild &b )
{
	if ( b.nodes.Count() == b.roots.Count() )
		return;
	const auto &g = b.grid;
	const float edge = 2 * g.spacing * hprobe::kBrickCells;
	const int dims[3] = { int( g.brickDims[0] / 2 ), int( g.brickDims[1] / 2 ), int( g.brickDims[2] / 2 ) };
	const auto cell = [&]( int x, int y, int z )
	{
		return x + dims[0] * ( y + dims[1] * z );
	};
	CUtlVector<uint8> receivers;
	receivers.SetCount( dims[0] * dims[1] * dims[2] );
	receivers.FillWithValue( 0 );
	FOR_EACH_VEC( b.scene.triangles, i )
	{
		int lo[3], hi[3];
		if ( !TriangleBox( b.scene.triangles[i], g.origin, edge, dims, 16.0f, 96.0f, lo, hi ) )
			continue;
		for ( int z = lo[2]; z <= hi[2]; ++z )
			for ( int y = lo[1]; y <= hi[1]; ++y )
				memset( receivers.Base() + cell( lo[0], y, z ), 1, hi[0] - lo[0] + 1 );
	}

	const int before = b.leaves;
	// Children were appended together, after their parent. Four leaves have at least 4*27 private
	// interior probes plus three extra leaf records, more than the maximum cost of a merged brick.
	for ( int i = b.nodes.Count() - 1; i >= 0; --i )
	{
		Leaf &parent = b.nodes[i];
		if ( parent.childCount < 4 )
			continue;
		const Brick &r = parent.brick;
		const int start = cell( r.x / 2, r.y / 2, r.z / 2 );
		const int side = 1 << ( r.level - 1 );
		bool keep = false;
		for ( int z = 0; !keep && z < side; ++z )
			for ( int y = 0; !keep && y < side; ++y )
				keep = memchr( receivers.Base() + start + cell( 0, y, z ), 1, side ) != nullptr;
		for ( int j = 0; !keep && j < parent.childCount; ++j )
			keep = b.nodes[parent.firstChild + j].split;
		if ( keep )
			continue;
		// Never replace usable fine coverage with a parent that FillGrid would discard.
		bool valid = false;
		for ( int probe : parent.probe )
			valid |= b.state[probe] == PROBE_VALID;
		if ( !valid )
			continue;
		for ( int j = 0; j < parent.childCount; ++j )
		{
			Leaf &child = b.nodes[parent.firstChild + j];
			child.split = true;
			for ( int probe : child.probe )
				--b.references[probe];
		}
		parent.split = false;
		for ( int probe : parent.probe )
			++b.references[probe];
		b.leaves -= parent.childCount - 1;
	}
	Msg( "Ambient probes: removed %d leaf bricks by merging empty air\n", before - b.leaves );
}

bool Refine( ProbeBuild &b )
{
	b.probeIds.Reserve( b.roots.Count() * 128 );
	FOR_EACH_VEC( b.roots, i )
	{
		AddLeaf( b, b.roots[i] );
	}
	const uint64 budget = uint64( b.options.ambientGridBudgetMB ) << 20;
	int first = 0;
	for ( ;; )
	{
		const int begin = b.sh.Count();
		if ( begin < b.positions.Count() && ( !ComputeValidity( b, begin ) || !ProjectCoefficients( b, begin ) || !AddSurfaceWorldLights( b, begin ) ) )
			return false;
		for ( ; first < b.nodes.Count(); ++first )
		{
			const Leaf &leaf = b.nodes[first];
			if ( !leaf.brick.level )
				continue;
			const float error = ReconstructionError( b, leaf );
			if ( error <= b.options.ambientGridError )
				continue;
			// Larger cells affect more receivers. A bounded batch amortizes GPU dispatches while
			// letting newly discovered hotspots compete with still-pending coarser regions.
			b.heap.AddToTail( Candidate{ error * float( 1u << leaf.brick.level ), first } );
			std::push_heap( b.heap.Base(), b.heap.Base() + b.heap.Count() );
		}
		while ( b.heap.Count() && b.nodes.Count() - first < 1024 )
		{
			std::pop_heap( b.heap.Base(), b.heap.Base() + b.heap.Count() );
			const int index = b.heap.Tail().index;
			b.heap.RemoveMultipleFromTail( 1 );
			const Brick brick = b.nodes[index].brick;
			Brick children[8];
			int n = 0;
			for ( uint32 i = 0; i < 8; ++i )
				if ( b.IntersectsAir( brick.Child( i ) ) )
					children[n++] = brick.Child( i );
			// Eight siblings use at most 9^3 distinct samples. Charge the upper bound before
			// committing, then account for actual shared references, including across siblings.
			const int count = b.leaves + n - 1;
			if ( !n || AssetBytes( count, b.unique + MIN( n * 125, 729 ) ) > budget || !FitsExpanded( b.grid, count ) )
				continue;
			b.nodes[index].split = true;
			b.nodes[index].firstChild = b.nodes.Count();
			b.nodes[index].childCount = uint8( n );
			--b.leaves;
			for ( int probe : b.nodes[index].probe )
				if ( !--b.references[probe] )
					--b.unique;
			for ( int i = 0; i < n; ++i )
				AddLeaf( b, children[i] );
		}
		if ( first == b.nodes.Count() )
			break;
	}
	b.open.Purge();
	CoarsenAir( b );
	FOR_EACH_VEC( b.state, i )
	{
		b.validCount += b.references[i] && b.state[i] == PROBE_VALID;
	}
	return b.validCount || Fail( "ambient grid has no probe in open space" );
}

int NeighborProbe( const ProbeBuild &b, uint64 key, int axis, bool positive )
{
	const int shift = 20 * axis;
	if ( !positive && !( ( key >> shift ) & 0xFFFFF ) )
		return -1;
	const UtlHashHandle_t handle = b.probeIds.Find( positive ? key + ( uint64( 1 ) << shift ) : key - ( uint64( 1 ) << shift ) );
	return b.probeIds.IsValidHandle( handle ) ? b.probeIds.Element( handle ) : -1;
}

// Two passes of the mean of valid 6-neighbours, but only across a source probe's certified full-spacing
// segment. A dilated probe advertises full distance only toward the neighbours that supplied it; all other
// directions remain zero, so it cannot pull values through a wall.
void DilateProbes( ProbeBuild &b )
{
	CUtlVector<int> filled;
	CUtlVector<ProbeSh> means;
	CUtlVector<uint32> distances;
	for ( int pass = 0; pass < 2; ++pass )
	{
		filled.RemoveAll();
		means.RemoveAll();
		distances.RemoveAll();
		for ( int i = 0; i < b.positions.Count(); ++i )
		{
			if ( !b.references[i] || b.state[i] != PROBE_INVALID )
				continue;
			ProbeSh sum;
			memset( &sum, 0, sizeof( sum ) );
			uint32 freeDistance = 0;
			int neighbors = 0;
			for ( int side = 0; side < 6; ++side )
			{
				const int neighbor = NeighborProbe( b, b.keys[i], side / 2, ( side & 1 ) == 0 );
				if ( neighbor < 0 || !b.references[neighbor] || b.state[neighbor] == PROBE_INVALID )
					continue;
				// The source's opposite ray must be free for a full spacing. Misses are encoded as 15.
				const int sourceSide = side ^ 1;
				if ( ( ( b.freeDistance[neighbor] >> ( sourceSide * 4 ) ) & 15u ) != 15u )
					continue;
				for ( int k = 0; k < 9; ++k )
					for ( int c = 0; c < 3; ++c )
						sum.e[k][c] += b.sh[neighbor].e[k][c];
				freeDistance |= 15u << ( side * 4 );
				++neighbors;
			}
			if ( !neighbors )
				continue;
			for ( int k = 0; k < 9; ++k )
				for ( int c = 0; c < 3; ++c )
					sum.e[k][c] /= neighbors;
			filled.AddToTail( i );
			means.AddToTail( sum );
			distances.AddToTail( freeDistance );
		}
		for ( int i = 0; i < filled.Count(); ++i )
		{
			b.sh[filled[i]] = means[i];
			b.freeDistance[filled[i]] = distances[i];
			b.state[filled[i]] = PROBE_DILATED;
		}
		b.dilatedCount += filled.Count();
	}
}

// Process hanging nodes coarse to fine. A probe's axis rays cannot certify a diagonal across a roof or wall.
// Trace each contributing segment, finishing all sources for one target in the same batch.
bool Stitch( ProbeBuild &b )
{
	if ( !b.rootLevel )
		return true;
	struct Tap
	{
		int source, target;
		float weight;
	};
	CUtlVector<Tap> taps;
	CUtlVector<ReSTIRGpuRay> rays;
	CUtlVector<ReSTIRGpuHit> hits;
	const auto flush = [&]()
	{
		if ( rays.Count() && !b.device.TraceRays( rays, RESTIR_RAY_MASK_SHADOW, hits ) )
			return Fail( "ambient probe seam tracing failed" );
		for ( int i = 0; i < taps.Count(); )
		{
			const int target = taps[i].target;
			ProbeBlend blend;
			do
			{
				if ( hits[i].t < 0 )
					blend.Add( b.sh[taps[i].source], taps[i].weight );
				++i;
			} while ( i < taps.Count() && taps[i].target == target );
			// No visible coarse sample: keep the fine probe's own measured irradiance.
			blend.Resolve( b.sh[target] );
		}
		taps.RemoveAll();
		rays.RemoveAll();
		return true;
	};
	CUtlVector<int> owner;
	owner.SetCount( int( hprobe::IndirectionCount( b.grid ) ) );
	owner.FillWithValue( -1 );
	FOR_EACH_VEC( b.nodes, i )
	{
		if ( b.nodes[i].split )
			continue;
		const Brick &r = b.nodes[i].brick;
		const uint32 side = 1u << r.level;
		for ( uint32 z = 0; z < side; ++z )
			for ( uint32 y = 0; y < side; ++y )
				for ( uint32 x = 0; x < side; ++x )
					owner[b.Cell( r.x + x, r.y + y, r.z + z )] = i;
	}
	for ( int level = int( b.rootLevel ) - 1; level >= 0; --level )
	{
		FOR_EACH_VEC( b.keys, i )
		{
			if ( !b.references[i] || b.state[i] == PROBE_INVALID || int( b.keys[i] >> 60 ) != level )
				continue;
			uint32 p[3], lo[3], hi[3];
			bool edge = false;
			for ( int a = 0; a < 3; ++a )
			{
				const uint32 coord = uint32( b.keys[i] >> ( 20 * a ) ) & 0xfffff;
				edge |= ( coord % 4 ) == 0;
				p[a] = coord << level;
				lo[a] = p[a] ? ( p[a] - 1 ) / 4 : 0;
				hi[a] = MIN( p[a] / 4, b.grid.brickDims[a] - 1 );
			}
			if ( !edge )
				continue;
			int best = -1;
			uint32 largest = uint32( level );
			for ( uint32 z = lo[2]; z <= hi[2]; ++z )
				for ( uint32 y = lo[1]; y <= hi[1]; ++y )
					for ( uint32 x = lo[0]; x <= hi[0]; ++x )
					{
						const int id = owner[b.Cell( x, y, z )];
						if ( id >= 0 && b.nodes[id].brick.level > largest )
						{
							best = id;
							largest = b.nodes[id].brick.level;
						}
					}
			if ( best < 0 )
				continue;
			const Brick &r = b.nodes[best].brick;
			const float step = float( 1u << largest );
			const Vector local( ( p[0] - r.x * 4 ) / step, ( p[1] - r.y * 4 ) / step, ( p[2] - r.z * 4 ) / step );
			VisitCorners( b, b.nodes[best], local, [&]( int source, float weight, const Vector & )
			{
				if ( weight == 1.0f )
				{
					b.sh[i] = b.sh[source];
					return;
				}
				rays.AddToTail( MakeRay( b.positions[source], b.positions[i] - b.positions[source] ) );
				taps.AddToTail( Tap{ source, i, weight } );
			} );
			if ( rays.Count() >= PROBE_CHUNK && !flush() )
				return false;
		}
		if ( !flush() )
			return false;
	}
	return true;
}

void EncodeProbe( const ProbeSh &sh, hprobe::ProbeDisk &out )
{
	float dc[3];
	for ( int c = 0; c < 3; ++c )
		dc[c] = MIN( MAX( sh.e[0][c] * SH_Y0, 0.0f ), 65024.0f );
	DirectX::PackedVector::XMFLOAT3PK packed;
	DirectX::PackedVector::XMStoreFloat3PK( &packed, DirectX::XMVectorSet( dc[0], dc[1], dc[2], 0.0f ) );
	out.dc = packed.v;
	for ( int c = 0; c < 3; ++c )
		for ( int k = 1; k < 9; ++k )
		{
			const float ratio = MIN( MAX( sh.e[k][c] / MAX( dc[c], 1e-6f ) * 0.25f, -1.0f ), 1.0f );
			out.bands[2 * c + ( k - 1 ) / 4][( k - 1 ) % 4] = int8( ratio * 127.0f + ( ratio >= 0.0f ? 0.5f : -0.5f ) );
		}
	memset( out.freeDistance, 0xff, sizeof( out.freeDistance ) );
}

bool FillGrid( ProbeBuild &b, ReSTIRAmbientProbeGrid &out )
{
	out.grid = b.grid;
	out.leaves.EnsureCapacity( b.leaves );
	out.probes.EnsureCapacity( b.validCount + b.dilatedCount );
	CUtlVector<uint32> dictionary;
	dictionary.SetCount( b.keys.Count() );
	dictionary.FillWithValue( hlight::kMissing );
	uint32 counts[4] = {};
	FOR_EACH_VEC( b.nodes, i )
	{
		const Leaf &leaf = b.nodes[i];
		if ( leaf.split )
			continue;
		hprobe::LeafDisk &disk = out.leaves[out.leaves.AddToTail()];
		disk.address = leaf.brick.Address();
		bool any = false;
		for ( int j = 0; j < 125; ++j )
		{
			const int id = leaf.probe[j];
			if ( b.state[id] != PROBE_INVALID && dictionary[id] == hlight::kMissing )
			{
				dictionary[id] = out.probes.AddToTail();
				EncodeProbe( b.sh[id], out.probes[dictionary[id]] );
			}
			disk.probe[j] = dictionary[id];
			any |= disk.probe[j] != hlight::kMissing;
		}
		if ( !any && b.options.ambientGridAdaptive && b.grid.reach )
			out.leaves.RemoveMultipleFromTail( 1 );
		else
			++counts[leaf.brick.level];
	}
	out.grid.brickCount = out.leaves.Count();
	hprobe::PackedAtlas( out.grid.brickCount, out.grid.atlasBricks );
	for ( uint32 level = 0; level <= b.rootLevel; ++level )
		Msg( "Ambient probes: %u leaves at spacing %g\n", counts[level], b.grid.spacing * ( 1u << level ) );
	if ( OverBudget( b, AssetBytes( out.grid.brickCount, out.probes.Count() ) ) )
		return false;

	// Spot-check the shader reconstruction along all six axes after quantization.
	const int stride = MAX( 1, out.probes.Count() / SELF_CHECK_PROBES );
	FOR_EACH_VEC( dictionary, probe )
	{
		if ( dictionary[probe] == hlight::kMissing || dictionary[probe] % stride )
			continue;
		const auto &encoded = out.probes[dictionary[probe]];
		DirectX::PackedVector::XMFLOAT3PK packed;
		packed.v = encoded.dc;
		const DirectX::XMVECTOR dc = DirectX::PackedVector::XMLoadFloat3PK( &packed );
		const float decodedDc[3] = { DirectX::XMVectorGetX( dc ), DirectX::XMVectorGetY( dc ), DirectX::XMVectorGetZ( dc ) };
		float expected[6][3], decoded[6][3], peak = 0.0f;
		for ( int side = 0; side < 6; ++side )
		{
			float basis[9];
			ShBasis( s_Axes[side], basis );
			for ( int c = 0; c < 3; ++c )
			{
				float sum = 0.0f;
				for ( int k = 1; k < 9; ++k )
					sum += encoded.bands[2 * c + ( k - 1 ) / 4][( k - 1 ) % 4] / 127.0f * basis[k];
				decoded[side][c] = decodedDc[c] * ( 1.0f + 4.0f * sum );
				expected[side][c] = Irradiance( b.sh[probe], c, basis );
				peak = MAX( peak, expected[side][c] );
			}
		}
		for ( int side = 0; side < 6; ++side )
			for ( int c = 0; c < 3; ++c )
				if ( fabsf( decoded[side][c] - expected[side][c] ) > peak / 16.0f + 1e-3f )
					return false;
	}
	return true;
}
}

bool ReSTIR_PlanAmbientProbeGrid( const ReSTIROptions &options, const ReSTIRScene &scene )
{
	ProbePlan plan( options, scene );
	return PlanGrid( plan ) && AllocateBricks( plan );
}

bool ReSTIR_BuildAmbientProbeGrid( const ReSTIROptions &options, const ReSTIRScene &scene, CReSTIRVulkanDevice &device, ReSTIRAmbientProbeGrid &out )
{
	out.Purge();
	ProbeBuild b( options, scene, device );
	if ( !PlanGrid( b ) || !AllocateBricks( b ) )
		return false;
	if ( !Refine( b ) )
		return false;
	ReSTIR_EditorProgress( LightBake::Filter );
	DeringProbes( b );
	DilateProbes( b );
	b.probeIds.Purge();
	if ( !Stitch( b ) )
		return false;
	ReSTIR_EditorProgress( LightBake::Filter, 1, 2 );
	if ( !FillGrid( b, out ) )
	{
		out.Purge();
		return Fail( "ambient probe encoding/addressing self-check failed" );
	}
	ReSTIR_BinProbeVisibility( scene, out );
	Msg( "Hlight: ambient probe grid: %d bricks (%ux%ux%u), %d probes (%d valid, %d dilated, %d deringed), %llu bytes\n",
	    out.grid.brickCount, b.grid.brickDims[0], b.grid.brickDims[1], b.grid.brickDims[2], out.probes.Count(),
	    b.validCount, b.dilatedCount, b.deringedCount, (unsigned long long)AssetBytes( out.grid.brickCount, out.probes.Count() ) );
	return true;
}
