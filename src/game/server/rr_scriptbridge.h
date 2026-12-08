//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Testbed code for loading decision rules from script, including the function bindings
// and the parser and so on. Quite messy for now, will start encapsulating and moving thing
// more properly as it becomes clearer how this wants to work.
// 
//=============================================================================//

#ifndef RR_SCRIPTBRIDGE_H
#define RR_SCRIPTBRIDGE_H

#include "director.h"
#include "game/server/rrlib1to2.h"

class AI_ResponseScriptWrapper;
extern ConVar rr_debugresponses;

/*! Testbed for exposing a rulescript object directly to Squirrel, along with bound functions.
Currently a bit of a mess as I work out what parts of this want to be shared with CSpeechScriptBridge.
*/
class CRuleScriptBridge
{
public:
	CRuleScriptBridge();
	~CRuleScriptBridge();

#pragma region Local types
	struct CScriptResponse_t : public rr2::IRulePayload 
	{
		CScriptAutoRef m_hRule; ///< the script representation of the rule to which this belongs
		CScriptAutoRef m_hResponse; ///< script handle to whatever the response object is.

		CScriptResponse_t( const HSCRIPT rule, const HSCRIPT response );
		virtual ~CScriptResponse_t( );

		bool IsValid() const ;

		virtual size_t GetSizeInMem() const { AssertMsg( false, "GetSizeInMem() not implemented for script responses" ); return 0; }
	private:
		// plz do not copy
		CScriptResponse_t( const CScriptResponse_t & other );
		CScriptResponse_t &operator=(const CScriptResponse_t&);
	};

#pragma endregion 

	inline bool IsInitialized() const { return m_pDB != NULL; }

	// Various debug options
	inline bool DebugInitialization() const { return rr_debugresponses.GetInt() > 0; }
	inline static bool DebugMatching()  { return rr_debugresponses.GetInt() > 0; }

	/// Initialize and terminate the attached backing response database.
	bool InitDB();  ///< safe to call twice, will Term() if you initialize an already-initialized bridge. A safety measure because the VM is destroyed and rebuilt so often.
	void TermDB();

	/// Convert a rule defined in script to a C++ hardcode rule stored in the database. Returns false if the rule failed to parse for some reason.
	/// Currently parse errors are logged directly to Warning() but could be made to go elsewhere.
	static bool AddRuleFromScript( rr2::IResponseDB * const pRDB, HSCRIPT hRule, bool bVerbose = false );

	/// Given a response query, turn it into a script table.
	static CScriptAutoRef ResponseQueryToScript( const rr2::CResponseQuery *pQuery );

	/// Given a script table, turn it into a response query. Return false on failure.
	static bool ScriptToResponseQuery( rr2::CResponseQuery &pOutQuery, HSCRIPT hInQuery );

	// ----------- Interface to script

	/// Add a single RRule object from script to the db.
	bool Binding_AddRuleFromScript( HSCRIPT hRule );

	/// Query the database and return the best result found. 
	/// If multiple results are found with equal score, an arbitrary one returns.
	HSCRIPT Binding_FindBestMatch( HSCRIPT query );

	/// Query the database and return an array of all responses matching.
	/// Any rule scoring within fLeeway of the best-scoring response is returned. If fLeeway < 0, all rules are returned. 
	HSCRIPT Binding_FindAllMatches( HSCRIPT query, const float fLeeway );

protected:
	/// given a handle to a script object representing a criterion, add it to the rule.
	/// \return false on failed validation.
	static bool AddCriterionFromScript( rr2::CRuleBuilder &rb, const CScriptAutoRef &hCrit );

	rr2::IResponseDB *  m_pDB; ///< points to the instance of the C++ database this owns.
};

/*! Testbed for loading speech-centric response rules from script, including global function bindings
	to add them to a global database and so on. 
 
 Quite messy for now, will start encapsulating and moving things
 more properly as it becomes clearer how this wants to work.
 */
class CSpeechScriptBridge
{
public:
	CSpeechScriptBridge();
	~CSpeechScriptBridge();

	/// What to do when a rule matches. Includes the traditional "response",
	/// eg the stuff about playing a VCD and so on, and whatever additional 
	/// script functions may have been there. Also has the information that would have
	/// been stored per-rule in the Rule object.
	struct CSpeechResponse_t : public CRuleScriptBridge::CScriptResponse_t
	{
		CScriptAutoRef m_hFuncToCall; ///< call this function when the response is played.

		CSpeechResponse_t( const HSCRIPT rule, const HSCRIPT response );
		virtual ~CSpeechResponse_t( );

		ScriptVariant_t CallFunc( ) const;
		bool IsValid() const; ///< deliberately not virtual, since we only call this version of the function when we know we have this particular type.

		typedef CRuleScriptBridge::CScriptResponse_t BASECLASS;
	};

	bool Init();  ///< safe to call twice, will Term() if you initialize an already-initialized bridge. A safety measure because the VM is destroyed and rebuilt so often.
	void Term();

#pragma region Interface to rr1, so we can run queries from the old system against this new system.
	/// Take a query from the old system, convert it to a script table, and match it against the new system.
	bool FindBestResponse( const AI_CriteriaSet& set, rr2::MatchInfo_t& match, AI_Response &outResponse, IResponseFilter *pFilter = NULL );

	/// returns map script because GetScriptScope always returns null for base script. We probably ought to find a more sensible scope here.
	inline const CScriptScope &GetScope() const { Assert(m_hScriptScope.IsInitialized()); return m_hScriptScope; }
	inline CScriptScope &GetScope() { Assert(m_hScriptScope.IsInitialized()); return m_hScriptScope; }
	
	/// Calls to CRuleScriptBridge::AddRuleFromScript	
	bool AddRuleFromScript( rr2::IResponseDB * const pRDB, HSCRIPT hRule, bool bVerbose = false );

	/// precache any referenced scene/sounds.
	void Precache(); 

	/// Make an AI_Response object from the CScriptResponse_t returned by our database,
	/// so we can actually play the scene etc through the old machinery.
	/// \return false if something failed and you can't actually play the response.
	bool MakeOldResponse( AI_Response *shim, const CSpeechResponse_t *pResponse, float fMatchScore );

	/// Convert from the .nut-defined enum to the old ResponseType_t enum. Depends on this bridge having been initialized.
	ResponseType_t ScriptToOldResponseType( int fromScript ) const;

	/// Encapsulate "get the global response system" since we actually use an instanced system in L4D and I haven't figured out how I want that to work yet.
	inline rr2::IResponseDB *DB() const { return m_pDB; }

	// -----------------
	/// static functions to export to script
	static bool Script_AddDecisionRule( HSCRIPT hEnt );

	/// Given an old-style AI_CriteriaSet, turn it into a script table.
	static CScriptAutoRef AICriteriaSetToScript( const AI_CriteriaSet *pQuery );

	/// Given a script table, turn it into an AI_CriteriaSet. (The results are merged, not overwritten, into pOutQuery)
	static bool ScriptToAICriteriaSet( AI_CriteriaSet *pOutQuery, HSCRIPT table );

	/// Given an AI_Response, turn it into a script table, so that there can be a persistent version stored and refcounted by Squirrel. 
	/// @todo This is a simpler alternative to plumbing Squirrel userdata through ivscript, but it's quite inefficient so in source2 
	/// we should employ userdata instead -- eg have Squirrel allocate an AI_Response-sized region of memory, and memcpy into it.
	static CScriptAutoRef CopyAIResponseToScriptTable( AI_Response *pResponse, AI_CriteriaSet *pOrigQuery );

	/// Reverse operation of above: parse a Squirrel table and populate an AI_Response and a CriteriaSet with it. Returns false on failure to 
	/// find any field.
	static bool UnpackScriptTableToAIResponse( AI_Response *pOutResponse, AI_CriteriaSet *pOrigQuery, AIConcept_t *pConcept, HSCRIPT hsc );

	/// Query the given entity's responses and return the best result found.
	static HSCRIPT Script_FindBestResponse( HSCRIPT ent, HSCRIPT query );

	/// Sends an AI_Response to a specific entity.
	static bool Script_CommitAIResponse( HSCRIPT entity, HSCRIPT response );

	/// Extract the 'concept' field from a criteria set and return it in the appropriate wrapped type
	static CAI_Concept AIConceptFromCriteriaSet( const AI_CriteriaSet & crits );

	/// Retrieve a table of all reasonable expresser targets, as the form { name:handle }
	/// @todo Should probably cache this result, or return a pointer to an existing always-maintained table, 
	/// rather than consturcting it on the fly each time.
	static HSCRIPT Script_GetExpressers();

protected:

	/// Because the old and new response rules systems have different symbol
	/// tables, map from one to the other. (Wrapped behind a function in case
	/// I make them the same symbol table in the future, or have some other 
	/// approach.) 
	rr2::Symbol TranslateSymbol( const AI_CriteriaSet::CritSymbol_t &sym );


	/// Turn an old-style response query (a criteriaset) 
	/// into a new-style CResponseQuery.
	void MapOldToNewQuery( const AI_CriteriaSet& inset, rr2::CResponseQuery * RESTRICT pOut );

	bool m_bInitialized; ///< has this been initialized yet?
	
	/// a possibly-temporary situation: have one global script scope, and one global instance,
	/// of the response database.
	CScriptScope m_hScriptScope;
	rr2::IResponseDB *  m_pDB; ///< temporarily for testing: local instance of response database

	// Reads the script enum values and populates the array that converts from script enums to old style enums
	// disabled for now
	// void InitScriptToResponse_tArray( ); 
	// disabled because scoping issues prevent properly reading the enum.
	// for now, using the brittle solution of just keeping the enums in sync.
	// CUtlVectorConservative<ResponseType_t> m_vScriptToOldResponseTypes;
};


extern CSpeechScriptBridge g_ExpresserRRScriptBridge;

#endif