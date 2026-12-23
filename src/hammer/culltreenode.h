//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $Workfile:     $
// $Date:         $
//
//-----------------------------------------------------------------------------
// $Log: $
//
// $NoKeywords: $
//=============================================================================//

#pragma once

#include "BoundBox.h"
#include "MapClass.h"

class CCullTreeNode;

class CCullTreeNode : public BoundBox
{
	public:

		CCullTreeNode(void);
		~CCullTreeNode(void);

		//
		// Children.
		//
		inline int GetChildCount(void) { return(m_Children.Count()); }
		inline CCullTreeNode *GetCullTreeChild(int nChild) { return(m_Children[nChild]); }

		void AddCullTreeChild(CCullTreeNode *pChild);
		
		//
		// Objects.
		//
		inline int GetObjectCount(void) { return(m_Objects.Count()); }
		inline CMapClass *GetCullTreeObject(int nObject) { return(m_Objects[nObject]); }

		// Files an object that is new to the tree under its culling bounds. Call on the root of a tree.
		void InsertCullTreeObject(CMapClass *pObject);

		void AddCullTreeObject(CMapClass *pObject);

		CCullTreeNode *FindCullTreeObjectRecurse(CMapClass *pObject);

		void RemoveAllCullTreeObjects(void);
		void RemoveAllCullTreeObjectsRecurse(void);

		void RemoveCullTreeObject(CMapClass *pObject);
		void RemoveCullTreeObjectRecurse(CMapClass *pObject);

		void UpdateAllCullTreeObjectsRecurse(void);

		void UpdateCullTreeObjectRecurse(CMapClass *pObject);

	protected:

		void AddCullTreeObjectRecurse(CMapClass *pObject, const Vector &vecMins, const Vector &vecMaxs);
		void RemoveCullTreeObjectRecurse(CMapClass *pObject, const Vector &vecMins, const Vector &vecMaxs);

		CUtlVector<CCullTreeNode*> m_Children;	// The child nodes. This is an octree.
		CMapObjectList m_Objects;		// The objects contained in this node.
};

