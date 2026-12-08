//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef AI_CRITERIA_H
#define AI_CRITERIA_H
#ifdef _WIN32
#pragma once
#endif

#include "tier1/utlrbtree.h"
#include "tier1/utlsymbol.h"
#include "interval.h"
#include "mathlib/compressed_vector.h"
#include "ai_responsetypes.h"

extern const char *SplitContext( const char *raw, char *key, int keylen, char *value, int valuelen, float *duration, const char *entireContext );

class AI_CriteriaSet
{
public:
	typedef CUtlSymbol CritSymbol_t;

	AI_CriteriaSet();
	AI_CriteriaSet( const AI_CriteriaSet& src );
	AI_CriteriaSet( const char *criteria, const char *value ) ;  // construct initialized with a key/value pair (convenience)
	~AI_CriteriaSet();

	static CUtlSymbol	ComputeCriteriaSymbol( const char *criteria );
	void		AppendCriteria( CUtlSymbol criteria, const char *value = "", float weight = 1.0f );
	void		AppendCriteria( const char *criteria, const char *value = "", float weight = 1.0f );
	void		RemoveCriteria( const char *criteria );

	void		Describe( CUtlBuffer &buf ) const;

	int			GetCount() const;
	int			FindCriterionIndex( CUtlSymbol criteria ) const;
	int			FindCriterionIndex( const char *name ) const;
	inline bool	IsValidIndex( int index ) const; 

	CUtlSymbol	GetNameSymbol( int nIndex ) const;
	inline static const char *SymbolToStr( const CUtlSymbol &symbol );
	const char *GetName( int index ) const;
	const char *GetValue( int index ) const;
	float		GetWeight( int index ) const;

	/// Merge another CriteriaSet into this one.
	void		Merge( const AI_CriteriaSet *otherCriteria );
	void		Merge( const char *modifiers ); // add criteria parsed from a text string

	/// add all of the contexts herein onto an entity. all durations are infinite.
	void		WriteToEntity( CBaseEntity *pEntity );

	// Accessors to things that need only be done under unusual circumstances.
	inline void EnsureCapacity( int num );
	void Reset(); // clear out this criteria (should not be necessary)

	// For iteration from beginning to end (also should not be necessary except in
	// save/load)
	inline int  Head() const;
	inline int  Next( int i ) const; 	// use with IsValidIndex above

	const static char kAPPLYTOWORLDPREFIX = '$';

	/// A last minute l4d2 change: deferred contexts prefixed with a '$'
	/// character are actually applied to the world. This matches the 
	/// related hack in CBaseEntity::AppplyContext.
	/// This function works IN-PLACE on the "from" parameter.
	/// any $-prefixed criteria in pFrom become prefixed by "world",
	/// and are also written into pSetOnWorld.
	/// *IF* a response matches using the modified criteria, then and only
	/// then should you write back the criteria in pSetOnWorld to the world
	/// entity, subsequent to the match but BEFORE the dispatch.
	/// Returns the number of contexts modified. If it returns 0, then 
	/// pSetOnWorld is empty.
	static int InterceptWorldSetContexts( AI_CriteriaSet * RESTRICT pFrom, 
		AI_CriteriaSet * RESTRICT pSetOnWorld );

private:
	void		RemoveCriteria( int idx, bool bTestForPrefix );

	struct CritEntry_t
	{
		CritEntry_t() :
				criterianame( UTL_INVAL_SYMBOL ),
				weight( 0.0f )
		{
			value[ 0 ] = 0;
		}

		CritEntry_t( const CritEntry_t& src )
		{
			criterianame = src.criterianame;
			value[ 0 ] = 0;
			weight = src.weight;
			SetValue( src.value );
		}

		CritEntry_t& operator=( const CritEntry_t& src )
		{
			if ( this == &src )
				return *this;

			criterianame = src.criterianame;
			weight = src.weight;
			SetValue( src.value );

			return *this;
		}

		static bool LessFunc( const CritEntry_t& lhs, const CritEntry_t& rhs )
		{
			return lhs.criterianame < rhs.criterianame;
		}

		void SetValue( char const *str )
		{
			if ( !str )
			{
				value[ 0 ] = 0;
			}
			else
			{
				Q_strncpy( value, str, sizeof( value ) );
			}
		}
				
		CUtlSymbol criterianame;
		char		value[ 64 ];
		float		weight;
	};

	static CUtlSymbolTable sm_CriteriaSymbols;
	typedef CUtlRBTree< CritEntry_t, short > Dict_t;
	Dict_t m_Lookup;
	int m_nNumPrefixedContexts; // number of contexts prefixed with kAPPLYTOWORLDPREFIX
};

inline void AI_CriteriaSet::EnsureCapacity( int num )
{
	m_Lookup.EnsureCapacity(num);
}

// Used as a failsafe in finding responses.
bool AI_Response::IsEmpty() const
{
	return m_szResponseName[0] == 0;
}

inline bool AI_CriteriaSet::IsValidIndex( int index ) const
{
	return ( index >= 0 && index < ((int)(m_Lookup.Count())) );
}


inline int AI_CriteriaSet::Head() const
{
	return m_Lookup.FirstInorder();
}

inline int AI_CriteriaSet::Next( int i ) const
{
	return m_Lookup.NextInorder(i);
}

inline const char *AI_CriteriaSet::SymbolToStr( const CUtlSymbol &symbol )
{
	return sm_CriteriaSymbols.String(symbol);
}

/*
// An AI response that is dynamically new'ed up and returned from SpeakFindResponse.
class AI_ResponseReturnValue : AI_Response
{

};
*/

#endif // AI_CRITERIA_H
