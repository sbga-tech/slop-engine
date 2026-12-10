// CS:GO 2019's parallel-split sun cascades (CCSMParallelSplit::CalculateShadowFrustaParallelSplits and the constants
// CCascadeLightManager feeds them) fitted for the DX12 shadow maps; see shadowmaps_csm_dx12.h.
#include "cbase.h"
#include "shadowmaps_csm_dx12.h"
#include "tier0/memdbgon.h"

ConVar r_csm_max_shadow_dist( "r_csm_max_shadow_dist", "560", FCVAR_ARCHIVE,
	"Sun cascade split range in units ahead of the camera (CS:GO's env_cascade_light maxshadowdistance 400, raised 1.4x "
	"at high quality); dynamic sun shadows reach about 1.4 slice diagonals further, then fade into the static sun map",
	true, 1, true, 10000 );
ConVar r_csm_cascades( "r_csm_cascades", "2", FCVAR_ARCHIVE,
	"Dynamic sun cascades (1-4). Up to 3 they are the farthest of CS:GO's three splits of r_csm_max_shadow_dist (2 is "
	"CS:GO's low quality, 3 its high); 4 splits it four ways. The reach stays the same, fewer cascades give coarser near "
	"shadows", true, 1, true, DX12_SHADOW_CSM_CASCADES );

namespace
{
// cl_csm_parallel_split_log_lin_lerp: logarithmic share of the split scheme.
const float kSplitLogShare = 0.94f;
// MAX_CSM_CASCADES: CS:GO always splits three ways; its low quality renders the far two.
const int kCsgoSplits = 3;
// cl_csm_max_visible_dist (clamped to 7500 by CCSMParallelSplit::Update): cascades past it are never fitted, and it
// bounds how far toward the sun a caster is captured.
const float kMaxVisibleDist = 5000.0f;
// cl_csm_shadow_split_radial_dist_lerp_factor_multiplier: share of the shadow distance before the radial fade starts.
const float kFadeStartShare = 0.85f;
// Depth bias in shadow depth over the shared range: the raster bias each cascade renders with
// (cl_csm_depthbias_c<i>, cl_csm_slopescaledepthbias_c<i>) plus the receiver bias of its texture matrix
// (ComputeCascadeProjToTexMatrices), both moving the comparison toward the sun. PC values.
const float kCascadeDepthBias[DX12_SHADOW_CSM_CASCADES] = { 0.000025f + 0.000005f, 0.000025f + 0.000005f,
	0.000025f + 0.000008f, 0.000025f + 0.00009f };
const float kCascadeSlopeBias[DX12_SHADOW_CSM_CASCADES] = { 1.3f, 2.0f, 2.0f, 2.0f };
// cl_csm_viewmodel_depthbias, cl_csm_viewmodel_slopescaledepthbias; the viewmodel cascade samples cascade 0's matrix.
const float kViewModelDepthBias = 0.00005f + 0.000005f, kViewModelSlopeBias = 1.5f;

// CCSMParallelSplit::CalculateSplitPlaneDistance without its developer overrides.
float SplitPlaneDistance( int split, int splits, float maxShadowDist, float zNear, float zFar )
{
	const float share = float( split ) / float( splits );
	const float f = MIN( maxShadowDist, zFar ), n = zNear;
	const float logarithmic = n * powf( f / n, share ), linear = n + ( f - n ) * share;
	return logarithmic * kSplitLogShare + linear * ( 1.0f - kSplitLogShare ) + 0.1f;
}

// CCSMParallelSplit::ComputeFarPlaneCameraRelativePoints: the slice's eight corners and its longest diagonal, the side
// of a square that holds its projection from any direction.
float SliceCorners( const ShadowCsmView_t &view, float nearDist, float farDist, Vector corners[8] )
{
	for ( int k = 0; k < 4; ++k )
	{
		corners[k] = view.nearCorners[k] + view.rays[k] * ( nearDist - view.zNear );
		corners[k + 4] = view.nearCorners[k] + view.rays[k] * ( farDist - view.zNear );
	}
	float diagonal = 0.0f;
	for ( int i = 0; i < 8; ++i )
		for ( int j = i + 1; j < 8; ++j )
			diagonal = MAX( diagonal, ( corners[i] - corners[j] ).Length() );
	return diagonal;
}

// CS:GO snaps both edges of the ortho box down to an even texel of the world-anchored grid (cl_csm_xlat_continuity).
float SnapToEvenTexel( float value, float texel )
{
	return float( int( floorf( value / texel ) ) & ~1 ) * texel;
}
}

bool ShadowMapsCSM_Fit( const ShadowCsmView_t &view, ShadowCsmFit_t &fit )
{
	const float zNear = MAX( 0.125f, view.zNear ), zFar = view.zFar;
	const float maxShadowDist = r_csm_max_shadow_dist.GetFloat();
	const int kept = r_csm_cascades.GetInt(), splits = MAX( kCsgoSplits, kept ), first = splits - kept;
	if ( !( zFar > zNear ) || view.useful <= 0 )
		return false;
	float distances[DX12_SHADOW_CSM_CASCADES + 1];
	distances[0] = zNear;
	for ( int i = 1; i <= splits; ++i )
		distances[i] = SplitPlaneDistance( i, splits, maxShadowDist, zNear, zFar );

	// The radial fade ends at the frustum diagonal up to the last split times sqrt(2), the reach of a square texture's
	// corner (CSM quality high); depth must cover receivers that far out.
	Vector corners[8];
	fit.fadeEnd = SliceCorners( view, zNear, distances[splits], corners ) * 1.42f;
	fit.fadeStart = fit.fadeEnd * kFadeStartShare;
	Vector fadeCorners[8];
	SliceCorners( view, zNear, fit.fadeEnd, fadeCorners );
	// How far toward the sun a caster may stand from its receiver: a fixed allowance for terrain and low suns.
	const float casterReach = MAX( fit.fadeEnd, MAX( MAX( kMaxVisibleDist, maxShadowDist ), 2000.0f ) );

	// The depth range spans every split, rendered or not, as CS:GO's does.
	float lo = FLT_MAX, hi = -FLT_MAX;
	for ( int c = 0; c < 8; ++c )
		hi = MAX( hi, DotProduct( fadeCorners[c], view.travel ) );
	fit.count = 0;
	for ( int i = 0; i < splits; ++i )
	{
		// Slices past the visible distance hold no visible shadow.
		if ( i && distances[i] > kMaxVisibleDist )
			break;
		const float diagonal = ceilf( SliceCorners( view, distances[i], distances[i + 1], corners ) * 100.0f ) / 100.0f;
		Vector2D mins( FLT_MAX, FLT_MAX ), maxs( -FLT_MAX, -FLT_MAX );
		for ( int c = 0; c < 8; ++c )
		{
			const Vector2D point( DotProduct( corners[c], view.basisX ), DotProduct( corners[c], view.basisY ) );
			Vector2DMin( mins, point, mins );
			Vector2DMax( maxs, point, maxs );
			const float depth = DotProduct( corners[c], view.travel );
			lo = MIN( lo, depth - casterReach );
			hi = MAX( hi, depth );
		}
		if ( i < first )
			continue;
		ShadowCsmCascade_t &cascade = fit.cascades[fit.count++];
		// The square keeps the diagonal as its side and the slice's light-space box center, its low edges on the grid.
		const float texel = diagonal / view.useful, half = diagonal * 0.5f;
		const Vector2D center = ( mins + maxs ) * 0.5f;
		const float x = SnapToEvenTexel( center.x - half, texel ) + half, y = SnapToEvenTexel( center.y - half, texel ) + half;
		cascade.center = view.basisX * x + view.basisY * y;
		cascade.halfExtent = half;
		// The nearest kept cascade also serves the receivers of the dropped ones.
		cascade.sampledFrom = i == first ? zNear : distances[i - 1];
		cascade.split = i;
	}
	// One range for every cascade, on whole units (cl_csm_xlat_continuity).
	fit.depthLo = floorf( lo );
	fit.depthHi = ceilf( hi );
	return fit.count > 0;
}

void ShadowMapsCSM_WriteConstants( const ShadowCsmFit_t &fit, DX12LightingViewConstantsV1 &constants )
{
	constants.cSunTravel[3] = fit.fadeEnd;
	constants.cSunBasisX[3] = fit.fadeStart;
	for ( int i = 0; i < fit.count; ++i )
	{
		constants.cCascadeSplits[i] = kCascadeSlopeBias[fit.cascades[i].split];
		constants.cCascadeBlend[i] = kCascadeDepthBias[fit.cascades[i].split];
	}
}

void ShadowMapsCSM_WriteViewModelBias( DX12LightingViewConstantsV1 &constants )
{
	for ( int i = 0; i < DX12_SHADOW_CSM_CASCADES; ++i )
	{
		constants.cCascadeSplits[i] = kViewModelSlopeBias;
		constants.cCascadeBlend[i] = kViewModelDepthBias;
	}
}
