/** \file
Machinery for converting a ResponseRules 1 system to a ResponseRules 2, at runtime. 
This is used when we have the systems running in parallel, and want to initialize one system
from the other's data, thus sharing the parsing code. 
*/

#include "cbase.h"
#include "zoneswitches.h"
#include "rr_scriptbridge.h"
#include "game/server/rrlib1to2.h"
#include "../../responselib/rule.h" ///< @todo figure out if I want this to be a public header or abstracted some other way
#include "vscript_server.h"
#include "ai_responsesystem.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CSpeechScriptBridge g_ExpresserRRScriptBridge;

using namespace rr2;


BEGIN_SCRIPTDESC_ROOT_NAMED( CRuleScriptBridge, "Decider", "An isolated instance of a rulescript database." )
DEFINE_SCRIPT_CONSTRUCTOR()
DEFINE_SCRIPTFUNC_NAMED( Binding_AddRuleFromScript, "AddRule", "AddRule(CRule) : Add a CRule object (defined in rulescript_base.nut) " )
DEFINE_SCRIPTFUNC_NAMED( Binding_FindBestMatch, "FindBestMatch", "Binding_FindBestMatch(query) : Query the database and return the best result found. If multiple of equal score found, an arbitrary one returns. " )
DEFINE_SCRIPTFUNC_NAMED( Binding_FindAllMatches, "FindAllMatches", "Binding_FindAllMatches(query,leeway) : Returns an array of all matching responses. If leeway is nonzero, all results scoring within 'leeway' of the best score return. " )
END_SCRIPTDESC()


/// Automatically handles doing a GetValue on a script scope, and if it's an HSCRIPT, 
/// storing it to an automanaged CScriptAutoRef . Returns false if the value is not an HSCRIPT.
static bool GetValueToAutoRef( CScriptAutoRef &out, // remaining parameters are passed through to GetValue
							  HSCRIPT hScope, const char *pszKey )
{
	ScriptVariant_t temp;
	
	if ( g_pScriptVM->GetValue( hScope, pszKey, &temp ) && temp.GetType() == FIELD_HSCRIPT )
	{
		out.SetNoAddref( temp ); // hand over ownership
		return true;
	}
	else
	{
		return false;
	}
}


/// A way to copy an AI_Response, which is usually discouraged but the only way that Squirrel can be permitted to safely hold on to a response.
class AI_ResponseScriptWrapper : public AI_Response
{
public:
	// only permitted to construct by copy
	inline AI_ResponseScriptWrapper( const AI_Response &from ) : AI_Response(from) {};
	// uncomment this if you need to override the assignment op
	/*
	inline AI_ResponseScriptWrapper operator=( const AI_ResponseScriptWrapper &from )
	{
		*((AI_Response *)this) = from;
		// add'l code goes here?
	}
	*/
	~AI_ResponseScriptWrapper();

};

AI_ResponseScriptWrapper::~AI_ResponseScriptWrapper()
{
	Assert(true); // just so I can drop a debugger bpoint on it
}

/// Make a scriptdesc for the AI_Response type so it can be passed to and from Squirrel as an opaque object.
BEGIN_SCRIPTDESC_ROOT_NAMED( AI_ResponseScriptWrapper, "AI_Response", "Opaque type representing a return value from the old response system." )
// the only func we care about is the destructor, so that we can pass pointers to these things into Squirrel,
// and let squirrel delete them on ref-count hitting zero.
DEFINE_SCRIPT_DESTRUCTOR_ONLY()
DEFINE_SCRIPTFUNC( GetMatchScore, "Relative score of this match's quality (based on number of criteria matched)" )
END_SCRIPTDESC();


/// I guess this is how I set a table key to point at an opaque AIResponse object?
static bool AddAIResponseToTable( HSCRIPT hTable, const char *pszTableKey, AI_Response *pResponse )
{
	// we need to make a copy of the response so that script can safely hang onto it for as long as it likes
	AI_ResponseScriptWrapper *pResponseForScript = new AI_ResponseScriptWrapper( *pResponse );
	HSCRIPT hInst = g_pScriptVM->RegisterInstance( pResponseForScript );
	if ( hInst )
	{
		bool bSuc = g_pScriptVM->SetValue( hTable, pszTableKey, hInst );
		g_pScriptVM->ReleaseScript( hInst );
		return bSuc ;
	}
	else
	{
		delete pResponseForScript;
		return NULL;
	}
}

const char *ScriptStatusToStr( const ScriptStatus_t status )
{
	switch ( status )
	{
		case SCRIPT_ERROR : return "SCRIPT_ERROR";
		case SCRIPT_DONE: return "SCRIPT_DONE";
		case SCRIPT_RUNNING: return "SCRIPT_RUNNING";
		default: return "SCRIPT UNKNOWN STATUS";
	}
}

AI_ResponseParams::ScriptFollowup_t::ScriptFollowup_t( const HSCRIPT &h, const HSCRIPT &hss, const float d )
	: hScript(g_pScriptVM->ReferenceScope( h )), hSourceScope(g_pScriptVM->ReferenceScope( hss )),  delay(d)
{
	Assert(hScript);
}

AI_ResponseParams::ScriptFollowup_t::ScriptFollowup_t( const AI_ResponseParams::ScriptFollowup_t &other )
	: hScript(g_pScriptVM->ReferenceScope( other.hScript ))
	, hSourceScope(g_pScriptVM->ReferenceScope( other.hSourceScope ))
	, delay(other.delay)
{
}

AI_ResponseParams::ScriptFollowup_t &AI_ResponseParams::ScriptFollowup_t::operator=( const AI_ResponseParams::ScriptFollowup_t &other  )
{
	hScript = ( g_pScriptVM->ReferenceScope( other.hScript ) );
	hSourceScope = ( g_pScriptVM->ReferenceScope( other.hSourceScope ) );
	delay = other.delay;
	return *this;
}

void AI_ResponseParams::ScriptFollowup_t::Release()
{
	if ( hScript )
	{
		g_pScriptVM->ReleaseScope( hScript );
		hScript = NULL;
	}
	if ( hSourceScope )
	{
		g_pScriptVM->ReleaseScope( hSourceScope );
		hSourceScope = NULL;
	}
}

AI_ResponseParams::ScriptFollowup_t::~ScriptFollowup_t()
{
	Release();
}



CRuleScriptBridge::CRuleScriptBridge()
	: m_pDB(NULL)
{
	InitDB();
}

CRuleScriptBridge::~CRuleScriptBridge()
{
	TermDB();
}

bool CRuleScriptBridge::InitDB()
{
	if ( IsInitialized() )
	{
		Msg("CRuleScriptBridge was double-initialized: tearing down and rebuilding\n");
		TermDB();
	}
	else
	{
		Msg("CRuleScriptBridge initializing...\n");
	}

	Assert( !IsInitialized() );
	m_pDB = rr2::IResponseDB::CreateDB();

	return IsInitialized();
}

void CRuleScriptBridge::TermDB()
{
	if ( IsInitialized() )
	{
		delete m_pDB;
		m_pDB = NULL;
	}
}





const AI_ResponseParams::ScriptFollowup_t & AI_Response::SetScriptFollowup( HSCRIPT hScript, HSCRIPT hSourceScope, float delay )
{
	return m_Params.m_hScriptFollowup = AI_ResponseParams::ScriptFollowup_t( hScript, hSourceScope, delay );
}

/// wraps a script function as a lambda criterion -- basically, "call this function that returns a bool"
/// The function is expected to take one paramter, a table representing the whole query.
/// @TODO: cache the script representation of the query table, for perf.
class CScriptFunctionCriterion : public ICriterionFunctor 
{
public:
	/// warning: swaps, rather than copies, the source vector; it therefore obliterates 
	/// its parameter.
	CScriptFunctionCriterion( HSCRIPT hFunc, HSCRIPT hScope = NULL ) 
		: ICriterionFunctor( kVARTYPE_DUMMY )
		, m_hFunc(hFunc)
		, m_hScope(hScope)
	{}

	virtual bool Compare( const Symbol &keyname, const RVariant &val, const CResponseQuery *pQuery )
	{
		// turn the query into a script table.
		// TODO: cache this.
		CScriptAutoRef hTab = CRuleScriptBridge::ResponseQueryToScript( pQuery );

		// call the function.
		// ScriptStatus_t Call( HSCRIPT hFunction, HSCRIPT hScope = NULL, bool bWait = true, ScriptVariant_t *pReturn = NULL )
		ScriptVariant_t retval;
		ScriptStatus_t status = g_pScriptVM->Call( m_hFunc, m_hScope, true, &retval, static_cast<HSCRIPT>(hTab) );
		((void)status);
		Assert( retval.GetType() != FIELD_HSCRIPT );
		AssertMsg1( status == SCRIPT_DONE, "rr2: C++ call to script lambda criterion failed, returned %d as ScriptStatus", status );
		return ( !retval.IsNull() && static_cast<bool>(retval) );
	}

protected:
	const CScriptAutoRef m_hFunc;
	const CScriptAutoRef m_hScope;
private:
	CScriptFunctionCriterion( const CScriptFunctionCriterion &other ); // no copy for you
};



CSpeechScriptBridge::CSpeechResponse_t::CSpeechResponse_t( const HSCRIPT hRule, const HSCRIPT hResponse  )
	: BASECLASS( hRule, hResponse )
{
	AssertMsg( hRule, "NULL script handle passed to CScriptResponse_t()" );

	// what function on the rule ought we to call when it matches?

	if ( !GetValueToAutoRef( m_hFuncToCall, m_hRule, "SelectResponse" ) || !m_hFuncToCall )
	{
		AssertMsg( false, "Couldn't find SelectResponse in rule passed to CScriptResponse_t()" );
	}
	/*
	else
	{
		AssertMsg( temp.GetType() == FIELD_FUNCTION, "SelectResponse member of response isn't a function." );
	}
	*/
}

CSpeechScriptBridge::CSpeechResponse_t::~CSpeechResponse_t( )
// , m_bEnabled( true ) // all rules start enabled
{
}


bool CSpeechScriptBridge::CSpeechResponse_t::IsValid( ) const
{
	return BASECLASS::IsValid() && m_hFuncToCall;
}

/// @todo temp -- makes a speechscript instead of a regular script response
bool CRuleScriptBridge::AddRuleFromScript( rr2::IResponseDB * const pRDB, HSCRIPT hRule, const bool bVerbose )
{	
	// start by asserting that this has all the types and members we expect
	const char *pszRuleName;
	CScriptAutoRef hCriteriaArray;
	CScriptAutoRef hResponseObject;

	// ----------- validation: -------------
	ScriptVariant_t vartemp; // not to be used for hscripts
	
	if ( !g_pScriptVM->GetValue( hRule, "rulename", &vartemp ) )
	{
		Warning( "Bad rule passed to Script_AddDecisionRule: no rulename\n" );
		return false;
	}
	else
	{
		pszRuleName = static_cast<const char *>(vartemp);
	}

	if ( !GetValueToAutoRef( hCriteriaArray, hRule, "criteria" ) )
	{
		Warning( "Bad rule passed to Script_AddDecisionRule: no criteria\n" );
		return false;
	}

	if ( !GetValueToAutoRef( hResponseObject, hRule, "responses" ) )
	{
		Warning( "Bad rule passed to Script_AddDecisionRule: no responses\n" );
		return false;
	}

	const int numCriteria = g_pScriptVM->GetArrayCount( hCriteriaArray ) ;
	if ( bVerbose )
	{
		Msg( "\tPROCESSING RESPONSE RULE FROM .NUT :\nrulename is %s\n", pszRuleName );
		Msg( "criteria is an array of %d\n", numCriteria );
	}
	if ( numCriteria < 1 )
	{
		Warning( "Rule %s had no criteria. Rejected!\n", pszRuleName );
		return false;
	}
	// -----------  -------------

	CRuleBuilder rb = pRDB->AddRule(); 
	rb.SetAutoCancel( true ); // validation may fail at any point, so don't actually submit the rule until we say so. 
	// setting "autocancel" as above means that the rulebuilder will abort on leaving scope unless you intentionally commit it.
	// we don't know how many criteria are optional and how many are mandatory
	// before we iterate over them, but we'd rather add them as we go than have
	// to over them once to count each type and then again to actually work on them.
	// so, we over-reserve -- preallocate the entire count of criteria in both the
	// mandatory and optional vectors -- and then use the RuleBuilder's behavior
	// of compacting the arrays when it's finished to make them take the right space.
	rb.ReserveStaticCriteria( numCriteria, false );
	rb.ReserveStaticCriteria( numCriteria, true );
	rb.ReserveLambdaCriteria( numCriteria, true );
	for ( int i = 0 ; i < numCriteria ; ++i )
	{
		g_pScriptVM->GetValue( hCriteriaArray, i, &vartemp );
		if ( vartemp.GetType() == FIELD_HSCRIPT )
		{
			AddCriterionFromScript( rb, vartemp );
			g_pScriptVM->ReleaseScript( vartemp );
		}
		else
		{
			Warning( "An entry in rule %s's \"criterion\" array wasn't a script table. Instead it was a %s.\n\tRejecting rule.",
				pszRuleName, VariantFieldTypeName( vartemp.GetType() )	);
			return false;
		}
	}

	// make rule payload from script object -- in this case, it's a thunk to a function on the script rule.
	// we pass the entire rule to the CScriptResponse_t constructor so *it* can handle refcounting the rule. (since CRule hasn't a virtual dtor)
	// CScriptResponse_t *pResponse = new CScriptResponse_t( hRule, hResponseObject );
	CSpeechScriptBridge::CSpeechResponse_t *pResponse = new CSpeechScriptBridge::CSpeechResponse_t( hRule, hResponseObject );
	if ( !(pResponse && pResponse->IsValid()) )
	{
		Warning( "Couldn't make response array for rule %s . Rejecting.\n", pszRuleName );
		delete pResponse; // remember delete is safe to call on NULL per C++ standard
		return false;
	}


	rb.SetPayload( pResponse );
	rb.SetAutoCancel( false ); // OK to commit rule.
	return true;
}



ScriptVariant_t CSpeechScriptBridge::CSpeechResponse_t::CallFunc( ) const
{
	ScriptVariant_t ret;
	if ( g_pScriptVM->Call( m_hFuncToCall, m_hRule, true, &ret ) != SCRIPT_DONE )
	{
		AssertMsg( false, "Calling CSpeechResponse m_hFuncToCall failed\n" );
	}
	return ret;
}

CSpeechScriptBridge::CSpeechScriptBridge()
	: m_bInitialized(false)
	, m_pDB(NULL)
{

}

CSpeechScriptBridge::~CSpeechScriptBridge()
{
	Term();
}

bool CSpeechScriptBridge::Init()
{
	if ( m_bInitialized )
	{
		Msg("CSpeechScriptBridge was double-initialized: tearing down and rebuilding\n");
		Term();
	}
	else
	{
		if ( g_ZoneServer.ShowMessage( 5 ) )
			Msg("CSpeechScriptBridge initializing...\n");
	}

	// create our global scope at root level for everything else to hang off of.
	m_hScriptScope.Init( "g_rr" );
	Assert( m_pDB == NULL );
	m_pDB = rr2::IResponseDB::CreateDB();

	const HSCRIPT hsc = GetScope();

	bool bScriptSuc = VScriptServerRunScript( "response_testbed", hsc , true );
	Msg("\tHSCRIPT %s\n", bScriptSuc ? "loaded successfully" : "failed to load");

	AssertMsg( bScriptSuc, "response_testbed.nut failed to load" );

	m_bInitialized = true;

	// InitScriptToResponse_tArray();
	return true;
}

void CSpeechScriptBridge::Term()
{
	if ( m_bInitialized )
	{
		m_bInitialized = false;
		m_hScriptScope.Term();
		delete m_pDB;
		m_pDB = NULL;
	}
}

/// A little convenience for below: try to look up the given field in the given scope, and interpret it as a bool.
/// Safely return false if it's missing, otherwise coerce as necessary and return.
static bool GetBoolField( const HSCRIPT scope, const char * const pszField )
{
	ScriptVariant_t var;
	if ( !g_pScriptVM->GetValue( scope, pszField, &var) )
		return false;

	// try all the necessary coercions
	if ( var.GetType() == FIELD_BOOLEAN )
		return static_cast<bool>(var);

	if ( var.GetType() == FIELD_INTEGER )
		return static_cast<int>(var) != 0; 

	if ( var.GetType() == FIELD_FLOAT )
		return static_cast<float>(var) != 0; 

	if ( var.GetType() == FIELD_HSCRIPT )
	{
		// oops, this isn't a bool. also now we need to release its refcount.
		g_pScriptVM->ReleaseValue( var );
	}

	return false;
}

CScriptAutoRef CRuleScriptBridge::ResponseQueryToScript( const rr2::CResponseQuery *pQuery )
{
	// make a table in script scope
	ScriptVariant_t table;
	g_pScriptVM->CreateTable( table );
	AssertMsg( !table.IsNull(), "g_pScriptVM->CreateTable returned NULL" );
	const int nFacts = pQuery->Count();
	for ( int i = 0 ; i < nFacts; ++i )
	{
		const CResponseQuery::CFact &fact = pQuery->Fact( i );
		if ( fact.val.IsSymbol() )
		{
			g_pScriptVM->SetValue( table, pQuery->String( fact.key ), pQuery->String( fact.val.Sym() ) ) ;
		}
		else // numeric type
		{
			g_pScriptVM->SetValue( table, pQuery->String( fact.key ), fact.val.Float() ) ;
		}
	}
	CScriptAutoRef ret;
	ret.SetNoAddref( table.Get<HSCRIPT>() ); // hand over ownership of the table
	return ret;
}



bool CSpeechScriptBridge::AddRuleFromScript( rr2::IResponseDB * const pRDB, HSCRIPT hRule, const bool bVerbose )
{
	return CRuleScriptBridge::AddRuleFromScript( pRDB, hRule, bVerbose );
}

bool CSpeechScriptBridge::Script_AddDecisionRule( HSCRIPT hScope )
{
	// sled straight to the member function on the singleton
	return g_ExpresserRRScriptBridge.AddRuleFromScript( g_ExpresserRRScriptBridge.DB(), hScope, false  );
}

bool CRuleScriptBridge::AddCriterionFromScript( rr2::CRuleBuilder &rb, const CScriptAutoRef & hCrit )
{
	// optional criterion?
	const bool bIsOptional = GetBoolField( hCrit, "optional" );

	// has weight?
	float fWeight = 1;
	{
		ScriptVariant_t vWeightField;
		if ( g_pScriptVM->GetValue( hCrit, "weight", &vWeightField ) )
		{
			fWeight = CoerceNumeric<float>(vWeightField);
		}
		if ( fWeight <= 0 )
		{
			Warning( "Criterion specified invalid weight %f, overriding to 1\n", fWeight );
			fWeight = 1;
		}
	}

	// determine whether this is a Criterion (static range) 
	// or CriterionFunc (functor). Since I don't know how to ask 
	// ivscript for a class's name/description, let's just use the
	// simpler gimmick of looking for whether there is a 'func' field.
	ScriptVariant_t vFunc;
	const bool bIsCriterionFunc = g_pScriptVM->GetValue( hCrit, "func", &vFunc );
	if ( bIsCriterionFunc )
	{
		if ( vFunc.GetType() != FIELD_HSCRIPT )
		{
			Warning( "criterion has a 'func' field with inappropriate type %s, rejecting.\n", VariantFieldTypeName( vFunc.GetType() ) ); 
			return false;
		}

		static Symbol sym_dummy = rb.DB()->Sym( "DUMMY_FACT_NOT_USED" );
		rb.AddCriterion( CriterionLambda( sym_dummy, new CScriptFunctionCriterion( vFunc ) ) );
		g_pScriptVM->ReleaseValue( vFunc );
		return true;
	}
	else // static range criterion
	{
		ScriptVariant_t key, bottom, top;

		// if the variants are hscripts (which they should not be), the VM has done an addref on them already,
		// so there's a memory leak here because they don't get released.
		AssertMsg( key.GetType() != FIELD_HSCRIPT, "Criterion key is an HSCRIPT object; you'll leak memory." );
		AssertMsg( bottom.GetType() != FIELD_HSCRIPT, "Criterion bottom is an HSCRIPT object; you'll leak memory." );
		AssertMsg( top.GetType() != FIELD_HSCRIPT, "Criterion top is an HSCRIPT object; you'll leak memory." );

		if ( !g_pScriptVM->GetValue( hCrit, "key", &key ) )
		{
			Warning( "criterion doesn't have a 'key' field, rejecting\n");
			return false;
		}
		if ( !g_pScriptVM->GetValue( hCrit, "bottom", &bottom ) )
		{
			Warning( "criterion doesn't have a 'bottom' field, rejecting\n");
			return false;
		}
		if ( !g_pScriptVM->GetValue( hCrit, "top", &top ) )
		{
			Warning( "criterion doesn't have a 'top' field, rejecting\n");
			return false;
		}
		if ( key.GetType() != FIELD_CSTRING )
		{
			Warning( "criterion specified invalid key of type %s\n", VariantFieldTypeName( vFunc.GetType() ) );
			return false;
		}
		const char * const pszKey = key;
		// ascertain whether string or integral type 
		if ( bottom.GetType() == FIELD_CSTRING )
		{
			if ( top.GetType() != FIELD_CSTRING )
			{
				Warning( "criterion has a 'bottom' field that's a string and a 'top' field that's a %s, this is meaningless\n",
					VariantFieldTypeName( top.GetType() ) );
				return false;
			}

			const char * const pszBot = static_cast<const char *>(bottom);
			const char * const pszTop = static_cast<const char *>(top);
			if ( V_strcmp( pszBot, pszTop ) != 0 )
			{
				Warning( "criterion specifies a 'bottom' of %s and a 'top' of %s; string range queries are not supported\n",
					pszBot, pszTop );
				return false;
			}
			rb.AddCriterion( CriterionStatic( rb.DB()->Sym( pszKey ) , rb.DB()->Sym( pszBot ), 	false, fWeight ), 
				!bIsOptional );
			return true;
		}
		else // numeric
		{
			float fBot = bottom.IsNull() ? CriterionBase::s_MAXFLOATNEG : CoerceNumeric<float>(bottom);
			float fTop = top.IsNull()	 ? CriterionBase::s_MAXFLOATPOS : CoerceNumeric<float>(top);

			rb.AddCriterion( CriterionStatic( rb.DB()->Sym( pszKey ) , fBot, fTop, false, true, true, fWeight ), 
				!bIsOptional );
			return true;
		}
	}
	// no return here, so the compiler can warn us if one of the if/else branches above fails to return a value.
}

// Sleds straight from the binding to the member function.
bool CRuleScriptBridge::Binding_AddRuleFromScript( HSCRIPT hRule )
{
	Assert( hRule );
	Assert( m_pDB );
	return AddRuleFromScript( m_pDB, hRule, DebugInitialization() );
}

HSCRIPT CRuleScriptBridge::Binding_FindBestMatch( HSCRIPT hquery )
{
	rr2::CResponseQuery r2query( *m_pDB );
	if ( !ScriptToResponseQuery( r2query, hquery ) )
	{
		AssertMsg( false, "Unable to parse script table to Decider query.\n" );
		Warning( "Unable to parse script table to Decider query.\n" );
		return NULL;
	}
	rr2::MatchInfo_t match = m_pDB->FindBestMatch( r2query );
	if ( match )
	{
		CScriptResponse_t *pResponse = assert_cast< CScriptResponse_t *>( match.pRulePayload );
		if ( pResponse )
		{
			return g_pScriptVM->ReferenceScope( pResponse->m_hResponse );
		}
		else
			return NULL;
	}
	else
	{
		// no match found.
		return NULL;
	}
}

HSCRIPT CRuleScriptBridge::Binding_FindAllMatches( HSCRIPT hquery, const float fLeeway )
{
	rr2::CResponseQuery r2query( *m_pDB );
	if ( !ScriptToResponseQuery( r2query, hquery ) )
	{
		AssertMsg( false, "Unable to parse script table to Decider query.\n" );
		Warning( "Unable to parse script table to Decider query.\n" );
		return NULL;
	}

	MatchList_t matches;
	int numMatches = m_pDB->FindMatches( r2query, matches, true );
	if ( numMatches < 1 )
		return NULL;

	// because FindMatches() had bSortByScore set true, the first match here has the highest score. 
	const float fBestScore = matches[0].score;

	// start the return array.
	ScriptVariant_t returnArray;
	g_pScriptVM->CreateArray( returnArray );

	for ( int i=0; i < numMatches && matches[i].score >= (fBestScore - fLeeway); ++i )
	{
		CScriptResponse_t *pResponse = assert_cast< CScriptResponse_t *>( matches[i].pRulePayload );
		if ( pResponse )
		{
			const int r = g_pScriptVM->ArrayAddToTail( returnArray, pResponse->m_hResponse );
			AssertMsg1( r > 0, "g_pScriptVM->ArrayAddToTail returned %d, whatever that means", r );
			r; // silence release compile
		}
		else 
		{
			AssertMsg( false, "NULL response in one of the matching rules to script query" );
		}
	}
	return returnArray.Get<HSCRIPT>(); ///< relinquish ownership
}

bool CRuleScriptBridge::ScriptToResponseQuery( rr2::CResponseQuery &pOutQuery, HSCRIPT hInQuery )
{
	// just do a simple key:value iteration
	if ( !g_pScriptVM->IsTable( hInQuery ) )
	{
		Warning( "Can't parse something that isn't a table into a Decider query.\n" );
		return false;
	}

	int num_entries = g_pScriptVM->GetNumTableEntries( hInQuery );
	ScriptVariant_t key;
	ScriptVariant_t value;

	int nIter = 0;
	for( int i = 0; i < num_entries; i++ )
	{
		nIter = g_pScriptVM->GetKeyValue( hInQuery, nIter, &key, &value );
		const char * const pszKey = key;
		if ( !pszKey )
		{
			Warning("query has invalid key of type %d\n", key.GetType() );
			continue;
		}

		switch( value.GetType() )
		{
			case FIELD_INTEGER:
			case FIELD_INTEGER64:
			case FIELD_SHORT:
			case FIELD_UINT:
			case FIELD_UINT64:
				pOutQuery.AddFact( pszKey, CoerceNumeric<int>(value) );
				break;

			case FIELD_FLOAT:
			case FIELD_FLOAT64:
				pOutQuery.AddFact( pszKey, CoerceNumeric<float>(value) );
				break;

			case FIELD_CSTRING:
				if ( DebugMatching() || IsDebug() )	// don't want to do this slow string test unnecessarily
				{
					if ( CResponseSystem::AppearsToBeANumber( value ) )
					{
						Warning( "Query key %s has value %s, which appears to be a number -- you should pass this as a numeric type instead.",
							pszKey, static_cast<const char *>(value) ) ;
						AssertMsg2( false, "Query key %s has value %s, which appears to be a number -- you should pass this as a numeric type instead.",
							pszKey, static_cast<const char *>(value) );
					}
				}
				pOutQuery.AddFact( pszKey, static_cast<const char *>(value) );
				break;

			default:
				Warning( "Table entry '%s' has inappropriate type %d, can't make a Decider query out of that.\n",
					pszKey, value.GetType() );
		}
	}
	return num_entries > 0;
}


CScriptAutoRef CSpeechScriptBridge::AICriteriaSetToScript( const AI_CriteriaSet *pQuery )
{
	ScriptVariant_t table;
	g_pScriptVM->CreateTable( table );
	AssertMsg( !table.IsNull(), "g_pScriptVM->CreateTable returned NULL" );

	const int nFacts = pQuery->GetCount();
	for (int i = 0 ; i < nFacts ; ++i)
	{
		const char * const pvalue = pQuery->GetValue( i );
		if ( CResponseSystem::AppearsToBeANumber(pvalue) )	
		{
			g_pScriptVM->SetValue( table, pQuery->GetName( i ), (float)atof(pvalue)  ) ;
		}
		else
		{
			g_pScriptVM->SetValue( table, pQuery->GetName( i ), pvalue  ) ;
		}
	}

	CScriptAutoRef ref; ref.SetNoAddref( table ); // relinquish ownership
	return ref;
}


// a convenience to make the function below more terse
template< typename T >
static bool SafeGet( HSCRIPT hScope, const char *pszFieldName, T &val, bool bAssertOnFail = true )
{
	ScriptVariant_t temp;
	if ( !g_pScriptVM->GetValue( hScope, pszFieldName, &temp ) || temp.IsNull() )
	{
		AssertMsg1( !bAssertOnFail, "Script failed to find field '%s'", pszFieldName );
		return false;
	}
	else
	{
		val = temp;
		return true;
	}
}

// specialize for HSCRIPTs
template<  >
bool SafeGet( HSCRIPT hScope, const char *pszFieldName, CScriptAutoRef &val, bool bAssertOnFail  )
{
	return GetValueToAutoRef( val, hScope, pszFieldName );
}

// You're not allowed to use this kind -- have to pass a ScriptVariantAuto_t.
template<  >
bool SafeGet( HSCRIPT hScope, const char *pszFieldName, ScriptVariant_t &val, bool bAssertOnFail  );

// Nor this -- have to pass a CScriptAutoRef
template<  >
bool SafeGet( HSCRIPT hScope, const char *pszFieldName, HSCRIPT &val, bool bAssertOnFail  );


void AI_Response::SetScript( const HSCRIPT &hFunc )
{
	m_hScriptResponse = hFunc;
}



// TODO: handle followups and applycontexttoworld
// TODO: add matchscore
bool CSpeechScriptBridge::MakeOldResponse( AI_Response *shim, const CSpeechScriptBridge::CSpeechResponse_t *pResponse, float fMatchScore )
{
	CScriptAutoRef responseref;
	{
		// the response as returned by script
		ScriptVariant_t response = pResponse->CallFunc();
		if ( response.IsNull() )
		{
			AssertMsg( false, "Script failed to return response after matching rule." );
			Warning( "Script failed to return response after matching rule.\n" );
			return false;
		}
		else if ( response.GetType() != FIELD_HSCRIPT )
		{
			AssertMsg1( false, "Script returned a response of inappropriate type %d", response.GetType() );
			Warning( "Script returned a response of inappropriate type %d\n", response.GetType() );
			return false;
		}
		else
		{	// safely turn into a raii type.
			responseref.SetNoAddref( response );
		}
	}


	// the values we will need to populate
	ResponseType_t oldtype = RESPONSE_NONE; 
	const char *pszResponseName = NULL;
	AI_ResponseParams airp;
	const char *pszRuleName = NULL; 
	const char *applyContext = NULL;
	bool bApplyContextToWorld = false;
	CScriptAutoRef hScriptFollowup = NULL;
	float fFollowupDelay = 0;
	shim->SetMatchScore( fMatchScore );
	{
		int scriptResponseKind = RESPONSE_NONE ;
		if ( !SafeGet( responseref, "kind", scriptResponseKind ) )
		{
			return false;
		}
		oldtype = ScriptToOldResponseType(scriptResponseKind);
	}

	// if there is a script function, execute it 
	if ( true )
	{
		CScriptAutoRef func;
		if ( GetValueToAutoRef( func, responseref, "func" ) )
			shim->SetScript( func );
	}
	

	if ( oldtype != RESPONSE_SCRIPT && oldtype != RESPONSE_SCENE )
	{
		AssertMsg1( false, "Unsupported response type %d", oldtype );
		Warning( "Unsupported response type %d", oldtype ); 
		return false;
	}
	
	if ( oldtype == RESPONSE_SCRIPT )
	{
		pszResponseName = "(script)";

	}
	else if ( SafeGet( responseref, "target", pszResponseName ) )
	{
		// ok
	}
	else
	{
		return false;
	}

	CScriptAutoRef hRule = NULL;
	if ( !SafeGet( responseref, "rule", hRule ) )
		return false;
	if ( !SafeGet( hRule, "rulename", pszRuleName ) )
		pszRuleName = "(broken)";

	// handle the response params
	CScriptAutoRef hParms;
	if ( !SafeGet( responseref, "params", hParms ) )
		return false;

	float ftemp; bool btemp; int itemp;
	if ( SafeGet( hParms, "predelay", ftemp, false ) )
	{
		airp.flags |= AI_ResponseParams::RG_DELAYBEFORESPEAK;
		airp.predelay.range = ftemp;
	}
	if ( SafeGet( hParms, "delay", ftemp, false ) )
	{
		airp.flags |= AI_ResponseParams::RG_DELAYAFTERSPEAK;
		airp.delay.range = ftemp;
	}
	if ( SafeGet( hParms, "speakonce", btemp, false ) && btemp )
	{
		airp.flags |= AI_ResponseParams::RG_SPEAKONCE;
	}
	if ( SafeGet( hParms, "noscene", btemp, false ) && btemp )
	{
		airp.flags |= AI_ResponseParams::RG_DONT_USE_SCENE;
	}
	if ( SafeGet( hParms, "stop_on_nonidle", btemp, false ) )
	{
		Warning( "stop_on_nonidle is not supported in squirrel rules!\n" );
	}
	if ( SafeGet( hParms, "odds", itemp, false ) )
	{
		airp.odds = itemp;
	}
	else
	{
		airp.odds = 1;
	}
	if ( SafeGet( hParms, "respeakdelay", ftemp, false ) )
	{
		airp.respeakdelay.range = ftemp;
	}
	if ( SafeGet( hParms, "soundlevel", itemp, false ) )
	{
		airp.soundlevel = itemp;
	}

	shim->Init( oldtype, pszResponseName, airp, pszRuleName, applyContext, bApplyContextToWorld );
	// params = { ... , followup = { func = lambda , delay = 1.0 } }

	CScriptAutoRef hTemp;
	if ( SafeGet( hParms, "followup", hTemp, false ) )
	{	
		if ( SafeGet( hTemp, "func", hScriptFollowup ) && SafeGet( hTemp, "delay", fFollowupDelay ) )
		{
			shim->SetScriptFollowup( hScriptFollowup, hTemp, fFollowupDelay );
		}
		else
		{
			Warning( "Script response in rule %s had a 'followup' parameter, but it didn't have 'func' and 'delay' keys", pszRuleName ); 
		}
	}

	return true;
}

/// For now just uses the brittle solution of keeping the two enums in sync.
/// @TODO properly load the enums from script scope (see InitScriptToResponse_tArray below)
ResponseType_t CSpeechScriptBridge::ScriptToOldResponseType( int fromScript ) const
{
	Assert( fromScript >= 0 && fromScript < NUM_RESPONSES );
	return (ResponseType_t) fromScript;
}

void CSpeechScriptBridge::Precache()
{
	AssertMsg( true, "CSpeechScriptBridge::Precache() is not yet implemented" );
}

// Promulgate this painful hack due to the quirky class hierarchy 
extern CAI_Expresser *InferExpresserFromBaseEntity(CBaseEntity * RESTRICT pEnt);

CAI_Concept CSpeechScriptBridge::AIConceptFromCriteriaSet( const AI_CriteriaSet &crits )
{
	// find the 'concept' field in the query
	const char *pszConcept = NULL;
	{
		const int i = crits.FindCriterionIndex( "concept" );
		if ( crits.IsValidIndex( i ) ) 
			pszConcept = crits.GetValue(i);
	}

	if ( !pszConcept )
	{
		Warning( "Script_FindBestResponse: Given query did not have a 'concept' field.\n");
		return CAI_Concept();
	}

	return CAI_Concept( pszConcept ); ///< convert from string to struct
}

HSCRIPT CSpeechScriptBridge::Script_FindBestResponse( HSCRIPT ent, HSCRIPT query )
{
	// Resolve ent to an entity, or more importantly, to its expresser.
	CBaseEntity * const pEnt = ToEnt( ent );
	if ( !pEnt )
	{
		Warning( "Couldn't resolve entity in Script_FindBestResponse\n" );
		return NULL;
	}
	CAI_Expresser * const pExpress = InferExpresserFromBaseEntity( pEnt );
	if ( !pExpress )
	{
		Warning( "Couldn't resolve entity %s to its AI expresser; you can't send it a speech query.\n",
			pEnt->GetDebugName() );
		return NULL;
	}

	AI_CriteriaSet crits;
	if ( !ScriptToAICriteriaSet( &crits, query ) )
	{
		Warning( "Script_FindBestResponse couldn't convert second parameter to a criterion set.\n ");
		return NULL;
	}

	AI_Response response;
	CAI_Concept concept = AIConceptFromCriteriaSet( crits ); ///< convert from string to struct
	pExpress->GatherLocalCriteria( &crits );  // add in any local criteria stored on the entity, since FindResponse() doesn't do it if you pass in a prebuilt set.
	if ( pExpress->FindResponse( response, concept, &crits ) )
	{
		return CopyAIResponseToScriptTable( &response, &crits );
	}
	else
	{
		return NULL;
	}

}

bool CSpeechScriptBridge::Script_CommitAIResponse( HSCRIPT entity, HSCRIPT scriptresponse )
{
	AI_Response response;
	AI_CriteriaSet criteria;
	AIConcept_t concept;
	if ( !UnpackScriptTableToAIResponse( &response, &criteria, &concept, scriptresponse ) )
	{
		Warning( "Couldn't convert script object at %p back to an AI_Response\n" , scriptresponse  );
		return false;
	}
	CAI_Expresser * const pExpress = InferExpresserFromBaseEntity( ToEnt( entity ) );
	if ( !pExpress )
	{
		Warning( "Couldn't convert %s to an entity type that has an expresser\n", ToEnt( entity )->GetDebugName() );
		return false;
	}

	return pExpress->SpeakDispatchResponse( concept, &response, &criteria );
}

CScriptAutoRef CSpeechScriptBridge::CopyAIResponseToScriptTable( AI_Response *pResponse, AI_CriteriaSet *pOrigQuery )
{
	ScriptVariant_t table;
	g_pScriptVM->CreateTable( table );
	AssertMsg( !table.IsNull(), "g_pScriptVM->CreateTable returned NULL" );

	AddAIResponseToTable( table, "response", pResponse );

	g_pScriptVM->SetValue( table, "orig_query", CSpeechScriptBridge::AICriteriaSetToScript( pOrigQuery ) );
	g_pScriptVM->SetValue( table, "score", pResponse->GetMatchScore() );
	CScriptAutoRef ref;
	ref.SetNoAddref( table ); // hand ownership to safe type.
	return ref;
}


bool CSpeechScriptBridge::UnpackScriptTableToAIResponse( AI_Response * const pOutResponse, AI_CriteriaSet *pOrigQuery, AIConcept_t *pConcept, HSCRIPT hsc )
{
	CScriptAutoRef hValResponse, hValOrigQuery;
	if ( !GetValueToAutoRef( hValResponse, hsc, "response" ) )
	{
		Warning("Didn't find a 'response' field in parameter to UnpackScriptTableToAIResponse\n");
		return false;
	}

	if ( !GetValueToAutoRef( hValOrigQuery, hsc, "orig_query" ) )
	{
		Warning("Didn't find a 'orig_query' field in parameter to UnpackScriptTableToAIResponse\n");
		return false;
	}

	AI_ResponseScriptWrapper *pScriptResponse = static_cast<AI_ResponseScriptWrapper *>( g_pScriptVM->GetInstanceValue( hValResponse, GetScriptDescForClass(AI_ResponseScriptWrapper) ) );
	*pOutResponse = *pScriptResponse;
	ScriptToAICriteriaSet( pOrigQuery, hValOrigQuery );
	*pConcept = AIConceptFromCriteriaSet( *pOrigQuery );

	return true;
}


bool CSpeechScriptBridge::ScriptToAICriteriaSet( AI_CriteriaSet *pOutQuery, HSCRIPT table )
{
	// just do a simple key:value iteration

	int num_entries = g_pScriptVM->GetNumTableEntries( table );
	ScriptVariant_t key;
	ScriptVariant_t value;

	int nIter = 0;
	for( int i = 0; i < num_entries; i++ )
	{
		nIter = g_pScriptVM->GetKeyValue( table, nIter, &key, &value );
		const char * const pszKey = key;
		if ( IsNumeric(value) )
		{
			// old criteria are all strings (yes, that's why I wrote a new system instead)
			char ick[64];
			V_snprintf( ick, sizeof(ick) - 1, "%f", CoerceNumeric<float>(value) );
			pOutQuery->AppendCriteria( pszKey, ick );
		}
		else if ( value.GetType() == FIELD_CSTRING )
		{
			pOutQuery->AppendCriteria( pszKey, value );
		}
		else
		{
			Assert( value.GetType() != FIELD_HSCRIPT ); // you've leaked memory
			Warning( "Unable to coerce table entry '%s' to AI_Criteria from type %d, they're incompatible\n",
				pszKey, value.GetType() );
		}
	}
	return num_entries > 0;
}

extern const char *GetResponseName( CBaseEntity *pEnt );


HSCRIPT CSpeechScriptBridge::Script_GetExpressers()
{
	// response queue keeps a list of where 'any' and 'all' targets can go
	const CResponseQueue * const pQueue = g_ResponseQueueManager.GetQueue();
	const int sentinel = pQueue->GetNumExpresserTargets();
	ScriptVariant_t table;
	g_pScriptVM->CreateTable( table );
	for ( int i = 0 ; i < sentinel ; ++i )
	{
		CBaseEntity * const pExHost = pQueue->GetExpresserHost(i);
		if ( pExHost )
		{
			g_pScriptVM->SetValue( table, GetResponseName( pExHost ), ToHScript(pExHost) );
		}
	}	
	return table.Get<HSCRIPT>();
}


/*
/// Disabled for now because scope issues seem to prevent reading the enum out like this.
/// So instead I'm just going with the brittle solution of keeping the two enums in sync.
void CSpeechScriptBridge::InitScriptToResponse_tArray()
{
	if ( !m_bInitialized )
	{
		AssertMsg( false, "Called InitScriptToResponse_tArray before the script bridge was initialized." );
	}

	// start with just the types we know how to deal with
	// RESPONSE_SCENE
	ScriptVariant_t etable;
	if ( !GetScope()->GetValue( "ResponseKind", &etable ) )
	{
		AssertMsg( false, "Couldn't find ResponseKind enum in script" );
		return;
	}

	ScriptVariant_t eval;
	if ( !GetScope()->GetValue( "scene", &eval ) )
	{
		AssertMsg( false, "Couldn't find 'scene' in ResponseKind script enum");
		return;
	}

	m_vScriptToOldResponseTypes.EnsureCapacity( eval );
	m_vScriptToOldResponseTypes[eval] = RESPONSE_SCENE;

	if ( !GetScope()->GetValue( "script", &eval ) )
	{
		AssertMsg( false, "Couldn't find 'script' in ResponseKind script enum");
		return;
	}

	m_vScriptToOldResponseTypes.EnsureCapacity( eval );
	m_vScriptToOldResponseTypes[eval] = RESPONSE_SCRIPT;
}
*/

CRuleScriptBridge::CScriptResponse_t::CScriptResponse_t( const HSCRIPT rule, const HSCRIPT response )
	: m_hRule( rule )
	, m_hResponse( response )
{
}

CRuleScriptBridge::CScriptResponse_t::~CScriptResponse_t()
{
	// CScriptAutoRefs will automatically clean themselves.
}

bool CRuleScriptBridge::CScriptResponse_t::IsValid() const
{
	return m_hRule && m_hResponse;
}
