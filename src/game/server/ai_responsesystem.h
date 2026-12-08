//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef AI_RESPONSESYSTEM_H
#define AI_RESPONSESYSTEM_H

#include "utlvector.h"

#ifdef _WIN32
#pragma once
#endif

#include "ai_criteria.h"
#include "ai_responsetypes.h"


abstract_class IResponseSystem
{
public:
	virtual ~IResponseSystem() {}

	virtual bool FindBestResponse( const AI_CriteriaSet& set, AI_Response& response, IResponseFilter *pFilter = NULL ) = 0;
	virtual void GetAllResponses( CUtlVector<AI_Response> *pResponses ) = 0;
	virtual void PrecacheResponses( bool bEnable ) = 0;
};

IResponseSystem *PrecacheCustomResponseSystem( const char *scriptfile );
IResponseSystem *BuildCustomResponseSystemGivenCriteria( const char *pszBaseFile, const char *pszCustomName, AI_CriteriaSet &criteriaSet, float flCriteriaScore );
void DestroyCustomResponseSystems();

class ISaveRestoreBlockHandler *GetDefaultResponseSystemSaveRestoreBlockHandler();
class ISaveRestoreOps *GetResponseSystemSaveRestoreOps();


const char *RR_Parse(const char *data, char *token );

//-----------------------------------------------------------------------------
// Purpose: The database of all available responses.
// The Rules are partitioned based on a variety of factors (presently,
// speaker and concept) for faster lookup, basically a seperate-chained hash.
//-----------------------------------------------------------------------------
abstract_class CResponseSystem : public IResponseSystem 
{
public:
	CResponseSystem();
	~CResponseSystem();

	typedef void (CResponseSystem::*pfnResponseDispatch)( void );
	typedef void (CResponseSystem::*pfnParseRuleDispatch)( Rule & );
	typedef void (CResponseSystem::*pfnParseResponseDispatch)( Response &, ResponseGroup&, AI_ResponseParams * );
	typedef void (CResponseSystem::*pfnParseResponseGroupDispatch) ( char const *responseGroupName, ResponseGroup &newGroup, AI_ResponseParams &groupResponseParams );

	typedef CUtlMap< unsigned,pfnResponseDispatch > DispatchMap_t;  
	typedef CUtlMap< unsigned,pfnParseRuleDispatch > ParseRuleDispatchMap_t;  
	typedef CUtlMap< unsigned,pfnParseResponseDispatch > ParseResponseDispatchMap_t;  
	typedef CUtlMap< unsigned,pfnParseResponseGroupDispatch > ParseResponseGroupDispatchMap_t;  


	// IResponseSystem
	virtual bool FindBestResponse( const AI_CriteriaSet& set, AI_Response& response, IResponseFilter *pFilter = NULL );
	virtual void GetAllResponses( CUtlVector<AI_Response> *pResponses );


	virtual void Release() = 0;

	virtual void DumpRules();

	virtual void Precache();

	virtual void PrecacheResponses( bool bEnable )
	{
		m_bPrecache = bEnable;
	}

	bool		ShouldPrecache()	{ return m_bPrecache; }
	bool		IsCustomManagable()	{ return m_bCustomManagable; }

	void		Clear();

	void		DumpDictionary( const char *pszName );

protected:

	void		BuildDispatchTables();
	bool		Dispatch( char const *pToken, unsigned int uiHash, DispatchMap_t &rMap );
	bool		DispatchParseRule( char const *pToken, unsigned int uiHash, ParseRuleDispatchMap_t &rMap, Rule &newRule );
	bool		DispatchParseResponse( char const *pToken, unsigned int uiHash, ParseResponseDispatchMap_t &rMap, Response &newResponse, ResponseGroup& group, AI_ResponseParams *rp );
	bool		DispatchParseResponseGroup( char const *pToken, unsigned int uiHash, ParseResponseGroupDispatchMap_t &rMap, char const *responseGroupName, ResponseGroup& newGroup, AI_ResponseParams &groupResponseParams );

	virtual const char *GetScriptFile( void ) = 0;
	void		LoadRuleSet( const char *setname );

	void		ResetResponseGroups();

	float		LookForCriteria( const AI_CriteriaSet &criteriaSet, int iCriteria );
	float		RecursiveLookForCriteria( const AI_CriteriaSet &criteriaSet, Criteria *pParent );

public:

	void		CopyRuleFrom( Rule *pSrcRule, ResponseRulePartition::tIndex iRule, CResponseSystem *pCustomSystem );
	void		CopyCriteriaFrom( Rule *pSrcRule, Rule *pDstRule, CResponseSystem *pCustomSystem );
	void		CopyResponsesFrom( Rule *pSrcRule, Rule *pDstRule, CResponseSystem *pCustomSystem );
	void		CopyEnumerationsFrom( CResponseSystem *pCustomSystem );

	//private:

	struct Enumeration
	{
		float		value;
	};

	struct ResponseSearchResult
	{
		ResponseSearchResult()
		{
			group = NULL;
			action = NULL;
		}

		ResponseGroup	*group;
		Response		*action;
	};

	inline bool ParseToken( void )
	{
		if ( m_bUnget )
		{
			m_bUnget = false;
			return true;
		}
		if ( m_ScriptStack.Count() <= 0 )
		{
			Assert( 0 );
			return false;
		}

		m_ScriptStack[ 0 ].currenttoken = RR_Parse( m_ScriptStack[ 0 ].currenttoken, token );;
		m_ScriptStack[ 0 ].tokencount++;

		return m_ScriptStack[ 0 ].currenttoken != NULL ? true : false;
	}

	inline void Unget()
	{
		m_bUnget = true;
	}

	inline bool TokenWaiting( void )
	{
		if ( m_ScriptStack.Count() <= 0 )
		{
			Assert( 0 );
			return false;
		}

		const char *p = m_ScriptStack[ 0 ].currenttoken;

		if ( !p )
		{
			Error( "AI_ResponseSystem:  Unxpected TokenWaiting() with NULL buffer in %s", (char * ) m_ScriptStack[ 0 ].name );
			return false;
		}


		while ( *p && *p!='\n')
		{
			// Special handler for // comment blocks
			if ( *p == '/' && *(p+1) == '/' )
				return false;

			if ( !V_isspace( *p ) || V_isalnum( *p ) )
				return true;

			p++;
		}

		return false;
	}

	void		ParseOneResponse( const char *responseGroupName, ResponseGroup& group, AI_ResponseParams *defaultParams = NULL );

	void		ParseInclude( void );
	void		ParseResponse( void );
	void		ParseCriterion( void );
	void		ParseRule( void );
	void		ParseEnumeration( void );

private:
	void		ParseRule_MatchOnce( Rule &newRule );
	void		ParseRule_ApplyContextToWorld( Rule &newRule );
	void		ParseRule_ApplyContext( Rule &newRule );
	void		ParseRule_Response( Rule &newRule );
	void		ParseRule_ForceWeight( Rule &newRule );
	void		ParseRule_Criteria( Rule &newRule );
	char const	*m_pParseRuleName;
	bool		m_bParseRuleValid;

	void		ParseResponse_Weight( Response &newResponse, ResponseGroup& group, AI_ResponseParams *rp );
	void		ParseResponse_PreDelay( Response &newResponse, ResponseGroup& group, AI_ResponseParams *rp );
	void		ParseResponse_NoDelay( Response &newResponse, ResponseGroup& group, AI_ResponseParams *rp );
	void		ParseResponse_DefaultDelay( Response &newResponse, ResponseGroup& group, AI_ResponseParams *rp );
	void		ParseResponse_Delay( Response &newResponse, ResponseGroup& group, AI_ResponseParams *rp );
	void		ParseResponse_SpeakOnce( Response &newResponse, ResponseGroup& group, AI_ResponseParams *rp );
	void		ParseResponse_NoScene( Response &newResponse, ResponseGroup& group, AI_ResponseParams *rp );
	void		ParseResponse_StopOnNonIdle( Response &newResponse, ResponseGroup& group, AI_ResponseParams *rp );
	void		ParseResponse_Odds( Response &newResponse, ResponseGroup& group, AI_ResponseParams *rp );
	void		ParseResponse_RespeakDelay( Response &newResponse, ResponseGroup& group, AI_ResponseParams *rp );
	void		ParseResponse_WeaponDelay( Response &newResponse, ResponseGroup& group, AI_ResponseParams *rp );
	void		ParseResponse_Soundlevel( Response &newResponse, ResponseGroup& group, AI_ResponseParams *rp );
	void		ParseResponse_DisplayFirst( Response &newResponse, ResponseGroup& group, AI_ResponseParams *rp );
	void		ParseResponse_DisplayLast( Response &newResponse, ResponseGroup& group, AI_ResponseParams *rp );
	void		ParseResponse_Fire( Response &newResponse, ResponseGroup& group, AI_ResponseParams *rp );
	void		ParseResponse_Then( Response &newResponse, ResponseGroup& group, AI_ResponseParams *rp );

	void		ParseResponseGroup_Start( char const *responseGroupName, ResponseGroup &newGroup, AI_ResponseParams &groupResponseParams );
	void		ParseResponseGroup_PreDelay( char const *responseGroupName, ResponseGroup &newGroup, AI_ResponseParams &groupResponseParams );
	void		ParseResponseGroup_NoDelay( char const *responseGroupName, ResponseGroup &newGroup, AI_ResponseParams &groupResponseParams );
	void		ParseResponseGroup_DefaultDelay( char const *responseGroupName, ResponseGroup &newGroup, AI_ResponseParams &groupResponseParams );
	void		ParseResponseGroup_Delay( char const *responseGroupName, ResponseGroup &newGroup, AI_ResponseParams &groupResponseParams );
	void		ParseResponseGroup_SpeakOnce( char const *responseGroupName, ResponseGroup &newGroup, AI_ResponseParams &groupResponseParams );
	void		ParseResponseGroup_NoScene( char const *responseGroupName, ResponseGroup &newGroup, AI_ResponseParams &groupResponseParams );
	void		ParseResponseGroup_StopOnNonIdle( char const *responseGroupName, ResponseGroup &newGroup, AI_ResponseParams &groupResponseParams );
	void		ParseResponseGroup_Odds( char const *responseGroupName, ResponseGroup &newGroup, AI_ResponseParams &groupResponseParams );
	void		ParseResponseGroup_RespeakDelay( char const *responseGroupName, ResponseGroup &newGroup, AI_ResponseParams &groupResponseParams );
	void		ParseResponseGroup_WeaponDelay( char const *responseGroupName, ResponseGroup &newGroup, AI_ResponseParams &groupResponseParams );
	void		ParseResponseGroup_Soundlevel( char const *responseGroupName, ResponseGroup &newGroup, AI_ResponseParams &groupResponseParams );

public:

	int			ParseOneCriterion( const char *criterionName );

	bool		Compare( const char *setValue, Criteria *c, bool verbose = false );
	bool		CompareUsingMatcher( const char *setValue, Matcher& m, bool verbose = false );
	void		ComputeMatcher( Criteria *c, Matcher& matcher );
	void		ResolveToken( Matcher& matcher, char *token, size_t bufsize, char const *rawtoken );
	float		LookupEnumeration( const char *name, bool& found );

	ResponseRulePartition::tIndex FindBestMatchingRule( const AI_CriteriaSet& set, bool verbose, float &scoreOfBestMatchingRule );

	float		ScoreCriteriaAgainstRule( const AI_CriteriaSet& set, ResponseRulePartition::tRuleDict &dict, int irule, bool verbose = false );
	float		RecursiveScoreSubcriteriaAgainstRule( const AI_CriteriaSet& set, Criteria *parent, bool& exclude, bool verbose /*=false*/ );
	float		ScoreCriteriaAgainstRuleCriteria( const AI_CriteriaSet& set, int icriterion, bool& exclude, bool verbose = false );
	void		FakeDepletes( ResponseGroup *g, IResponseFilter *pFilter );
	void		RevertFakedDepletes( ResponseGroup *g );
	bool		GetBestResponse( ResponseSearchResult& result, Rule *rule, bool verbose = false, IResponseFilter *pFilter = NULL );
	bool		ResolveResponse( ResponseSearchResult& result, int depth, const char *name, bool verbose = false, IResponseFilter *pFilter = NULL );
	int			SelectWeightedResponseFromResponseGroup( ResponseGroup *g, IResponseFilter *pFilter );
	void		DescribeResponseGroup( ResponseGroup *group, int selected, int depth );
	void		DebugPrint( int depth, const char *fmt, ... );

	void		LoadFromBuffer( const char *scriptfile, const char *buffer );

	void		GetCurrentScript( char *buf, size_t buflen );
	int			GetCurrentToken() const;
	void		SetCurrentScript( const char *script );

	inline bool IsRootCommand( unsigned int hash ) const
	{
		int slot = m_RootCommandHashes.Find( hash );
		return slot != m_RootCommandHashes.InvalidIndex();
	}

	inline bool IsRootCommand() const
	{
		return IsRootCommand( RR_HASH( token ) );
	}

	void		PushScript( const char *scriptfile, unsigned char *buffer );
	void		PopScript(void);

	void		ResponseWarning( const char *fmt, ... );

	CResponseDict< ResponseGroup >	m_Responses;
	CResponseDict< Criteria >	m_Criteria;
	// CResponseDict< Rule >	m_Rules;
	ResponseRulePartition m_RulePartitions;
	CResponseDict< Enumeration > m_Enumerations;

	CUtlVector<int> m_FakedDepletes;

	static bool AppearsToBeANumber( const char * token );	
	char		token[ 1204 ];

	bool		m_bUnget;
	bool		m_bPrecache;	

	bool		m_bCustomManagable;

	struct ScriptEntry
	{
		unsigned char	*buffer;
		FileNameHandle_t name;
		const char		*currenttoken;
		int				tokencount;
	};

	CUtlVector< ScriptEntry >		m_ScriptStack;
	CStringPool						m_IncludedFiles;

	// for debugging purposes only: concepts to be emitted from rr_debugresponses 2
	typedef CUtlLinkedList< AIConcept_t, unsigned short, false, unsigned int > ExcludeList_t;
	static ExcludeList_t m_DebugExcludeList;

	friend class CDefaultResponseSystemSaveRestoreBlockHandler;
	friend class CResponseSystemSaveRestoreOps;
	friend void TerrorResetNoRepeatResponses();

	DispatchMap_t					m_FileDispatch;
	ParseRuleDispatchMap_t			m_RuleDispatch;
	ParseResponseDispatchMap_t		m_ResponseDispatch;
	ParseResponseGroupDispatchMap_t m_ResponseGroupDispatch;
	CUtlRBTree< unsigned int >		m_RootCommandHashes;
};


#endif // AI_RESPONSESYSTEM_H
