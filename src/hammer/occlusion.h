//===== Copyright (c) Valve Corporation. All Rights Reserved. ======
//
// Purpose: Skips what brushes hide in the 3D view. The brush faces that cover the most of a view are rasterized on the
//          CPU, and the bounds of everything else are tested against their depth.
//
//==================================================================
#pragma once

#include "tier1/utlvector.h"
#include "mathlib/vector.h"
#include "mathlib/vmatrix.h"

class CCamera;
class CMapSolid;
class MaskedOcclusionCulling;

class COcclusionCuller
{
public:
	COcclusionCuller();
	~COcclusionCuller();

	// Starts a view. False when there is nothing to cull with: the view then draws everything.
	bool Begin( CCamera *pCamera );

	// Whether something with these bounds, or anything in it, can hide enough to be worth rasterizing.
	bool IsOccluderSized( const Vector &vecMins, const Vector &vecMaxs ) const { return Coverage( vecMins, vecMaxs ) >= 0.01f; }

	// Offers a brush of the view as an occluder. The caller leaves out brushes it does not draw.
	void AddSolid( CMapSolid *pSolid );
	void Rasterize( bool bLitPreview, bool bHideTools );

	bool IsOccluded( const Vector &vecMins, const Vector &vecMaxs ) const;

private:
	struct Occluder_t
	{
		CMapSolid *pSolid;
		float flCoverage;
	};
	float Coverage( const Vector &vecMins, const Vector &vecMaxs ) const;	// squared size over squared distance
	static int CompareCoverage( const Occluder_t *a, const Occluder_t *b );

	MaskedOcclusionCulling *m_pBuffer;
	int m_nWidth, m_nHeight;
	Vector m_vecEye;
	float m_flNear;
	VMatrix m_WorldToClip;
	CUtlVector<Occluder_t> m_Occluders;
	CUtlVector<Vector4D> m_Vertices;		// clip space
	CUtlVector<unsigned int> m_Indices;
};
