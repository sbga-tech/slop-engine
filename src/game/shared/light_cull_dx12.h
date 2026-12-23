// Per-view light culling for lighting ABI 7: the view's runtime lights sorted by depth, their compact
// DX12LightRecordV1 rows, the chart slots they reference, the 512 depth-bin ranges and the 16-pixel tile words.
// The client fills the source list from the map's runtime lights and editor lights; this file owns the build.
#ifndef LIGHT_CULL_DX12_H
#define LIGHT_CULL_DX12_H

#include "mathlib/vmatrix.h"
#include "mathlib/vector.h"
#include "shaderapi/ishaderapidx12lighting.h"
#include "tier1/utlvector.h"

// One light the view builder consumes. Radiance is already styled and scaled by the chart fade-in weight; the
// builder never reads engine state. Axis is light -> receiver and is zero for a point light.
struct DX12LightCullLight
{
	float origin[3];
	float axis[3];
	float cullRadius;			// ShadowMap_RuntimeWindow's zero point; 0 for a directional light
	float radiance[3];
	float innerConeCos, outerConeCos;
	float constantAttn, linearAttn, quadraticAttn, exponent;
	float capDist, fadeStart, fadeEnd;	// negative capDist: diffuse only
	uint32 owner;				// g_Locals index, or g_Locals.Count() + editor index; ~0 has no chart
};

struct DX12LightCullView
{
	Vector eye, forward, right, up;
	VMatrix worldToClip;
	int width, height;
	float zNear;
};

struct DX12LightCullStats
{
	uint32 lights;				// records written by the last build
	float buildMilliseconds;	// CPU time of the last build
	float fillMilliseconds;		// cull input and tile rects
	float sortMilliseconds;		// depth sort
	float tableMilliseconds;	// records, slots and depth bins
	float tileMilliseconds;		// tile words and the mean
};

struct DX12LightCullResult
{
	DX12LightRecordV1 *records;
	uint32 recordCount;
	DX12ShadowSlotV1 *shadowSlots;
	uint32 shadowSlotCount;
	uint32 *zbins;
	uint32 *tileWords;
	uint32 tileCount;
	uint32 tileWordsPerTile;
	float binsPerUnit;
	uint32 tilesX, tilesY;
};

namespace LightCullDX12
{
// Unstyled source entries with no chart owner.
DX12LightCullLight LocalLight( const DX12LightingSelectedLight &light, float cullRadius );
DX12LightCullLight DirectionalLight( const Vector &travel, const Vector &radiance );
// Main thread. Resizes and returns the per-view source buffer; only the first count entries are consumed.
DX12LightCullLight *Sources( int count );
// Main thread. Builds the records, slots, depth bins and tile words for one view. slots may be NULL.
void Build( const DX12LightCullView &view, int sourceCount, const DX12ViewShadowSlots *slots );
const DX12LightCullResult &Result();
const DX12LightCullStats &Stats();
// Copies the culling fields into a view packet; the packet borrows the result until the next Build.
void ApplyToPacket( DX12LightingViewPacketV2 &packet );
void Shutdown();
} // namespace LightCullDX12

#endif // LIGHT_CULL_DX12_H
