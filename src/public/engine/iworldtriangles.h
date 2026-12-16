// Load-time access to world geometry and displacement blending for surface placement.
#pragma once

#include "mathlib/vector.h"
#include "tier1/utlvector.h"

class IMaterial;

#define ENGINE_WORLD_TRIANGLES_INTERFACE_VERSION "EngineWorldTriangles001"

struct WorldTriangle_t
{
	Vector m_vecPos[3];
	uint8 m_nAlpha[3]; // Displacement blend alpha, 255 on brush faces.
	uint8 m_bDisplacement;
	IMaterial *m_pMaterial;
};

abstract_class IEngineWorldTriangles
{
public:
	// Appends render triangles to the caller's vector. Materials are borrowed for the level's lifetime.
	virtual void GetWorldTriangles( CUtlVector<WorldTriangle_t> & tris ) = 0;
};
