//========= Copyright © 1996-2010, Valve Corporation, All rights reserved. ============//
//
// Purpose: Stores a group of response-rules contexts in their values in one place,
//			so that they may be saved to disk or persisted across levels.
//
// $NoKeywords: $
//=============================================================================//

#ifndef AI_RR_LIFEBOAT_H
#define AI_RR_LIFEBOAT_H

#if defined( _WIN32 )
#pragma once
#endif

#include "ai_criteria.h"


/// Stores a group of response-rules contexts in their values in one place,
///	so that they may be saved to disk or persisted across levels.
/// Oddly, this should already have been handled by the World's datadesc,
/// but for some reason that is broken in L4D.
/// AI ResponseRules Lifeboat
class CAI_RR_Lifeboat
{
public:
	inline CAI_RR_Lifeboat();

	inline bool IsEmpty();

	/// Load all the contexts set on a particular entity into this lifeboat.
	void LoadFromEntity( CBaseEntity *pEnt );

	/// Write all the contexts stored in this lifeboat onto a specified entity.
	void WriteToEntity( CBaseEntity *pEnt );

	/// Empty out my contents and recover memory.
	void Reset(); 


	// Some convenience functions for the expected operations:
	
	void SaveWorldContexts(); ///< call this just before leaving a level
	void RestoreWorldContexts(); ///< call this just after loading a level (assuming this object has been kept in memory)

protected:
	AI_CriteriaSet m_contexts; ///< all our context data is stored herein.

#ifdef DEBUG
	/// for debugging and warnings only:
	char m_sEntityName[64];
#endif
};


bool CAI_RR_Lifeboat::IsEmpty()
{
	return m_contexts.GetCount() == 0;
}

CAI_RR_Lifeboat::CAI_RR_Lifeboat()
{
	Reset();
}

#endif