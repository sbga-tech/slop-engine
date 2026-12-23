//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Default implementation for interface common to 2D and 3D views.
//
// $Workfile:     $
// $Date:         $
//
//-----------------------------------------------------------------------------
// $Log: $
//
// $NoKeywords: $
//=============================================================================//

#include "stdafx.h"
#include "MapDoc.h"
#include "MapView.h"
#include "History.h"
#include "mapsolid.h"
#include "camera.h"

#define MMNOMIXER
#include <mmsystem.h>

#include "materialsystem/imaterialsystem.h"
#include "shaderapi/ishaderapidx12.h"
#include "../materialsystem/mod_impl/imatgpu_dx12.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>


#pragma warning(disable:4244 4305)


//-----------------------------------------------------------------------------
// Purpose: Constructor, sets to inactive.
//-----------------------------------------------------------------------------
CMapView::CMapView(void)
{
	m_bActive = false;
	m_bUpdateView = false;
	m_eDrawType = VIEW_INVALID;
	m_pCamera = NULL;
	m_dwTimeLastRender = 0;
	m_nRenderedFrames = 0;
	m_nSettleFrames = 0;
	m_pToolManager = NULL;
}

bool CMapView::IsOrthographic()
{
	return m_pCamera->IsOrthographic();
}

void CMapView::UpdateView( int nFlags )
{
	m_bUpdateView = true;

	if ( nFlags & MAPVIEW_RENDER_NOW )
	{
		RenderView();
	}
}



void CMapView::ActivateView(bool bActivate)
{
	if ( bActivate != m_bActive )
	{
		m_bActive = bActivate;
		m_bUpdateView = true;
	}
}

//-----------------------------------------------------------------------------
// Purpose: The renderer compiles pipelines and streams textures behind the frame that first needs them, which leaves
//			that frame incomplete. The game draws again anyway; a view here draws once per change, so it has to know.
//-----------------------------------------------------------------------------
bool CMapView::RendererIsSettling()
{
	static IShaderAPIDX12 *s_pRenderer;
	if ( !s_pRenderer )
	{
		CreateInterfaceFn factory = Sys_GetFactory( "shaderapidx12" );
		s_pRenderer = factory ? static_cast<IShaderAPIDX12 *>( factory( SHADERAPIDX12_INTERFACE_VERSION, NULL ) ) : NULL;
	}
	if ( s_pRenderer )
	{
		// Queued draws have not requested their pipelines yet.
		const MaterialLock_t lock = materials->Lock();
		const bool bPending = s_pRenderer->HasPendingPipelines();
		materials->Unlock( lock );
		if ( bPending )
			return true;
	}

	static IMaterialSystemDX12 *s_pMaterialSystem =
		static_cast<IMaterialSystemDX12 *>( materials->QueryInterface( MATERIALSYSTEM_DX12_INTERFACE_VERSION ) );
	if ( !s_pMaterialSystem )
		return false;
	TextureStreamingStatsDX12 stats;
	s_pMaterialSystem->GetTextureStreamingStats( stats );
	return stats.readsInFlight > 0;
}


//-----------------------------------------------------------------------------
// Purpose: Recalculates framerate since the last call to this function and
//			determines whether or not we are exceeding the framerate limit.
// Output : Returns true if we are beyond the framerate limit, false if not.
//-----------------------------------------------------------------------------
bool CMapView::ShouldRender()
{
	DWORD dwTimeNow = timeGetTime();

	if (m_dwTimeLastRender != 0)
	{
		DWORD dwTimeElapsed = dwTimeNow - m_dwTimeLastRender;
	
		if ( dwTimeElapsed <= 0 )
			return false;
	
		float flFrameRate = (1000.0f / dwTimeElapsed);

		if (flFrameRate > 100.0f)
		{
			// never update view faster then 100Hz
			return false;
		}
	}

	// A drawn texture requests its finer mips in the next frame and shows them in a later one, so a change is always
	// followed by a few redraws, and by more for as long as the renderer has work outstanding.
	const int kSettleFrames = 4;
	if ( m_bUpdateView )
	{
		m_nSettleFrames = kSettleFrames;
	}
	else if ( m_nSettleFrames > 0 )
	{
		if ( !RendererIsSettling() )
			--m_nSettleFrames;
		m_bUpdateView = true;
	}

	// update view if needed
	if ( m_bUpdateView )
	{
		m_dwTimeLastRender = dwTimeNow;
		m_nRenderedFrames++;
		return true;
	}

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : point - Point in client coordinates.
//			bMakeFirst - 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CMapView::SelectAt(const Vector2D &ptClient, bool bMakeFirst, bool bFace)
{
	CMapDoc *pDoc = GetMapDoc();
	CSelection *pSelection = pDoc->GetSelection();
	const CMapObjectList *pSelList = pSelection->GetList();

	pSelection->ClearHitList();

	GetHistory()->MarkUndoPosition(pSelList, "Selection");

	//
	// Check all the objects in the world for a hit at this point.
	//

	HitInfo_t HitData[MAX_PICK_HITS];
	int nHits = ObjectsAt(ptClient, HitData, MAX_PICK_HITS);
	
	//
	// If there were no hits at the given point, clear selection.
	//
	if ( nHits == 0 )
	{
		if (bMakeFirst)
		{
			pDoc->SelectFace(NULL, 0, scClear|scSaveChanges );
			pDoc->SelectObject(NULL, scClear|scSaveChanges );
		}

		return false;
	}

	SelectMode_t eSelectMode = pSelection->GetMode();

	for ( int i=0; i<nHits; i++ )
	{
		if ( HitData[i].pObject )
		{
			CMapClass *pSelObject = HitData[i].pObject->PrepareSelection( eSelectMode );
			if (pSelObject)
			{
				pSelection->AddHit(pSelObject);
			}
		}
	}

	//
	// If we're selecting faces, mark all faces on the first solid we hit.
	//
	if ( bFace )
	{
		const CMapObjectList *pList = pSelection->GetHitList();
		FOR_EACH_OBJ( *pList, pos )
		{
			CMapClass *pObject = (CUtlReference< CMapClass >)pList->Element(pos);
			if (pObject->IsMapClass(MAPCLASS_TYPE(CMapSolid)))
			{
				pDoc->SelectFace((CMapSolid*)pObject, -1, scSelect | (bMakeFirst ? scClear : 0));
				break;
			}
		}

		return true;
	}

	//
	// Select a single object.
	//
	if ( bMakeFirst )
	{
		pDoc->SelectFace(NULL, 0, scClear|scSaveChanges);
		pDoc->SelectObject(NULL, scClear|scSaveChanges);
	}

	pSelection->SetCurrentHit(hitFirst);

	return true;
}

void CMapView::BuildRay( const Vector2D &vView, Vector& vStart, Vector& vEnd )
{
	m_pCamera->BuildRay( vView, vStart, vEnd );
}

const Vector &CMapView::GetViewAxis()
{
	static Vector vForward;
	m_pCamera->GetViewForward(vForward);
	return vForward;
}


