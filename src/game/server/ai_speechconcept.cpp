//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"

#include "ai_speechconcept.h"

#include "game.h"
#include "engine/ienginesound.h"
#include "keyvalues.h"
#include "ai_basenpc.h"
#include "ai_criteria.h"
#include "isaverestore.h"
#include "sceneentity.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

#if AI_CONCEPTS_ARE_STRINGS
#else

// Used to turn ad-hoc concept from strings into numbers.
CAI_ConceptSymbolTable *g_pAIConceptTable = NULL; 

// Q&D hack to defer initialization of concept table until I can figure out where it
// really needs to come from.
static void InitializeAIConceptTable()
{
	if (g_pAIConceptTable == NULL)
	{
		g_pAIConceptTable = new CAI_ConceptSymbolTable( 64, 64, true );
	}
}

// construct from string
CAI_Concept::CAI_Concept(const char *fromString)
{
	InitializeAIConceptTable();
	m_iConcept = g_pAIConceptTable->AddString(fromString);
}

CAI_Concept &CAI_Concept::operator=(const char *fromString)
{
	InitializeAIConceptTable();
	m_iConcept = g_pAIConceptTable->AddString(fromString);
	return *this;
}

bool CAI_Concept::operator==(const char *pszConcept)
{
	int otherConcept = g_pAIConceptTable->Find(pszConcept);
	return ( otherConcept != UTL_INVAL_SYMBOL && otherConcept == m_iConcept );
}

const char *CAI_Concept::GetStringConcept() const
{
	InitializeAIConceptTable();
	AssertMsg( m_iConcept.IsValid(), "AI Concept has invalid string symbol.\n" );
	const char * retval = g_pAIConceptTable->String(m_iConcept);
	AssertMsg( retval, "An AI_Concept couldn't find its string in the symbol table!\n" );
	if (retval == NULL)
	{
		Warning( "An AI_Concept couldn't find its string in the symbol table!\n" );
		retval = "";
	}
	return retval;
}

const char *CAI_Concept::GetStringForGenericId(tGenericId generic)
{
	InitializeAIConceptTable();
	return g_pAIConceptTable->String(generic);
}

#endif
