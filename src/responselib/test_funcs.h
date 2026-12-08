//===== Copyright © 1996-2009, Valve Corporation, All rights reserved. ======//
/// @file
/// Header for a grab bag of loose functions used for testing the responselib.
/// \ingroup responselib
//===========================================================================//

#ifndef RESPONSELIB_TESTFUNCS_H
#define RESPONSELIB_TESTFUNCS_H
#ifdef _WIN32
#pragma once
#endif

#include "responselib/responselib.h"
#include "fasttimer.h"

#define TESTKEY "a"
namespace rr2 { namespace unittest
{
	void TestAddRules() ;
	void TestMatchRules( int32 val, const char * const key ) ;

	/// Create numsyms many random keynames and add them to the symbol table in 
	/// pdb. Return the generated symbols in the 'syms' vector.
	void InventKeyNames( rr2::IResponseDB *pdb, uint numsyms, CUtlVector<Symbol> &syms );

	/*! Test bulk-adding a bunch of rules each with many static criteria to a database.
	The number of criteria per rule, and the range of each criterion, is randomly determined via
	srand().

	\param ipdb		The database to add the rules to.
	\param randseed	Seed for the random number generator.
	\param numRules How many rules to add to the database.
	\param minCritPerRule	Each rule will have at least this many criteria.
	\param maxCritPerRule	Each rule will have at most this many criteria. 
	\param minCritVal		Lower bound on the static criterion ranges
	\param maxCritVal		Upper bound on the static criterion ranges
	\param symbols			A list of acceptable keynames for criteria.
	*/
	void TestAddManyRules( IResponseDB *ipdb, 
		const uint randseed, const uint numRules,
		const uint minCritPerRule, const uint maxCritPerRule,
		const int minCritVal, const int maxCritVal,
		const CUtlVector< Symbol > &symbols );

	/*! Perform a speed test on a response database of given rule count, 
	with an average of n many criteria per rule, and queries with a constant
	number of random facts.*/
	CCycleCount TestRRSpeed( const uint numRules, const uint avgCriteria, const uint numQueries, const uint querysize, bool bFindBestMatchOnly, const uint randseed = 42 );
}}

#endif