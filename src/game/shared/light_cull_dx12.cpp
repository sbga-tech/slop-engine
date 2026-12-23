// Per-view light culling for lighting ABI 7 (L4D2_LIGHTING_REDESIGN.md 6.3, 7 gate 1). Main thread only: the
// client fills the source list on its render producer thread, then builds once per main view. All scratch storage
// grows to the largest view seen and is reused; a steady-state build allocates nothing.
#include "tier1/convar.h"
#include "light_cull_dx12.h"
#include "shadowmap_bsp.h"
#include "tier0/fasttimer.h"
#include "tier0/vprof.h"
#include "tier0/strict_warnings.h"

ConVar r_pbr_light_cull( "r_pbr_light_cull", "1", FCVAR_CHEAT,
	"Skip lights outside each screen tile", true, 0, true, 1 );

namespace
{
const int kMaxSyntheticLights = 4096;
int g_SyntheticLights = 0;

struct LightCullEntry
{
	float nearDepth, farDepth;
	int source;
	int x0, y0, x1, y1;
};

CUtlVector<DX12LightCullLight> g_Sources;	// main-thread input scratch, reused across views
CUtlVector<DX12LightCullLight> g_Synthetic;	// synthetic gate lights, same lifetime
CUtlVector<LightCullEntry> g_Entries;		// depth-sort scratch, reused across views
CUtlVector<DX12LightRecordV1> g_Records;	// packet-owned output, stable until the next Build
CUtlVector<DX12ShadowSlotV1> g_ShadowSlots;
uint32 g_ZBins[DX12_LIGHT_ZBIN_COUNT];
CUtlVector<uint32> g_TileWords;
CUtlVector<uint32> g_TileAdd, g_TileRemove;	// per-row run boundaries of one 32-record group
DX12LightCullResult g_Result;
DX12LightCullStats g_Stats;

int EntryCompare( const LightCullEntry *a, const LightCullEntry *b )
{
	if ( a->nearDepth != b->nearDepth )
		return a->nearDepth < b->nearDepth ? -1 : 1;
	return a->source - b->source;
}

uint32 CountBits( uint32 value )
{
	value = value - ( ( value >> 1 ) & 0x55555555u );
	value = ( value & 0x33333333u ) + ( ( value >> 2 ) & 0x33333333u );
	value = ( value + ( value >> 4 ) ) & 0x0F0F0F0Fu;
	return ( value * 0x01010101u ) >> 24;
}

// The eight corners of the volume a light can reach: its cull sphere, or a spot's cone out to cullRadius.
void WindowCorners( const DX12LightCullLight &light, float radius, Vector corners[8] )
{
	const Vector origin( light.origin[0], light.origin[1], light.origin[2] );
	const bool spot = light.outerConeCos > -1.0f && light.outerConeCos < 1.0f;
	if ( !spot )
	{
		for ( int i = 0; i < 8; ++i )
			corners[i].Init( origin.x + ( i & 1 ? radius : -radius ), origin.y + ( i & 2 ? radius : -radius ),
				origin.z + ( i & 4 ? radius : -radius ) );
		return;
	}
	Vector forward( light.axis[0], light.axis[1], light.axis[2] );
	if ( forward.NormalizeInPlace() <= 0.0f )
	{
		for ( int i = 0; i < 8; ++i )
			corners[i] = origin;
		return;
	}
	Vector right, up;
	if ( fabsf( forward.z ) < 0.9f )
		right = CrossProduct( forward, Vector( 0, 0, 1 ) );
	else
		right = CrossProduct( forward, Vector( 1, 0, 0 ) );
	right.NormalizeInPlace();
	up = CrossProduct( forward, right );
	const float sinHalf = sqrtf( MAX( 1.0f - light.outerConeCos * light.outerConeCos, 0.0f ) );
	const float tanHalf = sinHalf / MAX( light.outerConeCos, 0.001f );
	const float base = radius * tanHalf;
	for ( int i = 0; i < 8; ++i )
	{
		const float distance = i & 4 ? radius : 0.0f;
		const Vector radial = right * ( i & 1 ? base : -base ) + up * ( i & 2 ? base : -base );
		corners[i] = origin + forward * distance + ( distance > 0.0f ? radial : Vector( 0, 0, 0 ) );
	}
}

bool ProjectPoint( const VMatrix &clip, const Vector &point, int width, int height, float &x, float &y )
{
	const float w = clip[3][0] * point.x + clip[3][1] * point.y + clip[3][2] * point.z + clip[3][3];
	if ( w <= 1e-4f )
		return false;
	x = ( clip[0][0] * point.x + clip[0][1] * point.y + clip[0][2] * point.z + clip[0][3] ) / w;
	y = ( clip[1][0] * point.x + clip[1][1] * point.y + clip[1][2] * point.z + clip[1][3] ) / w;
	x = ( 0.5f * x + 0.5f ) * width;
	y = ( 0.5f - 0.5f * y ) * height;
	return true;
}

// Conservative tile rectangle of the volume. False means the volume misses the view.
bool ProjectWindow( const DX12LightCullView &view, const Vector corners[8], LightCullEntry &entry )
{
	Vector forward = view.forward;
	const float nearPlane = view.zNear + 0.25f;
	float minX = FLT_MAX, minY = FLT_MAX, maxX = -FLT_MAX, maxY = -FLT_MAX;
	int projected = 0;
	for ( int i = 0; i < 8; ++i )
	{
		const float depthI = DotProduct( corners[i] - view.eye, forward );
		if ( depthI > nearPlane )
		{
			float x, y;
			if ( ProjectPoint( view.worldToClip, corners[i], view.width, view.height, x, y ) )
			{
				minX = MIN( minX, x ); maxX = MAX( maxX, x );
				minY = MIN( minY, y ); maxY = MAX( maxY, y );
				++projected;
			}
			continue;
		}
		for ( int j = 0; j < 8; ++j )
		{
			const float depthJ = DotProduct( corners[j] - view.eye, forward );
			if ( depthJ <= nearPlane || depthJ == depthI )
				continue;
			const float t = ( nearPlane - depthI ) / ( depthJ - depthI );
			const Vector point = corners[i] + ( corners[j] - corners[i] ) * t;
			float x, y;
			if ( ProjectPoint( view.worldToClip, point, view.width, view.height, x, y ) )
			{
				minX = MIN( minX, x ); maxX = MAX( maxX, x );
				minY = MIN( minY, y ); maxY = MAX( maxY, y );
				++projected;
			}
		}
	}
	if ( !projected )
		return false;
	const int tilesX = ( view.width + DX12_SHADOW_TILE_PIXELS - 1 ) / DX12_SHADOW_TILE_PIXELS;
	const int tilesY = ( view.height + DX12_SHADOW_TILE_PIXELS - 1 ) / DX12_SHADOW_TILE_PIXELS;
	// Reject against the padded rectangle before clamping: a volume entirely left of, above, right of or below the
	// viewport has no tile, and clamping it to the nearest edge would keep it in the border tiles. The 1-pixel pad
	// is a projection guard, so a rectangle ending exactly at an edge still overlaps the first/last tile.
	minX -= 1.0f;
	minY -= 1.0f;
	maxX += 1.0f;
	maxY += 1.0f;
	if ( maxX < 0.0f || minX > (float)view.width || maxY < 0.0f || minY > (float)view.height )
		return false;
	minX = clamp( minX, 0.0f, (float)view.width );
	minY = clamp( minY, 0.0f, (float)view.height );
	maxX = clamp( maxX, 0.0f, (float)view.width );
	maxY = clamp( maxY, 0.0f, (float)view.height );
	// A tile is in the rectangle when the half-open pixel range [x0*16, (x0+1)*16) intersects [minX, maxX].
	entry.x0 = MAX( (int)floorf( minX / DX12_SHADOW_TILE_PIXELS ), 0 );
	entry.y0 = MAX( (int)floorf( minY / DX12_SHADOW_TILE_PIXELS ), 0 );
	entry.x1 = MIN( (int)ceilf( maxX / DX12_SHADOW_TILE_PIXELS ), tilesX );
	entry.y1 = MIN( (int)ceilf( maxY / DX12_SHADOW_TILE_PIXELS ), tilesY );
	return entry.x0 < entry.x1 && entry.y0 < entry.y1;
}

struct LightConeWindow
{
	Vector axis;
	float cosine, sine;
};

bool GetConeWindow( const DX12LightRecordV1 &light, LightConeWindow &cone )
{
	if ( light.outerConeCos <= 0.0f )
		return false;
	cone.axis.Init( light.axis[0], light.axis[1], light.axis[2] );
	const float length = sqrtf( cone.axis.LengthSqr() );
	if ( length <= 0.0f )
		return false;
	cone.axis *= 1.0f / length;
	// Round outwards for the GPU's normalized receiver direction and the CPU's normalized plane.
	cone.cosine = clamp( light.outerConeCos / length - 0.0001f, 0.0f, 1.0f );
	cone.sine = sqrtf( 1.0f - cone.cosine * cone.cosine );
	return true;
}

float ConeReach( const LightConeWindow &cone, const Vector &normal )
{
	// The maximum is at the sphere pole, the cone rim, or the apex.
	const float d = DotProduct( normal, cone.axis );
	if ( d >= cone.cosine )
		return 1.0f;
	const float rim = cone.cosine * d + cone.sine * CrossProduct( normal, cone.axis ).Length();
	return MAX( 0.0f, rim );
}

// Test the range sphere (intersected with the cone for spots) against viewport split planes, not its enclosing box.
// Only change the mask: record indices, accumulation order and the uncull reference stay identical.
void TightenTileWindow( const DX12LightCullView &view, const DX12LightRecordV1 &light, LightCullEntry &entry )
{
	LightConeWindow cone;
	const bool conical = GetConeWindow( light, cone );
	// Keep the existing tile coverage for volumetric and projected lights. Their ray/cookie tests
	// are not interchangeable with the surface receiver's tests.
	if ( !conical && ( light.cullRadius == 0.0f ||
		( light.slots & ( DX12_LIGHT_SLOT_VOLUMETRIC | DX12_LIGHT_SLOT_PROJECTED ) ) != 0 ) )
		return;
	const Vector origin( light.origin[0], light.origin[1], light.origin[2] );
	const VMatrix &clip = view.worldToClip;
	const Vector w( clip[3][0], clip[3][1], clip[3][2] );
	for ( int dim = 0; dim < 2; ++dim )
	{
		int &first = dim ? entry.y0 : entry.x0;
		int &last = dim ? entry.y1 : entry.x1;
		if ( !conical && last - first <= 1 )
			continue;
		const float scale = ( dim ? -2.0f : 2.0f ) / ( dim ? view.height : view.width );
		const Vector row( clip[dim][0], clip[dim][1], clip[dim][2] );
		for ( int side = -1; side <= 1; side += 2 )
		{
			// Binary search from each edge. A negative support excludes the entire outer half-space,
			// not just the tested tile. Pad the split by one pixel as in ProjectWindow.
			int lo = first, hi = last;
			while ( lo < hi )
			{
				const int mid = ( lo + hi ) / 2;
				const int edge = ( mid + ( side < 0 ? 1 : 0 ) ) * DX12_SHADOW_TILE_PIXELS - side;
				const float ndc = edge * scale + ( dim ? 1.0f : -1.0f );
				const float sign = float( dim ? -side : side );
				Vector normal = ( row - w * ndc ) * sign;
				const float norm = sqrtf( normal.LengthSqr() );
				const float inverseNorm = 1.0f / norm;
				normal *= inverseNorm;
				const float offset = sign * ( clip[dim][3] - ndc * clip[3][3] ) * inverseNorm;
				const float distance = DotProduct( normal, origin ) + offset;
				const float reach = conical ? ConeReach( cone, normal ) : 1.0f;
				// Leave a quarter unit of slack for world-to-clip and depth reconstruction roundoff.
				const bool outside = distance + light.cullRadius * reach < -0.25f;
				const bool searchUpperHalf = side < 0 ? outside : !outside;
				if ( searchUpperHalf )
					lo = mid + 1;
				else
					hi = mid;
			}
			if ( side < 0 )
				first = lo;
			else
				last = lo;
		}
	}
}

void FillEntry( const DX12LightCullView &view, int source, const DX12LightCullLight &light, LightCullEntry &entry )
{
	if ( light.cullRadius == 0.0f )
	{
		entry.source = source;
		entry.nearDepth = -FLT_MAX;
		entry.farDepth = FLT_MAX;
		entry.x0 = entry.y0 = 0;
		entry.x1 = ( view.width + DX12_SHADOW_TILE_PIXELS - 1 ) / DX12_SHADOW_TILE_PIXELS;
		entry.y1 = ( view.height + DX12_SHADOW_TILE_PIXELS - 1 ) / DX12_SHADOW_TILE_PIXELS;
		return;
	}
	float radius = light.cullRadius;
	if ( !ShadowMap_IsFiniteFloat( radius ) || radius <= 0.0f )
		radius = 4096.0f;
	Vector corners[8];
	WindowCorners( light, radius, corners );
	const Vector origin( light.origin[0], light.origin[1], light.origin[2] );
	const bool enclosesEye = ( origin - view.eye ).LengthSqr() < radius * radius;
	entry.source = source;
	// The frozen sort key is the range sphere's near point; tightening must not reorder the light sum.
	const float sphereDepth = DotProduct( origin - view.eye, view.forward );
	entry.nearDepth = sphereDepth - radius;
	entry.farDepth = sphereDepth + radius;
	if ( entry.farDepth < view.zNear )
	{
		entry.x0 = entry.x1 = 0;
		entry.y0 = entry.y1 = 0;
		return;
	}
	if ( enclosesEye )
	{
		entry.x0 = entry.y0 = 0;
		entry.x1 = ( view.width + DX12_SHADOW_TILE_PIXELS - 1 ) / DX12_SHADOW_TILE_PIXELS;
		entry.y1 = ( view.height + DX12_SHADOW_TILE_PIXELS - 1 ) / DX12_SHADOW_TILE_PIXELS;
		return;
	}
	if ( !ProjectWindow( view, corners, entry ) )
	{
		entry.x0 = entry.x1 = 0;
		entry.y0 = entry.y1 = 0;
	}
}

void FillSynthetic( const DX12LightCullView &view, int index, int sourceIndex, DX12LightCullLight &light,
	LightCullEntry &entry )
{
	// A 32x32 lattice spread over the view at one depth, cycling through depth layers for larger counts.
	const int cell = index % 1024;
	const int layer = index / 1024;
	const float u = ( cell % 32 ) / 31.0f * 2.0f - 1.0f;
	const float v = ( cell / 32 ) / 31.0f * 2.0f - 1.0f;
	const float depth = 300.0f + layer * 400.0f;
	Vector origin = view.eye + view.forward * depth + view.right * ( u * depth * 0.7f ) + view.up * ( v * depth * 0.5f );
	memset( &light, 0, sizeof( light ) );
	light.origin[0] = origin.x; light.origin[1] = origin.y; light.origin[2] = origin.z;
	light.cullRadius = 140.0f + ( index % 7 ) * 30.0f;
	light.radiance[0] = light.radiance[1] = light.radiance[2] = 1.0f;
	light.outerConeCos = DX12_LIGHT_POINT_OUTER_CONE;
	light.innerConeCos = DX12_LIGHT_POINT_OUTER_CONE;
	light.constantAttn = 1.0f;
	light.exponent = 1.0f;
	light.capDist = 1.0e22f;
	light.owner = 0xFFFFFFFFu;
	FillEntry( view, sourceIndex, light, entry );
}

void LightCullSpawnCommand( const CCommand &args )
{
	int count = args.ArgC() > 1 ? atoi( args[1] ) : 1000;
	count = clamp( count, 0, kMaxSyntheticLights );
	g_SyntheticLights = count;
	Msg( "PbrLightCull: synthetic lights %d\n", count );
}

ConCommand r_pbr_light_cull_synthetic( "r_pbr_light_cull_synthetic", LightCullSpawnCommand,
	"Synthetic lights added to the view cull build for timing: <count> (0 off, 1000 is the culling gate); cheat",
	FCVAR_CHEAT );

void LightCullStatsCommand()
{
	uint64 bits = 0;
	const int64 words = (int64)g_Result.tileCount * g_Result.tileWordsPerTile;
	for ( int64 i = 0; i < words; ++i )
		bits += CountBits( g_TileWords[(int)i] );
	const float mean = g_Result.tileCount ? (float)bits / g_Result.tileCount : 0.0f;
	Msg( "PbrLightCull: lights=%u tiles=%ux%u meanTileBits=%.2f build=%.3f ms (fill=%.3f sort=%.3f table=%.3f "
		"tile=%.3f)\n", g_Stats.lights, g_Result.tilesX, g_Result.tilesY, mean, g_Stats.buildMilliseconds,
		g_Stats.fillMilliseconds, g_Stats.sortMilliseconds, g_Stats.tableMilliseconds, g_Stats.tileMilliseconds );
}

ConCommand r_pbr_light_cull_stats( "r_pbr_light_cull_stats", LightCullStatsCommand,
	"Show light counts per tile and culling time", FCVAR_NONE );
} // namespace

namespace LightCullDX12
{
DX12LightCullLight LocalLight( const DX12LightingSelectedLight &light, float cullRadius )
{
	DX12LightCullLight out = {};
	const bool spot = light.type == DX12_SHADOW_LIGHT_SPOT;
	memcpy( out.origin, light.origin, sizeof( out.origin ) );
	if ( spot ) memcpy( out.axis, light.direction, sizeof( out.axis ) );
	out.cullRadius = cullRadius;
	memcpy( out.radiance, light.radiance, sizeof( out.radiance ) );
	out.innerConeCos = spot ? light.innerConeCos : DX12_LIGHT_POINT_OUTER_CONE;
	out.outerConeCos = spot ? light.outerConeCos : DX12_LIGHT_POINT_OUTER_CONE;
	out.constantAttn = light.constantAttn;
	out.linearAttn = light.linearAttn;
	out.quadraticAttn = light.quadraticAttn;
	out.exponent = light.exponent;
	out.capDist = light.capDist;
	out.fadeStart = light.startFade;
	out.fadeEnd = light.endFade;
	out.owner = 0xFFFFFFFFu;
	return out;
}

DX12LightCullLight DirectionalLight( const Vector &travel, const Vector &radiance )
{
	DX12LightCullLight out = {};
	travel.CopyToArray( out.axis );
	radiance.CopyToArray( out.radiance );
	out.innerConeCos = out.outerConeCos = DX12_LIGHT_POINT_OUTER_CONE;
	out.owner = 0xFFFFFFFFu;
	return out;
}

DX12LightCullLight *Sources( int count )
{
	g_Sources.SetCountNonDestructively( count );
	return count ? g_Sources.Base() : NULL;
}

void Build( const DX12LightCullView &view, int sourceCount, const DX12ViewShadowSlots *slots )
{
	VPROF_BUDGET( "PbrLightCull", "Shadowmaps" );
	CFastTimer timer, stage;
	timer.Start();
	stage.Start();
	const int tilesX = ( view.width + DX12_SHADOW_TILE_PIXELS - 1 ) / DX12_SHADOW_TILE_PIXELS;
	const int tilesY = ( view.height + DX12_SHADOW_TILE_PIXELS - 1 ) / DX12_SHADOW_TILE_PIXELS;
	const int synthetic = g_SyntheticLights;
	g_Synthetic.SetCountNonDestructively( synthetic );
	g_Entries.SetCountNonDestructively( sourceCount + synthetic );
	int entryCount = 0;
	for ( int i = 0; i < sourceCount; ++i )
	{
		LightCullEntry entry;
		FillEntry( view, i, g_Sources[i], entry );
		if ( entry.x0 < entry.x1 && entry.y0 < entry.y1 )
			g_Entries[entryCount++] = entry;
	}
	for ( int i = 0; i < synthetic; ++i )
	{
		LightCullEntry entry;
		FillSynthetic( view, i, sourceCount + i, g_Synthetic[i], entry );
		if ( entry.x0 < entry.x1 && entry.y0 < entry.y1 )
			g_Entries[entryCount++] = entry;
	}
	g_Entries.SetCountNonDestructively( entryCount );
	stage.End();
	g_Stats.fillMilliseconds = (float)stage.GetDuration().GetMillisecondsF();
	stage.Start();
	g_Entries.Sort( EntryCompare );
	stage.End();
	g_Stats.sortMilliseconds = (float)stage.GetDuration().GetMillisecondsF();
	stage.Start();
	const int total = MIN( g_Entries.Count(), DX12_LIGHT_MAX_VIEW_LIGHTS );

	// Records in depth order. Slots are copied so the packet keeps no pointer into the atlas handoff.
	uint32 slotCount = slots && slots->slots ? slots->slotCount : 0;
	g_ShadowSlots.SetCountNonDestructively( slotCount );
	if ( slotCount )
		memcpy( g_ShadowSlots.Base(), slots->slots, slotCount * sizeof( DX12ShadowSlotV1 ) );
	g_Records.SetCountNonDestructively( total );
	const uint32 noSlot = DX12_LIGHT_SLOTS( DX12_LIGHT_SLOT_NONE, DX12_LIGHT_SLOT_NONE, 0 );
	for ( int i = 0; i < total; ++i )
	{
		const LightCullEntry &entry = g_Entries[i];
		const DX12LightCullLight &source =
			entry.source < sourceCount ? g_Sources[entry.source] : g_Synthetic[entry.source - sourceCount];
		DX12LightRecordV1 &record = g_Records[i];
		memcpy( record.origin, source.origin, sizeof( record.origin ) );
		record.cullRadius = source.cullRadius == 0.0f ? 0.0f :
			ShadowMap_IsFiniteFloat( source.cullRadius ) && source.cullRadius > 0.0f ? source.cullRadius : 4096.0f;
		memcpy( record.axis, source.axis, sizeof( record.axis ) );
		record.outerConeCos = source.outerConeCos;
		memcpy( record.radiance, source.radiance, sizeof( record.radiance ) );
		record.innerConeCos = source.innerConeCos;
		record.constantAttn = source.constantAttn;
		record.linearAttn = source.linearAttn;
		record.quadraticAttn = source.quadraticAttn;
		record.exponent = source.exponent != 0.0f ? source.exponent : 1.0f;
		record.capDist = source.capDist != 0.0f ? source.capDist : 1.0e22f;
		record.fadeStart = source.fadeStart;
		record.fadeEnd = source.fadeEnd;
		record.slots = slots && slots->lightSlots && source.owner < slots->lightSlotCount ?
			slots->lightSlots[source.owner] : noSlot;
	}

	// Keep the sphere sort order, but bound each ordinary spotlight's depth by its sphere/cone intersection.
	const int words = ( total + 31 ) / 32;
	const bool cull = r_pbr_light_cull.GetBool();
	float farDepth = 1.0f;
	for ( int i = 0; i < total; ++i )
		if ( g_Entries[i].farDepth != FLT_MAX ) farDepth = MAX( farDepth, g_Entries[i].farDepth );
	farDepth = MAX( farDepth, view.zNear + 1.0f );
	const float binsPerUnit = DX12_LIGHT_ZBIN_COUNT / farDepth;
	// Sweep the first and last index whose depth interval can reach each bin. Every bin still names one
	// inclusive record range, including any holes, without changing the order of records inside it.
	int nearIndex[DX12_LIGHT_ZBIN_COUNT], farIndex[DX12_LIGHT_ZBIN_COUNT];
	for ( int i = 0; i < DX12_LIGHT_ZBIN_COUNT; ++i )
		nearIndex[i] = farIndex[i] = -1;
	for ( int i = 0; i < total; ++i )
	{
		const LightCullEntry &entry = g_Entries[i];
		const DX12LightRecordV1 &light = g_Records[i];
		float nearDepth = entry.nearDepth, lightFar = entry.farDepth;
		LightConeWindow cone;
		if ( cull && light.cullRadius > 0.0f && ( light.slots & DX12_LIGHT_SLOT_PROJECTED ) == 0 &&
			GetConeWindow( light, cone ) )
		{
			const Vector origin( light.origin[0], light.origin[1], light.origin[2] );
			const float centerDepth = DotProduct( origin - view.eye, view.forward );
			// Match the tile guard for camera/receiver reconstruction roundoff.
			const float nearReach = light.cullRadius * ConeReach( cone, -view.forward );
			const float farReach = light.cullRadius * ConeReach( cone, view.forward );
			nearDepth = MAX( nearDepth, centerDepth - nearReach - 0.25f );
			lightFar = MIN( lightFar, centerDepth + farReach + 0.25f );
		}
		const int nearBin = clamp( (int)floorf( MAX( nearDepth, 0.0f ) * binsPerUnit ), 0, DX12_LIGHT_ZBIN_COUNT - 1 );
		const int farBin = lightFar == FLT_MAX ? DX12_LIGHT_ZBIN_COUNT - 1 :
			clamp( (int)floorf( MAX( lightFar, 0.0f ) * binsPerUnit ), 0, DX12_LIGHT_ZBIN_COUNT - 1 );
		nearIndex[nearBin] = i;
		if ( farIndex[farBin] < 0 )
			farIndex[farBin] = i;
	}
	int firstRun = -1;
	for ( int bin = DX12_LIGHT_ZBIN_COUNT - 1; bin >= 0; --bin )
	{
		if ( farIndex[bin] >= 0 )
			firstRun = firstRun < 0 ? farIndex[bin] : MIN( firstRun, farIndex[bin] );
		farIndex[bin] = firstRun;
	}
	int nearLast = -1;
	for ( int bin = 0; bin < DX12_LIGHT_ZBIN_COUNT; ++bin )
	{
		nearLast = MAX( nearLast, nearIndex[bin] );
		if ( !cull && total )
			g_ZBins[bin] = 0 | ( ( total - 1 ) << 16 );
		else if ( farIndex[bin] < 0 || farIndex[bin] > nearLast )
			g_ZBins[bin] = DX12_LIGHT_ZBIN_EMPTY;
		else
			g_ZBins[bin] = (uint32)farIndex[bin] | ( (uint32)nearLast << 16 );
	}

	stage.End();
	g_Stats.tableMilliseconds = (float)stage.GetDuration().GetMillisecondsF();
	stage.Start();
	// One bit per record per 16-pixel tile, in row order.
	const int tileCount = tilesX * tilesY;
	const int64 tileWordCount = (int64)tileCount * words;
	if ( tileWordCount > INT_MAX )
	{
		memset( &g_Result, 0, sizeof( g_Result ) );
		g_Stats.lights = 0;
		timer.End();
		g_Stats.buildMilliseconds = (float)timer.GetDuration().GetMillisecondsF();
		return;
	}
	g_TileWords.SetCountNonDestructively( (int)tileWordCount );
	if ( words )
	{
		if ( !cull )
			memset( g_TileWords.Base(), 0xFF, (size_t)tileCount * words * sizeof( uint32 ) );
		else
		{
			memset( g_TileWords.Base(), 0, (size_t)tileCount * words * sizeof( uint32 ) );
			// Up to eight 32-record groups at a time: mark each light's row runs in a small tile-width
			// difference array, then sweep x once and write the adjacent words of the tile together.
			// The alternative (a strided store per light per tile) walks the whole table once per record
			// and dominated the build.
			const int kWordsPerPass = 8, stride = tilesX + 1;
			const int passSize = stride * tilesY * kWordsPerPass;
			g_TileAdd.SetCountNonDestructively( passSize );
			g_TileRemove.SetCountNonDestructively( passSize );
			for ( int firstWord = 0; firstWord < words; firstWord += kWordsPerPass )
			{
				const int passWords = MIN( kWordsPerPass, words - firstWord );
				const int passCells = stride * tilesY * passWords;
				memset( g_TileAdd.Base(), 0, (size_t)passCells * sizeof( uint32 ) );
				memset( g_TileRemove.Base(), 0, (size_t)passCells * sizeof( uint32 ) );
				const int first = firstWord * 32, last = MIN( first + passWords * 32, total );
				for ( int i = first; i < last; ++i )
				{
					LightCullEntry &entry = g_Entries[i];
					TightenTileWindow( view, g_Records[i], entry );
					if ( entry.x0 == entry.x1 || entry.y0 == entry.y1 )
						continue;
					const int offset = i - first, group = offset >> 5;
					const uint32 bit = 1u << ( offset & 31 );
					for ( int ty = entry.y0; ty < entry.y1; ++ty )
					{
						const int row = ( ty * stride ) * passWords + group;
						g_TileAdd[row + entry.x0 * passWords] |= bit;
						g_TileRemove[row + entry.x1 * passWords] |= bit;
					}
				}
				for ( int ty = 0; ty < tilesY; ++ty )
				{
					uint32 mask[kWordsPerPass] = {};
					for ( int tx = 0; tx < tilesX; ++tx )
					{
						const int at = ( ty * stride + tx ) * passWords;
						uint32 *out = g_TileWords.Base() + ( (size_t)ty * tilesX + tx ) * words + firstWord;
						for ( int w = 0; w < passWords; ++w )
						{
							mask[w] = ( mask[w] & ~g_TileRemove[at + w] ) | g_TileAdd[at + w];
							out[w] = mask[w];
						}
					}
				}
			}
		}
	}
	g_Result.records = g_Records.Base();
	g_Result.recordCount = (uint32)total;
	g_Result.shadowSlots = g_ShadowSlots.Base();
	g_Result.shadowSlotCount = slotCount;
	g_Result.zbins = g_ZBins;
	g_Result.tileWords = words ? g_TileWords.Base() : NULL;
	g_Result.tileCount = (uint32)tileCount;
	g_Result.tileWordsPerTile = (uint32)words;
	g_Result.binsPerUnit = binsPerUnit;
	g_Result.tilesX = (uint32)tilesX;
	g_Result.tilesY = (uint32)tilesY;

	stage.End();
	g_Stats.tileMilliseconds = (float)stage.GetDuration().GetMillisecondsF();
	g_Stats.lights = (uint32)total;
	timer.End();
	g_Stats.buildMilliseconds = (float)timer.GetDuration().GetMillisecondsF();
}

const DX12LightCullResult &Result()
{
	return g_Result;
}

const DX12LightCullStats &Stats()
{
	return g_Stats;
}

void ApplyToPacket( DX12LightingViewPacketV2 &packet )
{
	packet.records = g_Result.records;
	packet.recordCount = g_Result.recordCount;
	packet.shadowSlots = g_Result.shadowSlots;
	packet.shadowSlotCount = g_Result.shadowSlotCount;
	packet.zbins = g_Result.recordCount ? g_Result.zbins : NULL;
	packet.tileWords = g_Result.tileWords;
	packet.tileCount = g_Result.tileCount;
	packet.constants.cShadowView1[0] = g_Result.tilesX;
	packet.constants.cShadowView1[1] = g_Result.tilesY;
	packet.constants.cShadowView1[2] = g_Result.recordCount;
	uint32 binsPerUnit;
	memcpy( &binsPerUnit, &g_Result.binsPerUnit, sizeof( binsPerUnit ) );
	packet.constants.cSunIdentity[2] = g_Result.tileWordsPerTile;
	packet.constants.cSunIdentity[3] = binsPerUnit;
}

void Shutdown()
{
	g_Sources.RemoveAll();
	g_Synthetic.RemoveAll();
	g_Entries.RemoveAll();
	g_Records.RemoveAll();
	g_ShadowSlots.RemoveAll();
	g_TileWords.RemoveAll();
	g_TileAdd.RemoveAll();
	g_TileRemove.RemoveAll();
	memset( g_ZBins, 0, sizeof( g_ZBins ) );
	memset( &g_Result, 0, sizeof( g_Result ) );
	memset( &g_Stats, 0, sizeof( g_Stats ) );
	g_SyntheticLights = 0;
}
} // namespace LightCullDX12
