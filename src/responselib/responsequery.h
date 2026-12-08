//===== Copyright © 1996-2009, Valve Corporation, All rights reserved. ======//
/// @file
/// Header for template functions used by CResponseQuery and others
///
/// \ingroup responselib
//===========================================================================//
#ifndef RESPONSELIB_QUERY_H
#define RESPONSELIB_QUERY_H
#ifdef _WIN32
#pragma once
#endif

#include "responselib/responselib.h"

namespace rr2
{
	// declaration of CResponseQuery is in responselib.h

	/// A comparator to be used when sorting vectors of things by their
	/// Symbol member. In current practice this happens via the CRT qsort()
	/// function, which actually takes a function pointer and makes a bazillion
	/// calls to it. That's bad, so eventually I'd like to replace all that
	/// with an stl-style static LessFunc comparator. This class exists to
	/// make that day easier when it comes.
	/// 
	/// @todo All call sites should use some faster templatized vector sort than 
	/// the old C-style zillions-of-function-calls sort
	/// @todo A binary predicate suitable for use in STL algorithms like std::sort
	template<class T, const Symbol T::*SYMPTR> 
	struct ComparatorBySymbol
	{
		/// returns <0 if the Symbol in A is less than the Symbol in B, 
		/// 0 if they're the same, 
		/// >0 if b.symbol > a.symbol
		inline static int Compare( const T &a, const T &b )
		{
			return a.*SYMPTR - b.*SYMPTR;
		}

		/// a static function suitable for use in CUtlVector::Sort() or qsort()
		static int __cdecl qsortcompare( const T *a, const T *b )
		{
			return Compare( *a, *b );
		}

		/// typedef of qsortcompare to simplify any other references to it.
		typedef int (__cdecl *sortfunc_t)( const T *a, const T *b );

		/// Use this version when trying to sort things that inherit from T, 
		/// rather than being T's themselves.
		///
		/// An irksome workaround for the fact that the compiler can't automatically 
		/// cast a pointer to an inherited member to a pointer to a base class member,
		/// eg attempting typedef ComparatorBySymbol< CriterionStatic,  &CriterionStatic::m_name >
		/// results in error C2440: 'specialization' : cannot convert from 'rr2::Symbol rr2::CriterionBase::* ' to 'const rr2::Symbol rr2::CriterionStatic::* '
		template< class U >
		static int __cdecl qsortchild( const U *a, const U *b )
		{
			return qsortcompare( a, b );
		}
	};
}

#endif