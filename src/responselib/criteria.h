//===== Copyright © 1996-2009, Valve Corporation, All rights reserved. ======//
/// @file
/// Header for criterion types used internally within the ResponseDB. 
///
/// \ingroup responselib
//===========================================================================//
#ifndef RESPONSELIB_CRITERIA_H
#define RESPONSELIB_CRITERIA_H
#ifdef _WIN32
#pragma once
#endif

#include "responselib/responselib.h"
#include "responsequery.h"

// define this to have the float criterion checks assert if comparands
// miss their ranges by less than epsilon (which may expose an inaccuracy
// in the static criteria -- see the warning on CriterionStatic). 
// having this many asserts may make debug builds unacceptably slow, so 
// if they become a problem, you can undef this even in assert builts.
#ifdef DBGFLAG_ASSERT
// #define RESPONSERULES_ASSERT_EPSILON_RANGES
#endif

/** \page rr_internal_criteria  Response Criteria

	In the responselib, criteria are either boolean numeric comparisons (like = or >) 
	or lambda-functions (like " < ($globalfunc() + 2)"). All strings become 32 bit 
	hashes, so equality to a string is really a numeric comparison.

	However, there are performance constraints: comparisons to numbers are faster 
	than running functions on the fly, and comparisons to static, compile-time 
	numbers are faster than comparisons to runtime variables. So we expose this
	constraint by treating three different kinds of comparison as distinct types:
	- static data (numbers known at load time), 
	- dynamic data (numbers loaded from runtime variables), and 
	- functions (arbitrary comparison code). 

	Static and dynamic criteria distinguish between int and float numbers
	(at compile time), rather than simply representing all data as floats, 
	because branching on an integer comparison is much faster than branching
	on floats for all CPUs we support (circa 2011), especially the PowerPCs in
	x360 and PS3. The binary search tree, in particular, ought to do lexical
	comparisons on floats as bit patterns.

	These three criteria DO NOT inherit functions from their common base class,
	because the whole point of treating the static and dynamic comparisons 
	differently is to avoid an indirect function call -- this system is built
	for speed! A rule's criteria set is built to contain these types in separate 
	lists, so that it can cull by the static comparisons first (via a binary 
	search tree), then the dynamic ones, then functions. If the static comparisons
	don't involve function calls, then they run much more quickly and become a
	fast first-pass cull. 

	The *one* thing all criteria do inherit is a symbol name, since they all
	have it and they all get sorted by it. 
 */

namespace rr2 
{
	/// Base class for criteria types. 
	/// Criteria \ref rr_internal_criteria "DO NOT inherit functions from their base class."
	/// Just a symbol name, since they all get sorted by it. 
	/// @todo Improve L1 cache locality by not storing names *in* the criteria,
	/// but in a parallel array. (Do this when moving to R-trees.)
	struct CriterionBase
	{
		// CriterionBase() : m_name(Symbol::kINVALID) {}
		CriterionBase( const Symbol &name, MatchScore_t weight = 1 ) : m_name(name), m_weight(weight) {}

		/// ***DO NOT*** replace this with a virtual function!
		inline MatchScore_t Weight() const { return m_weight; }
		inline const Symbol &Name() const { return m_name; }

		Symbol m_name;
		MatchScore_t m_weight;

		///@{
		/// @brief Some const limits used to specify infinities for 
		/// open ended ranges.
		///
		/// ie, x >= a is actually represented as x in [ a , +inf ]  
		static const int32 s_MAXINTPOS;
		static const int32 s_MAXINTNEG;
		static const float s_MAXFLOATPOS;
		static const float s_MAXFLOATNEG;
		///@}
	};

	/** A criterion consisting of a comparison to a static (compile-time) constant: 
		more specifically, determining a number (int or float) lies within a range
		[a,b] inclusive. The comparison x=c is accomplished by setting a=b=c, 
		and x!=c by setting the "not" flag. x >= c is accomplished by setting 
		b = +inf and a to c + epsilon. 

		The reason for representing all static comparisons as ranges is so that they
		can be searched with a spatial index data structure, like an R-tree, which ought
		to give us log-time.

		See \ref rr_internal_criteria "Response Criteria" for details.

		\warning For performance reasons, the internal float comparisons always use
		the "or-equal-than" inequality operators -- thus, to represent a < x , 
		we actually test a + epsilon <= x . This could lead to possible inaccuracies
		if ranges are close to epsilon in size, which is unlikely in practice. But 
		if it's a problem, add "useeq" bool flags and two additional if-comparisons
		before the float (sigh).

		\todo This has a Compare() member function for now, because the prototype
		will just use a linear search through a list, but in a fast implementation
		the DB should store these sorted in an R-tree and match them directly. The
		R-tree should use direct integer comparisons on the float bit patterns for 
		searching, as that's precisely the situation where the speedup is most 
		significant.

		\todo These structures could be made smaller by using eg 16-bit numbers, 
		but that's a complication not yet necessary.
	 */
	struct CriterionStatic : public CriterionBase
	{
		///@todo Do we want to make these via ctors, or via static factories?
		///@{
		inline CriterionStatic( const Symbol &keyname, int32 bottom, int32 top, bool bNot = false, MatchScore_t weight = 1 ); ///< true iff bottom <= x <= top  (or set m_bNot to mean the inverse)
		inline CriterionStatic( const Symbol &keyname, float bottom, float top, bool bNot = false, MatchScore_t weight = 1 ); ///< true iff bottom <= x <= top  (or set m_bNot to mean the inverse)
		inline CriterionStatic( const Symbol &keyname, const Symbol &strval, bool bNot = false, MatchScore_t weight = 1 );
		/// A variant that lets you specify whether the bottom and top are >= or > 
		/// so, distinguish between bottom <= x <= top and bottom < x < top
		/// @param bMinUseGeq if true, the comparison is bottom <= x ; if false, comparison is bottom < x
		/// @param bMaxUseLeq if true, the comparison is top >= x ; if false, comparison is top > x
		inline CriterionStatic( const Symbol &keyname, float bottom, float top, bool bNot, bool bMinUseGeq, bool bMaxUseLeq, MatchScore_t weight = 1 ); 
		///@}

		template< typename T >
		inline bool Compare( const T &x ); 

		/// for uniformity with the other criteria; the pQuery is not used.
		inline bool Compare( const RVariant &var, const CResponseQuery * const pQuery = NULL ); 

		inline bool CompareAsInt( int32 i ) const ;
		inline bool CompareAsFloat( const float &f ) const ;

		inline bool UseFloat() const { return m_bIsFloat; }

		inline const ICriterionFunctor::ParamType_t GetParamType() const 
		{  // would have probably been smarter to just store this in all criteria rather than all these m_b flags... should go back and fix that.
			if ( m_bIsString ) 
				return kVARTYPE_SYMBOL;
			else if ( m_bIsFloat )
				return kVARTYPE_FLOAT; 
			else
				return kVARTYPE_INT;
		}

		/// For debugging, print a text representation of this criterion.
		void DebugDump( CUtlBuffer &bufout, const RRSymbolTable_t &symbolTable ) const;
		
	protected:

		bool m_bIsFloat : 1; ///< true if this is a float value, false if it's an int value
		bool m_bIsString : 1; ///< true if the "ints" are actually symbols.
		bool m_bNot : 1; ///< if true, the meaning of this comparison is inverted (ie, x must be OUTSIDE [a,b])
		

		union 
		{
			struct 
			{
				int32 na, nb;
			} m_ints;
			struct 
			{
				float fa, fb;
			} m_floats;
		};
		
	};
	
	/// A criterion consisting of a comparison to a runtime variable (eg, a pointer). 
	/// This stores a pair of direct pointers to numerical types, providing a middle ground
	/// between the performance of searching in a sorted R-tree (the static criteria), 
	/// and the penalty of an indirect function call (the CriterionLambda). 
	/// Because this always stores a *range* of types, comparisons like x >= a must
	/// actually be comparisons of x in [ a, +inf ]. Thus this has some convenience 
	/// functions for automatically setting up ranges when you really want a basic
	/// inequality.
	///
	/// For performance reasons, only supports word-sized signed numerical types 
	/// (eg int and float). That's because these comparisons are supposed to compile
	/// to constant, known instruction streams with minimal branching and no indirect
	/// jumps (ie either vtable calls or switches). 
	///
	/// If you want to compare to a more exotic type, use a CriterionLambda. 
	/// 
	/// See \ref rr_internal_criteria "Response Criteria" for more.
	///
	/// \par Wisecrack
	///	With no less than four pointers, maybe this should have been called "CriterionCacheMiss" instead. 
	/// \todo In practice it may be too dangerous to store hot pointers like this so
	/// we may use a generic weak reference system, or something.
	struct CriterionDynamic : public CriterionBase
	{
		inline CriterionDynamic( const Symbol &name );

		bool Compare( int n ) const ;
		bool Compare( const float &f ) const ;
		inline bool Compare( const RVariant &var ) const ;
		/// for uniformity this also has a version of Compare() accepts a query parameter,
		/// which is then ignored.
		FORCEINLINE bool Compare( const RVariant &var, const CResponseQuery * const pQuery )
		{
			return Compare( var );
		}

		inline const ICriterionFunctor::ParamType_t GetParamType() const 
		{  // would have probably been smarter to just store this in all criteria rather than all these m_b flags... should go back and fix that.
			if ( m_bIsFloat )
				return kVARTYPE_FLOAT; 
			else
				return kVARTYPE_INT;
		}

		///@{
		/// @brief sets this as a comparison that returns true iff x >= *a and x <= *b. 
		/// \param bNot inverts the meaning (eg !( x >= *a && x <= *b ) ).
		/// \return Itself (fluent interface)
		inline CriterionDynamic & SetRange( const int *a, const int *b, bool bNot = false );
		inline CriterionDynamic & SetRange( const float *a, const float *b, bool bNot = false );
		///@}

		///@{
		/// @brief sets this as a comparison that returns true iff x == *a
		/// \param bNot inverts the meaning (eg x != a ).
		/// \return Itself (fluent interface)
		inline CriterionDynamic & SetCompareEq( const int *a, bool bNot = false );
		inline CriterionDynamic & SetCompareEq( const float *a, bool bNot = false );
		///@}

		///@{
		/// @brief sets this as a comparison that returns true iff x >= *a
		/// \param bNot inverts the meaning (eg x < a ).
		/// \return Itself (fluent interface)
		inline CriterionDynamic & SetCompareGte( const int *a, bool bNot = false );
		inline CriterionDynamic & SetCompareGte( const float *a, bool bNot = false );
		///@}

		///@{
		/// @brief sets this as a comparison that returns true iff x <= *a
		/// \param bNot inverts the meaning (eg x > a ).
		/// \return Itself (fluent interface)
		inline CriterionDynamic & SetCompareLte( const int *a, bool bNot = false );
		inline CriterionDynamic & SetCompareLte( const float *a, bool bNot = false );
		///@}

	protected:

		bool m_bIsFloat : 1; ///< true if this is a float range, false if it's an int range
		bool m_bNot : 1; ///< if true, the meaning of this comparison is inverted (ie, x must be OUTSIDE [a,b])

		/// a pair of pointers, a numeric range
		union 
		{
			/// specifies an integer range
			struct 
			{
				const int *pa; const int *pb;
			} m_intps;
			/// specifies an integer range
			struct 
			{
				const float *pfa; const float *pfb;
			} m_floatps;
		};
		
	};

	/// A criterion consisting of a call to an arbitrary function.
	///
	/// Ownership of the functor pointer you give it is tracked by reference count
	/// so you can have multiple CriterionLambdas all pointing at the same functor.
	/// The ref-counting will take care of deleting the ICriterionFunctor * object
	/// when the last lambda has gone.
	/// See \ref rr_internal_criteria "Response Criteria" for more.
	class CriterionLambda  : public CriterionBase
	{
	public:
		CriterionLambda( const Symbol &name, ICriterionFunctor *pFunc ) 
			: CriterionBase(name), m_pFunctor( pFunc ) { Assert(pFunc); }
		CriterionLambda( const CriterionLambda &other ) 
			: CriterionBase(other.m_name), m_pFunctor( other.m_pFunctor ) { Assert(m_pFunctor); }
		~CriterionLambda();

		/// Accessor to the set param type of this criterion.
		inline const ICriterionFunctor::ParamType_t &GetParamType() const { return m_pFunctor->GetParamType(); }

		inline bool Compare( const RVariant &var, const CResponseQuery * pQuery );

		/// prevent any foolishness with self-assignment 
		inline CriterionLambda &operator=( const CriterionLambda &other );
		
	protected:
		CSmartPtr<ICriterionFunctor> m_pFunctor;
		
	};
};

// inline function bodies live in their own file to 
// keep this one more readable
#include "criteria_inlines.h"



#endif
