// Bin shadow triangles, not representative rays: a thin occluder can lie between all of a probe's ray directions.
#include "ambient_probes.h"
#include <math.h>

namespace
{
// A triangle cut by six cell planes and two sector planes has at most eleven vertices. Clip in double
// precision so a large triangle grazing a cell does not lose the sub-cell distance when interpolated.
struct Point
{
	double v[3];
};

struct Polygon
{
	Point p[11];
	int count;
};

template <typename Distance>
bool Clip( const Polygon &in, Polygon &out, Distance distance )
{
	out.count = 0;
	const Point *prev = &in.p[in.count - 1];
	double a = distance( *prev );
	for ( int i = 0; i < in.count; ++i )
	{
		const Point &next = in.p[i];
		const double b = distance( next );
		if ( ( a < 0 && b > 0 ) || ( a > 0 && b < 0 ) )
		{
			const double t = a / ( a - b );
			Point &q = out.p[out.count++];
			for ( int j = 0; j < 3; ++j )
				q.v[j] = prev->v[j] + t * ( next.v[j] - prev->v[j] );
		}
		if ( b >= 0 )
			out.p[out.count++] = next;
		prev = &next;
		a = b;
	}
	return out.count != 0;
}

// Clip in slabs, so even a long diagonal face visits only cells touched by its area, not its bounding volume.
template <int Axis, typename Visit>
void Slabs( const Polygon &in, int cells, Visit visit )
{
	double lo = in.p[0].v[Axis], hi = lo;
	for ( int i = 1; i < in.count; ++i )
	{
		lo = MIN( lo, in.p[i].v[Axis] );
		hi = MAX( hi, in.p[i].v[Axis] );
	}
	const int first = MAX( 0, int( ceil( lo ) ) - 1 );
	const int last = MIN( cells - 1, int( floor( hi ) ) );
	for ( int cell = first; cell <= last; ++cell )
	{
		Polygon low, high;
		const Polygon *poly = &in;
		if ( lo < cell )
		{
			if ( !Clip( in, low, [=]( const Point &p ) { return p.v[Axis] - cell; } ) )
				continue;
			poly = &low;
		}
		if ( hi > cell + 1 )
		{
			if ( !Clip( *poly, high, [=]( const Point &p ) { return cell + 1 - p.v[Axis]; } ) )
				continue;
			poly = &high;
		}
		visit( *poly, cell );
	}
}

// In this octant the three sectors are square pyramids. Within each pyramid the dominant coordinate
// is the L-infinity distance, so its minimum over the clipped polygon occurs at a vertex.
void BinCell( const Polygon &poly, int x, int y, int z, const hprobe::LeafDisk &leaf, hprobe::ProbeDisk *probes )
{
	const int base = ( x & 3 ) + 5 * ( y & 3 ) + 25 * ( z & 3 );
	for ( int octant = 0; octant < 8; ++octant )
	{
		const int dx = octant & 1, dy = ( octant >> 1 ) & 1, dz = octant >> 2;
		const uint32 index = leaf.probe[base + dx + 5 * dy + 25 * dz];
		if ( index == hlight::kMissing )
			continue;
		const int shift = octant * 4;
		uint32 *depth = probes[index].freeDistance;
		Polygon relative;
		relative.count = poly.count;
		for ( int j = 0; j < poly.count; ++j )
		{
			const double *v = poly.p[j].v;
			relative.p[j] = { { dx ? x + 1 - v[0] : v[0] - x, dy ? y + 1 - v[1] : v[1] - y,
			    dz ? z + 1 - v[2] : v[2] - z } };
		}
		for ( int axis = 0; axis < 3; ++axis )
		{
			const uint32 current = ( depth[axis] >> shift ) & 15;
			if ( !current )
				continue;
			const int u = ( axis + 1 ) % 3, v = ( axis + 2 ) % 3;
			Polygon a, b;
			if ( !Clip( relative, a, [=]( const Point &p ) { return p.v[axis] - p.v[u]; } ) ||
			    !Clip( a, b, [=]( const Point &p ) { return p.v[axis] - p.v[v]; } ) )
				continue;
			double nearest = b.p[0].v[axis];
			for ( int j = 1; j < b.count; ++j )
				nearest = MIN( nearest, b.p[j].v[axis] );
			// Reserve 15 for an entirely open sector, including when a blocker lies on the far face.
			const uint32 distance = uint32( MAX( 0.0, ceil( nearest * 15.0 ) - 1.0 ) );
			if ( distance < current )
				depth[axis] -= ( current - distance ) << shift;
		}
	}
}
} // namespace

void ReSTIR_BinProbeVisibility( const ReSTIRScene &scene, ReSTIRAmbientProbeGrid &out )
{
	const double start = Plat_FloatTime();
	const auto &g = out.grid;
	for ( uint32 level = 0; level <= 3; ++level )
	{
		const int nx = g.brickDims[0] >> level, ny = g.brickDims[1] >> level, nz = g.brickDims[2] >> level;
		CUtlVector<int> slots;
		FOR_EACH_VEC( out.leaves, i )
		{
			const uint32 a = out.leaves[i].address;
			if ( ( a >> 30 ) != level )
				continue;
			if ( !slots.Count() )
			{
				slots.SetCount( nx * ny * nz );
				slots.FillWithValue( -1 );
			}
			const int x = ( a & 1023 ) >> level, y = ( ( a >> 10 ) & 1023 ) >> level, z = ( ( a >> 20 ) & 1023 ) >> level;
			slots[x + nx * ( y + ny * z )] = i;
		}
		if ( !slots.Count() )
			continue;
		const double spacing = g.spacing * ( 1u << level );
		FOR_EACH_VEC( scene.triangles, i )
		{
			const auto &tri = scene.triangles[i];
			// Alpha cutouts are conservative: their covered area cannot extend outside the source triangle.
			if ( !( tri.flags & RESTIR_TRI_SHADOW ) )
				continue;
			Polygon poly;
			poly.count = 3;
			for ( int a = 0; a < 3; ++a )
			{
				poly.p[0].v[a] = ( double( tri.v0[a] ) - g.origin[a] ) / spacing;
				poly.p[1].v[a] = ( double( tri.v1[a] ) - g.origin[a] ) / spacing;
				poly.p[2].v[a] = ( double( tri.v2[a] ) - g.origin[a] ) / spacing;
			}
			Slabs<2>( poly, nz * 4, [&]( const Polygon &slice, int z )
			{
				Slabs<1>( slice, ny * 4, [&]( const Polygon &row, int y )
				{
					const int start = nx * ( y / 4 + ny * ( z / 4 ) );
					Slabs<0>( row, nx * 4, [&]( const Polygon &cell, int x )
					{
						const int slot = slots[start + x / 4];
						if ( slot >= 0 )
							BinCell( cell, x, y, z, out.leaves[slot], out.probes.Base() );
					} );
				} );
			} );
		}
	}
	Msg( "Ambient probes: conservative sector visibility in %.3f s\n", Plat_FloatTime() - start );
}
