//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Class data for an AI Concept, an atom of response-driven dialog.
//
// $NoKeywords: $
//=============================================================================//

#ifndef AI_SPEECHCONCEPT_H
#define AI_SPEECHCONCEPT_H

#if defined( _WIN32 )
#pragma once
#endif

#include "utlsymbol.h"

#define AI_CONCEPTS_ARE_STRINGS 0


typedef CUtlSymbolTable CAI_ConceptSymbolTable;

class CAI_Concept
{
public: // local typedefs
	typedef CUtlSymbol tGenericId; // an int-like type that can be used to refer to all concepts of this type
	tGenericId m_iConcept;

public:
	CAI_Concept() {};
	// construct concept from a string.
	CAI_Concept(const char *fromString);

	// Return as a string
	const char *GetStringConcept() const;
	static const char *GetStringForGenericId(tGenericId generic);

	operator tGenericId() const { return m_iConcept; }
	operator const char *() const { return GetStringConcept(); }
	inline bool operator==(const CAI_Concept &other) // default is compare by concept ids
	{
		return m_iConcept == other.m_iConcept;
	}
	bool operator==(const char *pszConcept);

	// get/set BS
	inline EHANDLE GetSpeaker() const { return m_hSpeaker; }
	inline void SetSpeaker(EHANDLE val) { m_hSpeaker = val; }
	/*
	inline EHANDLE GetTarget() const { return m_hTarget; }
	inline void SetTarget(EHANDLE val) { m_hTarget = val; }
	inline EHANDLE GetTopic() const { return m_hTopic; }
	inline void SetTopic(EHANDLE val) { m_hTopic = val; }
	*/

protected:
	EHANDLE m_hSpeaker;
	/*
	EHANDLE m_hTarget;
	EHANDLE m_hTopic;
	*/
private:
	// dupe a concept
	// CAI_Concept& operator=(CAI_Concept &other);
	CAI_Concept& operator=(const char *fromString);
};


#endif
