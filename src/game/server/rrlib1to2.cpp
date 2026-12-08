/** \file
Machinery for converting a ResponseRules 1 system to a ResponseRules 2, at runtime. 
This is used when we have the systems running in parallel, and want to initialize one system
from the other's data, thus sharing the parsing code. 
*/

#include "cbase.h"
#include "game/server/rrlib1to2.h"
#include "rr_scriptbridge.h"
#include "ai_responsesystem.h"
#include "ai_criteria.h"
#include "responselib/responselib.h"
#include "filesystem.h"

#include "../../responselib/rule.h"

#include "tier1/fmtstr.h"

extern IFileSystem *filesystem;

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

typedef Response ParserResponse;
using namespace rr2;

///@todo Fix handling of fact weights ( they're actually a real, valid thing ) 
void CSpeechScriptBridge::MapOldToNewQuery( const AI_CriteriaSet& inset, rr2::CResponseQuery * RESTRICT pOut )
{
	// wash out the old query if necessary
	pOut->Clear();
	pOut->EnsureCapacity( inset.GetCount() );
	const static AI_CriteriaSet::CritSymbol_t TLK_CONCEPT = AI_CriteriaSet::ComputeCriteriaSymbol( "concept" );

	for ( int i = inset.Head(); inset.IsValidIndex(i) ; i = inset.Next(i) )
	{
		/*
		if ( inset.GetWeight(i) != 1.0 && 
			 !( inset.GetNameSymbol( i ) == TLK_CONCEPT && inset.GetWeight(i) == 5.0 ) )
		{
			Warning( "Query criterion %s has a strange weight %f -- they should always be 1.\n",
				inset.GetName(i), inset.GetWeight(i) );
		}
		*/
		// old system always stored values (even in queries) as strings. :-(
		const char * const pvalue = inset.GetValue( i );
		if ( CResponseSystem::AppearsToBeANumber(pvalue) )
		{
			pOut->AddFact(  TranslateSymbol( inset.GetNameSymbol( i ) ),
							(float)atof(pvalue) );
		}
		else
		{
			pOut->AddFact(	TranslateSymbol( inset.GetNameSymbol( i ) ),
							DB()->Sym( pvalue) );
		}
	}

	return;
}

rr2::Symbol CSpeechScriptBridge::TranslateSymbol( const AI_CriteriaSet::CritSymbol_t &sym )
{
	return DB()->Sym( AI_CriteriaSet::SymbolToStr(sym) );
}

bool CSpeechScriptBridge::FindBestResponse( const AI_CriteriaSet& set, rr2::MatchInfo_t& match, AI_Response &outResponse, IResponseFilter *pFilter /*= NULL */ )
{
// #pragma message("TODO: ELAN NOCHECKIN: Do we need to support IResponseFilter here, or is it redundant?")
	// AssertMsg( pFilter == NULL, "Non-NULL IResponseFilter -- not yet supported by new style response system" );
	rr2::CResponseQuery vQuery( *DB() );
	MapOldToNewQuery( set, &vQuery );
	match = m_pDB->FindBestMatch( vQuery );

	if ( match.IsValid() && match.score > 0 )
	{
		return MakeOldResponse( &outResponse, assert_cast<const CSpeechResponse_t *>(match.pRulePayload), match.score );
	}
	else
	{
		return false;
	}
}