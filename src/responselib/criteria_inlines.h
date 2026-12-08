//===== Copyright © 1996-2012, Valve Corporation, All rights reserved. ======//
/// @file
/// Inline function definitions for the CriterionXXX types. 
/// Meant to be included via criteria.h (don't include directly).
/// \ingroup responselib
///
//===========================================================================//
#ifdef _WIN32
#pragma once
#endif

// rather than the usual include-guards, throw an outright error 
// if this file is included improperly:
#ifndef RESPONSELIB_CRITERIA_H
#error criteria_inlines.h should only be included from inside criteria.h!
#endif

#ifdef RESPONSELIB_CRITERIA_INLINES_H
#error criteria_inlines.h was somehow included twice! (Shouldn't be possible if it's only included by criteria.h)
#else
#define RESPONSELIB_CRITERIA_INLINES_H
#endif


/// returns ( x >= a && x <= b )
/// \todo Make this a branchless implementation
FORCEINLINE bool iinrange( int x, int a, int b )
{
	return ( x >= a && x <= b );
}

rr2::CriterionStatic::CriterionStatic( const Symbol &keyname, int32 bottom, int32 top, bool bNot, MatchScore_t weight )
	: CriterionBase( keyname, weight )
	, m_bNot( bNot ), m_bIsFloat( false ), m_bIsString( false )
{
	m_ints.na = bottom;
	m_ints.nb = top;
}

rr2::CriterionStatic::CriterionStatic( const Symbol &keyname, float bottom, float top, bool bNot, MatchScore_t weight )
	: CriterionBase( keyname, weight )
	, m_bNot( bNot ), m_bIsFloat( true ), m_bIsString( false )
{
	m_floats.fa = bottom;
	m_floats.fb = top;
}


rr2::CriterionStatic::CriterionStatic( const Symbol &keyname, float bottom, float top, bool bNot, bool bMinUseGeq, bool bMaxUseLeq, MatchScore_t weight )
	: CriterionBase( keyname, weight )
	, m_bNot( bNot ), m_bIsFloat( true ), m_bIsString( false )
{
	m_floats.fa = bMinUseGeq ? bottom : bottom * ( 1.0 + FLT_EPSILON );
	m_floats.fb = bMaxUseLeq ? top : top * ( 1.0 - FLT_EPSILON );
}

rr2::CriterionStatic::CriterionStatic( const Symbol &keyname, const Symbol &strval, bool bNot, MatchScore_t weight  )
	: CriterionBase( keyname, weight )
	, m_bNot( bNot ), m_bIsFloat( false ), m_bIsString( true )
{
	m_ints.na = m_ints.nb = strval;
}


/** \todo Maybe this is bad: comparing a float like 3.5 to an int range like [-2, 3] will
			still return TRUE because the float gets rounded down. Maybe we need to always 
			promote to the most general type?
 */
template <typename T>
bool rr2::CriterionStatic::Compare( const T &x )
{
	return m_bIsFloat ? CompareAsFloat( x ) : CompareAsInt(x) ;
}


bool rr2::CriterionStatic::Compare( const RVariant &var, const CResponseQuery * const pQuery )
{
	AssertMsg2( !(m_bIsFloat && var.IsSymbol()), 
		"Tried to compare variant with symbol value \"%s\" to a floating-point criterion %s.\n",
		pQuery->String( var.Sym() ),
		pQuery->String( m_name ) );
	return m_bIsFloat ? CompareAsFloat( var.Float() ) : CompareAsInt( var.Int() ) ;
}

/*
bool rr2::CriterionStatic::Compare( int i )
{
	return m_bIsFloat ? CompareAsFloat( i ) : CompareAsInt( i );
}

bool rr2::CriterionStatic::Compare( float f )
{
	return m_bIsFloat ? CompareAsFloat( f ) : CompareAsInt( i );
}
*/

inline bool rr2::CriterionStatic::CompareAsInt( int32 i ) const 
{
	return i >= m_ints.na && i <= m_ints.nb ;
}

/// @todo Compare using the int unit instead of the float unit
inline bool rr2::CriterionStatic::CompareAsFloat( const float &f ) const
{
	// In assert mode, throw asserts if f misses its range by less than epsilon,
	// as this could expose an inaccuracy in the way we test inequalities.
#ifdef RESPONSERULES_ASSERT_EPSILON_RANGES
	AssertMsg3( f >= m_floats.fa || m_floats.fa - f > FLT_EPSILON * 8.0 , "%f is %E below %f, possible floating point inaccuracy error",
		f, m_floats.fa - f, m_floats.fa	);
	AssertMsg3( f <= m_floats.fb || f - m_floats.fb > FLT_EPSILON * 8.0 , "%f is %E above %f, possible floating point inaccuracy error",
		f, f - m_floats.fb, m_floats.fb	);
#endif

	return f >= m_floats.fa && f <= m_floats.fb;
}

// default constructor
rr2::CriterionDynamic::CriterionDynamic( const Symbol &name ) 
	: m_bIsFloat( false )
	, m_bNot( false )
	, CriterionBase( name )
{
	// null out my pointers
	m_intps.pa = m_intps.pb = NULL;
}

inline rr2::CriterionDynamic & rr2::CriterionDynamic::SetRange( const int *a, const int *b, bool bNot )
{
	Assert( a );
	Assert( b );
	m_intps.pa = a;
	m_intps.pb = b;
	m_bNot = bNot;
	m_bIsFloat = false;
	return *this;
}

inline rr2::CriterionDynamic & rr2::CriterionDynamic::SetRange( const float *a, const float *b, bool bNot )
{
	Assert( a );
	Assert( b );
	m_floatps.pfa = a;
	m_floatps.pfb = b;
	m_bNot = bNot;
	m_bIsFloat = true;
	return *this;
}

inline rr2::CriterionDynamic & rr2::CriterionDynamic::SetCompareEq( const int *a, bool bNot  )
{
	Assert( a );
	m_intps.pa = a; 
	m_intps.pb = a; 
	m_bNot = bNot;
	m_bIsFloat = false;
	return *this;
}

inline rr2::CriterionDynamic & rr2::CriterionDynamic::SetCompareEq( const float *a, bool bNot )
{
	Assert( a && _finite( *a ) );
	m_floatps.pfa = a;
	m_floatps.pfb = a;
	m_bNot = bNot;
	m_bIsFloat = true;
	return *this;
}

inline rr2::CriterionDynamic & rr2::CriterionDynamic::SetCompareGte( const int *a, bool bNot  )
{
	Assert( a );
	m_intps.pa = a; 
	m_intps.pb = &s_MAXINTPOS; 
	m_bNot = bNot;
	m_bIsFloat = false;
	return *this;
}

inline rr2::CriterionDynamic & rr2::CriterionDynamic::SetCompareGte( const float *a, bool bNot )
{
	Assert( a && _finite( *a ) );
	m_floatps.pfa = a;
	m_floatps.pfb = &s_MAXFLOATPOS;
	m_bNot = bNot;
	m_bIsFloat = true;
	return *this;
}

inline rr2::CriterionDynamic & rr2::CriterionDynamic::SetCompareLte( const int *a, bool bNot  )
{
	Assert( a );
	m_intps.pa = &s_MAXINTNEG; 
	m_intps.pb = a; 
	m_bNot = bNot;
	m_bIsFloat = false;
	return *this;
}

inline rr2::CriterionDynamic & rr2::CriterionDynamic::SetCompareLte( const float *a, bool bNot )
{
	Assert( a && _finite( *a ) );
	m_floatps.pfa = &s_MAXFLOATNEG;
	m_floatps.pfb = a;
	m_bNot = bNot;
	m_bIsFloat = true;
	return *this;
}

inline bool rr2::CriterionDynamic::Compare( int n ) const
{
	// the != m_bNot here ought to compile to an XOR ( logical exclusive disjunction ) 
	if ( m_bIsFloat )
	{	// promote to floating point comparison 
		return ( n >= *m_floatps.pfa && n <= *m_floatps.pfb ) != m_bNot;
	}
	else // basic int-int comparison 
	{
		return iinrange( n, *m_intps.pa, *m_intps.pb ) != m_bNot;
	}
}

/// if the internal range is stored as ints, this promotes
/// them to floats to do the comparison, which is slow but
/// avoids things like 3.1 being considered "equal" to 3
/// \todo make branchless (as much as possible)
inline bool rr2::CriterionDynamic::Compare( const float &f ) const 
{
	// the != m_bNot here ought to compile to an XOR ( logical exclusive disjunction ) 
	if ( m_bIsFloat )
	{
		return ( f >= *m_floatps.pfa && f <= *m_floatps.pfb ) != m_bNot;
	}
	else
	{
		return ( f >= *m_intps.pa && f <= *m_intps.pb ) != m_bNot;
	}
}

inline bool rr2::CriterionDynamic::Compare( const RVariant &var ) const 
{
	AssertMsg( !var.IsSymbol(), "Tried to compare SYMBOL fact to a FLOAT criterion range" );
	if ( m_bIsFloat )
	{
		const float &f = var.Float();
		return ( f >= *m_floatps.pfa && f <= *m_floatps.pfb ) != m_bNot;
	}
	else
	{
		const int32 &n = var.Int();
		return iinrange( n, *m_intps.pa, *m_intps.pb ) != m_bNot;
	}
}

inline rr2::CriterionLambda &rr2::CriterionLambda::operator=( const CriterionLambda &other )
{
	if ( this == &other )
	{
		AssertMsg( false, "Self-assignment of CriterionLambda is inappropriate" );
		return *this;
	}
	else
	{
#ifdef DBGFLAG_ASSERT
		int refct = other.m_pFunctor->GetRefCount();
#endif
		Assert( refct > 0 );
		m_pFunctor = other.m_pFunctor;
		Assert( m_pFunctor->GetRefCount() == refct + 1 );
		
		return *this;
	}
}

inline bool rr2::CriterionLambda::Compare( const RVariant &var, const CResponseQuery * pQuery )
{
	ICriterionFunctor * const RESTRICT pf = m_pFunctor.GetObject();
	AssertMsg( pf, "CriterionLambda has NULL functor!" );

	if ( var.CanCoerce( pf->GetParamType() ) )
		return pf->Compare( m_name, var, pQuery );
	else
		return false;
}
