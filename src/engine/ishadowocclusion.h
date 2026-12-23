// Synchronous, render-producer-only visibility tests against a shadow chart's own opaque world draw.
#pragma once

#include "tier1/interface.h"

class VMatrix;
class Vector;
class IWorldRenderList;

#define ENGINE_SHADOW_OCCLUSION_VERSION "EngineShadowOcclusion001"

abstract_class IShadowOcclusion : public IBaseInterface
{
public:
	// A successful build is valid until the next Build. No world list or sky vertices are retained.
	virtual bool Build( IWorldRenderList *list, unsigned long flags, const VMatrix &clip, bool ortho, int size,
		const float *skyPositions, int skyVertices ) = 0;
	virtual bool Hidden( const Vector &mins, const Vector &maxs ) = 0;
};
