//===== Copyright (c) Valve Corporation. All Rights Reserved. ======
//
// Purpose: See occlusion.h.
//
//==================================================================
#include "stdafx.h"
#include "occlusion.h"
#include "camera.h"
#include "ieditortexture.h"
#include "lightpreview.h"
#include "mapface.h"
#include "mapsolid.h"
#include "materialsystem/imaterial.h"
#include "options.h"
#include "texturesystem.h"
#include "../thirdparty/masked_occlusion_culling/MaskedOcclusionCulling.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

static const int kMaxOccluders = 4096;

// Bounds are tested this much larger, so what lies on a brush face (decals, overlays, the brush itself) is not lost to
// rounding.
static const float kTestMargin = 2.0f;


COcclusionCuller::COcclusionCuller()
{
	m_pBuffer = MaskedOcclusionCulling::Create();
	m_nWidth = m_nHeight = 0;
}


COcclusionCuller::~COcclusionCuller()
{
	if ( m_pBuffer )
		MaskedOcclusionCulling::Destroy( m_pBuffer );
}


bool COcclusionCuller::Begin( CCamera *pCamera )
{
	if ( !m_pBuffer || pCamera->IsOrthographic() )
		return false;
	int nWidth, nHeight;
	pCamera->GetViewPort( nWidth, nHeight );
	if ( nWidth <= 0 || nHeight <= 0 )
		return false;

	nWidth = ALIGN_VALUE( nWidth, 8 );
	nHeight = ALIGN_VALUE( nHeight, 4 );
	if ( nWidth != m_nWidth || nHeight != m_nHeight )
	{
		m_pBuffer->SetResolution( nWidth, nHeight );
		m_nWidth = nWidth;
		m_nHeight = nHeight;
	}
	m_pBuffer->ClearBuffer();
	m_flNear = pCamera->GetNearClip();
	m_pBuffer->SetNearClipPlane( m_flNear );
	pCamera->GetViewPoint( m_vecEye );
	pCamera->GetViewProjMatrix( m_WorldToClip );
	m_Occluders.RemoveAll();
	return true;
}


float COcclusionCuller::Coverage( const Vector &vecMins, const Vector &vecMaxs ) const
{
	Vector vecNearest;
	VectorMax( vecMins, m_vecEye, vecNearest );
	VectorMin( vecMaxs, vecNearest, vecNearest );
	return vecMins.DistToSqr( vecMaxs ) / MAX( vecNearest.DistToSqr( m_vecEye ), 1.0f );
}


void COcclusionCuller::AddSolid( CMapSolid *pSolid )
{
	// A selected brush can be drawn as an outline only; one with a displacement has holes.
	if ( pSolid->GetSelectionState() != SELECT_NONE || pSolid->HasDisp() )
		return;

	Vector vecMins, vecMaxs;
	pSolid->GetCullBox( vecMins, vecMaxs );
	Occluder_t &occluder = m_Occluders[ m_Occluders.AddToTail() ];
	occluder.pSolid = pSolid;
	occluder.flCoverage = Coverage( vecMins, vecMaxs );
}


int COcclusionCuller::CompareCoverage( const Occluder_t *a, const Occluder_t *b )
{
	return a->flCoverage > b->flCoverage ? -1 : a->flCoverage < b->flCoverage;
}


// Whether the face hides everything behind it, the way CMapFace::Render3D draws it.
static bool IsOpaque( CMapFace *pFace, bool bLitPreview, bool bHideTools )
{
	IEditorTexture *pTexture = pFace->GetTexture();
	IMaterial *pMaterial = pTexture ? pTexture->GetMaterial() : NULL;
	if ( !pMaterial || pFace->ShouldRenderLast() || pFace->GetSelectionState() != SELECT_NONE )
		return false;
	if ( bLitPreview && ( !pFace->DrawsInLightPreview() || ( pFace->IsSky() && LightPreview::HasSky() ) ) )
		return false;
	if ( !Options.general.bShowNoDrawBrushes && pTexture == g_Textures.GetNoDrawTexture() )
		return false;
	if ( bHideTools && ( !V_strnicmp( pFace->texture.texture, "tools/", 6 ) || !V_strnicmp( pFace->texture.texture, "tools\\", 6 ) ) )
		return false;
	// Water and refracting glass show what is behind them without being translucent.
	return !pMaterial->IsAlphaTested() &&
		!pMaterial->NeedsPowerOfTwoFrameBufferTexture( false ) && !pMaterial->NeedsFullFrameBufferTexture( false ) &&
		!pMaterial->GetMaterialVarFlag( MATERIAL_VAR_ADDITIVE ) && !pMaterial->GetMaterialVarFlag( MATERIAL_VAR_IGNOREZ ) &&
		!pMaterial->GetMaterialVarFlag( MATERIAL_VAR_WIREFRAME ) && !pMaterial->GetMaterialVarFlag( MATERIAL_VAR_NO_DRAW ) &&
		V_strnicmp( pMaterial->GetShaderName(), "Water", 5 ) != 0;
}


void COcclusionCuller::Rasterize( bool bLitPreview, bool bHideTools )
{
	m_Occluders.Sort( CompareCoverage );
	if ( m_Occluders.Count() > kMaxOccluders )
		m_Occluders.SetCountNonDestructively( kMaxOccluders );

	m_Vertices.RemoveAll();
	m_Indices.RemoveAll();
	FOR_EACH_VEC( m_Occluders, i )
	{
		CMapSolid *pSolid = m_Occluders[i].pSolid;
		for ( int f = 0; f < pSolid->GetFaceCount(); ++f )
		{
			CMapFace *pFace = pSolid->GetFace( f );
			// The view culls back faces.
			if ( DotProduct( pFace->plane.normal, m_vecEye ) <= pFace->plane.dist || !IsOpaque( pFace, bLitPreview, bHideTools ) )
				continue;
			const int nPoints = pFace->GetPointCount();
			const int nFirst = m_Vertices.AddMultipleToTail( nPoints );
			for ( int p = 0; p < nPoints; ++p )
			{
				Vector vecPoint;
				pFace->GetPoint( vecPoint, p );
				m_WorldToClip.V4Mul( Vector4D( vecPoint.x, vecPoint.y, vecPoint.z, 1.0f ), m_Vertices[nFirst + p] );
			}
			for ( int p = 2; p < nPoints; ++p )
			{
				unsigned int *pIndices = m_Indices.Base() + m_Indices.AddMultipleToTail( 3 );
				pIndices[0] = nFirst;
				pIndices[1] = nFirst + p - 1;
				pIndices[2] = nFirst + p;
			}
		}
	}
	if ( m_Indices.Count() )
		m_pBuffer->RenderTriangles( m_Vertices.Base()->Base(), m_Indices.Base(), m_Indices.Count() / 3, NULL,
			MaskedOcclusionCulling::BACKFACE_NONE );
}


bool COcclusionCuller::IsOccluded( const Vector &vecMins, const Vector &vecMaxs ) const
{
	const Vector vecMargin( kTestMargin, kTestMargin, kTestMargin );
	const Vector mins = vecMins - vecMargin, maxs = vecMaxs + vecMargin;
	float flMinX = FLT_MAX, flMinY = FLT_MAX, flMaxX = -FLT_MAX, flMaxY = -FLT_MAX, flMinW = FLT_MAX;
	for ( int i = 0; i < 8; ++i )
	{
		Vector4D clip;
		m_WorldToClip.V4Mul( Vector4D( i & 1 ? maxs.x : mins.x, i & 2 ? maxs.y : mins.y, i & 4 ? maxs.z : mins.z, 1.0f ), clip );
		if ( clip.w <= m_flNear )
			return false;
		const float flX = clip.x / clip.w, flY = clip.y / clip.w;
		flMinX = MIN( flMinX, flX );
		flMinY = MIN( flMinY, flY );
		flMaxX = MAX( flMaxX, flX );
		flMaxY = MAX( flMaxY, flY );
		flMinW = MIN( flMinW, clip.w );
	}
	return m_pBuffer->TestRect( flMinX, flMinY, flMaxX, flMaxY, flMinW ) == MaskedOcclusionCulling::OCCLUDED;
}
