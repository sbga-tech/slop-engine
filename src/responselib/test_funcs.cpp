//===== Copyright © 1996-2007, Valve Corporation, All rights reserved. ======//
//
/// \file
///	Functions for testing features of the response lib.
/// \ingroup responselib
//
//===========================================================================//

#include "tier0/platform.h"
#include "tier0/vprof.h"
#include "tier1/utlbuffer.h"
#include "responselib/responselib.h"
#include "criteria.h"
#include "rule.h"
#include "responsedb.h"

#include "tier1/utlstring.h"

#include "test_funcs.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace rr2;
using namespace rr2::unittest;

#pragma region TEST BATCH 1

/// singleton 
struct rDB
{
	static inline CResponseDB *Get()
	{
		if ( spDB == NULL )
		{
			spDB = assert_cast<CResponseDB *>(IResponseDB::CreateDB());
		}
		return spDB;
	}

	static CResponseDB *spDB;
};

CResponseDB *rDB::spDB = NULL;

#define TESTKEY "a"


class CRuleTestPayload : public IRulePayload 
{
public:
	CRuleTestPayload( const char *pstr ) : m_str( pstr ) {}
	
	virtual size_t GetSizeInMem() const ;
	CUtlString m_str;
};

size_t CRuleTestPayload::GetSizeInMem() const
{
	return sizeof(*this) + m_str.Length();
}

int32 g_test_B = 1;
int32 g_test_C = 2;

struct CPowerOfTwoTester : public ICriterionFunctorNumeric
{
	virtual bool Compare(  const Symbol &keyname, const RVariant &val, const CResponseQuery *pquery )	
	{
		return val.Int() == val.Float() && IsPowerOfTwo( val.Int() );
	}
};


void rr2::unittest::TestAddRules() 
{
	CResponseDB * const pdb = rDB::Get();
		
	/// set a rule: "a = 0"
	{
		CRuleBuilder rb = pdb->AddRule();
		rb.ReserveStaticCriteria( 1, true );
		rb.AddCriterion( CriterionStatic( pdb->SymTable().AddString(TESTKEY), 0, 0 ) );
		rb.SetPayload( new CRuleTestPayload("a = 0") );
	}

	/// set a rule: "a between 0 and 1"
	{
		CRuleBuilder rb = pdb->AddRule();
		rb.ReserveStaticCriteria( 1, true );
		rb.AddCriterion( CriterionStatic( pdb->SymTable().AddString(TESTKEY), 0, 1 ) );
		rb.SetPayload( new CRuleTestPayload("a between 0 and 1") );
	}

	/// set a rule: "a > 1"
	{
		CRuleBuilder rb = pdb->AddRule();
		rb.ReserveStaticCriteria( 1, true );
		rb.AddCriterion( CriterionStatic( pdb->SymTable().AddString(TESTKEY), 2, CriterionBase::s_MAXINTPOS ) );
		rb.SetPayload( new CRuleTestPayload("a > 1") );
	}


	/// set a rule: "*pb <= a <= *pc"
	{
		CRuleBuilder rb = pdb->AddRule();
		rb.ReserveDynamicCriteria( 1, true );
		rb.AddCriterion( CriterionDynamic(pdb->SymTable().AddString(TESTKEY)).SetRange( &g_test_B, &g_test_C ) );
		rb.SetPayload( new CRuleTestPayload("pb = &1; pc = &2; *pb <= a <= *pc") );
	}

	/// set a rule: "a < 0 && a > -100"
	{
		CRuleBuilder rb = pdb->AddRule();
		rb.ReserveStaticCriteria( 1, true );
		rb.AddCriterion( CriterionStatic( pdb->SymTable().AddString(TESTKEY), -100, -1 ) );
		rb.SetPayload( new CRuleTestPayload("a < 0 && a > -100") );
	}

	/// set a rule: "a is a power of two"
	{
		CRuleBuilder rb = pdb->AddRule();
		rb.ReserveLambdaCriteria( 1, true );
		rb.AddCriterion( CriterionLambda( pdb->SymTable().AddString(TESTKEY), new CPowerOfTwoTester ) );
		rb.SetPayload( new CRuleTestPayload("a is a power of two") );
	}
}

void rr2::unittest::TestMatchRules( int32 val, const char * const key ) 
{
	CResponseDB * const pdb = rDB::Get();

	// set up a query
	CResponseQuery query( *pdb );
	query.AddFact( key, val );
	{
		Msg("Query:\n");
		CUtlBuffer buf( 0, 1024, CUtlBuffer::TEXT_BUFFER | CUtlBuffer::CONTAINS_CRLF );
		query.GetHumanReadableStringForDebuggingOnly( buf );
		if ( buf.TellPut() > 0 )
			Msg( (const char *)(buf.Base()) );
	}

	MatchList_t matches;
	Msg( "Found %d matches\n", pdb->FindMatches( query, matches, true ) );
	for ( int i = 0 ; i < matches.Count() ; ++i ) 
	{
		const MatchInfo_t &m = matches[i];
		Msg("\t%s : score %f, %dm %do\n", 
			assert_cast<CRuleTestPayload *>(m.pRulePayload)->m_str.Get(),
			(float) m.score, m.mandatoryCriteriaMatched, m.optionalCriteriaMatched	);
	}
}

void rr2::unittest::InventKeyNames(  rr2::IResponseDB *pdb, uint numsyms, CUtlVector<Symbol> &syms )
{
	// just format the numbers to hexadecimal to make some quick and dirty strings
	syms.RemoveAll();
	syms.EnsureCapacity( numsyms );
	for ( uint i = 0 ; i < numsyms ; ++i )
	{
		char buf[16];
		V_snprintf( buf, sizeof(buf), "%x", i );
		syms.AddToTail( pdb->SymTable().AddString(buf) );
	}
}

void rr2::unittest::TestAddManyRules( IResponseDB *ipdb, 
	const uint randseed, const uint numRules,
	const uint minCritPerRule, const uint maxCritPerRule,
	const int minCritVal, const int maxCritVal,
	const CUtlVector< Symbol > &symbols )
{
	srand( randseed );
	/// temporary hack until I decide what needs to be hoisted out to the interface
	/// and what can be hidden
	CResponseDB *pdb = assert_cast<CResponseDB *>(ipdb); 
	Assert( minCritPerRule > 0 );
	Assert( maxCritPerRule > minCritPerRule );
	Assert( maxCritPerRule < RAND_MAX );
	Assert( minCritVal < maxCritVal );
	Assert( maxCritVal - minCritVal <  RAND_MAX );
	for ( uint ruleiter = 0 ; ruleiter < numRules ; ++ruleiter )
	{
		// copy the vector of symbol names so we can pull at random
		CUtlVector<Symbol> names;
		names.CopyArray( symbols.Base(), symbols.Count());
		const uint numcrit = rand() % ( maxCritPerRule - minCritPerRule ) + minCritPerRule;
		// reserve space
		CRuleBuilder rb = pdb->AddRule();
		rb.ReserveStaticCriteria( numcrit, true );
		for ( uint i = 0 ; i < numcrit ; ++i )
		{
			// choose a symbol at random
			Symbol name;
			{
				uint s = rand() % names.Count();
				name = names[s];
				names.FastRemove(s);
			}
			// choose a range
			int a = ( rand() % (maxCritVal - minCritVal) ) + minCritVal;
			int b = ( rand() % (maxCritVal - minCritVal) ) + minCritVal;
			rb.AddCriterion( CriterionStatic( name, MIN(a,b), MAX(a,b) ) );
		}
	}
}

CCycleCount rr2::unittest::TestRRSpeed( const uint numRules, const uint avgCriteria, const uint numQueries, const uint querysize, bool bFindBestMatchOnly, const uint randseed )
{
	CResponseDB rdb;
	const uint minCriteria = MAX( avgCriteria >> 1, 1 );
	const uint maxCriteria = avgCriteria + minCriteria;
	const uint numTotalSyms = MAX(maxCriteria,querysize) + minCriteria;
	CUtlVector< Symbol > allkeys;
	InventKeyNames( &rdb, numTotalSyms, allkeys );
	TestAddManyRules( &rdb,	randseed, numRules, minCriteria, maxCriteria, -100, 100, allkeys );

	// construct some queries
	CUtlVector<CResponseQuery> queries( 0, numQueries );
	for ( uint i = 0 ; i < numQueries ; ++i )
	{
		// copy the vector of symbol names so we can pull at random
		CUtlVector<Symbol> names;
		names.CopyArray( allkeys.Base(), allkeys.Count());
		queries.AddToTail( CResponseQuery(rdb) );
		queries[i].EnsureCapacity( querysize );
		for ( uint f = 0 ; f < querysize ; ++f )
		{
			// choose a symbol at random
			Symbol name;
			{
				uint s = rand() % names.Count();
				name = names[s];
				names.FastRemove(s);
			}
			queries[i].AddFact( name, rand() % 200 - 100 );
		}
	}

	// start the test
	CFastTimer timer;
	int numRulesMatched = 0;
	// int sumScore = 0;
	MatchList_t matches;
	CUtlVector<IResponseDB::MatchProfilingData_t> profiles;

	if ( !bFindBestMatchOnly ) // find all matching rules
	{
		profiles.SetCount( numQueries );
		timer.Start();
		for ( uint Q = 0; Q < numQueries ; ++Q )
		{
			// try a match
			matches.RemoveAll();

			rdb.FindMatches( queries[Q], matches, false, &profiles[Q] );
			numRulesMatched += matches.Count();
		}
		timer.End();
	}
	else // find best match only 
	{
		timer.Start();
		for ( uint Q = 0; Q < numQueries ; ++Q )
		{
			// try a match
			numRulesMatched += rdb.FindBestMatch( queries[Q], NULL ).IsValid() ? 1 : 0;
		}
		timer.End();
	}
	Msg( "A database of %d rules with an average of %d criteria each was queried %d times in %.4f msec,\n"
		"with an average of %.2f rules matching each query.\n",
		numRules, avgCriteria, numQueries, timer.GetDuration().GetMillisecondsF(), 
		((float)(numRulesMatched) / numQueries ));
	Msg( "Average time per query: %.3f usec\n", timer.GetDuration().GetMicrosecondsF() / numQueries );
	
	if ( !bFindBestMatchOnly )
	{	// compute averages from the profiles
		CCycleCount sumProfileMatch;
		CCycleCount sumProfileSort;
		for ( int i = 0 ; i < profiles.Count() ; ++i )
		{
			sumProfileMatch += profiles[i].nTotalTime;
			sumProfileSort  += profiles[i].nQuerySortTime;
		}
		Msg( "Builtin profiler says an average of %.3fusec per query, %.3fusec in sorting.\n",
			sumProfileMatch.GetMicrosecondsF() / profiles.Count(),
			sumProfileSort.GetMicrosecondsF() / profiles.Count() );
	}
	return timer.GetDuration();
}

#pragma endregion
