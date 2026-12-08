//===== Copyright © 1996-2007, Valve Corporation, All rights reserved. ======//
//
/// \file
///	implementation of CResponseDB
/// \ingroup responselib
//
//===========================================================================//

#include "tier0/platform.h"
#include <typeinfo>
#include "tier0/vprof.h"
#include "responselib/responselib.h"
#include "criteria.h"
#include "rule.h"
#include "responsedb.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace rr2;

IResponseDB *IResponseDB::CreateDB( void ) 
{
	return new CResponseDB;
}

void IResponseDB::DestroyDB( IResponseDB *pdb )
{
	AssertMsg( pdb, "NULL IResponseDB passed to IResponseDB::DestroyDB()");
	delete pdb;
}


/// @todo More and better profiling data -- number of criteria tried, rules culled by mandatory phase, etc.
int CResponseDB::FindMatches( CResponseQuery &query, MatchList_t &matchlist, bool bSortByScore, MatchProfilingData_t * RESTRICT pProfileInfo )
{
	VPROF( "CResponseDB::FindMatches" );

	CFastTimer querySortTimer, matchTimer;
	querySortTimer.Start();
	// sort the keys in the query for fast matching
	query.Sort();
	querySortTimer.End();

	// make a heuristic guess at the needed capacity in the matchlist
	matchlist.RemoveAll();
	matchlist.EnsureCapacity( GuessMatchListSize(query) );

	// for now, a really simple linear search. 
	const int sentinel = m_Rules.Count();
	int i;

	matchTimer.Start();

	// pre-create the next matchinfo in the list so that it
	// can be written into directly, rather than needing a copy. 
	matchlist.AddToTail();
	for ( i = 0 ; i < sentinel ; ++i )
	{
		if ( m_Rules[i].Match( &query, &matchlist.Tail() ) != 0 )
		{
			// the rule matched. Add a new one to the end of the list to contain the next match!
			matchlist.AddToTail();
		}
	}
	// at the end of the search, remove the dummy element at the tail of the output.
	matchlist.FastRemove( matchlist.Count() - 1 );
	// sort the list if requested
	if ( bSortByScore )
		matchlist.SortByScoreDescending();

	matchTimer.End();

	// write out the profiling data if requested
	if ( pProfileInfo )
	{
		pProfileInfo->nQuerySize = query.Size();
		pProfileInfo->nRulesTested = i;
		pProfileInfo->nTotalTime = matchTimer.GetDuration();
		pProfileInfo->nQuerySortTime = querySortTimer.GetDuration();
	}
	return matchlist.Count();
}

/// @todo Verify no hinky load-hit-stores due to the passing of a MatchInfo_t * to m_Rules[i].Match 
MatchInfo_t CResponseDB::FindBestMatch( CResponseQuery &query, MatchProfilingData_t * RESTRICT pProfileInfo )
{
	VPROF("CResponseDB::FindBestMatch");
	CFastTimer querySortTimer, matchTimer;
	MatchInfo_t retval; 
	retval.Clear();

	querySortTimer.Start();
	// sort the keys in the query for fast matching
	query.Sort();
	querySortTimer.End();

	// test each rule in turn, keeping only the best match.
	const int sentinel = m_Rules.Count();
	int i = 0;
	matchTimer.Start();
	for ( i = 0; i < sentinel ; ++i )
	{
		MatchInfo_t test;
		if ( m_Rules[i].Match( &query, &test ) >= retval.score )
		{
			retval = test;
		}
	}
	matchTimer.End();

	// write out the profiling data if requested
	if ( pProfileInfo )
	{
		pProfileInfo->nQuerySize = query.Size();
		pProfileInfo->nRulesTested = i;
		pProfileInfo->nTotalTime = matchTimer.GetDuration();
		pProfileInfo->nQuerySortTime = querySortTimer.GetDuration();
	}

	return retval;
}

/// @todo Invent some heuristic for guessing the size of a match list given a query.
/// For now, just use the base-2 log of the number of rules I have.
int CResponseDB::GuessMatchListSize( CResponseQuery &query )
{
	return Q_log2( m_Rules.Count() );
}

/// \note This returns a pointer to an entry in a utlvector. This is typically
/// dangerous, because the contents of the vector could be relocated when it grows.
/// However this function is private, and only used inside a RuleBuilder, at which 
/// point we know the vector isn't being expanded. 
/// Might use a "rule handle" consisting of a pointer to a vector and an index instead
/// if necessary.
CRule * CResponseDB::AllocRule( void )
{
	return &m_Rules[m_Rules.AddToTail()];
}

bool CResponseDB::DeleteRule( CRule *pRule ) 
{
	// find the rule corresponding to this pointer
	int idx = pRule - m_Rules.Base();
	if ( idx >= 0 && m_Rules.IsValidIndex(idx) && &m_Rules[idx] == pRule )
	{
		m_Rules.FastRemove( idx );
		return true;
	}
	else
	{
		AssertMsg2( false, "Tried to delete rule %p from vector %p but it doesn't belong there.",
			pRule, m_Rules.Base() );
		return false;
	}
}

void CResponseDB::ReserveRules( int nEnsureCapacity ) 
{
	m_Rules.EnsureCapacity( nEnsureCapacity );
}

void CResponseDB::GetHumanReadableStringForDebuggingOnly( CUtlBuffer &buf ) const
{
	AssertMsg( false, "TODO: implement CResponseDB::GetHumanReadableStringForDebuggingOnly" );
}

size_t CResponseDB::GetMemStats()
{
	size_t retval = sizeof( *this );
	const int sentinel = m_Rules.Count();
	for ( int i = 0 ; i < sentinel ; ++i )
	{
		retval += m_Rules[i].GetSizeInMem();
	}
	return retval;
}