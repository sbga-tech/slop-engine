// Runtime lights of a view, lighting ABI 7 (ishaderapidx12lighting.h, L4D2_LIGHTING_REDESIGN.md 6.3): the compact
// light records, the shadow chart slots they point at, and the two culling tables that say which records can reach
// a pixel. Stage-neutral and self-contained: the deferred pass and the forward variant share one light loop built on
// these accessors. Records are sorted by view depth, so a pixel's depth bin names one index range, and its
// 16-pixel tile holds one bit per record; the candidates are the tile bits inside the bin's range.
// Space 2 also holds the textures the slots address: t0 static atlas, t1 work page, t2 cascade atlas, t3 static sun.
#ifndef PBR_LIGHT_RECORD_HLSLI
#define PBR_LIGHT_RECORD_HLSLI

// DX12LightRecordV1, 80 bytes. Rows are read in order; a failed range or cone test loads nothing further.
struct PBRLightRecord
{
	float4 originRadius;   // origin and radius; a zero radius is an unbounded directional light
	float4 axisOuter;      // light -> receiver axis and outer cone cos (no cone for a point/directional light)
	float4 radianceInner;  // styled radiance, inner cone cos
	float4 attenuationExp; // constant, linear, quadratic, cone exponent
	float3 capFade;        // capDist (negative: diffuse only), fadeStart, fadeEnd
	uint slots;            // PBR_LIGHT_SLOT_*
};

// DX12ShadowSlotV1, 96 bytes: one chart face in the static atlas or the work page.
struct PBRShadowSlot
{
	float4 worldToClip[4];     // rows; clip = dot( row, float4( world, 1 ) )
	uint4 rect;                // x, y, size in texels, 0
	float4 depthPlaneWeight;   // depthNear, depthFar, planeToTexel, overlay weight
};

StructuredBuffer<PBRLightRecord> g_LightRecords : register( t4, space2 );
StructuredBuffer<PBRShadowSlot> g_LightShadowSlots : register( t5, space2 );
StructuredBuffer<uint> g_LightZBins : register( t6, space2 );
StructuredBuffer<uint> g_LightTileWords : register( t7, space2 );

#define PBR_LIGHT_ZBIN_COUNT 512u
#define PBR_LIGHT_TILE_PIXELS 16.0
#define PBR_LIGHT_SLOT_NONE 0x3fffu
#define PBR_LIGHT_SLOT_OVERLAY_SHIFT 14u
#define PBR_LIGHT_SLOT_CUBE 0x10000000u
#define PBR_LIGHT_SLOT_VOLUMETRIC 0x20000000u
#define PBR_LIGHT_SLOT_VOLUMETRIC_BEAM 0x40000000u
#define PBR_LIGHT_SLOT_PROJECTED 0x80000000u
#define PBR_LIGHT_POINT_OUTER_CONE -2.0

// The candidate records of one pixel. first > last: none.
struct PBRLightCull
{
	uint first; // inclusive record index range of the pixel's depth bin
	uint last;
	uint tile;  // first word of the pixel's tile
};

// tile = uint2( ( svPosition.xy - cShadowViewport.xy ) / PBR_LIGHT_TILE_PIXELS ); viewDepth = dot( positionWS -
// cEyePosition.xyz, cViewForward.xyz ); tilesX = cShadowView1.x; tileWords = cSunIdentity.z;
// binsPerUnit = asfloat( cSunIdentity.w ) of the view's DX12LightingViewConstantsV1.
PBRLightCull PBR_BeginLightCull( uint2 tile, float viewDepth, uint tilesX, uint tileWords, float binsPerUnit )
{
	uint bin = min( uint( max( viewDepth, 0.0 ) * binsPerUnit ), PBR_LIGHT_ZBIN_COUNT - 1u );
	uint range = g_LightZBins[bin];
	PBRLightCull cull;
	cull.first = range & 0xffffu;
	cull.last = range >> 16u;
	cull.tile = ( tile.y * tilesX + tile.x ) * tileWords;
	return cull;
}

// The words to walk: PBR_LightCullFirstWord .. PBR_LightCullLastWord, only while cull.first <= cull.last.
uint PBR_LightCullFirstWord( PBRLightCull cull )
{
	return cull.first >> 5u;
}
uint PBR_LightCullLastWord( PBRLightCull cull )
{
	return cull.last >> 5u;
}

// Candidates among records 32 * word .. 32 * word + 31; bit b is record 32 * word + b. word must lie in the range
// above.
uint PBR_LightCullWord( PBRLightCull cull, uint word )
{
	uint base = word << 5u;
	uint low = max( cull.first, base ) - base;
	uint high = min( cull.last, base + 31u ) - base;
	return g_LightTileWords[cull.tile + word] & ( 0xffffffffu << low ) & ( 0xffffffffu >> ( 31u - high ) );
}

// Row 0. A directional reaches the whole view and uses its own axis instead of an emitter position.
bool PBR_LightInRange( float4 originRadius, float3 P, out float3 offset, out float distanceSquared )
{
	if ( originRadius.w == 0.0 )
	{
		offset = 0.0;
		distanceSquared = 0.0;
		return true;
	}
	offset = originRadius.xyz - P;
	distanceSquared = dot( offset, offset );
	return distanceSquared > 0.0 && distanceSquared < originRadius.w * originRadius.w;
}

float3 PBR_LightDirection( float4 axisOuter, float3 offset, float distanceSquared )
{
	return distanceSquared > 0.0 ? offset * rsqrt( distanceSquared ) : -axisOuter.xyz;
}

bool PBR_LightIsSpot( float4 axisOuter )
{
	return axisOuter.w >= -1.0;
}

// Row 1. L = receiver to light, unit. A point light has a zero axis and passes.
bool PBR_LightInCone( float4 axisOuter, float3 L, out float coneDot )
{
	coneDot = -dot( L, axisOuter.xyz );
	return coneDot > axisOuter.w;
}

// ShadowMap_RuntimeWindow (shadowmap_bsp.h): the share of the light that is not baked at this distance.
float PBR_LightWindow( float distanceSquared, float cullRadius )
{
	float ratio2 = distanceSquared / ( cullRadius * cullRadius );
	float edge = saturate( 1.0 - ratio2 * ratio2 );
	return edge * edge;
}

// Unshadowed radiance of a record that passed both tests: the baker's falloff (ReSTIR_BakedLocalRadiance) times the
// window. The record stores an authored cone exponent of 0 as 1.
float3 PBR_LightRadiance( PBRLightRecord light, float distanceSquared, float coneDot, bool editorPreview )
{
	if ( light.originRadius.w == 0.0 )
		return light.radianceInner.rgb;
	float clampedDistance = max( sqrt( distanceSquared ), 1.0 );
	float evaluationDistance = min( clampedDistance, abs( light.capFade.x ) );
	float denominator = light.attenuationExp.x + evaluationDistance * light.attenuationExp.y +
		evaluationDistance * evaluationDistance * light.attenuationExp.z;
	float falloff = denominator > 0.0 ? 1.0 / denominator : 0.0;
	[branch] if ( PBR_LightIsSpot( light.axisOuter ) )
	{
		float cone = saturate( ( coneDot - light.axisOuter.w ) / ( light.radianceInner.w - light.axisOuter.w ) );
		if ( light.attenuationExp.w != 1.0 )
			cone = pow( cone, light.attenuationExp.w );
		falloff *= coneDot * cone;
	}
	[branch] if ( light.capFade.z > light.capFade.y )
	{
		float t = 1.0 - saturate( ( clampedDistance - light.capFade.y ) / ( light.capFade.z - light.capFade.y ) );
		falloff *= t * t * t * ( t * ( t * 6.0 - 15.0 ) + 10.0 );
	}
	// Preview owns the entire direct term. The bake's window only partitions light with its baked remainder.
	const float window = editorPreview ? 1.0 : PBR_LightWindow( distanceSquared, light.originRadius.w );
	return light.radianceInner.rgb * ( falloff * window );
}

// Hammer's preview of a light that the bake puts in the lightmap: no highlight, as in the game.
bool PBR_LightDiffuseOnly( PBRLightRecord light )
{
	return light.capFade.x < 0.0;
}

// First static chart slot of the light, PBR_LIGHT_SLOT_NONE for an unshadowed light.
uint PBR_LightStaticSlot( uint slots )
{
	return slots & PBR_LIGHT_SLOT_NONE;
}

// First overlay (moving casters, top-N lights) slot, PBR_LIGHT_SLOT_NONE outside the top N.
uint PBR_LightOverlaySlot( uint slots )
{
	return ( slots >> PBR_LIGHT_SLOT_OVERLAY_SHIFT ) & PBR_LIGHT_SLOT_NONE;
}

// Face of a chart that holds the direction light -> receiver: +X, -X, +Y, -Y, +Z, -Z for a cube, else 0.
uint PBR_LightSlotFace( uint slots, float3 lightToReceiver )
{
	float3 a = abs( lightToReceiver );
	uint face = lightToReceiver.z >= 0.0 ? 4u : 5u;
	if ( a.x >= a.y && a.x >= a.z )
		face = lightToReceiver.x >= 0.0 ? 0u : 1u;
	else if ( a.y >= a.z )
		face = lightToReceiver.y >= 0.0 ? 2u : 3u;
	return ( slots & PBR_LIGHT_SLOT_CUBE ) != 0u ? face : 0u;
}

// Projects a world position into a chart slot: xy = texel coordinates in the slot's texture, z = compare depth in
// [0,1]. False behind the chart's projection or outside the slot.
bool PBR_ShadowSlotProject( uint slot, float3 positionWS, out float3 texelDepth )
{
	float4 p = float4( positionWS, 1.0 );
	float4 clip;
	clip.x = dot( g_LightShadowSlots[slot].worldToClip[0], p );
	clip.y = dot( g_LightShadowSlots[slot].worldToClip[1], p );
	clip.z = dot( g_LightShadowSlots[slot].worldToClip[2], p );
	clip.w = dot( g_LightShadowSlots[slot].worldToClip[3], p );
	uint4 rect = g_LightShadowSlots[slot].rect;
	float3 projected = clip.w > 0.0 ? clip.xyz / clip.w : float3( 2.0, 2.0, 0.0 );
	float2 uv = projected.xy * float2( 0.5, -0.5 ) + 0.5;
	texelDepth = float3( float2( rect.xy ) + uv * float( rect.z ), projected.z );
	return all( uv >= 0.0 ) && all( uv <= 1.0 ) && projected.z >= 0.0 && projected.z <= 1.0;
}

#endif
