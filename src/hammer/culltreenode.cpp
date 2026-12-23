//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#include "stdafx.h"
#include "CullTreeNode.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>


// dvs: decide how this code should be organized
bool BoxesIntersect(Vector const &mins1, Vector const &maxs1, Vector const &mins2, Vector const &maxs2);


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CCullTreeNode::CCullTreeNode(void)
{
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CCullTreeNode::~CCullTreeNode(void)
{
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : pChild - 
//-----------------------------------------------------------------------------
void CCullTreeNode::AddCullTreeChild(CCullTreeNode *pChild)
{
	m_Children.AddToTail(pChild);
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : pObject - 
//-----------------------------------------------------------------------------
void CCullTreeNode::AddCullTreeObject(CMapClass *pObject)
{
	m_Objects.AddToTail(pObject);
}


void CCullTreeNode::InsertCullTreeObject(CMapClass *pObject)
{
	pObject->m_pCullTree = this;
	pObject->GetCullBox(pObject->m_vecCullTreeMins, pObject->m_vecCullTreeMaxs);
	AddCullTreeObjectRecurse(pObject, pObject->m_vecCullTreeMins, pObject->m_vecCullTreeMaxs);
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : pObject - 
//-----------------------------------------------------------------------------
void CCullTreeNode::AddCullTreeObjectRecurse(CMapClass *pObject, const Vector &vecMins, const Vector &vecMaxs)
{
	//
	// If the object intersects this node, add it to this node and recurse,
	// testing each of our children in the same fashion.
	//
	if (!BoxesIntersect(vecMins, vecMaxs, bmins, bmaxs))
		return;

	if (!m_Children.Count())
	{
		AddCullTreeObject(pObject);
		return;
	}

	// dvs: we should split when appropriate!
	// otherwise the tree becomes less optimal over time.
	FOR_EACH_VEC(m_Children, i)
		m_Children[i]->AddCullTreeObjectRecurse(pObject, vecMins, vecMaxs);
}


//-----------------------------------------------------------------------------
// Purpose: Removes all objects from this node.
//-----------------------------------------------------------------------------
void CCullTreeNode::RemoveAllCullTreeObjects(void)
{
	m_Objects.RemoveAll();
}


//-----------------------------------------------------------------------------
// Purpose: Removes all objects from this branch of the tree recursively.
//-----------------------------------------------------------------------------
void CCullTreeNode::RemoveAllCullTreeObjectsRecurse(void)
{
	RemoveAllCullTreeObjects();

	int nChildCount = GetChildCount();
	for (int nChild = 0; nChild < nChildCount; nChild++)
	{
		CCullTreeNode *pChild = GetCullTreeChild(nChild);
		pChild->RemoveAllCullTreeObjectsRecurse();
	}
}


//-----------------------------------------------------------------------------
// Purpose: Removes all instances of a given object from this node.
// Input  : pObject - 
//-----------------------------------------------------------------------------
void CCullTreeNode::RemoveCullTreeObject(CMapClass *pObject)
{
	// Remove occurrence of pObject from the array
	m_Objects.FindAndFastRemove( pObject );

	// make sure it's not in there twice
	Assert( m_Objects.Find( pObject) == -1 );
}


//-----------------------------------------------------------------------------
// Purpose: Removes all instances of a given object from this node.
// Input  : pObject - 
//-----------------------------------------------------------------------------
void CCullTreeNode::RemoveCullTreeObjectRecurse(CMapClass *pObject)
{
	if (pObject->m_pCullTree != this)
		return;

	RemoveCullTreeObjectRecurse(pObject, pObject->m_vecCullTreeMins, pObject->m_vecCullTreeMaxs);
	pObject->m_pCullTree = NULL;
}


void CCullTreeNode::RemoveCullTreeObjectRecurse(CMapClass *pObject, const Vector &vecMins, const Vector &vecMaxs)
{
	if (!BoxesIntersect(vecMins, vecMaxs, bmins, bmaxs))
		return;

	if (!m_Children.Count())
		RemoveCullTreeObject(pObject);

	FOR_EACH_VEC(m_Children, i)
		m_Children[i]->RemoveCullTreeObjectRecurse(pObject, vecMins, vecMaxs);
}


//-----------------------------------------------------------------------------
// Purpose: Removes all instances of a given object from this node.
// Input  : pObject - 
//-----------------------------------------------------------------------------
CCullTreeNode *CCullTreeNode::FindCullTreeObjectRecurse(CMapClass *pObject)
{
	for (int i = 0; i < m_Objects.Count(); i++)
	{
		CMapClass *pCurrent = m_Objects[i];
		if (pCurrent == pObject)
		{
			return(this);
		}
	}

	int nChildCount = GetChildCount();
	for (int nChild = 0; nChild < nChildCount; nChild++)
	{
		CCullTreeNode *pChild = GetCullTreeChild(nChild);
		CCullTreeNode *pFound = pChild->FindCullTreeObjectRecurse(pObject);
		if (pFound != NULL)
		{
			return(pFound);
		}
	}

	return(NULL);
}


//-----------------------------------------------------------------------------
// Purpose: Updates the culling tree due to a change in the bounding box of a
//			given object within the tree. The object is added to any leaf nodes
//			that it now intersects, and is removed from any leaf nodes that it
//			no longer intersects.
// Input  : pObject - The object whose bounding box has changed.
//-----------------------------------------------------------------------------
void CCullTreeNode::UpdateCullTreeObjectRecurse(CMapClass *pObject)
{
	Vector mins;
	Vector maxs;
	pObject->GetCullBox(mins, maxs);
	if (pObject->m_pCullTree == this && mins == pObject->m_vecCullTreeMins && maxs == pObject->m_vecCullTreeMaxs)
		return;

	RemoveCullTreeObjectRecurse(pObject);
	InsertCullTreeObject(pObject);
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : pObject - The object whose bounding box has changed.
//-----------------------------------------------------------------------------
void CCullTreeNode::UpdateAllCullTreeObjectsRecurse(void)
{
	int nChildCount = GetChildCount();
	if (nChildCount != 0)
	{
		for (int nChild = 0; nChild < nChildCount; nChild++)
		{
			CCullTreeNode *pChild = GetCullTreeChild(nChild);
			pChild->UpdateAllCullTreeObjectsRecurse();
		}
	}
	else
	{
		int nObjectCount = GetObjectCount();
		for (int nObject = 0; nObject < nObjectCount; nObject++)
		{
			CMapClass *pObject = GetCullTreeObject(nObject);

			Vector mins;
			Vector maxs;
			pObject->GetCullBox(mins, maxs);
			if (!BoxesIntersect(mins, maxs, bmins, bmaxs))
			{
				RemoveCullTreeObject(pObject);
			}
		}
	}
}
