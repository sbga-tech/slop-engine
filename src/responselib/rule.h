//===== Copyright © 1996-2009, Valve Corporation, All rights reserved. ======//
/// @file
/// Header for rule types used internally within the ResponseDB. 
/// \ingroup responselib
/// \todo This is just a loose sketch and needs implementation.
//===========================================================================//

#ifndef RESPONSELIB_RULE_H
#define RESPONSELIB_RULE_H
#ifdef _WIN32
#pragma once
#endif

#include "criteria.h"

namespace rr2 
{
	class CRuleBuilder;

	/** Represents a single "rule" in the response system --
		a group of mandatory criteria which must be matched,
		optional criteria which increase score if matched, 
		and a payload. 
		
		\todo This is just a loose sketch and needs implementation.
	 */
	class CRule
	{
	public:
		/// base ctor, makes an empty rule. 
		inline CRule();
		~CRule();

		/// try to match against the given rule. 
		/// Returns a score if matched, 0 if failed to match at all.
		/// The score is, by default, the number of criteria matched.
		MatchScore_t Match( CResponseQuery *pQuery, MatchInfo_t * RESTRICT pStats ) ;
		
		/// These functions **DO NOT** automaticallly addref() on the IRulePayload
		/// when called -- if you plan to hang onto the pointer, you must do that yourself!
		const IRulePayload *GetPayload() const { return m_pPayload; }
		IRulePayload *GetPayload() { return m_pPayload; }

		/// True if this rule has a criterion that tests the given key.
		/// Slow to call, should only be used for debugging.
		bool HasCriterionWithKey( const Symbol &keyname ) const;

			// debugging
		/// for profiling
		size_t GetSizeInMem() const; 

		/// Make a human-readable string representing this query.
		/// For debugging only, hence the obnoxious name.
		void GetHumanReadableStringForDebuggingOnly( CUtlBuffer &buf ) const;
		
	protected:
		struct  CriteriaList_t
		{
			/// a sorted vector of static range interval criteria.
			/// (ultimately the rules will actually be sorted by these intervals in a spatial tree)
			CUtlVectorConservative< CriterionStatic > m_static;

			/// a sorted vector of comparisons-to-pointers
			CUtlVectorConservative< CriterionDynamic > m_dynamic;

			/// a sorted vector of comparisons-by-functions
			CUtlVectorConservative< CriterionLambda > m_functors;

			inline CriteriaList_t(){}
			size_t GetSizeInMem() const;
		private:
			/// no copies -- very bad!
			CriteriaList_t( const CriteriaList_t &other );
			CriteriaList_t &operator=( const CriteriaList_t &other );
		} m_mandatoryCriteria, m_optionalCriteria;


		/// Does an AddRef on the payload object given, since they are refcounted.
		void SetPayload( IRulePayload *pPayload ) ;

		/// Should this be a wrapper, a refcount, a ???
		IRulePayload * m_pPayload;

#ifdef DBGFLAG_ASSERT
		/// the RuleBuilder working on me, if any. Used only for asserts --
		/// disabled otherwise so as to waste less memory.
		CRuleBuilder *m_pBuilder; 
#endif
		
	private:
		/// These things are huge, please don't copy them.
		CRule( const CRule &other );
		CRule &operator=( const CRule &other );

		friend class CRuleBuilder;
		// friend class CritListIterator;
	};

	inline CRule::CRule() 
		: m_pPayload(NULL) 
#ifdef DBGFLAG_ASSERT
		, m_pBuilder(NULL)
#endif
	{};

	/// Machinery for creating new CRules and filling them with criteria. 
	/// You "attach" a builder to a rule, call your add criteria/payload/etc 
	/// operations, then detach the builder when you're done. It does important
	/// organizational work inside the rule on detach. The constructor and 
	/// destructor attach and detach the rulebuilder, so coming into and leaving
	/// scope will take care of the work for you.
	///
	/// A Rule is not valid for matching so long as a CRuleBuilder is working on it .
	class CRuleBuilder
	{
	public:
		inline CRuleBuilder( IResponseDB *pdb, CRule *pRule );
		inline ~CRuleBuilder();

		/// Cancel the rule build, so that it isn't added to the database.
		/// This rule builder becomes invalid.
		void Cancel();

		/// Set this builder to auto-cancel on delete. 
		/// A convenience for cases where you've got a big function building a rule, and
		/// you want to be able to early-out of it in case validation fails partway through.
		/// If you set this to true, the rulebuilder will automatically abort when it goes out of
		/// scope; thus, you can "commit" the rule by calling AutoCancel(false). 
		/// AutoCancel defaults to false, so in the default case any CRuleBuilder is committed as
		/// soon as it goes out of scope.
		inline void SetAutoCancel( bool bAutoCancel = true );

		/// Set the payload object for the attached rule.
		void SetPayload( IRulePayload *payload );

		///@{
		/// Reserve space for this many more criteria of the specified type. 
		/// This reservation is in addition to any space previously reserved.
		/// If you over-reserve space, it'll get compacted back down when the
		/// rulebuilder exits.
		/// \param nCount Number of criteria to allocate
		/// \param bMandatory reserve space in the mandatory criteria pool if true, else the optional pool
		void ReserveStaticCriteria(	 int nCount, bool bMandatory );
		void ReserveDynamicCriteria( int nCount, bool bMandatory );
		void ReserveLambdaCriteria(  int nCount, bool bMandatory );
		///@}

		/// Get the rule this builder is currently working on -- you are
		/// not allowed to change it.
		inline const CRule *GetRule() const { return m_pRule; }
		
		/// Compact down the criterion vectors to use only as much space as they
		/// actually need -- convenient in cases when you over-reserve at startup
		/// because you don't know how much space you'll need. This automatically
		/// gets called when the RuleBuilder detaches.
		void Compact();

		///@ name Placeholder add functions
		///		  All these should be replaced with a more efficient bulk-add.
		///@{

		/// Add a static criterion. 
		/// @todo  maybe should have some parameter type that isn't the actual criterion class.
		void AddCriterion( const CriterionStatic &crit, bool bMandatory = true );

		/// Add a dynamic criterion. 
		/// @todo  maybe should have some parameter type that isn't the actual criterion class.
		void AddCriterion( const CriterionDynamic &crit, bool bMandatory = true );

		/// Add a functor criterion. 
		/// Ownership of the functor pointer you give it is tracked by reference count,
		/// so the ICriterionFunctor will be deleted when the response DB is cleaned up
		/// (unless you hold a reference to it from somewhere else of course).
		/// \param pFunc a pointer to some subclass of the ICriterionFunctor object
		/// that contains the logic for your comparator. 
		/// \param bMandatory If true, rule will be rejected altogether if this rule doesn't match. If false, this rule can only improve score.
		/// \see CriterionLambda
		void AddCriterion( const CriterionLambda &crit, bool bMandatory = true );

		///@}

		inline bool IsCancelled() const { return m_pRule == NULL; }

		/// A convenience to get the attached database
		inline IResponseDB *DB() const { return m_pDB; }

	private:
		/// set up the rule before starting work
		void Begin();

		/// all done with working on this rule.
		void Done();

		/// some asserts that we want to run during the destructor
		void OnDestructAsserts() const;

	protected:
		bool m_bAutoCancel;
		CRule *  m_pRule;
		IResponseDB * const m_pDB;
	};

	CRuleBuilder::CRuleBuilder( IResponseDB *pdb, CRule *pRule ) 
		: m_pRule(pRule), m_pDB( pdb ), m_bAutoCancel(false)
	{
		AssertMsg( pRule, "NULL rule passed to CRuleBuilder" );
		Begin();
	}

	CRuleBuilder::~CRuleBuilder() 
	{
		if ( m_bAutoCancel && !IsCancelled() )
		{
			Cancel();
		}
		Done();
		OnDestructAsserts();
	}


	void CRuleBuilder::SetAutoCancel( bool bAutoCancel )
	{
		m_bAutoCancel = bAutoCancel;
	}
}

#endif