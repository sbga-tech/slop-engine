//===== Copyright © 1996-2009, Valve Corporation, All rights reserved. ======//
//
/// \file
/// public header file for responselib.lib
/// \ingroup responselib
//
// $Header: $
// $NoKeywords: $
//===========================================================================//

#ifndef RESPONSELIB_H
#define RESPONSELIB_H
#ifdef _WIN32
#pragma once
#endif

#include "tier1/utlsymbol.h"
#include "tier1/refcount.h"
#include "tier1/smartptr.h"
#include "fasttimer.h"

/** \addtogroup responselib
 *  @{
 */

/// The "response rules 2.0" package, or "responselib".
/// Named "rr2" because that's four times easier to type than "responselib".
namespace rr2 
{
	// forward declarations
	class CResponseQuery;
	class CRule;

	/// The private implementation details of the response library ( pImpl pattern ).
	class CResponseDB;
	class IResponseDB;

	/// The numerical type used to represent a match score (in case I decide to switch between ints or floats again)
	typedef float MatchScore_t;
	
	/// Numerical type used to represent strings within the response system
	/// similar to DECLARE_PRIVATE_SYMBOLTYPE, but CResponseDBs don't all share a single static table between them,
	/// so you can't call member functions on this directly -- you must always, always go through the table.
	struct Symbol
	{	
	public:												
		inline Symbol() {};							
		inline Symbol( const CUtlSymbol &sym ) : m_Sym(sym) {};
		inline Symbol& operator=( Symbol const& src ) { m_Sym = src.m_Sym; return *this; }		
		inline bool operator==( Symbol const& src ) const { return m_Sym == src.m_Sym; }	
		inline bool operator!=( Symbol const& src ) const { return m_Sym != src.m_Sym; }
		/// cast to an int for fast comparison
		inline operator int32() const { return m_Sym; }
		inline operator const CUtlSymbol &() const { return m_Sym; }

		enum { kINVALID = UTL_INVAL_SYMBOL };
		
	private:						
		CUtlSymbol m_Sym;							
	};	

	/// Symbol table type used by the responselib. 
	/// @todo use a hash table instead of an RB tree for symbols!
	typedef CUtlSymbolTable RRSymbolTable_t;

	/// used to indicate what kind of variable an ICriterionFunctor expects.
	enum VarType_t
	{
		kVARTYPE_ERR = 0x0,		///< "unknown" type, used to represent errors
		kVARTYPE_INT   = 0x1,
		kVARTYPE_FLOAT = 0x2,
		kVARTYPE_SYMBOL = 0x4,	///< a symbol in a UtlSymbolTable.
		kVARTYPE_STRING = 0x8,	///< a pointer to a char string (shame on you)
		kVARTYPE_DUMMY = 0x10,	///< always tested with a "0" value; useful for lambda queries that don't need to be passed a specific value, but do their own thing with whatever global data they touch.
		kVARTYPE_MAX = kVARTYPE_DUMMY,	///< maximum value stored by this enum
		kVARTYPE_T_BITS = 5,	///< number of bits needed to store this enum (for bitfield packing)
	};

	/// A specific kind of variant used to speed up response queries -- 
	/// it only supports three kinds of data (int, float, and symbol), 
	/// and coerces to all of them immediately on construction. That's
	/// to speed up comparisons when walking through the criteria matches. 
	/// 
	/// \note carefully designed to fit into 64 bits, meaning that it's 
	/// always aligned and an even divisor of cache line width. To accomplish
	/// this we use the float word to store type info: if you assign a symbol
	/// to a variant, the int word contains the symbol, but the float is invalid. 
	/// So, if the float contains a NaN, then this variant contains a symbol 
	/// (and can therefore be compared to other symbols). If it contains 
	/// a finite real, the int field is an ordinary number and shouldn't be
	/// compared to symbols.
	struct RVariant
	{
		// the int and float ctors are by const ref in the hopes that the
		// number is already in memory and we can avoid a load-hit store
		inline RVariant( const int32 &n );
		inline RVariant( const float &f );
		inline RVariant( const Symbol &s );
		inline RVariant( const RVariant &other );
		inline RVariant &operator= ( const RVariant &other );

		inline int32 Int() const { return m_n; }
		inline const float &Float() const { return m_f; }
		inline Symbol Sym() const { return IsSymbol() ? Symbol( m_n ) : Symbol(UTL_INVAL_SYMBOL); }

		/// true if this contains a symbol (rather than just an ordinary int)
		inline bool IsSymbol() const; 

		/// true if this variant can be coerced to the given type
		inline bool CanCoerce( VarType_t toType ) const;
		inline bool CanCoerce( uint toType ) const { return CanCoerce( (VarType_t) toType); }

		/// The bit pattern for a signalling NAN as used here
		const static uint32 sNaN = 0x7fbfffff;
	protected:
		int		m_n; ///< also doubles as storage for the symbol
		union 
		{
			float	m_f; ///< is an sNaN if this contains a symbol instead of a number
			uint32  m_floatBits; ///< used for doing NAN queries without going through the float unit 
		};
	};
 
	/*! @brief the user-specified payload put into a response rule
		structure. Placeholder until I know what that needs to look like.
		This will get deleted when the rule destructs.
	 */
	struct IRulePayload 
	{
		inline IRulePayload(){};
		virtual ~IRulePayload() {};
		virtual size_t GetSizeInMem() const = 0;

	private: // forbid copy
		IRulePayload( const IRulePayload &other );
		IRulePayload &operator=( const IRulePayload &other );
	};

	/// The result type returned by a query into the response database:
	/// represents one match between a query and a rule. 
	/// You can have a sorted list of these when multiple rules match.
	/// @todo Ensure return value optimization occurs at all call sites.
	/// @todo Guarantee pass-in-register for platforms that support it. 
	struct MatchInfo_t
	{
		MatchScore_t score; ///< a numerical score representing some weighted amalgam how many criteria matched
		uint16 mandatoryCriteriaMatched; ///< the number of mandatory criteria on the rule this query matched
		uint16 optionalCriteriaMatched; ///< how many of the rule's optional criteria this matched.
		IRulePayload *pRulePayload; ///< payload pointer of the matched rule ( to save you having to look it up via the ruleidx ). 

		inline bool IsValid() const;
		inline operator bool() const { return IsValid(); }
		
		/// set to the "invalid" state.
		/// Done as a function rather than a ctor so that this struct remains POD. 
		inline void Clear(); 

		/// for sorting 
		static int CompareByScoreDesc( const MatchInfo_t *a, const MatchInfo_t *b );
	};

	/// Represents a list of matches, which may be sorted, etc. 
	/// This is essentially just a utl container with some convenience functions.
	struct MatchList_t : public CUtlVector<MatchInfo_t> 
	{
		/// Sort by highest-scoring to lowest-scoring.
		void SortByScoreDescending();
	};

	

	/// Interface for criteria which "compare" by calling to arbitrary functions. 
	/// To use, inherit from this, implement the abstract function, and pass an
	/// instance in when creating the criteria. Your Compare() function will be 
	/// passed an RVariant type, which contains an integer, float, or symbol.
	/// It is also passed a pointer to the CResponseQuery in progress, which in
	/// turn has a pointer to the IResponseDB.
	///
	/// RVariants automatically coerce between ints and floats, but do not coerce
	/// between symbols and numeric types. (That's deliberate, to prevent any 
	/// possibility of people formatting numbers to strings and then testing the
	/// strings against each other.)
	///
	/// ICriterionFunctor is refcounted, so that multiple criteria can refer to 
	/// the same functor object, and automatically clean it up when all referring
	/// criteria have gone away.
	///
	/// This class stores a flag indicating which datatype it expects to compare,
	/// providing a quick early cull based on variant data type alone (eg, a
	/// function that expects a string won't even be tested with an integer.)
	///
	/// The TypeError() function is provided as a convenience that throws a warning
	/// about bad param types, ten returns false -- ie, you can "return TypeError()" 
	/// from your Compare function if it's passed bad data.
	///
	/// You can also inherit from the ICriterionFunctorNumeric, ICriterionFunctorSymbol,
	/// and ICriterionFunctorString convenience types instead. 
	class ICriterionFunctor : public CRefCounted<>
	{
		typedef CRefCounted<> RefCtBaseClass;
	public:
		// // // // typedefs
		typedef uint8 ParamType_t;
		/*
		enum ParamType_t
		{
			kVARTYPE_ERR = 0x0,		///< "unknown" type, used to represent errors
			kVARTYPE_INT   = 0x1,
			kVARTYPE_FLOAT = 0x2,
			kVARTYPE_SYMBOL = 0x4,	///< a symbol in a UtlSymbolTable.
			kVARTYPE_STRING = 0x8,	///< a pointer to a char string (shame on you)
			kVARTYPE_DUMMY = 0x10,	///< always tested with a "0" value; useful for lambda queries that don't need to be passed a specific value, but do their own thing with whatever global data they touch.
		};
		*/

		// // // // ctor/dtor
		/// you must specify an expected param type during construction
		inline ICriterionFunctor( ParamType_t nType ) : m_nParamType(nType) {} ;
		/// declare a virtual destructor in case inheritors need to actually destroy something
		virtual ~ICriterionFunctor() {};
		inline int GetRefCount() const { return RefCtBaseClass::GetRefCount(); }

		/// Accessor to the set param type of this criterion.
		inline const ParamType_t &GetParamType() const { return m_nParamType; }

		/// The Compare function, which you must implement.
		/// \param keyname The (symbol) name of the Fact being compared, eg for a criterion "who = coach" this is "who"
		/// \param val	The RVariant value of the fact to be compared. 
		/// \param pquery The response query underway, which you can also use to get a pointer to the symbol table use by the keyname and variant, or to the IResponseDB.
		/// \return true if the rule matches, false otherwise.
		virtual bool Compare( const Symbol &keyname, const RVariant &val, const CResponseQuery *pquery ) = 0;

		/// resolve a ParamType_t to a human-readable string (for debugging only)
		static const char *ParamTypeToStr( const ParamType_t nType );

	protected:
		/// Throws an error about mismatched types, then always returns false.
		bool TypeError( const ParamType_t &nBadType );
		const ParamType_t m_nParamType;
	};

	/// A convenience inheritor of ICriterionFunctor for functions that
	/// accept both numeric types ( int or float )
	class ICriterionFunctorNumeric : public ICriterionFunctor
	{
	public:
		ICriterionFunctorNumeric()  : ICriterionFunctor( kVARTYPE_INT | kVARTYPE_FLOAT ) {}
	};

	/// A convenience inheritor of ICriterionFunctor for when you want to specify 
	/// a function that expects a string. Instead of overriding Compare, instead
	/// override CompareString( const char *pszKey, const char *pszVal ) 
	class ICriterionFunctorString : public ICriterionFunctor
	{
	public:
		ICriterionFunctorString() : ICriterionFunctor(kVARTYPE_STRING | kVARTYPE_SYMBOL) {};

		/// You must override this. 
		/// \param pszKey the NAME of the fact being tested ( eg "who" )
		/// \param pszVal the VALUE of the fact being tested ( eg "coach" )
		virtual bool CompareString( const char *pszKey, const char *pszVal ) = 0;

	private:
		virtual bool Compare( const Symbol &keyname, const RVariant &val, const CResponseQuery *pquery );
	};  

	/// A query into the response system, as a vector of keys and values.
	/// A given query always belongs to a particular database -- you need
	/// to specify which database you're planning on working with when 
	/// constructing one of these, and a query for one database can't be used
	/// to find matches in another, because the symbols and sort orders might
	/// be different. 
	class CResponseQuery
	{
	public:
		/// \param db Which response database this query is intended for (affects the meaning of symbols)
		CResponseQuery( IResponseDB &db ) : m_db(db), m_bSorted(false) {}

		/// this copy constructor doesn't copy the facts array. Avoid using it, it's only for debugging.
		CResponseQuery( const CResponseQuery &other )
			: m_db(other.m_db), m_bSorted(false) {}

		/// A single key:value pair representing one of the facts to be matched.
		struct CFact
		{
			Symbol key;
			MatchScore_t weight;
			RVariant val;

			/// Constructor can take any type the RVariant ctor knows about.
			template<class T>
			inline CFact( const Symbol &k, const T &v, MatchScore_t w ) : key(k), val(v), weight(w) {}
		};

		/// Gets the symbol for a string. We know which symbol table to use,
		/// since the this object knows which database it belongs to.
		Symbol GetSymbol( const char *pszString ) ;

		/// Turn a symbol back into a string.
		inline const char *String( const Symbol &s ) const;

		/// Get the symbol table backing the Symbol s used here
		inline RRSymbolTable_t &SymbolTable() const;

		/// how many keys are in this query?
		inline int Size() const  { return m_facts.Count(); }
		inline int Count() const { return m_facts.Count(); }

		/// reserve enough room for at least n facts.
		inline void EnsureCapacity( int n ) { m_facts.EnsureCapacity(n); }

		/// Delete all facts currently in this query (but do not deallocate memory)
		inline void Clear();

		///@{
		/// Adds one key-value pair to the query. 
		void AddFact( const Symbol &key, int n, MatchScore_t weight = 1 ); 
		void AddFact( const Symbol &key, float f, MatchScore_t weight = 1 ); 
		void AddFact( const Symbol &key, const Symbol &s, MatchScore_t weight = 1 );
		inline void AddFact( const char *key, int n, MatchScore_t weight = 1 );
		inline void AddFact( const char *key, float f, MatchScore_t weight = 1 ); 
		inline void AddFact( const char *key, const char *s, MatchScore_t weight = 1 );
		///@}

		/// Get the nth fact.
		inline const CFact &Fact( int i ) const { return m_facts[i]; }
		inline const CFact &operator[](int i) const { return Fact(i); }


		/// Code for iterating through a query as a sorted list of facts. Each successive call to 
		/// Get() will step the internal iterator forward to the first fact in the list with 
		/// a key greater than or equal to the one queried. Get() returns a pointer to 
		/// the CFact (if one exists within the query) or a NULL (if it doesn't).
		/// When this walks off the end of the list, it marks itself Done. 
		class CQueryIterator
		{
		public:
			inline CQueryIterator( const CResponseQuery &query ) 
				: m_query(query)
				, m_nCurIdx(0)
				, m_nCount( query.Count() )
			{	
				Assert( query.TestIsSorted() );
			}

			inline const CResponseQuery::CFact *Get( const Symbol &sym );
			inline bool IsDone( ) const { return m_nCurIdx >= m_nCount; }

		protected:
			const CResponseQuery &m_query;
			int m_nCurIdx;
			const int m_nCount; ///< stored locally for a little speed
		};

		/// Try to work out the total current memory consumption of this query.
		unsigned int GetMemStats() ;

		/// Make a human-readable string representing this query.
		/// For debugging only, hence the obnoxious name.
		void GetHumanReadableStringForDebuggingOnly( CUtlBuffer &buf ) const;

		/// Test that the array is sorted (for debugging only).
		bool TestIsSorted() const ; 
	protected:

		/// Sort the facts to search order. 
		void Sort(); 

		/// The list of facts to be matched. Should be sorted before
		/// calling IResponseDB::Match(). 
		CUtlVector< CFact > m_facts;

		/// Tracks which response DB this query is meant for. 
		IResponseDB &m_db; 

		/// true if the "facts" array has been sorted for search,
		/// false if it's "dirty" ( ie after an Add() operation )
		bool m_bSorted; 

		friend class CResponseDB;
	};
	
	class CRuleBuilder;
	/// Public interface to a response database. 
	class IResponseDB
	{
	public:
		IResponseDB() : m_SymTab( 0, 64, true ) {};
		virtual ~IResponseDB() {}; ///< abstract classes get virtual dtors... it's the law!

		struct MatchProfilingData_t; // forward declaration (want to keep the order of this class readable)
		
		/// Find the single highest-scoring match for the query.
		/// If multiple rules match with the same score, an arbitrary one is returned. 
		/// \return an invalid MatchInfo_t if no rules matched.
		virtual MatchInfo_t FindBestMatch( CResponseQuery &query, MatchProfilingData_t *pProfileInfo = NULL ) = 0;

		/// Find all matches for the given query. 
		/// \param matchlist All found matches will go here. 
		/// \param sorted If true, matches will be sorted in reverse order (highest score to lowest)
		/// \return number of matches found. 
		virtual int FindMatches( CResponseQuery &query, MatchList_t &matchlist, bool bSortByScore = true, MatchProfilingData_t *pProfileInfo = NULL ) = 0;

		/// Get the symbol table this responseDB uses to turn strings into integers. 
		/// At present the symbol table is hosted here in the parent interface because every DB will 
		/// need one, and I expect that it's going to be accessed a lot by consumer systems.
		inline RRSymbolTable_t &SymTable() { return m_SymTab; }

		/// Turn a string into a symbol (add it to the table if necessary)
		inline Symbol Sym( const char* pString ) { return m_SymTab.AddString( pString ); }
		
		/// Turn a Symbol back into a string
		inline const char *String( const Symbol &sym ) { return m_SymTab.String( (int32)sym ); }

		/// Pre-reserve space for many rules for cases when you have a sense of how many you'll need.
		virtual void ReserveRules( int nEnsureCapacity ) = 0;

		/// Allocate a new rule to the database and return an object that you can use to start populating
		/// it. CRuleBuilder must be #included separately.  Nonvirtual since this is actually a wrapper around
		/// AllocRule.
		CRuleBuilder AddRule(void);
		
		/// @name Factory create/delete
		/// Factory functions for generating/destroying response databases.
		/// Just a placeholder until I work out what the manager class is supposed to look like.
		///@{
		static IResponseDB *CreateDB( void ) ; 
		static void DestroyDB( IResponseDB *pdb );
		///@}

	public:
		/// @name Profiling 
		///		  Functions and data for performance and memory profiling.
		///@{

		/// Perf data on how long it took to do a match.
		struct MatchProfilingData_t
		{
			/// total time to perform the match query.
			CCycleCount nTotalTime;

			/// time used to sort the query.
			CCycleCount nQuerySortTime;

			/// number of keys in the query
			int nQuerySize;

			/// number of rules examined (whether they matched or not). 
			int nRulesTested;		
		};

		/// Try to work out the total current memory consumption of this DB.
		virtual size_t GetMemStats() = 0;

		/// Make a human-readable string representing this database.
		/// For debugging only, hence the obnoxious name.
		virtual void GetHumanReadableStringForDebuggingOnly( CUtlBuffer &buf ) const = 0;
		///@}

		/// Allocate space for a rule in this db, so you can fill it in.
		/// Since you will presumably want to add data to this rule, you probably actually want AddRule() instead.
		/// (CRules can't be copied.)
		virtual CRule *AllocRule( void ) = 0;

	protected:


		/// Kill this rule in the db, and then DELETE IT. The rule pointer
		/// is invalid after a call to this function.
		/// \return false if the rule couldn't be found in the database. In this case the rule is not deleted.
		virtual bool DeleteRule( CRule *pRule ) = 0;

		/// The symbol table this responseDB uses to turn strings into integers. 
		/// For now each DB has its own individual table, in case we decide to 
		/// serialize the symbol table along with the compiled database input --
		/// to prevent inadvertently writing code that assumes all DBs share 
		/// the same symbols.
		RRSymbolTable_t m_SymTab;

	private:
		/// copying DBs is bad and wrong.
		IResponseDB( const CResponseDB &copyingIsForbidden );
		IResponseDB& operator=( CResponseDB const &assignmentIsForbidden );

	friend class CRuleBuilder;
	};

}

#pragma region Inline function definitions


inline rr2::RRSymbolTable_t &rr2::CResponseQuery::SymbolTable() const 
{ 
	return m_db.SymTable(); 
}

inline const char *rr2::CResponseQuery::String( const rr2::Symbol &s ) const
{
	return SymbolTable().String( s );
}

inline rr2::RVariant::RVariant( const int &n ) : m_n( n ),  m_f(n)
{
}

inline rr2::RVariant::RVariant( const float &f ) : m_n( f ), m_f(f)
{
}

/// sets the float field to a signaling NAN so that the CPU 
/// will raise hell if you try to use it
inline rr2::RVariant::RVariant( const Symbol &s ) : m_n( s ), m_floatBits( sNaN )
{
}

inline bool rr2::RVariant::IsSymbol( ) const
{
	// perform a NaN query without involving the float unit (which would throw 
	// an exception as soon as it tried to load the number). 
	// See IEEE754 for the origin of these bit constants.
	return (m_floatBits & 0x7f800000) == 0x7f800000;
}

/// explicit copy constructor to prevent the CPU from using
/// the float unit to copy the m_f field ( which would throw
/// an exception immediately if there were a signalling NaN 
/// in there ). 
inline rr2::RVariant::RVariant( const RVariant &other ) 
	: m_n( other.m_n ), m_floatBits( other.m_floatBits )
{}

/// explicit assignment operator to prevent the CPU from using
/// the float unit to copy the m_f field ( which would throw
/// an exception immediately if there were a signalling NaN 
/// in there ). 
inline rr2::RVariant &rr2::RVariant::operator= ( const RVariant &other ) RESTRICT 
{
	m_n = other.m_n;
	m_floatBits = other.m_floatBits;
	return *this;
}

inline bool rr2::RVariant::CanCoerce( VarType_t toType ) const
{
	// Response lib does not support coercing integers to strings -- 
	// that's a horribly unperformant matching pattern.
	AssertMsg1( !( (toType & (kVARTYPE_INT	 | kVARTYPE_FLOAT )) &&
		(toType & (kVARTYPE_SYMBOL | kVARTYPE_STRING)) ),
		"RVariant::CanCoerce passed invalid type %x; it's meaningless to coerce to both a string and a number.",
		toType );

	if ( (toType & (kVARTYPE_INT | kVARTYPE_FLOAT)) == toType )
	{
		// is this numeric?
		return !IsSymbol();
	}
	else if ( (toType & (kVARTYPE_SYMBOL | kVARTYPE_STRING)) == toType )
	{	// string type?
		return IsSymbol();
	}
	else if ( toType == kVARTYPE_DUMMY )
	{
		return true;
	}
	else
	{
		AssertMsg1( false, "RVariant::CanCoerce passed invalid type %x", toType );
		return false;
	}
}


inline void rr2::CResponseQuery::AddFact( const char *key, int n, MatchScore_t weight )
{
	return AddFact( GetSymbol(key), n, weight );
}

inline void rr2::CResponseQuery::AddFact( const char *key, float f, MatchScore_t weight )
{
	return AddFact( GetSymbol(key), f, weight );
}

inline void rr2::CResponseQuery::AddFact( const char *key, const char *s, MatchScore_t weight )
{
	return AddFact( GetSymbol(key), GetSymbol(s), weight );
}

inline void rr2::CResponseQuery::Clear() 
{
	m_facts.RemoveAll();
	m_bSorted = true; // an empty query is trivially sorted
}

inline bool rr2::MatchInfo_t::IsValid() const
{
	if ( score == INT_MIN )
	{
		return false;
	}
	else
	{
		AssertMsg1( score >= 0 , "MatchInfo_t has a negative score %f", score );
		return true;
	}
}

inline void rr2::MatchInfo_t::Clear() RESTRICT
{
	score = INT_MIN;
	mandatoryCriteriaMatched = optionalCriteriaMatched = 0;
	pRulePayload = NULL;
}



inline const rr2::CResponseQuery::CFact *rr2::CResponseQuery::CQueryIterator::Get( const Symbol &sym )
{
	// skip ahead until we find the symbol
	while ( m_nCurIdx < m_nCount )
	{
		if ( m_query[m_nCurIdx].key < sym )
		{
			++m_nCurIdx;
		}
		else if ( m_query[m_nCurIdx].key == sym )
		{
			return &m_query[m_nCurIdx];
		}
		else
			return NULL; // this query does not contain the requested key.
	}
	return NULL;
}

#pragma endregion


/** @}*/


#endif // RESPONSELIB_H

