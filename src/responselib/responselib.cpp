//===== Copyright © 1996-2007, Valve Corporation, All rights reserved. ======//
//
/// \file
///	main file for responselib.lib
/// \ingroup responselib
//
//===========================================================================//

#include "tier0/platform.h"
#include <typeinfo>
#include "responselib/responselib.h"
#include "criteria.h"
#include "rule.h"
#include "responsedb.h"
#include <typeinfo>
#include <limits>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace rr2;

const int	CriterionBase::s_MAXINTPOS	=  INT_MAX;
const int	CriterionBase::s_MAXINTNEG	=  INT_MIN;
const float CriterionBase::s_MAXFLOATPOS =  FLT_MAX;
const float CriterionBase::s_MAXFLOATNEG = -FLT_MAX; // floats are sign-magnitude



CRuleBuilder IResponseDB::AddRule()
{
	return CRuleBuilder( this, AllocRule() );
}

/*
// for quickly checking the sizes of these structs ( just look at the asm output )
uint dbg_sizeofcriterionstatic = sizeof(rr2::CriterionStatic);
uint dbg_sizeofcriteriondynamic = sizeof(rr2::CriterionDynamic);
uint dbg_sizeofcriterionlambda = sizeof(rr2::CriterionLambda);
*/

bool ICriterionFunctor::TypeError( const ParamType_t &nBadType )
{
	const char * const pszRealTypeName = typeid(*this).name();
	const char * const pszExpectedType = ParamTypeToStr( m_nParamType );
	const char * const pszReceivedType = ParamTypeToStr( nBadType );
	Warning(  "Criterion functor %s expected param of type %s but got %s.\n",
		pszRealTypeName, pszExpectedType, pszReceivedType );
	AssertMsg3( false, "Criterion functor %s expected param of type %s but got %s.\n",
		pszRealTypeName, pszExpectedType, pszReceivedType );
	return false;
}

const char * ICriterionFunctor::ParamTypeToStr( const ParamType_t nType )
{
	switch ( nType )
	{
	case kVARTYPE_ERR	  :
		return "ERROR";
	case kVARTYPE_INT   :
		return "int";
	case kVARTYPE_FLOAT :
		return "float";
	case kVARTYPE_SYMBOL:
		return "UtlSymbol";
	case kVARTYPE_STRING:
		return "(const char *)";
	default:
		return "UNKNOWN";
	}
}


bool ICriterionFunctorString::Compare( const Symbol &keyname, const RVariant &val, const CResponseQuery *pquery )
{
	AssertMsg1( val.IsSymbol() , "Tried to compare a non-symbol CFact value to a string in %s", typeid(*this).name() );
	return CompareString( pquery->String(keyname), pquery->String(val.Sym()) );
}

/// @todo Need to decide who deletes the actual functor
/// objects -- does it happen here, in the DB, or is it
/// refcounted?
CriterionLambda::~CriterionLambda()
{
}

void MatchList_t::SortByScoreDescending()
{
	Sort( MatchInfo_t::CompareByScoreDesc );
}

int MatchInfo_t::CompareByScoreDesc( const MatchInfo_t *a, const MatchInfo_t *b  )
{
	return b->score - a->score;
}

// certain compile time asserts are only available in C++0x 
// per standard section n3242 : In C++0x the macro __cplusplus will be set to a value that differs from (is greater than) the current 199711L.
#if defined(__cplusplus) && ( _MSC_VER >= 1600 || __cplusplus > 199711L )
#define CPP11
// for the static_assert below
#include <type_traits>
#else 
#define static_assert( x, y )  COMPILE_TIME_ASSERT( x )
#endif

/// This function exists only to assert various things at compile time.
static void CompileTimeAsserts()
{
	// if this assert trips, a string symbol won't fit into an int, so 
	// you can't turn an rr2::Symbol into an int, and so the R-tree will
	// fail to look up symbols. 
	static_assert( sizeof(UtlSymId_t) <= sizeof(int32), "if this assert trips, a string symbol won't fit into an int, so you can't turn an rr2::Symbol into an int, and so the R-tree will fail to look up symbols." );

	// Packing of the CriterionStatic assumes that we're using 32-bit
	// IEEE754 floats.
	static_assert( sizeof( float ) == sizeof(int32), "Packing of the CriterionStatic assumes that we're using 32-bit IEEE754 floats." );

	// Packing of CriterionDynamic assumes that pointers to numerical types
	// are the same size. 
	static_assert( sizeof( float *) == sizeof ( int * ), "Packing of CriterionDynamic assumes that pointers to numerical types are the same size." );

	// make sure the VarType_t's claims about its bit size are consistent
	static_assert( kVARTYPE_MAX < (1 << kVARTYPE_T_BITS), "VarType_t's claims about its bit size are inconsistent" );

	///////// assumptions about RVariant:
	static_assert( sizeof( RVariant ) <= 8, "RVariant size is assumed to be 64 bits (see its desc for details)" );

#ifdef CPP11
	static_assert( std::is_pod<MatchInfo_t>::value, "MatchInfo_t must be a POD type. Did you add a constructor or some other naughty C++ism?" );
#endif

	// not really important assumptions, just tripwires to warn me if I inadvertently
	// do something that makes a criterion object bigger ( they're very sensitive to L1 pressure )
	static_assert( sizeof( CriterionStatic )  <= 0x14 , "CriterionStatic is bigger than 20 bytes" );
	// static_assert( sizeof( CriterionDynamic ) <= sizeof(int*) * 4, "CriterionDynamic is bigger than 4 pointers" );
	static_assert( sizeof( CriterionLambda )  <= sizeof(void*) * 3, "CriterionLambda is bigger than 3 pointers" );
}

