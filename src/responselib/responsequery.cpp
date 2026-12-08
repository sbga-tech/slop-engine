//===== Copyright © 1996-2007, Valve Corporation, All rights reserved. ======//
//
/// \file
///	implementation of CResponseQuery
/// \ingroup responselib
//
//===========================================================================//

#include "tier0/platform.h"
#include "tier1/utlbuffer.h"
#include "responselib/responselib.h"
#include "responsequery.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace rr2;

void CResponseQuery::Sort()
{
	AssertMsg( m_facts.Count() > 0, "Tried to sort empty CResponseQuery!" ) ;
	AssertMsg( m_bSorted == false, "Resorting an already sorted CResponseQuery." );
	m_facts.Sort( ComparatorBySymbol<CFact, &CFact::key>::qsortcompare );
	m_bSorted = true;
}

void CResponseQuery::GetHumanReadableStringForDebuggingOnly( CUtlBuffer &buf ) const
{
	if ( Size() < 1 )
	{
		buf.PutString( "{}\n" );
		return;
	}

	buf.PutString("{");
	const int sentinel = Size();
	for ( int i = 0 ; i < sentinel ; ++i )
	{
		const CFact &fact = m_facts[i];
		if ( fact.val.IsSymbol() )
		{
			buf.Printf( "\t%s : %s\n", m_db.String(fact.key),  m_db.String(fact.val.Sym()) );
		}
		else
		{
			buf.Printf( "\t%s : %.2f\n", m_db.String(fact.key), fact.val.Float() );
		}
	}
	buf.PutString("}\n");
}

Symbol CResponseQuery::GetSymbol( const char *pszString )
{
	return m_db.SymTable().AddString( pszString );
}


void CResponseQuery::AddFact( const Symbol &key, int n, MatchScore_t weight )
{
	m_facts.AddToTail( CFact( key, n, weight ) );
	m_bSorted = false;
}

void CResponseQuery::AddFact( const Symbol &key, float f, MatchScore_t weight )
{
	m_facts.AddToTail( CFact( key, f, weight ) );
	m_bSorted = false;
} 

void CResponseQuery::AddFact( const Symbol &key, const Symbol &s, MatchScore_t weight )
{
	m_facts.AddToTail( CFact( key, s, weight ) );
	m_bSorted = false;
}

/// assert monotonically increasing sort order
bool CResponseQuery::TestIsSorted() const 
{
	for ( int i = 1 ; i < m_facts.Count() ; ++i )
	{
		if ( m_facts[i].key < m_facts[i-1].key ) 
			return false;
	}

	// if we made it down here, we're sorted
	return true;
}