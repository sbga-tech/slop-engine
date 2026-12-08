//===== Copyright © 1996-2007, Valve Corporation, All rights reserved. ======//
//
/// \file
///	implementation of CRule functions
/// \ingroup responselib
//
//===========================================================================//

#include "tier0/platform.h"
#include "tier0/vprof.h"
#include "tier1/refcount.h"
#include "responselib/responselib.h"
#include "criteria.h"
#include "rule.h"
#include "responsedb.h"
#include <typeinfo>
#include "utlbuffer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace rr2;

#pragma warning( push )
#pragma warning( disable : 4706 ) // we use assignment inside asserts to handle a field that exists only in debug
void CRuleBuilder::Begin()
{
	/// nothing to do here, yet.
	Assert( m_pRule->m_pBuilder == NULL );
	Assert( m_pRule->m_pBuilder = this );
}

#pragma warning( pop )

void rr2::CRuleBuilder::Compact()
{
	m_pRule->m_mandatoryCriteria.m_static.Compact();
	m_pRule->m_mandatoryCriteria.m_dynamic.Compact();
	m_pRule->m_mandatoryCriteria.m_functors.Compact();
	m_pRule->m_optionalCriteria.m_static.Compact();
	m_pRule->m_optionalCriteria.m_dynamic.Compact();
	m_pRule->m_optionalCriteria.m_functors.Compact();
}

void rr2::CRuleBuilder::Cancel()
{
	AssertMsg( !IsCancelled(), "Trying to double-cancel a rule build." );
	if ( !m_pDB->DeleteRule( m_pRule ) )
	{
		AssertMsg2( false, "CRuleBuilder::Cancel couldn't delete rule %p from database %p",
			m_pRule, m_pDB );
		// leak the memory since it might be in some other DB and we can't safely delete it.
	}
	m_pRule = NULL;
}

void CRuleBuilder::Done()
{
	if ( IsCancelled() )
		return;

	// assert that there is at least one mandatory criterion. 
	AssertMsg1( m_pRule->m_mandatoryCriteria.m_static.Count() > 0	|| 
		m_pRule->m_mandatoryCriteria.m_dynamic.Count() > 0		||
		m_pRule->m_mandatoryCriteria.m_functors.Count() > 0, 
		"Tried to build response-rule at %p with no mandatory criteria!",
		m_pRule );

	Compact();

	// Sort all the criterion arrays when finished. 
	typedef ComparatorBySymbol< CriterionBase,  &CriterionBase::m_name  > Sorter;
	m_pRule->m_mandatoryCriteria.m_static.Sort( Sorter::qsortchild< CriterionStatic > );
	m_pRule->m_mandatoryCriteria.m_dynamic.Sort( Sorter::qsortchild< CriterionDynamic > );
	m_pRule->m_mandatoryCriteria.m_functors.Sort( Sorter::qsortchild< CriterionLambda > );

	m_pRule->m_optionalCriteria.m_static.Sort( Sorter::qsortchild< CriterionStatic > );
	m_pRule->m_optionalCriteria.m_dynamic.Sort( Sorter::qsortchild< CriterionDynamic > );
	m_pRule->m_optionalCriteria.m_functors.Sort( Sorter::qsortchild< CriterionLambda > );

	Assert( (m_pRule->m_pBuilder = NULL) == NULL );
}

template < class T > 
static inline void AssertNoSlack( const T& v, const char * const msg )
{
#if !defined(LEFT4DEAD) // don't really care about this in l4d
	AssertMsg3( v.NumAllocated() == v.Count(), 
		"%s has %d cells allocated but uses only %d",
		msg, v.NumAllocated(), v.Count() );
#endif
}

void CRuleBuilder::OnDestructAsserts() const 
{
	if ( IsCancelled() )
		return;

	AssertNoSlack( m_pRule->m_mandatoryCriteria.m_static, "m_mandatoryCriteria.m_static" );
	AssertNoSlack( m_pRule->m_mandatoryCriteria.m_dynamic, "m_mandatoryCriteria.m_dynamic" );
	AssertNoSlack( m_pRule->m_mandatoryCriteria.m_functors, "m_mandatoryCriteria.m_functors" );

	AssertNoSlack( m_pRule->m_optionalCriteria.m_static, "m_optionalCriteria.m_static" );
	AssertNoSlack( m_pRule->m_optionalCriteria.m_dynamic, "m_optionalCriteria.m_dynamic" );
	AssertNoSlack( m_pRule->m_optionalCriteria.m_functors, "m_optionalCriteria.m_functors" );
}

void CRuleBuilder::SetPayload( IRulePayload *payload ) RESTRICT
{
	return m_pRule->SetPayload( payload );
}

/// convenience shared code for the ReserveXXXCriteria functions.
template< class T >
static void ReserveCS( T& list, int nCount )
{
	AssertMsg2( nCount > 0 , "Tried to reserve space for %d vector elements in a %s?!", 
		nCount, typeid( list ).name() );
	list.EnsureCapacity( list.NumAllocated() + nCount );
}

void CRuleBuilder::ReserveStaticCriteria(  int nCount, bool bMandatory )
{
	if ( bMandatory )
	{
		ReserveCS( m_pRule->m_mandatoryCriteria.m_static, nCount );
	}
	else
	{
		ReserveCS( m_pRule->m_optionalCriteria.m_static, nCount );
	}
}

void CRuleBuilder::ReserveDynamicCriteria( int nCount, bool bMandatory )
{
	if ( bMandatory )
	{
		ReserveCS( m_pRule->m_mandatoryCriteria.m_dynamic, nCount );
	}
	else
	{
		ReserveCS( m_pRule->m_optionalCriteria.m_dynamic, nCount );
	}
}

void CRuleBuilder::ReserveLambdaCriteria(  int nCount, bool bMandatory )
{	
	if ( bMandatory )
	{
		ReserveCS( m_pRule->m_mandatoryCriteria.m_functors, nCount );
	}
	else
	{
		ReserveCS( m_pRule->m_optionalCriteria.m_functors, nCount );
	}
}

void CRuleBuilder::AddCriterion( const CriterionStatic &crit, bool bMandatory /*= true */ )
{
	CRule::CriteriaList_t &list = ( bMandatory ? m_pRule->m_mandatoryCriteria : m_pRule->m_optionalCriteria );
	AssertMsg( list.m_static.NumAllocated() > list.m_static.Count(), "Forced to dynamically grow criteria vector in response rule... you should always call Reserve() first!" );
	list.m_static.AddToTail( crit );
}

void CRuleBuilder::AddCriterion( const CriterionDynamic &crit, bool bMandatory /*= true */ )
{
	CRule::CriteriaList_t &list = ( bMandatory ? m_pRule->m_mandatoryCriteria : m_pRule->m_optionalCriteria );
	AssertMsg( list.m_dynamic.NumAllocated() > list.m_dynamic.Count(), "Forced to dynamically grow criteria vector in response rule... you should always call Reserve() first!" );
	list.m_dynamic.AddToTail( crit );
}

void CRuleBuilder::AddCriterion( const CriterionLambda &crit, bool bMandatory /*= true */ )
{
	CRule::CriteriaList_t &list = ( bMandatory ? m_pRule->m_mandatoryCriteria : m_pRule->m_optionalCriteria );
	AssertMsg( list.m_functors.NumAllocated() > list.m_functors.Count(), "Forced to dynamically grow criteria vector in response rule... you should always call Reserve() first!" );
	list.m_functors.AddToTail( crit );
}


CRule::~CRule()
{
	if ( m_pPayload )
	{
		delete m_pPayload;
		m_pPayload = NULL;
	}
	else
	{
		// AssertMsg( false, "A rr2::CRule has no payload!\n");
	}
}

void CRule::SetPayload( IRulePayload *payload ) RESTRICT
{
	if ( m_pPayload != NULL )
	{
		AssertMsg3( false, "Setting payload on rule @%p to %p, but it was already set to %p!",
			this, payload, m_pPayload );
		delete m_pPayload;
	}
	m_pPayload = payload;
}

size_t CRule::GetSizeInMem() const
{
	return sizeof(*this) 
		+ m_mandatoryCriteria.GetSizeInMem()
		+ m_optionalCriteria.GetSizeInMem()
		+ (m_pPayload ? m_pPayload->GetSizeInMem() : 0);
}

size_t CRule::CriteriaList_t::GetSizeInMem() const
{
#if 1
	AssertMsg( false, "CRule::CriteriaList_t::GetSizeInMem() disabled in this branch." );
	return 0;
#else
	return (uint)
		( sizeof(*this) 
		+ m_static.AllocSize()
		+ m_dynamic.AllocSize()
		+ m_functors.AllocSize() );
#endif
}

namespace
{


	/// Returns the accumulated score from all the matches.
	/// If BMANDATORY is true, failing to match any criterion 
	/// immediately returns 0.
	template < bool BMANDATORY, class CVECTORT >
	MatchScore_t TestCriteria( CVECTORT &criteriaVector,
		const CResponseQuery * RESTRICT pQuery, 
		MatchInfo_t * RESTRICT pStats )
	{
		typedef typename CVECTORT::ElemType_t Crit_t ;
		const int numCrit = criteriaVector.Count();
		CResponseQuery::CQueryIterator facts( *pQuery );
		MatchScore_t score = 0;
		for ( int i = 0 ; i < numCrit ; ++i )
		{
			Crit_t * const RESTRICT pCrit = &criteriaVector[i];
			if ( pCrit->GetParamType() == kVARTYPE_DUMMY ) 
			{
				// we don't actually need a "fact" to test against; the criterion is probably a lambda  and
				// we just compare it against a dummy.
				if ( pCrit->Compare( 0, pQuery ) )
				{
					score += pCrit->Weight() ;
					pStats->mandatoryCriteriaMatched += 1;
				}
				else if ( BMANDATORY )
				{
					return 0; // failed to match a mandatory criterion!
				}
			}
			else
			{
				const CResponseQuery::CFact * RESTRICT pFact = facts.Get( pCrit->m_name );
#ifdef DEBUG
				const char *pFactName =  pFact
					? pQuery->String( pFact->key ) 
					: NULL ; 
				const char *pFactStr  =  pFact 
					? (pFact->val.IsSymbol() ? pQuery->String( pFact->val.Sym() ) : NULL) 
					: NULL ;
				const char *pCritName = pQuery->String( pCrit->m_name );
				Assert( pFactName || pFactStr || pCritName || true ); /// just to quash warning C4189
#endif
				if ( pFact && pCrit->Compare( pFact->val, pQuery ) )
				{
					score += pCrit->Weight() * pFact->weight;
					pStats->mandatoryCriteriaMatched += 1;
				}
				else if ( BMANDATORY )
				{
					return 0; // failed to match a mandatory criterion!
				}
			}
		}

		return score;
	}
}

/// @return The score of the match (equivalent to the number of criteria matched), or 0 if no match.
/// @todo An algorithm better than O(n) time.
MatchScore_t CRule::Match( CResponseQuery * RESTRICT pQuery, MatchInfo_t * RESTRICT pStats ) 
{
	VPROF("CRule::Match");
	Assert( pQuery );
	Assert( pStats );
	pStats->Clear();
	Assert( pStats->mandatoryCriteriaMatched == 0 && pStats->optionalCriteriaMatched == 0 );
	
	// for now, perform a simple linear iteration over each criterion type in turn.
	// the query should have been sorted by key, as should have our criteria.
	AssertMsg( pQuery->TestIsSorted(), "Query to CRule::Match is not sorted!" );
	
	MatchScore_t score = 0;
	// for each criterion, iterate over the facts.
	
	// static mandatory 
	if ( m_mandatoryCriteria.m_static.Count() > 0 )
	{
		const MatchScore_t x = TestCriteria<true>( m_mandatoryCriteria.m_static, pQuery, pStats );
		if ( x > 0 )
			score += x;
		else 
			return 0; // failed a mandatory criterion.
	}

	// dynamic mandatory
	if ( m_mandatoryCriteria.m_dynamic.Count() > 0 )
	{
		const MatchScore_t x = TestCriteria<true>( m_mandatoryCriteria.m_dynamic, pQuery, pStats );
		if ( x > 0 )
			score += x;
		else 
			return 0; // failed a mandatory criterion.
	}

	// lambda mandatory
	if ( m_mandatoryCriteria.m_functors.Count() > 0 )
	{
		const MatchScore_t x = TestCriteria<true>( m_mandatoryCriteria.m_functors, pQuery, pStats );
		if ( x > 0 )
			score += x;
		else 
			return 0; // failed a mandatory criterion.
	}

	// static optional
	score += TestCriteria<false>( m_optionalCriteria.m_static, pQuery, pStats );

	// dynamic optional
	score += TestCriteria<false>( m_optionalCriteria.m_dynamic, pQuery, pStats );

	// lambda optional
	score += TestCriteria<false>( m_optionalCriteria.m_functors, pQuery, pStats );
	

	// did we match?
	if ( score > 0 )
	{
		pStats->pRulePayload = m_pPayload;
		pStats->score = score;
	}
	return score;
}




void CriterionStatic::DebugDump( CUtlBuffer &bufout, const RRSymbolTable_t &symbolTable ) const
{
	bufout.PutString( symbolTable.String( m_name ) );
	bufout.PutString( m_bNot ? " not in " : " in " );
	if ( m_bIsFloat )
	{
		bufout.Printf( "[%f, %f]", m_floats.fa, m_floats.fb );
	}
	else if ( m_bIsString )
	{
		AssertMsg4( m_ints.na == m_ints.nb, "Criterion has different symbol values %d (%s) and %d (%s) \n",
			m_ints.na, symbolTable.String( m_ints.na ), 
			m_ints.nb, symbolTable.String( m_ints.nb )	);
		bufout.Printf( "(\"%s\")", symbolTable.String( m_ints.na ) );
	}
	else // plain ints...
	{
		bufout.Printf( "[%d, %d]", m_ints.na, m_ints.nb );
	}
}


template < class T > 
static bool CriterionListHasKey( const T &list, const Symbol key )
{
	const int count = list.Count();
	for ( int i = 0 ; i < count ; ++i )
	{
		if ( list[i].Name() == key )
			return true;
	}
	return false;
}

bool rr2::CRule::HasCriterionWithKey( const Symbol &keyname ) const
{
	return 
		CriterionListHasKey( m_mandatoryCriteria.m_static, keyname ) ||
		CriterionListHasKey( m_mandatoryCriteria.m_dynamic, keyname ) ||
		CriterionListHasKey( m_mandatoryCriteria.m_functors, keyname ) ||
		CriterionListHasKey( m_optionalCriteria.m_static, keyname ) ||
		CriterionListHasKey( m_optionalCriteria.m_dynamic, keyname ) ||
		CriterionListHasKey( m_optionalCriteria.m_functors, keyname ) ;
}
