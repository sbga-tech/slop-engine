//===== Copyright © 1996-2009, Valve Corporation, All rights reserved. ======//
/// @file
/// Contains the private implementation of CResponseDB.
/// \ingroup responselib
/// \todo This is just a loose sketch and needs implementation.
//===========================================================================//

#ifndef RESPONSELIB_RESPONSEDB_H
#define RESPONSELIB_RESPONSEDB_H
#ifdef _WIN32
#pragma once
#endif


namespace rr2
{
	
	// detailed documentation
/*! \class IResponseDB

    Because the rules database needs to store a bunch of types that are internal to the 
    response system, we can't declare the class itself here in the public header. It 
    has to be hidden behind either an abstract interface, or a pImpl opaque pointer idiom.
    We've used the abstract interface here, which means that all of these function calls have
    a virtual lookup penalty (about 20-40 cyc on the PPC) This is probably okay because all
    of these functions take many microseconds to execute, so the relative overhead is small, 
    but be careful not to introduce anything to this interface that you expect to call many times
    per query. For example, FindMatches()'s return structure is an array, so it returns a lot
    of data per call; moreover, the array's elements contain direct pointers to the payload
    data, avoiding the need for a GetRuleByIndex() function, which would be too slow.

    @todo Maybe there ought to be a way to access the CRule type itself,
    	  rather than just the payload. That would require exposing the CRule
    	  type declaration in the public headers. Or maybe hide it all behind
    	  interfaces? That's a lot of wrapping layers just to hide some ugliness..
 */

/// Implementation of a response database.
class CResponseDB : public IResponseDB
{
public:
	/// an index into the rules vector (for loading frm outside this class) 
	typedef int RuleIdx_t; 
	
	/// Find the single highest-scoring match for the query.
	/// If multiple rules match with the same score, an arbitrary one is returned. 
	/// \return an invalid MatchInfo_t if no rules matched.
	virtual MatchInfo_t FindBestMatch( CResponseQuery &query, MatchProfilingData_t *pProfileInfo = NULL );

	/// Find all matches for the given query. 
	/// \param matchlist All found matches will go here. 
	/// \param sorted If true, matches will be sorted in reverse order (highest score to lowest)
	/// \return number of matches found. 
	virtual int FindMatches( CResponseQuery &query, MatchList_t &matchlist, bool bSortByScore = true , MatchProfilingData_t *pProfileInfo = NULL );

	inline CRule &GetRule( const RuleIdx_t &i ) { return m_Rules[i]; }
	inline const CRule &GetRule( const RuleIdx_t &i ) const { return m_Rules[i]; }

	inline CRule &operator[]( const RuleIdx_t &i ) { return GetRule(i); }
	inline const CRule &operator[]( const RuleIdx_t &i ) const { return GetRule(i); }

	/// Allocate space for a rule in this db, so you can fill it in.
	/// (CRules can't be copied.)
	CRule *AllocRule( void );

protected:

	/// Kill this rule in the db, and then DELETE IT. The rule pointer
	/// is invalid after a call to this function.
	/// \return false if the rule couldn't be found in the database. In this case the rule is not deleted.
	bool DeleteRule( CRule *pRule );

public: // Loading and unloading the database.

	void ReserveRules( int nEnsureCapacity );

public:
	/// @name Profiling 
	///		  Functions and data for performance and memory profiling.
	///@{

	/// Try to work out the total current memory consumption of this DB.
	virtual size_t GetMemStats() ;

	/// Make a human-readable string representing this database.
	/// For debugging only, hence the obnoxious name.
	virtual void GetHumanReadableStringForDebuggingOnly( CUtlBuffer &buf ) const;
	///@}

protected:
	/// Make a heuristic guess at how many elements ought to be reserved in the
	/// MatchList_t to contain all results from the query.
	int GuessMatchListSize( CResponseQuery &query );

	/// The internal store of Rules (not sorted in any useful way right now)
	CUtlVector< CRule > m_Rules;

};



}


#endif