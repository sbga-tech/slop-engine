//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: All the types necessary to make response rules work. Pulling them into a header
// like this is rather messy, but this codebase is at the end of its lifecycle and now I just
// want to make Chet's experiments work.
//
//=============================================================================//

#ifndef AI_RESPONSETYPES_H
#define AI_RESPONSETYPES_H

#include "ai_speechconcept.h"
#include "interval.h"



inline unsigned FASTCALL HashStringConventional( const char *pszKey )
{
	unsigned hash = 0xAAAAAAAA; // Alternating 1's and 0's to maximize the effect of the later multiply and add

	for( ; *pszKey ; pszKey++ )
	{
		hash = ( ( hash << 5 ) + hash ) + (uint8)(*pszKey);
	}

	return hash;
}

// Note: HashString causes collisions!!!
#define RR_HASH HashStringConventional

namespace RR
{
	extern CUtlSymbolTable g_RS;;
}
class CResponseSystem;


//-----------------------------------------------------------------------------
// Purpose: Generic container for a response to a match to a criteria set
//  This is what searching for a response returns
//-----------------------------------------------------------------------------
enum ResponseType_t
{
	RESPONSE_NONE = 0,
	RESPONSE_SPEAK,
	RESPONSE_SENTENCE,
	RESPONSE_SCENE,
	RESPONSE_RESPONSE, // A reference to another response by name
	RESPONSE_PRINT,
	RESPONSE_SCRIPT, // only used by new-style response system (rr2.0)

	NUM_RESPONSES,
};

abstract_class IResponseFilter
{
public:
	virtual bool IsValidResponse( ResponseType_t type, const char *pszValue ) = 0;
};


// Wrap string lookup with a hash on the string so that all of the repetitive playerxxx type strings get bucketed out better
#define STRING_BUCKETS_COUNT 64		// Must be power of two
#define STRING_BUCKETS_MASK ( STRING_BUCKETS_COUNT - 1 )

class CResponseStringBuckets
{
public:
	CResponseStringBuckets()
	{
		for ( int i = 0; i < ARRAYSIZE( g_ResponseStrings ); ++i )
		{
			g_ResponseStrings[ i ].SetLessFunc( &StringLessThan );
		}
	}

	// include this as a member so that it's initialized before the ctor above.
	// (if it were global, there would be no reliable order for whether this gets initialized
	//  first or the g_ResponseStrings is initialized first.)
	CUtlRBTree<const char *> g_ResponseStrings[ STRING_BUCKETS_COUNT ];
} ;

extern CResponseStringBuckets g_ReponseStringBucketInitializer;

static inline const char *ResponseCopyString( const char *in )
{
	if ( !in )
		return NULL;
	if ( !*in )
		return "";

	int	bucket = ( RR_HASH( in ) & STRING_BUCKETS_MASK );

	CUtlRBTree<const char *> &list = g_ReponseStringBucketInitializer.g_ResponseStrings[ bucket ];

	int i = list.Find( in );
	if ( i != list.InvalidIndex() )
	{
		return list[i];
	}

	int len = Q_strlen( in );
	char *out = new char[ len + 1 ];
	Q_memcpy( out, in, len );
	out[ len ] = 0;
	list.Insert( out );
	return out;
}

enum
{ 
	kIDX_ELEM_MASK = 0xFFFF, ///< this is used to mask the element number part of a ResponseRulePartition::tIndex.
};

template <typename T, typename I = unsigned short>
class CResponseDict : public CUtlMap<unsigned int, T, I>
{
public:
	CResponseDict() : CUtlMap<unsigned int, T, I>( DefLessFunc( unsigned int ) ), m_ReverseMap( DefLessFunc( unsigned int ) )
	{
	}

	I Insert( const char *pName, const T &element )
	{
		AssertMsg( this->Count() < kIDX_ELEM_MASK, "A CResponseDict has exceeded an element count that can be packed into a tIndex; either increase kIDX_ELEM_MASK or the number of rule partitions." );
		char const *pString = ResponseCopyString( pName );
		unsigned int hash = RR_HASH( pString );
		m_ReverseMap.Insert( hash, pString );
		return CUtlMap<unsigned int, T, I>::Insert( hash, element );
	}

	I Insert( const char *pName )
	{
		AssertMsg( this->Count() < kIDX_ELEM_MASK, "A CResponseDict has exceeded an element count that can be packed into a tIndex; either increase kIDX_ELEM_MASK or the number of rule partitions." );
		char const *pString = ResponseCopyString( pName );
		unsigned int hash = RR_HASH( pString );
		m_ReverseMap.Insert( hash, pString );
		return CUtlMap<unsigned int, T, I>::Insert( hash );
	}

	I Find( char const *pName ) const
	{
		unsigned int hash = RR_HASH( pName );
		return CUtlMap<unsigned int, T, I>::Find( hash );
	}

	const char *GetElementName( I i )
	{
		int k = this->Key( i );
		int slot = m_ReverseMap.Find( k );
		if ( slot == m_ReverseMap.InvalidIndex() )
			return "";
		return m_ReverseMap[ slot ];
	}

	const char *GetElementName( I i ) const
	{
		int k = this->Key( i );
		int slot = m_ReverseMap.Find( k );
		if ( slot == m_ReverseMap.InvalidIndex() )
			return "";
		return m_ReverseMap[ slot ];
	}

private:
	CUtlMap< unsigned int, const char * > m_ReverseMap;

};

#pragma pack(1)
class Matcher
{
public:
	Matcher()
	{
		valid = false;
		isnumeric = false;
		notequal = false;
		usemin = false;
		minequals = false;
		usemax = false;
		maxequals = false;
		maxval = 0.0f;
		minval = 0.0f;

		token = UTL_INVAL_SYMBOL;
		rawtoken = UTL_INVAL_SYMBOL;
	}

	void Describe( void )
	{
		if ( !valid )
		{
			DevMsg( "    invalid!\n" );
			return;
		}
		char sz[ 128 ];

		sz[ 0] = 0;
		int minmaxcount = 0;
		if ( usemin )
		{
			Q_snprintf( sz, sizeof( sz ), ">%s%.3f", minequals ? "=" : "", minval );
			minmaxcount++;
		}
		if ( usemax )
		{
			char sz2[ 128 ];
			Q_snprintf( sz2, sizeof( sz2 ), "<%s%.3f", maxequals ? "=" : "", maxval );

			if ( minmaxcount > 0 )
			{
				Q_strncat( sz, " and ", sizeof( sz ), COPY_ALL_CHARACTERS );
			}
			Q_strncat( sz, sz2, sizeof( sz ), COPY_ALL_CHARACTERS );
			minmaxcount++;
		}

		if ( minmaxcount >= 1 )
		{
			DevMsg( "    matcher:  %s\n", sz );
			return;
		}

		if ( notequal )
		{
			DevMsg( "    matcher:  !=%s\n", GetToken() );
			return;
		}

		DevMsg( "    matcher:  ==%s\n", GetToken() );
	}

	float	maxval;
	float	minval;

	bool	valid : 1;      //1
	bool	isnumeric : 1;  //2
	bool	notequal : 1;   //3
	bool	usemin : 1;     //4
	bool	minequals : 1;  //5
	bool	usemax : 1;     //6
	bool	maxequals : 1;  //7

	void	SetToken( char const *s )
	{
		token = RR::g_RS.AddString( s );
	}

	char const *GetToken() const
	{
		if ( token.IsValid() )
		{
			return RR::g_RS.String( token );
		}
		return "";
	}
	void	SetRaw( char const *raw )
	{
		rawtoken = RR::g_RS.AddString( raw );
	}
	char const *GetRaw() const
	{
		if ( rawtoken.IsValid() )
		{
			return RR::g_RS.String( rawtoken );
		}
		return "";
	}

private:
	CUtlSymbol	token;
	CUtlSymbol	rawtoken;
};


struct Criteria
{
	Criteria() 
	{
		value = NULL;
		weight.SetFloat( 1.0f );
		required = false;
	}
	Criteria& operator =(const Criteria& src )
	{
		if ( this == &src )
			return *this;

		nameSym = src.nameSym;
		value = ResponseCopyString( src.value );
		weight = src.weight;
		required = src.required;

		matcher = src.matcher;

		int c = src.subcriteria.Count();
		subcriteria.EnsureCapacity( c );
		for ( int i = 0; i < c; i++ )
		{
			subcriteria.AddToTail( src.subcriteria[ i ] );
		}

		return *this;
	}
	Criteria(const Criteria& src )
	{
		operator=( src );
	}
	~Criteria()
	{
	}

	bool IsSubCriteriaType() const
	{
		return ( subcriteria.Count() > 0 ) ? true : false;
	}

	// const char					*name;
	CUtlSymbol					nameSym;
	const char					*value;
	float16						weight;
	bool						required;

	Matcher						matcher;

	// Indices into sub criteria
	CUtlVectorConservative< unsigned short >	subcriteria;
};

struct Rule
{
	Rule() : m_nForceWeight(0)
	{
		m_bMatchOnce = false;
		m_bEnabled = true;
		m_szContext = NULL;
		m_bApplyContextToWorld = false;
	}

	Rule& operator =( const Rule& src )
	{
		if ( this == &src )
			return *this;

		int i;
		int c;

		c = src.m_Criteria.Count(); 
		m_Criteria.EnsureCapacity( c );
		for ( i = 0; i < c; i++ )
		{
			m_Criteria.AddToTail( src.m_Criteria[ i ] );
		}

		c = src.m_Responses.Count(); 
		m_Responses.EnsureCapacity( c );
		for ( i = 0; i < c; i++ )
		{
			m_Responses.AddToTail( src.m_Responses[ i ] );
		}

		SetContext( src.m_szContext );
		m_bMatchOnce = src.m_bMatchOnce;
		m_bEnabled = src.m_bEnabled;
		m_bApplyContextToWorld = src.m_bApplyContextToWorld;
		m_nForceWeight = src.m_nForceWeight;
		return *this;
	}

	Rule( const Rule& src )
	{
		operator=(src);
	}

	~Rule()
	{
	}

	void SetContext( const char *context )
	{
		m_szContext = ResponseCopyString( context );
	}

	const char *GetContext( void ) const { return m_szContext; }

	bool	IsEnabled() const { return m_bEnabled; }
	void	Disable() { m_bEnabled = false; }
	bool	IsMatchOnce() const { return m_bMatchOnce; }
	bool	IsApplyContextToWorld() const { return m_bApplyContextToWorld; }
	const char *GetValueForRuleCriterionByName( CResponseSystem *pSystem, const CUtlSymbol &pCritNameSym );
	const Criteria *GetPointerForRuleCriterionByName( CResponseSystem *pSystem, const CUtlSymbol &pCritNameSym );

	// Indices into underlying criteria and response dictionaries
	CUtlVectorConservative< unsigned short >	m_Criteria;
	CUtlVectorConservative< unsigned short>		m_Responses;

	const char			*m_szContext;
	uint8				m_nForceWeight;

	bool				m_bApplyContextToWorld : 1;
	bool				m_bMatchOnce : 1;
	bool				m_bEnabled : 1;

private:
	// what is this, lisp?
	const char *RecursiveGetValueForRuleCriterionByName( CResponseSystem *pSystem, const Criteria *pCrit, const CUtlSymbol &pCritNameSym );
	const Criteria *RecursiveGetPointerForRuleCriterionByName( CResponseSystem *pSystem, const Criteria *pCrit, const CUtlSymbol &pCritNameSym );
};
#pragma pack()


// define this to 1 to enable printing some occupancy
// information on the response system via concommmand
// rr_dumphashinfo
#define RR_DUMPHASHINFO_ENABLED 0
// must be a power of two and less than 2^16 :
#define N_RESPONSE_PARTITIONS 256 
// The Rules are partitioned based on a variety of factors (presently,
// speaker and concept) for faster lookup, basically a seperate-chained hash.
struct ResponseRulePartition
{
	ResponseRulePartition( void );
	~ResponseRulePartition();

	typedef CResponseDict< Rule * > tRuleDict;
	typedef uint32 tIndex; // an integer that can be used to find any rule in the dict

	/// get the appropriate m_rules dict for the provided rule
	tRuleDict &GetDictForRule( CResponseSystem *pSystem, Rule *pRule );

	/// get all bucket full of rules that might possibly match the given criteria.
	/// (right now they are bucketed such that all rules that can possibly match a 
	///  criteria are in one of two dictionaries)
	void GetDictsForCriteria( CUtlVectorFixed< ResponseRulePartition::tRuleDict *, 2 > *pResult, const AI_CriteriaSet &criteria );

	// dump everything.
	void RemoveAll();

	inline Rule &operator[]( tIndex idx );
	int Count( void ); // number of elements inside, but you can't iterate from 0 to this
	char const *GetElementName( const tIndex &i ) const;

	/// given a dictionary and an element number inside that dict,
	/// return a tIndex
	tIndex IndexFromDictElem( tRuleDict* pDict, int elem );

	// for iteration:
	inline tIndex First( void );
	inline tIndex Next( const tIndex &idx );
	inline bool IsValid( const tIndex &idx ) const;
	inline static tIndex InvalidIdx( void ) 
	{
		return ((tIndex) -1);
	}

	// used only for debug prints, do not rely on them otherwise
	inline unsigned int BucketFromIdx( const tIndex &idx ) const ;
	inline unsigned int PartFromIdx( const tIndex &idx ) const ;

#if RR_DUMPHASHINFO_ENABLED
	void PrintBucketInfo( CResponseSystem *pSys );
#endif

private:
	tRuleDict m_RuleParts[N_RESPONSE_PARTITIONS];
	unsigned int GetBucketForSpeakerAndConcept( const char *pszSpeaker, const char *pszConcept, const char *pszSubject );
};



//-------------------------------------

//-------------------------------------
// An id that represents the core meaning of a spoken phrase, 
// eventually to be mapped to a sentence group or scene

#if AI_CONCEPTS_ARE_STRINGS
typedef const char *AIConcept_t;
inline bool CompareConcepts( AIConcept_t c1, AIConcept_t c2 ) 
{
	return ( (void *)c1 == (void *)c2 || ( c1 && c2 && Q_stricmp( c1, c2 ) == 0 ) );
}
#else
typedef CAI_Concept AIConcept_t;
inline bool CompareConcepts( AIConcept_t c1, AIConcept_t c2 ) 
{
	return c1.m_iConcept == c2.m_iConcept;
}
#endif


#pragma pack(1)
template<typename T>
struct response_interval_t
{
	T start;
	T range;

	interval_t &ToInterval( interval_t &dest ) const	{ dest.start = start; dest.range = range; return dest; }
	void FromInterval( const interval_t &from )			{ start = from.start; range = from.range; }
	float Random() const								{ interval_t temp = { start, range }; return RandomInterval( temp ); }
};

typedef response_interval_t<float16_with_assign> responseparams_interval_t;

struct Response;

struct AI_ResponseFollowup 
{
	/*
	enum eNextSpeaker
	{
	kYOU, // the other bot. (see, this is a hack.)
	kMYSELF, // loop back at me
	kBOTHOFUS, // me and he
	};
	*/


	// TODO: make less wasteful of memory, by using a symbol table.
	const char					*followup_concept;							// 12  -- next response
	const char					*followup_contexts;							// 16
	float						followup_delay;								// 20
	const char 					*followup_target;							// 24 -- to whom is this despatched?
	// AIConceptHandle_t			hConcept;
	const char					*followup_entityiotarget;	//< if this rule involves firing entity io
	const char					*followup_entityioinput;	//< if this rule involves firing entity io
	float						followup_entityiodelay;
	bool						bFired;

	inline bool IsValid( void ) const { return (followup_concept && followup_contexts); }
	inline void Invalidate() { followup_concept = NULL; followup_contexts = NULL; }
	inline void SetFired( bool fired ) { bFired = fired; }
	inline bool HasBeenFired() { return bFired; }

private:
	AI_ResponseFollowup( void ) : followup_concept(NULL), followup_contexts(NULL), followup_delay(0), followup_target(NULL), followup_entityiotarget(NULL), followup_entityioinput(NULL), followup_entityiodelay(0), bFired(false)
	{};
	AI_ResponseFollowup( char *_followup_concept, char *_followup_contexts, float _followup_delay, char *_followup_target,
		char *_followup_entityiotarget, char *_followup_entityioinput, float _followup_entityiodelay ) :
	followup_concept(_followup_concept), followup_contexts(_followup_contexts), followup_delay(_followup_delay), followup_target(_followup_target),
		followup_entityiotarget(_followup_entityiotarget), followup_entityioinput(_followup_entityioinput), followup_entityiodelay(_followup_entityiodelay),		
		bFired(false)
	{};

	friend struct Response;
};

struct AI_ResponseParams
{
	DECLARE_SIMPLE_DATADESC();

	enum
	{
		RG_DELAYAFTERSPEAK =	(1<<0),
		RG_SPEAKONCE =			(1<<1),
		RG_ODDS =				(1<<2),
		RG_RESPEAKDELAY =		(1<<3),
		RG_SOUNDLEVEL =			(1<<4),
		RG_DONT_USE_SCENE =		(1<<5),
		RG_STOP_ON_NONIDLE =	(1<<6),
		RG_WEAPONDELAY =		(1<<7),
		RG_DELAYBEFORESPEAK =	(1<<8),
	};

	AI_ResponseParams()
	{
		flags = 0;
		odds = 100;
		delay.start = 0;
		delay.range = 0;
		respeakdelay.start = 0;
		respeakdelay.range = 0;
		weapondelay.start = 0;
		weapondelay.range = 0;
		soundlevel = 0;
		predelay.start = 0;
		predelay.range = 0;
		m_pFollowup = NULL;
	}

	responseparams_interval_t				delay;			//4
	responseparams_interval_t				respeakdelay;	//8
	responseparams_interval_t				weapondelay;	//12

	short					odds;							//14

	short					flags;							//16
	byte 					soundlevel;						//17

	responseparams_interval_t				predelay;		//21

	ALIGN32 AI_ResponseFollowup *m_pFollowup;
	/// a new-style followup, which is a script function that gets called at some future time.
	struct ScriptFollowup_t
	{
		HSCRIPT hScript;		///< if there is a scripted followup event, it goes here.
		HSCRIPT hSourceScope; 
		float delay; ///< need this accessed quickly

		inline bool IsValid() const { return hScript != NULL; }
		void Release();
		inline ScriptFollowup_t() : hScript(NULL), hSourceScope(NULL), delay(0) {}
		ScriptFollowup_t( const HSCRIPT &h, const HSCRIPT &_hSourceScope, const float d );
		~ScriptFollowup_t(); ///< just a reminder to myself that I need to actually populate this
		ScriptFollowup_t &operator=( const ScriptFollowup_t &other  );
		ScriptFollowup_t( const ScriptFollowup_t &other ); // please no copying
	} m_hScriptFollowup;
	

};
#pragma pack()

class AI_Response
{
public:
	DECLARE_SIMPLE_DATADESC();

	AI_Response();
	AI_Response( const AI_Response &from );
	AI_Response &operator=( const AI_Response &from );
	~AI_Response();

public:
	// void	Release(); // we no longer encourage new and delete on these things
	void			GetName( char *buf, size_t buflen ) const;
	void			GetResponse( char *buf, size_t buflen ) const;
public:
	const AI_ResponseParams *GetParams() const { return &m_Params; }
	ResponseType_t	GetType() const { return (ResponseType_t)m_Type; }
	soundlevel_t	GetSoundLevel() const;
	float			GetRespeakDelay() const;
	float			GetWeaponDelay() const;
	bool			GetSpeakOnce() const;
	bool			ShouldntUseScene( ) const;
	bool			ShouldBreakOnNonIdle( void ) const;
	int				GetOdds() const;
	float			GetDelay() const;
	float			GetPreDelay() const;
	inline HSCRIPT  GetScript() const { return m_hScriptResponse; }
	void			SetScript( const HSCRIPT &hFunc );

	inline bool		IsEmpty() const; // true iff my response name is empty 
	void			Invalidate() ; // wipe out my contents, mark me invalid

	// Get/set the contexts we apply to character and world after execution
	void			SetContext( const char *context );
	const char *	GetContext( void ) const { return m_szContext; }
	
	// Get/set the score I matched with (under certain circumstances)
	inline float	GetMatchScore( void ) { return m_fMatchScore; }
	inline void		SetMatchScore( float f ) { m_fMatchScore = f; }

	bool			IsApplyContextToWorld( void ) { return m_bApplyContextToWorld; }

	void Describe() ; 

	void	Init( ResponseType_t type, 
				const char *responseName, 
				const AI_ResponseParams& responseparams,
				const char *matchingRule,
				const char *applyContext,
				bool bApplyContextToWorld );

	/// set the parameters for a scripted followup event
	const AI_ResponseParams::ScriptFollowup_t &SetScriptFollowup( HSCRIPT hScript, HSCRIPT hSourceScope, float delay );

	static const char *DescribeResponse( ResponseType_t type );

	enum
	{
		MAX_RESPONSE_NAME = 64,
		MAX_RULE_NAME = 64
	};


	inline const char *ResponseName() const { return m_szResponseName; }

protected:
	byte			m_Type;
	char			m_szResponseName[ MAX_RESPONSE_NAME ];
	char			m_szMatchingRule[ MAX_RULE_NAME ];
	CScriptAutoRef	m_hScriptResponse; ///< if this response is a scripted function rather than a scene name, the script handle goes here.

	AI_ResponseParams m_Params;
	float	m_fMatchScore; // when instantiated dynamically in SpeakFindResponse, the score of the rule that matched it.

	char *			m_szContext; // context data we apply to character after running
	bool			m_bApplyContextToWorld;
};


struct Response
{
	DECLARE_SIMPLE_DATADESC();

	Response() : m_followup()
	{
		type = RESPONSE_NONE;
		value = NULL;
		weight.SetFloat( 1.0f );
		depletioncount = 0;
		first = false;
		last = false;
	}

	Response& operator =( const Response& src )
	{
		if ( this == &src )
			return *this;
		weight = src.weight;
		type = src.type;
		value = ResponseCopyString( src.value );
		depletioncount = src.depletioncount;
		first = src.first;
		last = src.last;
		params = src.params;

		m_followup.followup_concept = ResponseCopyString(src.m_followup.followup_concept);
		m_followup.followup_contexts = ResponseCopyString(src.m_followup.followup_contexts);
		m_followup.followup_target = ResponseCopyString(src.m_followup.followup_target);
		m_followup.followup_entityioinput = ResponseCopyString(src.m_followup.followup_entityioinput);
		m_followup.followup_entityiotarget = ResponseCopyString(src.m_followup.followup_entityiotarget);
		m_followup.followup_delay = src.m_followup.followup_delay;
		m_followup.followup_entityiodelay = src.m_followup.followup_entityiodelay;

		return *this;
	}

	Response( const Response& src )
	{
		operator=( src );
	}

	~Response()
	{
	}

	ResponseType_t GetType() { return (ResponseType_t)type; }

	AI_ResponseParams			params;
	const char					*value;  // fixed up value spot		// 4
public:
	float16						weight;								// 6

	byte						depletioncount;						// 7
	byte						type : 6;							// 8
	byte						first : 1;							// 
	byte						last : 1;							// 

	AI_ResponseFollowup			m_followup; // info on whether I should force the other guy to say something

};


struct ResponseGroup
{
	DECLARE_SIMPLE_DATADESC();

	ResponseGroup()
	{
		// By default visit all nodes before repeating
		m_bSequential = false;
		m_bNoRepeat = false;
		m_bEnabled = true;
		m_nCurrentIndex = 0;
		m_bDepleteBeforeRepeat = true;
		m_nDepletionCount = 1;
		m_bHasFirst = false;
		m_bHasLast = false;
	}

	ResponseGroup& operator=( const ResponseGroup& src )
	{
		if ( this == &src )
			return *this;
		int c = src.group.Count();
		group.EnsureCapacity( c );
		for ( int i = 0; i < c; i++ )
		{
			group.AddToTail( src.group[ i ] );
		}

		m_bDepleteBeforeRepeat = src.m_bDepleteBeforeRepeat;
		m_nDepletionCount = src.m_nDepletionCount;
		m_bHasFirst = src.m_bHasFirst;
		m_bHasLast = src.m_bHasLast;
		m_bSequential = src.m_bSequential;
		m_bNoRepeat = src.m_bNoRepeat;
		m_bEnabled = src.m_bEnabled;
		m_nCurrentIndex = src.m_nCurrentIndex;
		return *this;
	}

	ResponseGroup( const ResponseGroup& src )
	{
		operator=( src );
	}

	bool	HasUndepletedChoices() const
	{
		if ( !m_bDepleteBeforeRepeat )
			return true;

		int c = group.Count();
		for ( int i = 0; i < c; i++ )
		{
			if ( group[ i ].depletioncount != m_nDepletionCount )
				return true;
		}

		return false;
	}

	void	MarkResponseUsed( int idx )
	{
		if ( !m_bDepleteBeforeRepeat )
			return;

		if ( idx < 0 || idx >= group.Count() )
		{
			Assert( 0 );
			return;
		}

		group[ idx ].depletioncount = m_nDepletionCount;
	}

	void	ResetDepletionCount()
	{
		if ( !m_bDepleteBeforeRepeat )
			return;
		++m_nDepletionCount;
	}

	void	Reset()
	{
		ResetDepletionCount();
		SetEnabled( true );
		SetCurrentIndex( 0 );
		m_nDepletionCount = 1;

		for ( int i = 0; i < group.Count(); ++i )
		{
			group[ i ].depletioncount = 0;
		}
	}

	bool HasUndepletedFirst( int& index )
	{
		index = -1;

		if ( !m_bDepleteBeforeRepeat )
			return false;

		int c = group.Count();
		for ( int i = 0; i < c; i++ )
		{
			Response *r = &group[ i ];

			if ( ( r->depletioncount != m_nDepletionCount ) && r->first )
			{
				index = i;
				return true;
			}
		}

		return false;
	}

	bool HasUndepletedLast( int& index )
	{
		index = -1;

		if ( !m_bDepleteBeforeRepeat )
			return false;

		int c = group.Count();
		for ( int i = 0; i < c; i++ )
		{
			Response *r = &group[ i ];

			if ( ( r->depletioncount != m_nDepletionCount ) && r->last )
			{
				index = i;
				return true;
			}
		}

		return false;
	}

	bool	ShouldCheckRepeats() const { return m_bDepleteBeforeRepeat; }
	int		GetDepletionCount() const { return m_nDepletionCount; }

	bool	IsSequential() const { return m_bSequential; }
	void	SetSequential( bool seq ) { m_bSequential = seq; }

	bool	IsNoRepeat() const { return m_bNoRepeat; }
	void	SetNoRepeat( bool norepeat ) { m_bNoRepeat = norepeat; }

	bool	IsEnabled() const { return m_bEnabled; }
	void	SetEnabled( bool enabled ) { m_bEnabled = enabled; }

	int		GetCurrentIndex() const { return m_nCurrentIndex; }
	void	SetCurrentIndex( byte idx ) { m_nCurrentIndex = idx; }

	CUtlVectorConservative< Response >	group;

	bool					m_bEnabled;

	byte					m_nCurrentIndex;
	// Invalidation counter
	byte					m_nDepletionCount;

	// Use all slots before repeating any
	bool					m_bDepleteBeforeRepeat : 1;
	bool					m_bHasFirst : 1;
	bool					m_bHasLast : 1;
	bool					m_bSequential : 1;
	bool					m_bNoRepeat : 1;

};


#endif
