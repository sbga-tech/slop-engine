// Main-camera occlusion from the opaque BSP faces submitted by the world-list builder.
#pragma once

#if defined( ENGINE_MAIN_VIEW_OCCLUSION )
#include "surfacehandle.h"

class VMatrix;
class Vector;

namespace MainViewOcclusion
{
	// Only IDs returned to the renderable-list builder carry this bit. Raw authored IDs (including 0) are unchanged.
	constexpr int kViewTokenBit = 1 << 30;

	void LevelInit();
	void LevelShutdown();
	void BeginView( const VMatrix &worldToClip, float flNear, float flFar );
	void SetViewActive( bool bActive );
	bool BeginBuild( bool bEligible );
	bool AddSurface( SurfaceHandle_t surfID );
	void EndBuild( bool bHasWater );
	int ViewToken( int nAuthoredView );
	bool Test( int &nViewToken, const Vector &vecMins, const Vector &vecMaxs );
}
#endif
