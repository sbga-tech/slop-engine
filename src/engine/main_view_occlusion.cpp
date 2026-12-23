// Rasterize a bounded set of safe BSP faces for the main camera's prop/studio visibility tests.
#include "render_pch.h"
#include "main_view_occlusion.h"
#include "icvar.h"
#include "tier0/threadtools.h"
#include "tier1/strtools.h"
#include "../thirdparty/masked_occlusion_culling/MaskedOcclusionCulling.h"

#include "tier0/memdbgon.h"

extern ConVar r_occlusion;

namespace MainViewOcclusion
{
namespace
{
ConVar r_worldocclusion( "r_worldocclusion", "1", 0,
	"Main camera static-world occlusion: 0 off, 1 cull props/studio models, 2 measure without culling." );

constexpr int kWidth = 512;
constexpr int kHeight = 288;
constexpr int kMinWorldFaces = 1024;
constexpr int kMaxCandidates = 1536;
constexpr int kMaxTriangles = 512;
constexpr int kBatchSize = 256;
constexpr int kMaxFaceVertices = 48;
constexpr float kWorldMargin = 2.0f;
// Inset coverage by more than a cell in each axis, then pad queries by an additional cell.
constexpr float kCellX = 2.0f / kWidth;
constexpr float kCellY = 2.0f / kHeight;
constexpr float kMinScreenArea = 96.0f * kCellX * kCellY;
constexpr int kViewSerialShift = 8;
constexpr int kViewIdMask = ( 1 << kViewSerialShift ) - 1;
constexpr int kViewSerialMask = ( kViewTokenBit - 1 ) >> kViewSerialShift;

struct MaterialEntry_t
{
	IMaterial *m_pMaterial;
	bool m_bOpaque;
};

struct Counters_t
{
	uint64 m_nBuiltViews;
	uint64 m_nWetViews;
	uint64 m_nFaces;
	uint64 m_nTriangles;
	uint64 m_nTests;
	uint64 m_nOccluded;
};

// Main render thread only. World jobs may collect only when the client executes them synchronously here.
struct OcclusionState_t
{
	MaskedOcclusionCulling *m_pBuffer;
	const ConVar *m_pDrawOpaqueWorld;
	const ConVar *m_pBuildingCubemaps;
	VMatrix m_WorldToClip;
	float m_flNear;
	float m_flFar;
	bool m_bActive;
	bool m_bReady;
	int m_nViewSerial;
	int m_nCandidates;
	int m_nFaces;
	int m_nTriangles;
	int m_nBatchVertices;
	int m_nBatchTriangles;
	Vector4D m_Vertices[kBatchSize];
	unsigned int m_Indices[3 * kBatchSize];
	MaterialEntry_t m_Materials[64];
	Counters_t m_Counters;
};

OcclusionState_t s_State;

bool IsSafeMaterial( IMaterial *pMaterial )
{
	if ( IsErrorMaterial( pMaterial ) || pMaterial->HasProxy() )
		return false;

	// Only shaders known to draw a solid, depth-writing world pass. An unknown shader can discard or move pixels
	// without being classified as translucent by the engine.
	const char *pShader = pMaterial->GetShaderName();
	if ( V_stricmp( pShader, "LightmappedGeneric" ) && V_stricmp( pShader, "PBR_LightmappedGeneric" ) )
		return false;

	constexpr auto kUnsafeFlags = static_cast<MaterialVarFlags_t>( MATERIAL_VAR_NO_DRAW | MATERIAL_VAR_VERTEXALPHA |
		MATERIAL_VAR_ADDITIVE | MATERIAL_VAR_PSEUDO_TRANSLUCENT | MATERIAL_VAR_ZNEARER | MATERIAL_VAR_IGNOREZ |
		MATERIAL_VAR_DECAL | MATERIAL_VAR_TRANSLUCENT | MATERIAL_VAR_MULTIPLY | MATERIAL_VAR_WIREFRAME |
		MATERIAL_VAR_ALLOWALPHATOCOVERAGE );
	return !pMaterial->GetMaterialVarFlag( kUnsafeFlags ) && pMaterial->GetAlphaModulation() == 1.0f &&
		!pMaterial->IsAlphaTested() && !pMaterial->IsTranslucent() &&
		!pMaterial->NeedsPowerOfTwoFrameBufferTexture( false ) && !pMaterial->NeedsFullFrameBufferTexture( false );
}

bool IsSafeSurface( SurfaceHandle_t surfID )
{
	constexpr uint32 kUnsafeFlags = SURFDRAW_NODRAW | SURFDRAW_SKY | SURFDRAW_TRANS | SURFDRAW_ALPHATEST |
		SURFDRAW_DYNAMIC | SURFDRAW_HAS_DISP | SURFDRAW_HAS_PRIMS | SURFDRAW_WATERSURFACE | SURFDRAW_UNDERWATER;
	if ( MSurf_Flags( surfID ) & kUnsafeFlags )
		return false;

	IMaterial *pMaterial = MSurf_TexInfo( surfID )->material;
	const size_t i = ( reinterpret_cast<uintptr_t>( pMaterial ) >> 4 ) & ( ARRAYSIZE( s_State.m_Materials ) - 1 );
	MaterialEntry_t &entry = s_State.m_Materials[i];
	if ( entry.m_pMaterial != pMaterial )
	{
		entry.m_pMaterial = pMaterial;
		entry.m_bOpaque = IsSafeMaterial( pMaterial );
	}
	return entry.m_bOpaque;
}

void FlushTriangles()
{
	if ( s_State.m_nBatchTriangles == 0 )
		return;

	s_State.m_pBuffer->RenderTriangles( s_State.m_Vertices[0].Base(), s_State.m_Indices, s_State.m_nBatchTriangles,
		nullptr, MaskedOcclusionCulling::BACKFACE_NONE );
	s_State.m_nBatchVertices = 0;
	s_State.m_nBatchTriangles = 0;
}

void AddPolygon( SurfaceHandle_t surfID, int nVertices )
{
	Vector2D polygon[kMaxFaceVertices];
	Vector2D vCenter( 0.0f, 0.0f );
	Vector2D vMin( FLT_MAX, FLT_MAX ), vMax( -FLT_MAX, -FLT_MAX );
	float flFarthestW = 0.0f;
	const unsigned int *pIndices = host_state.worldbrush->vertindices + MSurf_FirstVertIndex( surfID );
	const mvertex_t *pVertices = host_state.worldbrush->vertexes;
	for ( int i = 0; i < nVertices; ++i )
	{
		const Vector &v = pVertices[pIndices[i]].position;
		Vector4D clip;
		s_State.m_WorldToClip.V4Mul( Vector4D( v.x, v.y, v.z, 1.0f ), clip );
		// Positive w is camera-space depth for the admitted perspective views. Ignore near/far crossings.
		if ( clip.w <= s_State.m_flNear + kWorldMargin || clip.w >= s_State.m_flFar - kWorldMargin )
			return;
		const float flInvW = 1.0f / clip.w;
		const Vector2D vNdc( clip.x * flInvW, clip.y * flInvW );
		if ( !vNdc.IsValid() )
			return;
		polygon[i] = vNdc;
		vCenter += vNdc;
		vMin.x = MIN( vMin.x, vNdc.x );
		vMin.y = MIN( vMin.y, vNdc.y );
		vMax.x = MAX( vMax.x, vNdc.x );
		vMax.y = MAX( vMax.y, vNdc.y );
		flFarthestW = MAX( flFarthestW, clip.w );
	}

	const float flWidth = MIN( vMax.x, 1.0f ) - MAX( vMin.x, -1.0f );
	const float flHeight = MIN( vMax.y, 1.0f ) - MAX( vMin.y, -1.0f );
	if ( flWidth <= 0.0f || flHeight <= 0.0f || flWidth * flHeight < kMinScreenArea )
		return;

	// Convex BSP faces use a triangle fan. Contract the complete face, not its triangles, so fan diagonals do not
	// become holes. Every contracted edge leaves room for a whole raster cell plus projection/raster rounding.
	vCenter /= static_cast<float>( nVertices );
	float flInset = 0.0f;
	float flWinding = 0.0f;
	for ( int i = 0, j = nVertices - 1; i < nVertices; j = i++ )
	{
		const Vector2D edge = polygon[i] - polygon[j];
		const float flFootprint = 1.5f * ( fabsf( edge.x ) * kCellY + fabsf( edge.y ) * kCellX );
		if ( flFootprint == 0.0f )
			continue;
		const Vector2D toCenter = vCenter - polygon[j];
		const float flSide = edge.x * toCenter.y - edge.y * toCenter.x;
		if ( fabsf( flSide ) <= flFootprint || ( flWinding != 0.0f && ( flSide < 0.0f ) != ( flWinding < 0.0f ) ) )
			return;
		flWinding = flSide;
		flInset = MAX( flInset, flFootprint / fabsf( flSide ) );
	}

	const int nTriangles = nVertices - 2;
	if ( s_State.m_nBatchVertices + nVertices > kBatchSize || s_State.m_nBatchTriangles + nTriangles > kBatchSize )
		FlushTriangles();

	// Flat depth at the farthest vertex (plus a bias) cannot hide anything the real, sloping face would not hide.
	const float flDepth = flFarthestW + kWorldMargin;
	const float flScale = 1.0f - flInset;
	const unsigned int nBase = static_cast<unsigned int>( s_State.m_nBatchVertices );
	for ( int i = 0; i < nVertices; ++i )
	{
		const Vector2D v = vCenter + ( polygon[i] - vCenter ) * flScale;
		s_State.m_Vertices[s_State.m_nBatchVertices++].Init( v.x * flDepth, v.y * flDepth, 0.0f, flDepth );
	}

	for ( int i = 2; i < nVertices; ++i )
	{
		unsigned int *pTriangle = &s_State.m_Indices[3 * s_State.m_nBatchTriangles++];
		pTriangle[0] = nBase;
		pTriangle[1] = nBase + static_cast<unsigned int>( i - 1 );
		pTriangle[2] = nBase + static_cast<unsigned int>( i );
	}

	++s_State.m_nFaces;
	s_State.m_nTriangles += nTriangles;
}
}

void LevelInit()
{
	s_State.m_pDrawOpaqueWorld = g_pCVar->FindVar( "r_drawopaqueworld" );
	s_State.m_pBuildingCubemaps = g_pCVar->FindVar( "building_cubemaps" );
	s_State.m_Counters = {};
	if ( host_state.worldbrush->numsurfaces < kMinWorldFaces || s_State.m_pBuffer )
		return;

	s_State.m_pBuffer = MaskedOcclusionCulling::Create();
	if ( s_State.m_pBuffer )
		s_State.m_pBuffer->SetResolution( kWidth, kHeight );
}

void LevelShutdown()
{
	s_State.m_bActive = false;
	s_State.m_bReady = false;
	if ( s_State.m_pBuffer )
	{
		MaskedOcclusionCulling::Destroy( s_State.m_pBuffer );
		s_State.m_pBuffer = nullptr;
	}
}

void BeginView( const VMatrix &worldToClip, float flNear, float flFar )
{
	s_State.m_WorldToClip = worldToClip;
	s_State.m_flNear = flNear;
	s_State.m_flFar = flFar;
	s_State.m_bReady = false;
}

void SetViewActive( bool bActive )
{
	s_State.m_bActive = bActive;
}

bool BeginBuild( bool bEligible )
{
	if ( !ThreadInMainThread() || !s_State.m_bActive )
		return false;

	s_State.m_bReady = false;
	if ( !bEligible || !s_State.m_pBuffer || !r_worldocclusion.GetBool() || !r_occlusion.GetBool() ||
		!s_State.m_pDrawOpaqueWorld || !s_State.m_pDrawOpaqueWorld->GetBool() ||
		( s_State.m_pBuildingCubemaps && s_State.m_pBuildingCubemaps->GetBool() ) ||
		s_State.m_flNear <= 0.0f || s_State.m_flFar <= s_State.m_flNear )
		return false;

	s_State.m_nCandidates = 0;
	s_State.m_nFaces = 0;
	s_State.m_nTriangles = 0;
	s_State.m_nBatchVertices = 0;
	s_State.m_nBatchTriangles = 0;
	V_memset( s_State.m_Materials, 0, sizeof( s_State.m_Materials ) );
	s_State.m_pBuffer->SetNearClipPlane( s_State.m_flNear );
	s_State.m_pBuffer->ClearBuffer();
	return true;
}

bool AddSurface( SurfaceHandle_t surfID )
{
	const int nVertices = MSurf_VertCount( surfID );
	if ( nVertices >= 3 && nVertices <= kMaxFaceVertices && s_State.m_nTriangles + nVertices - 2 <= kMaxTriangles &&
		IsSafeSurface( surfID ) )
		AddPolygon( surfID, nVertices );

	return ++s_State.m_nCandidates < kMaxCandidates && s_State.m_nTriangles < kMaxTriangles;
}

void EndBuild( bool bHasWater )
{
	if ( bHasWater )
	{
		++s_State.m_Counters.m_nWetViews;
		return;
	}
	if ( s_State.m_nTriangles == 0 )
		return;

	FlushTriangles();
	s_State.m_nViewSerial = ( s_State.m_nViewSerial + 1 ) & kViewSerialMask;
	s_State.m_bReady = true;
	++s_State.m_Counters.m_nBuiltViews;
	s_State.m_Counters.m_nFaces += static_cast<uint64>( s_State.m_nFaces );
	s_State.m_Counters.m_nTriangles += static_cast<uint64>( s_State.m_nTriangles );
}

int ViewToken( int nAuthoredView )
{
	if ( !ThreadInMainThread() || !s_State.m_bActive || !s_State.m_bReady )
		return nAuthoredView;

	Assert( nAuthoredView >= 0 && nAuthoredView <= kViewIdMask );
	return kViewTokenBit | ( s_State.m_nViewSerial << kViewSerialShift ) | nAuthoredView;
}

bool Test( int &nViewToken, const Vector &vecMins, const Vector &vecMaxs )
{
	const int nViewSerial = ( nViewToken >> kViewSerialShift ) & kViewSerialMask;
	nViewToken &= kViewIdMask;
	if ( !ThreadInMainThread() || !s_State.m_bActive || !s_State.m_bReady || nViewSerial != s_State.m_nViewSerial )
		return false;

	const int nMode = r_worldocclusion.GetInt();
	if ( nMode == 0 || !r_occlusion.GetBool() )
		return false;

	const Vector vMargin( kWorldMargin, kWorldMargin, kWorldMargin );
	const Vector vMin = vecMins - vMargin, vMax = vecMaxs + vMargin;
	float flMinX = FLT_MAX, flMinY = FLT_MAX, flMaxX = -FLT_MAX, flMaxY = -FLT_MAX, flMinW = FLT_MAX;
	for ( int i = 0; i < 8; ++i )
	{
		Vector4D clip;
		s_State.m_WorldToClip.V4Mul( Vector4D( i & 1 ? vMax.x : vMin.x, i & 2 ? vMax.y : vMin.y,
			i & 4 ? vMax.z : vMin.z, 1.0f ), clip );
		if ( clip.w <= s_State.m_flNear )
			return false;
		const float flInvW = 1.0f / clip.w;
		const float flX = clip.x * flInvW, flY = clip.y * flInvW;
		flMinX = MIN( flMinX, flX );
		flMinY = MIN( flMinY, flY );
		flMaxX = MAX( flMaxX, flX );
		flMaxY = MAX( flMaxY, flY );
		flMinW = MIN( flMinW, clip.w );
	}

	if ( flMaxX <= -1.0f || flMinX >= 1.0f || flMaxY <= -1.0f || flMinY >= 1.0f )
		return false;

	++s_State.m_Counters.m_nTests;
	if ( s_State.m_pBuffer->TestRect( MAX( flMinX - kCellX, -1.0f ), MAX( flMinY - kCellY, -1.0f ),
		MIN( flMaxX + kCellX, 1.0f ), MIN( flMaxY + kCellY, 1.0f ), flMinW ) != MaskedOcclusionCulling::OCCLUDED )
		return false;

	++s_State.m_Counters.m_nOccluded;
	return nMode != 2;
}

CON_COMMAND( r_worldocclusion_stats, "Print main-camera static-world occlusion counters, or reset them with 'reset'." )
{
	if ( args.ArgC() == 2 && !V_stricmp( args[1], "reset" ) )
		s_State.m_Counters = {};

	const Counters_t &stats = s_State.m_Counters;
	ConMsg( "World occlusion mode %d: %llu built views, %llu skipped wet views, %llu faces, %llu triangles, "
		"%llu tests, %llu occluded\n", r_worldocclusion.GetInt(), stats.m_nBuiltViews, stats.m_nWetViews,
		stats.m_nFaces, stats.m_nTriangles, stats.m_nTests, stats.m_nOccluded );
}
}
