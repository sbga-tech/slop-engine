//========== Copyright © 2008, Valve Corporation, All rights reserved. ========
//
// Purpose:
//
//=============================================================================

#include "cbase.h"
#include "vscript_server.h"
#include "icommandline.h"
#include "tier1/utlbuffer.h"
#include "tier1/fmtstr.h"
#include "filesystem.h"
#include "eventqueue.h"
#include "characterset.h"
#include "isaverestore.h"
#include "gameeventlistener.h"
#include "vscript_utils.h"
#include "mapentities.h"
#include "functorutils.h"
#include "zombiemanager.h"
#include "weapons/basebackpackitem.h"
#include "weapons/terrorweapon.h"
#include "director_tactical.h"
#include "zombiebot/infected/infected.h"
#include "rr_scriptbridge.h"
#include "gameinterface.h"
#include "terrorfunctorutils.h"
#include "weapons/spitterprojectile.h"
#include "weapons/molotovprojectile.h"
#include "netpropmanager.h"
#include "triggers.h"
#include "engine/IEngineSound.h"
#include "entityoutput.h"
#include "ai_criteria.h"
#include "ai_speechqueue.h"


//#include "client.h"       // for attempt at host_say - but the prototype there is actually wrong for this branch... investigate!

#ifdef TERROR
#include "director.h"
#include "terrorgamerules.h"
#include "director_challenge.h"
#include "director_scavenge.h"
#include "director_survival.h"
#include "director_versus.h"
#endif
#if defined( _WIN32 ) || defined ( POSIX )
#include "vscript_server_nut.h"
#endif

IScriptVM * g_pScriptVM;
extern ScriptClassDesc_t * GetScriptDesc( CBaseEntity * );

extern CServerGameDLL g_ServerGameDLL;


ConVar script_attach_debugger_at_startup( "script_attach_debugger_at_startup", "0" );
ConVar script_break_in_native_debugger_on_error( "script_break_in_native_debugger_on_error", "0" );

/// Exposes convars to script
class CScriptConvarAccessor
{
public:
	ScriptVariant_t GetFloat( const char *cvar );
	ScriptVariant_t GetStr( const char *cvar );
	const char *GetClientConvarValue( const char *cvar, int entindex );
	void SetValue( const char *cvar, ScriptVariant_t value );
	
};
CScriptConvarAccessor g_ScriptConvars;

ScriptVariant_t CScriptConvarAccessor::GetFloat( const char *cvar )
{
	ConVarRef cref( cvar );
	if ( cref.IsValid() )
	{
		return cref.GetFloat();
	}
	else
	{
		return ScriptVariant_t(); // default ctor is NULL
	}
}

ScriptVariant_t CScriptConvarAccessor::GetStr( const char *cvar )
{
	ConVarRef cref( cvar );
	if ( cref.IsValid() )
	{
		return cref.GetString();
	}
	else
	{
		return ScriptVariant_t(); // default ctor is NULL
	}
}

const char *CScriptConvarAccessor::GetClientConvarValue( const char *cvar, int entindex )
{
	return engine->GetClientConVarValue( entindex, cvar );
}

void CScriptConvarAccessor::SetValue( const char *cvar, ScriptVariant_t value )
{
	ConVarRef cref( cvar );
	if ( cref.IsValid() )
	{
		switch( value.GetType() )
		{
		case FIELD_BOOLEAN:
			cref.SetValue( (bool)value );
			break;
		case FIELD_INTEGER:
			cref.SetValue( (int)value );
			break;
		case FIELD_FLOAT:
			cref.SetValue( (float)value );
			break;
		case FIELD_CSTRING:
			cref.SetValue( (const char *)value );
			break;
		default:
			Warning( "%s.SetValue() unsupported value type %s\n", cvar, ScriptFieldTypeName( value.GetType() ) );
		}
	}
}

BEGIN_SCRIPTDESC_ROOT_NAMED( CScriptConvarAccessor, "Convars", SCRIPT_SINGLETON "Access to convar functions" )
DEFINE_SCRIPTFUNC( GetFloat, "GetFloat(name) : returns the convar as a float. May return null if no such convar." )
DEFINE_SCRIPTFUNC( GetStr, "GetFloat(name) : returns the convar as a string. May return null if no such convar." )
DEFINE_SCRIPTFUNC( GetClientConvarValue, "GetClientConvarValue(name) : returns the convar value for the entindex as a string." )
DEFINE_SCRIPTFUNC( SetValue, "SetValue(name, value) : sets the value of the convar. Supported types are bool, int, float, string." )
END_SCRIPTDESC()

//-----------------------------------------------------------------------------
// Exposes entity outputs to script: the actions connected to a named output can be read, added and removed.
//-----------------------------------------------------------------------------
class CScriptEntityOutputs
{
public:
	int GetNumElements( HSCRIPT hEntity, const char *pszOutput )
	{
		CBaseEntityOutput *pOutput = FindOutput( hEntity, pszOutput );
		return pOutput ? pOutput->NumberOfElements() : -1;
	}

	void GetOutputTable( HSCRIPT hEntity, const char *pszOutput, HSCRIPT hTable, int nElement )
	{
		CBaseEntityOutput *pOutput = FindOutput( hEntity, pszOutput );
		if ( !pOutput || nElement < 0 )
			return;

		CEventAction *pAction = pOutput->GetFirstAction();
		for ( ; pAction && nElement > 0; --nElement )
		{
			pAction = pAction->m_pNext;
		}
		if ( !pAction )
			return;

		g_pScriptVM->SetValue( hTable, "target", STRING( pAction->m_iTarget ) );
		g_pScriptVM->SetValue( hTable, "input", STRING( pAction->m_iTargetInput ) );
		g_pScriptVM->SetValue( hTable, "parameter", STRING( pAction->m_iParameter ) );
		g_pScriptVM->SetValue( hTable, "delay", pAction->m_flDelay );
		g_pScriptVM->SetValue( hTable, "times_to_fire", pAction->m_nTimesToFire );
	}

	bool HasOutput( HSCRIPT hEntity, const char *pszOutput )
	{
		return FindOutput( hEntity, pszOutput ) != NULL;
	}

	bool HasAction( HSCRIPT hEntity, const char *pszOutput )
	{
		CBaseEntityOutput *pOutput = FindOutput( hEntity, pszOutput );
		return pOutput && pOutput->GetFirstAction();
	}

	void AddOutput( HSCRIPT hEntity, const char *pszOutput, const char *pszTarget, const char *pszInput,
		const char *pszParameter, float flDelay, int nTimesToFire )
	{
		CBaseEntityOutput *pOutput = FindOutput( hEntity, pszOutput );
		if ( !pOutput )
			return;

		CEventAction *pAction = new CEventAction( NULL );
		pAction->m_iTarget = AllocPooledString( pszTarget );
		pAction->m_iTargetInput = AllocPooledString( pszInput );
		pAction->m_iParameter = AllocPooledString( pszParameter );
		pAction->m_flDelay = flDelay;
		pAction->m_nTimesToFire = nTimesToFire;
		pOutput->AddEventAction( pAction );
	}

	// An empty input or parameter matches any.
	void RemoveOutput( HSCRIPT hEntity, const char *pszOutput, const char *pszTarget, const char *pszInput,
		const char *pszParameter )
	{
		CBaseEntityOutput *pOutput = FindOutput( hEntity, pszOutput );
		if ( !pOutput )
			return;

		CEventAction *pAction = pOutput->GetFirstAction();
		while ( pAction )
		{
			CEventAction *pNext = pAction->m_pNext;
			if ( !V_stricmp( STRING( pAction->m_iTarget ), pszTarget ) &&
				 ( !*pszInput || !V_stricmp( STRING( pAction->m_iTargetInput ), pszInput ) ) &&
				 ( !*pszParameter || !V_strcmp( STRING( pAction->m_iParameter ), pszParameter ) ) )
			{
				pOutput->RemoveEventAction( pAction );
				delete pAction;
			}
			pAction = pNext;
		}
	}

private:
	static CBaseEntityOutput *FindOutput( HSCRIPT hEntity, const char *pszOutput )
	{
		CBaseEntity *pEntity = ToEnt( hEntity );
		return pEntity ? pEntity->FindNamedOutput( pszOutput ) : NULL;
	}
} g_ScriptEntityOutputs;

BEGIN_SCRIPTDESC_ROOT_NAMED( CScriptEntityOutputs, "CScriptEntityOutputs", SCRIPT_SINGLETON "Used to access entity output data" )
	DEFINE_SCRIPTFUNC( GetNumElements, "Arguments: ( entity, outputName ) - returns the number of array elements" )
	DEFINE_SCRIPTFUNC( GetOutputTable, "Arguments: ( entity, outputName, table, arrayElement ) - returns a table of output information" )
	DEFINE_SCRIPTFUNC( HasOutput, "Arguments: ( entity, outputName ) - returns true if the output exists" )
	DEFINE_SCRIPTFUNC( HasAction, "Arguments: ( entity, outputName ) - returns true if an action exists for the output" )
	DEFINE_SCRIPTFUNC( AddOutput, "Arguments: ( entity, outputName, targetName, inputName, parameter, delay, timesToFire ) - add a new output to the entity" )
	DEFINE_SCRIPTFUNC( RemoveOutput, "Arguments: ( entity, outputName, targetName, inputName, parameter ) - remove an output from the entity" )
END_SCRIPTDESC()

//-----------------------------------------------------------------------------
// Exposes the response criteria an entity presents to the response system.
//-----------------------------------------------------------------------------
class CScriptResponseCriteria
{
public:
	const char *GetValue( HSCRIPT hEntity, const char *pszCriterion )
	{
		static char s_szValue[256];
		AI_CriteriaSet set;
		int i = GatherCriteria( hEntity, set ) ? set.FindCriterionIndex( pszCriterion ) : -1;
		if ( !set.IsValidIndex( i ) )
			return "";
		V_strncpy( s_szValue, set.GetValue( i ), sizeof( s_szValue ) );
		return s_szValue;
	}

	void GetTable( HSCRIPT hEntity, HSCRIPT hTable )
	{
		AI_CriteriaSet set;
		if ( !GatherCriteria( hEntity, set ) )
			return;

		for ( int i = set.Head(); set.IsValidIndex( i ); i = set.Next( i ) )
		{
			g_pScriptVM->SetValue( hTable, set.GetName( i ), set.GetValue( i ) );
		}
	}

	bool HasCriterion( HSCRIPT hEntity, const char *pszCriterion )
	{
		AI_CriteriaSet set;
		return GatherCriteria( hEntity, set ) && set.IsValidIndex( set.FindCriterionIndex( pszCriterion ) );
	}

private:
	static bool GatherCriteria( HSCRIPT hEntity, AI_CriteriaSet &set )
	{
		CBaseEntity *pEntity = ToEnt( hEntity );
		if ( !pEntity )
			return false;
		pEntity->ModifyOrAppendCriteria( set );
		pEntity->ModifyOrAppendDerivedCriteria( set );
		return true;
	}
} g_ScriptResponseCriteria;

BEGIN_SCRIPTDESC_ROOT_NAMED( CScriptResponseCriteria, "CScriptResponseCriteria", SCRIPT_SINGLETON "Used to get response criteria" )
	DEFINE_SCRIPTFUNC( GetValue, "Arguments: ( entity, criteriaName ) - returns a string" )
	DEFINE_SCRIPTFUNC( GetTable, "Arguments: ( entity, table ) - returns a table of all criteria" )
	DEFINE_SCRIPTFUNC( HasCriterion, "Arguments: ( entity, criteriaName ) - returns true if the criterion exists" )
END_SCRIPTDESC()

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
class CScrollingScreenOverlay
{
public:
	CScrollingScreenOverlay( float x = 0.01, float y = 0.0, float duration = FLT_MAX, int iFirstLine = 1, int nLines = 50, int r = 255, int g = 255, int b = 255 );

	void SetXY( float x, float y );
	void SetTextDuration( float duration );
	void SetFirstLine( int iFirstLine );
	void SetNumLines( int nLines );

	void AddText( const char *pszText, int r, int g, int b );
	void AddText( const char *pszText );

	void Clear();

	void Draw();

private:
	struct TextLine_t
	{
		CUtlString m_text;
		float m_time;
		int m_r, m_g, m_b;
	};

	CUtlLinkedList< TextLine_t > m_Text;
	float m_x, m_y;
	float m_duration;
	int m_iFirstLine;
	int m_nLines;
	int m_r, m_g, m_b;
};

CScrollingScreenOverlay::CScrollingScreenOverlay( float x, float y, float duration, int iFirstLine, int nLines, int r, int g, int b ) :
	m_x( x ),
	m_y( y ),
	m_duration( duration ),
	m_iFirstLine( iFirstLine ),
	m_nLines( nLines ), 
	m_r( r ), 
	m_g( g ),
	m_b( b )
{
}

void CScrollingScreenOverlay::SetXY( float x, float y )
{
	m_x = x;
	m_y = y;
}

void CScrollingScreenOverlay::SetTextDuration( float duration )
{
	m_duration = duration;
}

void CScrollingScreenOverlay::SetFirstLine( int iFirstLine )
{
	m_iFirstLine = iFirstLine;
}

void CScrollingScreenOverlay::SetNumLines( int nLines )
{
	m_nLines = nLines;
}

void CScrollingScreenOverlay::AddText( const char *pszText, int r, int g, int b )
{
	while ( m_Text.Count() && m_Text.Count() >= m_nLines )
	{
		m_Text.Remove( m_Text.Head() );
	}
	int iNew = m_Text.AddToTail();
	m_Text[iNew].m_text = pszText;
	m_Text[iNew].m_time = gpGlobals->curtime;
	m_Text[iNew].m_r = r;
	m_Text[iNew].m_g = g;
	m_Text[iNew].m_b = b;
}

void CScrollingScreenOverlay::AddText( const char *pszText )
{
	AddText( pszText, m_r, m_g, m_b );
}

void CScrollingScreenOverlay::Clear()
{
	m_Text.RemoveAll();
}

void CScrollingScreenOverlay::Draw()
{
	if ( developer.GetBool() )
	{
		int line = m_iFirstLine;
		int i;
		int alpha;
		float age;

		while ( ( i = m_Text.Head() ) != m_Text.InvalidIndex() )
		{
			age = gpGlobals->curtime - m_Text[i].m_time;

			if ( age >= m_duration )
			{
				m_Text.Remove( m_Text.Head() );
			}
			else
			{
				break;
			}
		}

		CFmtStrN<1024> msg;
		float msgTime;
		for ( int i = m_Text.Head(); i != m_Text.InvalidIndex(); i = m_Text.Next( i ) )
		{
			msgTime = m_Text[i].m_time;
			age = gpGlobals->curtime - msgTime;
			if ( age <= m_duration - 1.0f )
			{
				alpha = 255;
			}
			else
			{
				alpha = 255 * ( m_duration - age );
			}
			
			msg.sprintf( "(%0.2f): %s", msgTime, m_Text[i].m_text.operator const char *() );
			NDebugOverlay::ScreenTextLine( m_x, m_y, line++, msg, m_Text[i].m_r, m_Text[i].m_g, m_Text[i].m_b, alpha, NDEBUG_PERSIST_TILL_NEXT_SERVER );
		}
	}
}


CScrollingScreenOverlay g_ScriptErrorScreenOverlay( 0.01, 0.0, 20.0f, 14, 30, 255, 0, 0 );

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
bool VScriptServerScriptErrorFunc( ScriptErrorLevel_t /*eLevel*/, const char *pszText )
{
	if ( script_break_in_native_debugger_on_error.GetBool() )
	{
		DebuggerBreakIfDebugging();
		script_break_in_native_debugger_on_error.SetValue( "0" );
	}
	if ( developer.GetBool() )
	{
		char szTemp[1024];
		V_strncpy( szTemp, pszText, ARRAYSIZE(szTemp) );

		char *pszCurrent = szTemp;
		char *pszNewline = pszCurrent;

		while ( *pszCurrent )
		{
			while ( *pszNewline )
			{
				if ( *pszNewline == '\n' )
				{
					*pszNewline++ = 0;
					break;
				}
				pszNewline++;
			}
			g_ScriptErrorScreenOverlay.AddText( pszCurrent );
			pszCurrent = pszNewline;
		}
	}
	return true;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
class CScriptEntityIterator
{
public:
	HSCRIPT First() { return Next(NULL); }

	HSCRIPT Next( HSCRIPT hStartEntity )
	{
		return ToHScript( gEntList.NextEnt( ToEnt( hStartEntity ) ) );
	}

	HSCRIPT FindByClassname( HSCRIPT hStartEntity, const char *szName )
	{
		return ToHScript( gEntList.FindEntityByClassname( ToEnt( hStartEntity ), szName ) );
	}

	HSCRIPT FindByName( HSCRIPT hStartEntity, const char *szName )
	{
		return ToHScript( gEntList.FindEntityByName( ToEnt( hStartEntity ), szName ) );
	}

	HSCRIPT FindInSphere( HSCRIPT hStartEntity, const Vector &vecCenter, float flRadius )
	{
		return ToHScript( gEntList.FindEntityInSphere( ToEnt( hStartEntity ), vecCenter, flRadius ) );
	}

	HSCRIPT FindByTarget( HSCRIPT hStartEntity, const char *szName )
	{
		return ToHScript( gEntList.FindEntityByTarget( ToEnt( hStartEntity ), szName ) );
	}

	HSCRIPT FindByModel( HSCRIPT hStartEntity, const char *szModelName )
	{
		return ToHScript( gEntList.FindEntityByModel( ToEnt( hStartEntity ), szModelName ) );
	}

	HSCRIPT FindByNameNearest( const char *szName, const Vector &vecSrc, float flRadius )
	{
		return ToHScript( gEntList.FindEntityByNameNearest( szName, vecSrc, flRadius ) );
	}

	HSCRIPT FindByNameWithin( HSCRIPT hStartEntity, const char *szName, const Vector &vecSrc, float flRadius )
	{
		return ToHScript( gEntList.FindEntityByNameWithin( ToEnt( hStartEntity ), szName, vecSrc, flRadius ) );
	}

	HSCRIPT FindByClassnameNearest( const char *szName, const Vector &vecSrc, float flRadius )
	{
		return ToHScript( gEntList.FindEntityByClassnameNearest( szName, vecSrc, flRadius ) );
	}

	HSCRIPT FindByClassnameWithin( HSCRIPT hStartEntity , const char *szName, const Vector &vecSrc, float flRadius )
	{
		return ToHScript( gEntList.FindEntityByClassnameWithin( ToEnt( hStartEntity ), szName, vecSrc, flRadius ) );
	}

private:
} g_ScriptEntityIterator;

BEGIN_SCRIPTDESC_ROOT_NAMED( CScriptEntityIterator, "CEntities", SCRIPT_SINGLETON "The global list of entities" )
	DEFINE_SCRIPTFUNC( First, "Begin an iteration over the list of entities" )
	DEFINE_SCRIPTFUNC( Next, "Continue an iteration over the list of entities, providing reference to a previously found entity" )
	DEFINE_SCRIPTFUNC( FindByClassname, "Find entities by class name. Pass 'null' to start an iteration, or reference to a previously found entity to continue a search"  )
	DEFINE_SCRIPTFUNC( FindByName, "Find entities by name. Pass 'null' to start an iteration, or reference to a previously found entity to continue a search"  )
	DEFINE_SCRIPTFUNC( FindInSphere, "Find entities within a radius. Pass 'null' to start an iteration, or reference to a previously found entity to continue a search"  )
	DEFINE_SCRIPTFUNC( FindByTarget, "Find entities by targetname. Pass 'null' to start an iteration, or reference to a previously found entity to continue a search"  )
	DEFINE_SCRIPTFUNC( FindByModel, "Find entities by model name. Pass 'null' to start an iteration, or reference to a previously found entity to continue a search"  )
	DEFINE_SCRIPTFUNC( FindByNameNearest, "Find entities by name nearest to a point."  )
	DEFINE_SCRIPTFUNC( FindByNameWithin, "Find entities by name within a radius. Pass 'null' to start an iteration, or reference to a previously found entity to continue a search"  )
	DEFINE_SCRIPTFUNC( FindByClassnameNearest, "Find entities by class name nearest to a point."  )
	DEFINE_SCRIPTFUNC( FindByClassnameWithin, "Find entities by class name within a radius. Pass 'null' to start an iteration, or reference to a previously found entity to continue a search"  )
END_SCRIPTDESC()

class CVScriptGameEventListener : public CGameEventListener
{
public:
	virtual void FireGameEvent( IGameEvent *event );
	
	void RunGameEventCallbacks( const char* szName, HSCRIPT params );

	void Init();
	void CollectGameEventCallbacksInScope( HSCRIPT scope );

private:

	HSCRIPT m_RunGameEventCallbacksFunc;
	HSCRIPT m_CollectGameEventCallbacksFunc;
};

CVScriptGameEventListener g_VScriptGameEventListener;

void CVScriptGameEventListener::Init()
{
	m_RunGameEventCallbacksFunc = INVALID_HSCRIPT;
	m_CollectGameEventCallbacksFunc = INVALID_HSCRIPT;
}
void CVScriptGameEventListener::FireGameEvent( IGameEvent *event )
{
	// Pass all keyvales as a table of parameters
	HSCRIPT paramsTable = ScriptTableFromKeyValues( g_pScriptVM, event->GetDataKeys() );
	RunGameEventCallbacks( event->GetName(), paramsTable );
}

// Calls a squirrel func (see vscript_server.nut) to call each
// registered script function associated with this game event.
void CVScriptGameEventListener::RunGameEventCallbacks( const char* szName, HSCRIPT params )
{
	Assert( szName );
	if ( !szName )
		return;

	if ( m_RunGameEventCallbacksFunc == INVALID_HSCRIPT )
		m_RunGameEventCallbacksFunc = g_pScriptVM->LookupFunction( "__RunGameEventCallbacks" );

	if ( m_RunGameEventCallbacksFunc )
	{
		g_pScriptVM->Call( m_RunGameEventCallbacksFunc, NULL, true, NULL, szName, params );
	}
}

void CVScriptGameEventListener::CollectGameEventCallbacksInScope( HSCRIPT scope )
{
	if ( m_CollectGameEventCallbacksFunc == INVALID_HSCRIPT )
		m_CollectGameEventCallbacksFunc = g_pScriptVM->LookupFunction( "__CollectGameEventCallbacks" );

	if ( m_CollectGameEventCallbacksFunc )
	{
		g_pScriptVM->Call( m_CollectGameEventCallbacksFunc, NULL, true, NULL, scope );
	}
}

void RegisterScriptGameEventListener( const char* pszEventName )
{
	g_VScriptGameEventListener.ListenForGameEvent( pszEventName );
}

void CollectGameEventCallbacksInScope( HSCRIPT scope )
{
	g_VScriptGameEventListener.CollectGameEventCallbacksInScope( scope );
}

void ClearScriptGameEventListeners( void )
{
	g_VScriptGameEventListener.StopListeningForAllEvents();
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
static float Time()
{
	return gpGlobals->curtime;
}

static void SendToConsole( const char *pszCommand )
{
	CBasePlayer *pPlayer = UTIL_GetLocalPlayerOrListenServerHost();
	if ( !pPlayer )
	{
		DevMsg ("Cannot execute \"%s\", no player\n", pszCommand );
		return;
	}

	engine->ClientCommand( pPlayer->edict(), "%s", pszCommand );
}

static void SendToServerConsole( const char *pszCommand )
{
	engine->ServerCommand( UTIL_VarArgs( "%s\n", pszCommand ) );
}

static const char *DoUniqueString( const char *pszBase )
{
	static char szBuf[512];
	g_pScriptVM->GenerateUniqueKey( pszBase, szBuf, ARRAYSIZE(szBuf) );
	return szBuf;
}

static void DoEntFire( const char *pszTarget, const char *pszAction, const char *pszValue, float delay, HSCRIPT hActivator, HSCRIPT hCaller )
{
	const char *target = "", *action = "Use";
	variant_t value;

	target = STRING( AllocPooledString( pszTarget ) );

	// Don't allow them to run anything on a point_servercommand unless they're the host player. Otherwise they can ent_fire
	// and run any command on the server. Admittedly, they can only do the ent_fire if sv_cheats is on, but 
	// people complained about users resetting the rcon password if the server briefly turned on cheats like this:
	//    give point_servercommand
	//    ent_fire point_servercommand command "rcon_password mynewpassword"
	if ( gpGlobals->maxClients > 1 && V_stricmp( target, "point_servercommand" ) == 0 )
	{
		return;
	}

	if ( *pszAction )
	{
		action = STRING( AllocPooledString( pszAction ) );
	}
	if ( *pszValue )
	{
		value.SetString( AllocPooledString( pszValue ) );
	}
	if ( delay < 0 )
	{
		delay = 0;
	}

	g_EventQueue.AddEvent( target, action, value, delay, ToEnt(hActivator), ToEnt(hCaller) );
}

// filled in by RunScript, below - hack for now to avoid having to add a &bool passthrough all the way in/out of the ScriptVM
static bool g_ScriptLastCompileScriptMissing = false;

bool DoIncludeScript( const char *pszScript, HSCRIPT hScope )
{
	if ( !VScriptServerRunScript( pszScript, hScope, true ) )
	{
		if (!g_ScriptLastCompileScriptMissing)   // only raise exception if we found a script and failed to compile, not if just a missing/empty file
			g_pScriptVM->RaiseException( CFmtStr( "Failed to include script \"%s\"", ( pszScript ) ? pszScript : "unknown" ) );
		else
			DevMsg( "IncludeScript Warning - Script %s either missing or empty\n", ( pszScript ) ? pszScript : "unknown" );
		return false;
	}
	return true;
}

// Some game events pass entity's by their entindex. This lets scripts translate that
// into a handle to the entity's script instance.
HSCRIPT EntIndexToHScript( int entityIndex )
{
	return ToHScript( UTIL_EntityByIndex( entityIndex ) );
}

HSCRIPT PlayerInstanceFromIndex( int idx )
{
	return ToHScript( UTIL_PlayerByIndex( idx ) );
}

// Fires a game event from a script file to any listening script hooks.
// NOTE: this only goes from script, to script. No C code game event listeners
// will be notified.
bool ScriptFireGameEvent( const char* szName, HSCRIPT params )
{
	if ( !szName )
		return false;

	g_VScriptGameEventListener.RunGameEventCallbacks( szName, params );
	return true;
}

const Vector &RotatePosition( const Vector rotateOrigin, const QAngle rotateAngles, const Vector position )
{
	VMatrix rotationMatrix;
	static Vector vecRotated;
	rotationMatrix.SetupMatrixOrgAngles( rotateOrigin, rotateAngles );
	vecRotated = rotationMatrix.ApplyRotation( position );
	return vecRotated;
}

QAngle RotateOrientation( QAngle posAngles, QAngle entAngles )
{
	matrix3x4_t posMat;
	AngleMatrix( posAngles, posMat );

	matrix3x4_t entMat;
	AngleMatrix( entAngles, entMat );

	matrix3x4_t outMat;
	ConcatTransforms( posMat, entMat, outMat );
	
	QAngle outAngles;
	MatrixAngles( outMat, outAngles );
	return outAngles;
}

//-----------------------------------------------------------------------------
static void ParseTable( CBaseEntity *pEntity, HSCRIPT spawn_table, const char *pKeyNameOverride = NULL )
{
	ScriptVariant_t vKey, vValue;
	int nIter = 0;
	int num_entries = g_pScriptVM->GetNumTableEntries( spawn_table );

	for( int i = 0; i < num_entries; i++ )
	{
		nIter = g_pScriptVM->GetKeyValue( spawn_table, nIter, &vKey, &vValue);
		const char *pKeyName = pKeyNameOverride ? pKeyNameOverride : (const char *)vKey;

		switch ( vValue.GetType() )
		{
		case FIELD_VECTOR:
			pEntity->KeyValueFromVector( pKeyName, vValue );
			break;
		case FIELD_INTEGER:
			pEntity->KeyValueFromInt( pKeyName, (int)vValue );
			break;
		case FIELD_FLOAT:
			pEntity->KeyValueFromInt( pKeyName, vValue );
			break;
		case FIELD_CSTRING:
			pEntity->KeyValueFromString( pKeyName, vValue );
			break;
		case FIELD_BOOLEAN:
			pEntity->KeyValueFromInt( pKeyName, (vValue ? 1 : 0) );
			break;
		case FIELD_HSCRIPT:				
			ParseTable( pEntity, vValue, vKey );
			break;
		default:
			Warning( "Unsupported KeyValue type for key %s (type %s)\n", (const char *)vKey, VariantFieldTypeName( vValue.GetType() ) );
			break;
		}

		g_pScriptVM->ReleaseValue( vKey );	
		g_pScriptVM->ReleaseValue( vValue );
	}
}

//// @todo: rewrite there 4 to not need classname everywhere since it is always in the spawntable!
//-----------------------------------------------------------------------------
static CBaseEntity *VScript_ParseEntity( const char *pszClassname, HSCRIPT hSpawnTable )
{
	CBaseEntity *pEntity = CreateEntityByName( pszClassname );
	if ( !pEntity )
	{
		Warning( "Cannot spawn entity %s\n", pszClassname );
		return NULL;
	}

	ParseTable( pEntity, hSpawnTable );
	return pEntity;
}

//-----------------------------------------------------------------------------
CBaseEntity *ScriptCreateEntityFromTable( const char *pszClassname, HSCRIPT hSpawnTable )
{
	CBaseEntity *pEntity = VScript_ParseEntity( pszClassname, hSpawnTable );

	TheDirector->GetChallengeMode()->RecordScriptSpawnedEntity( pEntity );

	return pEntity;
}

//-----------------------------------------------------------------------------
static HSCRIPT Script_SpawnEntityFromTable( const char *pszName, HSCRIPT spawn_table )
{
	CBaseEntity *pEntity = ScriptCreateEntityFromTable( pszName, spawn_table );
	if ( !pEntity )
		return 0;

	pEntity->Precache();
	DispatchSpawn( pEntity );
	pEntity->Activate();

	return ToHScript( pEntity );
}

//-----------------------------------------------------------------------------
static bool Script_SpawnEntityGroupFromTable( HSCRIPT groupSpawnTables )
{
	int nIter = 0;
	ScriptVariant_t vKey, vValue, vClassname, vSpawnTable;
	int nEntities = g_pScriptVM->GetNumTableEntries( groupSpawnTables );

	HierarchicalSpawn_t *pSpawnList = (HierarchicalSpawn_t*)stackalloc( nEntities * sizeof(HierarchicalSpawn_t) );

	int numEnts = 0;
	for ( int i = 0; i < nEntities; ++i )
	{
		nIter = g_pScriptVM->GetKeyValue( groupSpawnTables, nIter, &vKey, &vValue );

		Assert( vValue.GetType() == FIELD_HSCRIPT );
		g_pScriptVM->GetKeyValue( vValue, 0, &vClassname, &vSpawnTable );

		// Create the entity from the spawn table
		CBaseEntity *pEntity = ScriptCreateEntityFromTable( vClassname, vSpawnTable );
		if ( pEntity == NULL )
		{
			Msg( "Failed to spawn group entity %s\n", (const char *)vClassname );
			continue;
		}

		pSpawnList[numEnts].m_pEntity = pEntity;
		pSpawnList[numEnts].m_nDepth = 0;
		pSpawnList[numEnts].m_pDeferredParent = NULL;
		++numEnts;

 		g_pScriptVM->ReleaseValue( vKey );	
 		g_pScriptVM->ReleaseValue( vValue );
 		g_pScriptVM->ReleaseValue( vClassname );	
 		g_pScriptVM->ReleaseValue( vSpawnTable );
	}

	SpawnHierarchicalList( numEnts, pSpawnList, true );

	return true;
}

//-----------------------------------------------------------------------------
static void Script_EmitSoundOn( const char *pszSoundName, HSCRIPT hEnt )
{
	CBaseEntity *pEnt = ToEnt( hEnt );
	if ( pEnt )
	{
		pEnt->EmitSound( pszSoundName );
	}
}


//-----------------------------------------------------------------------------
static void Script_StopSoundOn( const char *pszSoundName, HSCRIPT hEnt )
{
	CBaseEntity *pEnt = ToEnt( hEnt );
	if ( pEnt )
	{
		pEnt->StopSound( pszSoundName );
	}
}


//-----------------------------------------------------------------------------
static void Script_EmitSoundOnClient( const char *pszSoundName, HSCRIPT hEnt )
{
	CBaseEntity *pEnt = ToEnt( hEnt );
	if ( pEnt && pEnt->IsPlayer() )
	{
		CSingleUserRecipientFilter filter( ToBasePlayer( pEnt ) );
		pEnt->EmitSound( filter, pEnt->entindex(), pszSoundName );
	}
}


//-----------------------------------------------------------------------------
static float Script_GetCurrentFlowDistanceForPlayer( HSCRIPT hEnt )
{
	float flFlowDistance = 0.0f;
	CTerrorPlayer *pPlayer = ToTerrorPlayer( ToEnt( hEnt ) );
	if ( pPlayer )
	{
		flFlowDistance = pPlayer->GetFlowDistance();
	}

	return flFlowDistance;
}


//-----------------------------------------------------------------------------
static float Script_GetCurrentFlowPercentForPlayer( HSCRIPT hEnt )
{
	float flFlowPercent = 0.0f;
	CTerrorPlayer *pPlayer = ToTerrorPlayer( ToEnt( hEnt ) );
	if ( pPlayer )
	{
		flFlowPercent = TheTerrorNavMesh()->GetMaxFlowDistance() > 0 ? 100.0f * pPlayer->GetFlowDistance() / TheTerrorNavMesh()->GetMaxFlowDistance() : 0.0f;
	}

	return flFlowPercent;
}


//-----------------------------------------------------------------------------
static float Script_GetFlowDistanceForPosition( Vector vPosition )
{
	float flFlowDistance = 0.0f;

	TerrorNavArea *pArea = (TerrorNavArea*)TheTerrorNavMesh()->GetNearestNavArea( vPosition );
	if ( pArea )
	{
		flFlowDistance = pArea->GetFlowDistance( TerrorNavArea::INCREASING_AWAY_FROM_START );
	}

	return flFlowDistance;
}


//-----------------------------------------------------------------------------
static float Script_GetFlowPercentForPosition( Vector vPosition, bool bWhich )
{
	float flFlowPercent = 0.0f;

	TerrorNavArea *pArea = (TerrorNavArea*)TheTerrorNavMesh()->GetNearestNavArea( vPosition );
	if ( pArea )
	{
		if ( bWhich )
		{
			flFlowPercent = TheTerrorNavMesh()->GetMaxFlowDistance() > 0 ? 100.0f * pArea->GetFlowDistance( TerrorNavArea::INCREASING_AWAY_FROM_START ) / TheTerrorNavMesh()->GetMaxFlowDistance() : 0.0f;
		}
		else
		{
			flFlowPercent = TheTerrorNavMesh()->GetMaxFlowDistance() > 0 ? 100.0f * pArea->GetFlowDistance( TerrorNavArea::INCREASING_TOWARD_GOAL ) / TheTerrorNavMesh()->GetMaxFlowDistance() : 0.0f;
		}
	}

	return flFlowPercent;
}


//-----------------------------------------------------------------------------
static float Script_GetMaxFlowDistance()
{
	return TheTerrorNavMesh()->GetMaxFlowDistance();
}


//-----------------------------------------------------------------------------
static float Script_GetAverageSurvivorFlowDistance()
{
	AverageFlowDistance averageSurvivorFlow( TEAM_SURVIVOR, AverageFlowDistance::IGNORE_INCAPACITATED );
	ForEachSurvivor( averageSurvivorFlow );

	return averageSurvivorFlow.m_flow;
}


//-----------------------------------------------------------------------------
static bool Script_PrecacheItemFromTable( HSCRIPT hSpawnTable )
{
	ScriptVariant_t vClassname;
	if ( !g_pScriptVM->GetValue( hSpawnTable, "classname", &vClassname ) )
	{
		DevWarning( "Hey - your spawntable doesn't have a classname");
		return false;
	}
		//	CBaseEntity *pEntity = VScript_ParseEntity( pszClassname, spawn_table );
	CBaseEntity *pEntity = VScript_ParseEntity( vClassname, hSpawnTable );
	if ( pEntity )
	{
		DispatchSpawn( pEntity, false );
		UTIL_Remove( pEntity );
		return true;
	}
	return false;
}

#ifdef TERROR
static void Script_HUDManageTimers( int iTimerId, int iOp, float fNewBase = 0.0f )
{
	TheDirector->GetChallengeMode()->GetScriptHud().HUDManageTimers( iTimerId, iOp, fNewBase );
}

static float Script_HUDReadTimer( int iTimerId )
{
	return TheDirector->GetChallengeMode()->GetScriptHud().HUDReadTimer( iTimerId );
}

static void Script_HUDSetLayout( HSCRIPT hHUDTable )
{
	TheDirector->GetChallengeMode()->GetScriptHud().HUDSetLayout( hHUDTable );
}

static void Script_HUDRefresh( void )
{
	TheDirector->GetChallengeMode()->GetScriptHud().HUDRefresh();
}

static void Script_HUDPlace( int iSlot, float fX, float fY, float fW, float fH )
{
	TheDirector->GetChallengeMode()->GetScriptHud().HUDSetPosition( iSlot, fX, fY, fW, fH );
}

static void Script_GetInvTable( HSCRIPT hEnt, HSCRIPT hTab )
{
	CBaseEntity *pEnt = ToEnt( hEnt );
	CTerrorPlayer *pPlayer = dynamic_cast< CTerrorPlayer* >( pEnt );
	char slotstr[64];
	ScriptVariant_t vEnt;

	for ( int i=WEAPON_NONE+1; i<WEAPON_MAX; ++i )
	{
		CTerrorWeapon *weapon = pPlayer->GetTerrorWeapon( (CSWeaponID)i );
		if ( !weapon )
			continue;

		// DevMsg( "slot %d weapon %s\n", weapon->GetSlot(), weapon->GetDebugName() );
		V_snprintf( slotstr, sizeof(slotstr), "slot%d", weapon->GetSlot() );
		vEnt = ToHScript( weapon );
		g_pScriptVM->SetValue( hTab, slotstr, vEnt );

		if ( weapon->GetSlot() == WEAPON_SLOT_FIRSTAID )
		{
			CBaseBackpackItem *pBackpackItem = dynamic_cast< CBaseBackpackItem * >( weapon );
			if ( pBackpackItem && pBackpackItem->IsPerformingAction() )
			{
				DevMsg("   is performing action!\n");
				continue;
			}
		}
	}

	CBaseEntity *pHeld = pPlayer->GetHeldEntity();
	if ( pHeld )
	{
		DevMsg( "Holding %s\n", pHeld->GetDebugName() );
		vEnt = ToHScript( pHeld );
		g_pScriptVM->SetValue( hTab, "Held", vEnt );
	}
}

static void Script_SaveTable( const char *pName, HSCRIPT hTable )
{
	TheDirector->GetChallengeMode()->SaveScriptTable( pName, hTable );
}

static void Script_RestoreTable( const char *pName, HSCRIPT hTable )
{
	TheDirector->GetChallengeMode()->RestoreScriptTable( pName, hTable );
}

static void Script_ClearSavedTables( void )
{
	TheDirector->GetChallengeMode()->ClearSavedScriptTables();
}
#endif

static float Script_GetFriction( HSCRIPT hEnt )
{
	CBaseEntity *pEnt = ToEnt( hEnt );
	return pEnt->GetFriction();
}

static void Script_PickupObject( HSCRIPT hPlayer, HSCRIPT hEnt)
{
	CBaseEntity *pEnt  = ToEnt( hEnt );
	CBaseEntity *pBaseP = ToEnt( hPlayer );
	CTerrorPlayer *pPlayer = dynamic_cast< CTerrorPlayer* >(pBaseP);
	if (pPlayer)
		pPlayer->PickupObject( pEnt, false );
}

static void Script_DropSpit( Vector vOrigin )
{
	CSpitterProjectile::Create( vOrigin, QAngle( -90.0f, 0.0f, 0.0f ), Vector( 0.0f, 0.0f, -5.0f ), AngularImpulse( RandomFloat( -10, 10 ), RandomFloat( -10, 10 ), 0.0f ), NULL );	
}

static void Script_DropFire( Vector vOrigin )
{
	CMolotovProjectile::Create( vOrigin, QAngle( -90.0f, 0.0f, 0.0f ), Vector( 0.0f, 0.0f, -5.0f ), AngularImpulse( RandomFloat( -10, 10 ), RandomFloat( -10, 10 ), 0.0f ), NULL );	
}

static void Script_OverlayCircle( Vector vCenter, Vector vCol, float flAlpha, float flRad, bool bZTest, float flDur )
{
	NDebugOverlay::Circle( vCenter, Vector( 1, 0, 0 ), Vector( 0, -1, 0 ), flRad, vCol.x, vCol.y, vCol.z, flAlpha, bZTest, flDur);
}

static void Script_OverlayLine_vCol( Vector vStart, Vector vEnd, Vector vCol, bool bZTest, float flDur )
{
	NDebugOverlay::Line( vStart, vEnd, vCol.x, vCol.y, vCol.z, bZTest, flDur );
}

static void Script_OverlayBoxDirection( Vector vCenter, Vector vMin, Vector vMax, Vector vForward, Vector vCol, float flAlpha, float flDur )
{
	NDebugOverlay::BoxDirection( vCenter, vMin, vMax, vForward, vCol.x, vCol.y, vCol.z, flAlpha, flDur);
}

static void Script_OverlayClear( void )
{
	if (debugoverlay)
		debugoverlay->ClearAllOverlays();
	else
		DevMsg("No debugoverlay to clear with\n");
}

static void Script_GetInfectedStats( HSCRIPT hTable )
{
	LivePlayerCounter specialsAlive( TEAM_ZOMBIE );
	ForEachPlayer( specialsAlive );

	g_pScriptVM->SetValue( hTable, "Witches", TheDirector->GetWitchCount() );
	g_pScriptVM->SetValue( hTable, "Tanks", TheDirector->GetTankCount() );
	g_pScriptVM->SetValue( hTable, "Specials", specialsAlive.GetCount() );
	g_pScriptVM->SetValue( hTable, "Commons", TheDirector->GetTacticalServices()->GetCommonInfectedCount() );
	g_pScriptVM->SetValue( hTable, "SpecialsSpawned", TheZombieManager->GetTotalSpecialsSpawnedCount() );

	g_pScriptVM->SetValue( hTable, "PanicWaveSpecials", TheZombieManager->GetTotalSpecialsSpawnedThisWave() );
// 	for ( int i = 0; i < NUM_SPECIAL_ZOMBIES; i++ )
// 	{
// 		char cFieldName[] = "PanicWaveTypeX";
// 		cFieldName[V_strlen(cFieldName)-1] = '0' + i;
// 		g_pScriptVM->SetValue( hTable, "PanicWaveSpecials", TheZombieManager->GetSpecialsSpawnedThisWave( i ) );
// 	}
	// add intensity, counts, clocks? how far do we go?
}

static const Vector& Script_GetPhysVelocity( HSCRIPT hEnt )
{
	CBaseEntity *pEnt = ToEnt(hEnt);
	if ( pEnt->GetMoveType() == MOVETYPE_VPHYSICS )
	{
		static Vector vVel;
		pEnt->VPhysicsGetObject()->GetVelocity( &vVel, NULL);
		return vVel;
	}
	else
		return pEnt->GetAbsVelocity();
}

static const Vector& Script_GetPhysAngularVelocity( HSCRIPT hEnt )
{
	CBaseEntity *pEnt = ToEnt(hEnt);
	static Vector vAng = Vector(0,0,0);
	if ( pEnt->GetMoveType() == MOVETYPE_VPHYSICS )
	{
		pEnt->VPhysicsGetObject()->GetVelocity( NULL, &vAng);
	}
	else
	{
		QAngle qAng = pEnt->GetLocalAngularVelocity();
		vAng.x = qAng.x; vAng.y = qAng.y; vAng.z = qAng.z;
	}
	return vAng;
}

// the prototype in client.h is actually wrong
extern void Host_Say( edict_t *pEdict, const CCommand &args, bool teamonly );

static void Script_Say( HSCRIPT srcEnt, const char *pszStr, bool bTeamOnly = false )
{
	CCommand tmpArg;
	CBaseEntity *pEntity = ToEnt( srcEnt );

	// char tmp[1024];
	// V_snprintf(tmp,sizeof(tmp),"say%s %s",bT)
	
	tmpArg.Tokenize(pszStr);
	if ( pEntity )
	{
		//if (( pPlayer->LastTimePlayerTalked() + TALK_INTERVAL ) < gpGlobals->curtime) 
		Host_Say( pEntity->edict(), tmpArg, bTeamOnly);
		// pPlayer->NotePlayerTalked();
	}
	else
	{
		Host_Say( NULL, tmpArg, 0 );
	}
}

static ConVarRef ref_script_think_interval("sv_script_think_interval", "0.1");
static void Script_AddThinkToEnt( HSCRIPT srcEnt, const char *pszThinkFunc )
{
	CBaseEntity *pEntity = ToEnt( srcEnt );
	// this is horrifying
	if (pszThinkFunc)
	{
		pEntity->m_iszScriptThinkFunction = AllocPooledString( pszThinkFunc );
		pEntity->SetContextThink(&CBaseEntity::ScriptThink, gpGlobals->curtime + ref_script_think_interval.GetFloat(), "ScriptThink" );
	}
	else 
		pEntity->SetContextThink(NULL, 0, "ScriptThink" );  		//pEntity->m_iszScriptThinkFunction = NULL_STRING;
}

static void Script_StartAssault( void )
{
	TheNextBots().StartAssault();
}

static const char *Script_GetCharacterDisplayName( HSCRIPT hEnt )
{
	CTerrorPlayer *pPlayer = ToTerrorPlayer( ToEnt (hEnt) );
	return pPlayer && pPlayer->GetTeamNumber() == TEAM_SURVIVOR ? SurvivorCharacterDisplayName( pPlayer->GetCharacter() ) : "";
}

static HSCRIPT Script_GetPlayerFromUserID( int userID )
{
	CBasePlayer *pPlayer = UTIL_PlayerByUserId( userID );     // returns NULL if nonexistant
	// DevMsg("p.s. id %d player %x is %s\n", userID, pPlayer, engine->IsUserIDInUse( userID ) ? "InUse" : "NotInUse" );
	return pPlayer ? ToHScript( pPlayer ) : 0;
}

static HSCRIPT Script_GetPlayerFromCharacter( int survivor_type )
{
	CTerrorPlayer *pPlayer = CTerrorPlayer::GetPlayerByCharacter( SurvivorCharacterType( survivor_type ) );
	return pPlayer ? ToHScript( pPlayer ) : 0;
}

static bool Script_IsPlayerABot( HSCRIPT hEnt )
{
	CTerrorPlayer *pPlayer = ToTerrorPlayer( ToEnt( hEnt ) );
	return pPlayer ? pPlayer->IsBot() : false;
}

// Users have requested the ability to write to subdirectories of /ems/, so some extra
// validation will be needed to prevent writing to any locations outside the ems directory
template <size_t maxLenInChars> 
static bool CreateAndValidateFileLocation( char (&pDest)[maxLenInChars], const char *pFileName )
{
	// establish the ems directory
	char szFullEMSPath[MAX_PATH];
	g_pFullFileSystem->CreateDirHierarchy( "ems" );
	V_MakeAbsolutePath( szFullEMSPath, sizeof( szFullEMSPath ), "ems" );

	// Get the filepath, clean it up, and make it a subdir of /ems/
	char szPath[MAX_PATH];
	char szFullFilePath[MAX_PATH];
	char szFixedPathName[MAX_PATH];
	V_FixupPathName( szFixedPathName, sizeof( szFixedPathName ), pFileName );
	V_snprintf( szPath, sizeof( szPath ), "ems%c%s", CORRECT_PATH_SEPARATOR, szFixedPathName );
	V_MakeAbsolutePath( szFullFilePath, sizeof( szFullFilePath ), szPath );

	// Get the relative path, if possible
	char szRelativePath[MAX_PATH];
	bool bSuccess = V_MakeRelativePath( szFullFilePath, szFullEMSPath, szRelativePath, sizeof( szRelativePath ) );

	// Don't allow users to move outside the ems folder
	if ( !bSuccess || V_stristr( szRelativePath, ".." ) )
	{
		Warning( "Invalid file location: %s\n", szFullFilePath );
		return false;
	}

	// Now build the final path
	V_snprintf( pDest, maxLenInChars, "ems%c%s", CORRECT_PATH_SEPARATOR, szRelativePath );
	return true;
}

static bool Script_StringToFile( const char *pszFileName, const char *pszTmp )
{
	char szFilePath[MAX_PATH];
	if ( !CreateAndValidateFileLocation( szFilePath, pszFileName ) )
		return false;

	// Now create the directory tree
	char szPath[MAX_PATH];
	V_ExtractFilePath( szFilePath, szPath, sizeof( szPath ) );
	g_pFullFileSystem->CreateDirHierarchy( szPath );

	FileHandle_t hFile = g_pFullFileSystem->Open( szFilePath, "wt", "DEFAULT_WRITE_PATH" );  // is this failing and not allowing a rewrite?
	if (hFile == FILESYSTEM_INVALID_HANDLE || hFile == NULL )
	{
		Warning("Couldn't open %s (as %x) to write out the table\n", szFilePath, pszFileName );
		return false;
	}
//	int rval = 
	g_pFullFileSystem->Write( pszTmp, V_strlen(pszTmp)+1, hFile );
//	DevMsg("Think we wrote to %s rval is %d and size is %d\n", pszFileName, rval, V_strlen(pszTmp)+1 );
	g_pFullFileSystem->Close( hFile );
	return true;
}

static char fileReadBuf[16384];
static const char *Script_FileToString( const char *pszFileName )
{
	char szFilePath[MAX_PATH];
	if ( !CreateAndValidateFileLocation( szFilePath, pszFileName ) )
		return false;

	FileHandle_t hFile = g_pFullFileSystem->Open( szFilePath, "r", "DEFAULT_WRITE_PATH" );
	if (hFile == FILESYSTEM_INVALID_HANDLE || hFile == NULL )
		return NULL;

	g_pFullFileSystem->Seek( hFile, 0, FILESYSTEM_SEEK_TAIL );
	uint iFLen = g_pFullFileSystem->Tell( hFile );
	if ( iFLen > sizeof(fileReadBuf) )
	{
		Warning("File %s (from %s) is len %d too long for a ScriptFileRead\n", szFilePath, pszFileName, iFLen );
		return NULL;
	}
	g_pFullFileSystem->Seek( hFile, 0, FILESYSTEM_SEEK_HEAD );
	uint rval = g_pFullFileSystem->Read( fileReadBuf, iFLen, hFile);
	fileReadBuf[ rval ] = 0;  // null terminate the thing we just read!
	g_pFullFileSystem->Close( hFile );
//	DevMsg("Think we loaded, rval was %d and iflen was %d for file %s\n", rval, iFLen, pszFileName );
	return fileReadBuf;
}

static void Script_LoadMOTD( void )
{
	g_ServerGameDLL.LoadMessageOfTheDay();
}

// Inputs: start, end, mask, ignore  -- outputs: pos, fraction, hit, enthit, startsolid
static bool Script_TraceLine( HSCRIPT hTable )
{
	int mask = MASK_VISIBLE_AND_NPCS;
	int coll = COLLISION_GROUP_NONE;
	ScriptVariant_t rval;
	Vector vStart, vEnd;
	CBaseEntity *pIgnoreEnt = NULL;
	bool bNoParams = false;

	if (g_pScriptVM->GetValue( hTable, "start", &rval ) )
		vStart = rval;
	else
		bNoParams = true;
	if (g_pScriptVM->GetValue( hTable, "end", &rval ) )
		vEnd = rval;
	else
		bNoParams = true;
	if (g_pScriptVM->GetValue( hTable, "mask", &rval ))
		mask = rval;
	if (bNoParams)
	{
		Warning("Didnt supply start and end to Script TraceLine call, failing, setting called to false\n");
		DevMsg("Inputs: start, end, mask, ignore  -- outputs: pos, fraction, hit, enthit, startsolid");
		return false;
	}
	if (g_pScriptVM->GetValue( hTable, "ignore", &rval ))
	{
		pIgnoreEnt = ToEnt((HSCRIPT)rval);
	}
	trace_t tr;
	UTIL_TraceLine( vStart, vEnd, mask, pIgnoreEnt, coll, &tr );
	g_pScriptVM->SetValue( hTable, "fraction", tr.fraction );
	g_pScriptVM->SetValue( hTable, "hit", (tr.fraction != 1.0 || tr.startsolid ));
	if (tr.m_pEnt)
		g_pScriptVM->SetValue( hTable, "enthit", ToHScript(tr.m_pEnt));
	if (tr.startsolid)
		g_pScriptVM->SetValue( hTable, "startsolid", tr.startsolid);
	Vector vPos = vStart + ( tr.fraction * (vEnd - vStart));
	g_pScriptVM->SetValue( hTable, "pos", vPos);
	return true;
}

class NextBotCmdFunctor {
public:
	NextBotCmdFunctor( void )
	{
		m_pTarg = NULL;
		m_pvPos = NULL;
		m_bRetreat = false;
		m_bReset = false;
	}

	void SetTargetEntity( CBaseEntity *pTarg )
	{
		m_pTarg = pTarg;
	}

	void SetMoveTarget ( Vector *pvPos )
	{
		m_pvPos = pvPos;
	}

	// change this to a set a #def?
	void SetRetreat( )
	{
		m_bRetreat = true;
	}

	void SetAttack( )
	{
		m_bAttack = true;
	}

	void SetReset()
	{
		m_bReset = true;
	}

	bool operator() ( INextBot *bot )
	{
		if (bot != NULL)
		{
			if (m_bReset)
				bot->Reset();
			else if (m_bRetreat && m_pTarg)
				bot->OnCommandRetreat( m_pTarg );
			else if (m_bAttack && m_pTarg)
				bot->OnCommandAttack( m_pTarg );
			else if (m_pvPos)
				bot->OnCommandApproach( *m_pvPos );
			else
				Warning("No valid command for bot functor in CommandABot\n");
		}
		else
			Warning("Null bot passed to botcmd from script\n");
		return true;
	}

private:
	Vector *m_pvPos;
	CBaseEntity *m_pTarg;
	bool m_bRetreat;
	bool m_bAttack;
	bool m_bReset;
};

static bool Script_CommandABot( HSCRIPT hCmdTable )
{
	CBaseEntity *pBot = NULL, *pTarg = NULL;
	ScriptVariant_t rval;
	Vector vPos = Vector(0,0,0);
	bool bHavePos = false;
	int iCmd = 0;

	if (g_pScriptVM->GetValue( hCmdTable, "cmd", &rval ) )
		iCmd = rval;
	else
	{
		Warning("You can't CommandABot w/o a Command!\n");
		return false;
	}
	if (g_pScriptVM->GetValue( hCmdTable, "bot", &rval ) )
	{
		pBot = ToEnt( rval );
		if (pBot->MyNextBotPointer() == NULL)
		{
			Warning("You can't CommandABot a non-Bot! [%s]\n", pBot->GetDebugName() );
			return false;
		}

	}
	if (g_pScriptVM->GetValue( hCmdTable, "target", &rval ) )
		pTarg = ToEnt( rval );
	if (g_pScriptVM->GetValue( hCmdTable, "pos", &rval ) )
	{
		vPos = rval;
		bHavePos = true;
	}
	NextBotCmdFunctor botcmd;
	switch (iCmd)
	{
	case SCRIPT_BOT_CMD_MOVE:
		if (pTarg)
			vPos += pTarg->GetAbsOrigin();
		botcmd.SetMoveTarget(&vPos);
		break;
	case SCRIPT_BOT_CMD_ATTACK:
		if (!pTarg)
		{
			Warning("Cannot CommandABot to attack w/o a Target!\n");
			return false;
		}
		botcmd.SetTargetEntity(pTarg);
		botcmd.SetAttack();
		break;
	case SCRIPT_BOT_CMD_RETREAT:
		if (!pTarg)
		{
			Warning("Cannot CommandABot to retreat w/o a Threat entity!\n");
			return false;
		}
		botcmd.SetTargetEntity(pTarg);
		botcmd.SetRetreat();
		break;
	case SCRIPT_BOT_CMD_RESET:
		botcmd.SetReset();
		break;
	default:
		Warning("Invalid Command passed to CommandABot\n");
		return false;
		break;
	}
	if (pBot)
		botcmd( pBot->MyNextBotPointer() );
	else
		TheNextBots().ForEachBot( botcmd );
	return true;
}

// should we expose this?
//    int	CPlayerInfo::GetUserID() 

class NextBotCmdFlags {
public:
	NextBotCmdFlags( int flags )
	{
		m_flags = flags;
	}

	bool operator () ( INextBot *bot )
	{
		if (bot != NULL)
		{
			Infected *pInf = bot->GetEntity()->MyInfectedPointer();
			if (pInf)
			{
				pInf->RemoveInfectedFlags( INFECTED_FLAG_CANT_FEEL_SURVIVORS | INFECTED_FLAG_CANT_HEAR_SURVIVORS | INFECTED_FLAG_CANT_SEE_SURVIVORS );
				pInf->AddInfectedFlags( m_flags );
			}
		}
		else
			Warning("Null bot passed to botcmd from script\n");
		return true;
	}

private:
	int m_flags;
};

// this isnt enough though, need to clear current knowledge as well... hmmmm
static void Script_ReapplyInfectedFlags( int flags, HSCRIPT hEnt )
{
	CBaseEntity *pBot = ToEnt(hEnt);
	NextBotCmdFlags botflags(flags);
	if (pBot)
		botflags( pBot->MyNextBotPointer() );
	else
		TheNextBots().ForEachBot( botflags );
}

static int Script_GetFrameCount( void )
{
	return gpGlobals->framecount;
}

static bool Script_IsModelPrecached( const char *pszModelName )
{
	return engine->IsModelPrecached( pszModelName );
}

static bool Script_HasPlayerControlledZombies()
{
	return CTerrorGameRules::HasPlayerControlledZombies();
}

//-----------------------------------------------------------------------------
// Globals retail L4D2 added after 2.1 (The Last Stand and later)
//-----------------------------------------------------------------------------
static bool Script_HasConfigurableDifficultySetting()
{
	return CTerrorGameRules::HasConfigurableDifficultySetting();
}

static int Script_GetDifficulty()
{
	return GetDifficulty();
}

static const char *Script_GetDifficultyString()
{
	return GetDifficultyString( GetDifficulty() );
}

static bool Script_IsMissionFinalMap()
{
	return CTerrorGameRules::IsMissionFinalMap();
}

static int Script_GetScavengeItemsRemaining()
{
	return TerrorGameRules()->GetScavengeItemsRemaining();
}

static int Script_GetScavengeItemsGoal()
{
	return TerrorGameRules()->GetScavengeItemsGoal();
}

static void Script_SetScavengeItemsRemaining( int nCount )
{
	TheDirector->SetScavengeItemsRemaining( nCount );
}

static void Script_SetScavengeItemsGoal( int nCount )
{
	TerrorGameRules()->SetScavengeItemsGoal( nCount );
}

static HSCRIPT Script_FindRescueAreaTrigger()
{
	return ToHScript( TheDirector->GetChallengeMode()->FindRescueAreaTrigger() );
}

static void Script_RushVictim( HSCRIPT hVictim, float flRange )
{
	CTerrorPlayer *pVictim = ToTerrorPlayer( ToEnt( hVictim ) );
	if ( pVictim )
	{
		TheNextBots().RushVictim( pVictim, flRange );
	}
}

static void Script_QueueSpeak( HSCRIPT hEntity, const char *pszConcept, float flDelay, const char *pszCriteria )
{
	CBaseEntity *pEntity = ToEnt( hEntity );
	if ( !pEntity )
		return;

	AI_CriteriaSet criteria;
	criteria.Merge( pszCriteria );
	QueueSpeak( pszConcept, EHANDLE( pEntity ), flDelay, criteria );
}

static void Script_ForceVersusStart()
{
	TheDirector->GetVersusMode()->ForceVersusStart();
}

static void Script_ForceSurvivalStart()
{
	TheDirector->GetSurvivalMode()->OnSurvivalRoundStarted( CDirectorSurvivalMode::SURVIVAL_TRIGGER_BATTLEFIELD );
}

static void Script_ForceScavengeStart()
{
	TheDirector->GetScavengeMode()->OnEndRoundSetupTime();
	TheDirector->GetScavengeMode()->OnScavengeRoundStarted();
}

static void Script_GetLocalTime( HSCRIPT hTable )
{
	struct tm now;
	Plat_GetLocalTime( &now );
	g_pScriptVM->SetValue( hTable, "second", now.tm_sec );
	g_pScriptVM->SetValue( hTable, "minute", now.tm_min );
	g_pScriptVM->SetValue( hTable, "hour", now.tm_hour );
	g_pScriptVM->SetValue( hTable, "day", now.tm_mday );
	g_pScriptVM->SetValue( hTable, "month", now.tm_mon + 1 );
	g_pScriptVM->SetValue( hTable, "year", now.tm_year + 1900 );
	g_pScriptVM->SetValue( hTable, "dayofweek", now.tm_wday );
	g_pScriptVM->SetValue( hTable, "dayofyear", now.tm_yday );
	g_pScriptVM->SetValue( hTable, "daylightsavings", now.tm_isdst );
}

static bool Script_IsSoundPrecached( const char *pszSoundName )
{
	return enginesound->IsSoundPrecached( pszSoundName );
}

static float Script_GetSoundDuration( const char *pszSoundName, const char *pszActorModel )
{
	return CBaseEntity::GetSoundDuration( pszSoundName, pszActorModel );
}

static HSCRIPT Script_GetListenServerHost()
{
	return ToHScript( UTIL_GetListenServerHost() );
}

static bool Script_IsDedicatedServer()
{
	return engine->IsDedicatedServer();
}

static int Script_GetModelIndex( const char *pszModelName )
{
	return modelinfo->GetModelIndex( pszModelName );
}

static void Script_PrecacheSound( const char *pszSoundName )
{
	CBaseEntity::PrecacheSound( pszSoundName );
}

static void Script_PrecacheModel( const char *pszModelName )
{
	CBaseEntity::PrecacheModel( pszModelName );
}

// A null player fades everyone.
static void Script_ScreenFade( HSCRIPT hPlayer, int r, int g, int b, int a, float flFadeTime, float flFadeHold, int nFlags )
{
	color32 color = { (byte)r, (byte)g, (byte)b, (byte)a };
	CBaseEntity *pPlayer = ToEnt( hPlayer );
	if ( pPlayer )
	{
		UTIL_ScreenFade( pPlayer, color, flFadeTime, flFadeHold, nFlags );
	}
	else
	{
		UTIL_ScreenFadeAll( color, flFadeTime, flFadeHold, nFlags );
	}
}

static void Script_ScreenShake( const Vector &vecCenter, float flAmplitude, float flFrequency, float flDuration, float flRadius,
	int nCommand, bool bAirShake )
{
	UTIL_ScreenShake( vecCenter, flAmplitude, flFrequency, flDuration, flRadius, (ShakeCommand_t)nCommand, bAirShake );
}

static void Script_SetFakeClientConVarValue( HSCRIPT hPlayer, const char *pszConVar, const char *pszValue )
{
	CBasePlayer *pPlayer = ToBasePlayer( ToEnt( hPlayer ) );
	if ( pPlayer && pPlayer->IsFakeClient() )
	{
		engine->SetFakeClientConVarValue( pPlayer->edict(), pszConVar, pszValue );
	}
}

static void ScriptEmitAmbientSoundOn( const char *pszSoundName, float flVolume, int nSoundLevel, int nPitch, HSCRIPT hEntity )
{
	CBaseEntity *pEntity = ToEnt( hEntity );
	if ( pEntity )
	{
		UTIL_EmitAmbientSound( pEntity->entindex(), pEntity->GetAbsOrigin(), pszSoundName, flVolume, (soundlevel_t)nSoundLevel,
			SND_NOFLAGS, nPitch );
	}
}

static void ScriptStopAmbientSoundOn( const char *pszSoundName, HSCRIPT hEntity )
{
	CBaseEntity *pEntity = ToEnt( hEntity );
	if ( pEntity )
	{
		UTIL_EmitAmbientSound( pEntity->entindex(), pEntity->GetAbsOrigin(), pszSoundName, 0.0f, SNDLVL_NONE, SND_STOP, 0 );
	}
}

// A null player prints to everyone.
static void Script_ClientPrint( HSCRIPT hPlayer, int nDestination, const char *pszMessage )
{
	if ( !hPlayer )
	{
		UTIL_ClientPrintAll( nDestination, pszMessage );
		return;
	}

	CBasePlayer *pPlayer = ToBasePlayer( ToEnt( hPlayer ) );
	if ( pPlayer )
	{
		ClientPrint( pPlayer, nDestination, pszMessage );
	}
}

static void Script_OverlayBoxAngles( const Vector &vCenter, const Vector &vMin, const Vector &vMax, const QAngle &angles,
	const Vector &vCol, float flAlpha, float flDur )
{
	NDebugOverlay::BoxAngles( vCenter, vMin, vMax, angles, (int)vCol.x, (int)vCol.y, (int)vCol.z, (int)flAlpha, flDur );
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------

bool VScriptServerInit()
{
	Assert( !g_pScriptVM );
	if( scriptmanager != NULL )
	{
		ScriptLanguage_t scriptLanguage = SL_DEFAULT;

		char const *pszScriptLanguage;
		if ( CommandLine()->CheckParm( "-scriptlang", &pszScriptLanguage ) )
		{
			if( !Q_stricmp(pszScriptLanguage, "gamemonkey") )
			{
				scriptLanguage = SL_GAMEMONKEY;
			}
			else if( !Q_stricmp(pszScriptLanguage, "squirrel") )
			{
				scriptLanguage = SL_SQUIRREL;
			}
			else
			{
				DevWarning("-server_script does not recognize a language named '%s'. virtual machine did NOT start.\n", pszScriptLanguage );
				scriptLanguage = SL_NONE;
			}

		}
		if( scriptLanguage != SL_NONE )
		{
			g_pScriptVM = scriptmanager->CreateVM( scriptLanguage );

			if ( ( script_attach_debugger_at_startup.GetBool() || CommandLine()->CheckParm( "-vscriptdebug" ) ) && g_pScriptVM )
			{
				g_pScriptVM->ConnectDebugger();
			}

			if( g_pScriptVM )
			{
				DevMsg("VSCRIPT: Started VScript virtual machine using script language '%s'\n", g_pScriptVM->GetLanguageName() );
				g_pScriptVM->SetErrorCallback( &VScriptServerScriptErrorFunc );

				ScriptRegisterFunctionNamed( g_pScriptVM, UTIL_ShowMessageAll, "ShowMessage", "Print a hud message on all clients" );
				ScriptRegisterFunction( g_pScriptVM, SendToConsole, "Send a string to the console as a client command" );
				ScriptRegisterFunction( g_pScriptVM, SendToServerConsole, "Send a string to the console as a server command" );
				ScriptRegisterFunction( g_pScriptVM, Time, "Get the current server time" );
				ScriptRegisterFunction( g_pScriptVM, DoEntFire, SCRIPT_ALIAS( "EntFire", "Generate and entity i/o event" ) );
				ScriptRegisterFunction( g_pScriptVM, DoUniqueString, SCRIPT_ALIAS( "UniqueString", "Generate a string guaranteed to be unique across the life of the script VM, with an optional root string. Useful for adding data to tables when not sure what keys are already in use in that table." ) );
				ScriptRegisterFunction( g_pScriptVM, DoIncludeScript, "Execute a script (internal)" );
				ScriptRegisterFunction( g_pScriptVM, RegisterScriptGameEventListener, "Register as a listener for a game event from script." );
				ScriptRegisterFunction( g_pScriptVM, EntIndexToHScript, "Turn an entity index integer to an HScript representing that entity's script instance." );
				ScriptRegisterFunction( g_pScriptVM, PlayerInstanceFromIndex, "Get a script instance of a player by index." );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptFireGameEvent, "FireGameEvent", "Fire a game event to a listening callback function in script. Parameters are passed in a squirrel table." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_IsModelPrecached, "IsModelPrecached", "Checks if the modelname is precached." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_HasPlayerControlledZombies, "HasPlayerControlledZombies", "Does the current game mode have humans playing as zombies?" );

				ScriptRegisterFunctionNamed( g_pScriptVM, Script_HasConfigurableDifficultySetting, "HasConfigurableDifficultySetting", "Returns true if the mode has more than a single difficulty." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_SetScavengeItemsRemaining, "SetScavengeItemsRemaining", "Set the number of Scavenge items remaining." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_SetScavengeItemsGoal, "SetScavengeItemsGoal", "Set the number of Scavenge items needed." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetScavengeItemsRemaining, "GetScavengeItemsRemaining", "Returns number of Scavenge items remaining." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetScavengeItemsGoal, "GetScavengeItemsGoal", "Returns number of Scavenge items needed." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetDifficultyString, "GetDifficultyString", "Returns the current difficulty as a string." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetDifficulty, "GetDifficulty", "Returns the current difficulty as a numeric value." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_FindRescueAreaTrigger, "FindRescueAreaTrigger", "Returns the trigger for the rescue area" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_IsMissionFinalMap, "IsMissionFinalMap", "True if the current map is the final map of the campaign" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_RushVictim, "RushVictim", "(hVictim, flRange) Make all common zombies in range rush the victim" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_QueueSpeak, "QueueSpeak", "(hEntity, szConcept, flDelay, szCriteria) Queue a speech concept" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_ForceScavengeStart, "ForceScavengeStart", "Starts the scavenge round, even if the setup timer hasn't elapsed" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_ForceSurvivalStart, "ForceSurvivalStart", "Starts the survival round, even if the survivors haven't activated the radio" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_ForceVersusStart, "ForceVersusStart", "Starts the versus round, even if the survivors haven't left the safe room" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetLocalTime, "LocalTime", "Fills out a table with the local time (second, minute, hour, day, month, year, dayofweek, dayofyear, daylightsavings)" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_IsSoundPrecached, "IsSoundPrecached", "Takes a sound name" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetSoundDuration, "GetSoundDuration", "Returns float duration of the sound. Takes soundname and optional actormodelname." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetListenServerHost, "GetListenServerHost", "Get the local player on a listen server." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_IsDedicatedServer, "IsDedicatedServer", "Returns true if this server is a dedicated server." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetModelIndex, "GetModelIndex", "Returns the index of the named model." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_PrecacheSound, "PrecacheSound", "Precache a sound." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_PrecacheModel, "PrecacheModel", "Precache a model." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_ScreenFade, "ScreenFade", "Start a screenfade with the following parameters. player, red, green, blue, alpha, flFadeTime, flFadeHold, flags" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_ScreenShake, "ScreenShake", "Start a screenshake with the following parameters. vecCenter, flAmplitude, flFrequency, flDuration, flRadius, eCommand( SHAKE_START = 0, SHAKE_STOP = 1 ), bAirShake" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_SetFakeClientConVarValue, "SetFakeClientConVarValue", "Sets a USERINFO client ConVar for a fakeclient" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptStopAmbientSoundOn, "StopAmbientSoundOn", "Stop named ambient sound on an entity." );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptEmitAmbientSoundOn, "EmitAmbientSoundOn", "Play named ambient sound on an entity." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_ClientPrint, "ClientPrint", "Print a client message" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_OverlayBoxAngles, "DebugDrawBoxAngles", "Draw a debug oriented box (cent, min, max, angles(p,y,r), vRgb, a, duration)" );

				ScriptRegisterFunctionNamed( g_pScriptVM, Script_SpawnEntityFromTable, "SpawnEntityFromTable", "Spawn entity from KeyValues in table - 'name' is entity name, rest are KeyValues for spawn." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_SpawnEntityGroupFromTable, "SpawnEntityGroupFromTable", "Hierarchically spawn an entity group from a set of spawn tables." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_PrecacheItemFromTable, "PrecacheEntityFromTable", "Precache an entity from KeyValues in table" );

				ScriptRegisterFunction( g_pScriptVM, RotatePosition, "Rotate a Vector around a point." );
				ScriptRegisterFunction( g_pScriptVM, RotateOrientation, "Rotate a QAngle by another QAngle." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_EmitSoundOn, "EmitSoundOn", "Play named sound on Entity" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_EmitSoundOnClient, "EmitSoundOnClient", "Play named sound only on the client for the passed in player" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_StopSoundOn, "StopSoundOn", "Stop named sound on Entity" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetPhysVelocity, "GetPhysVelocity","Get Velocity for VPHYS or normal object" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetPhysAngularVelocity, "GetPhysAngularVelocity","Get Angular Velocity for VPHYS or normal object" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_Say, "Say", "Have Entity say string, and teamOnly or not" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetInfectedStats, "GetInfectedStats", "Fill passed in table with current stats about infected in the world" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_AddThinkToEnt, "AddThinkToEnt", "Adds a late bound think function to the C++ think tables for the obj" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_StartAssault, "StartAssault", "Tells all existing nextbots to swap into assault mode and not hide/dither/loiter" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_ZSpawn, "ZSpawn", "Does a z_spawn like spawn based on an input table" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetCharacterDisplayName, "GetCharacterDisplayName", "Return null if not a survivor, else the survivors 'real name'" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetFriction, "GetFriction", "Returns the Friction on a player entity, meaningless if not a player");

				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetPlayerFromCharacter, "GetPlayerFromCharacter", "Given a character type, return the entity, or null");
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetPlayerFromUserID, "GetPlayerFromUserID", "Given a user id, return the entity, or null");
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_IsPlayerABot, "IsPlayerABot", "Is this player/entity a bot");

				ScriptRegisterFunctionNamed( g_pScriptVM, NDebugOverlay::ScreenTextLine, "DebugDrawScreenTextLine", "Draw text with a line offset" );
				ScriptRegisterFunctionNamed( g_pScriptVM, NDebugOverlay::Text, "DebugDrawText", "Draw text in 3d (origin, text, bViewCheck, duration)" );
				ScriptRegisterFunctionNamed( g_pScriptVM, NDebugOverlay::Box, "DebugDrawBox", "Draw a debug overlay box" );
				ScriptRegisterFunctionNamed( g_pScriptVM, NDebugOverlay::Line, "DebugDrawLine", "Draw a debug overlay line" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_OverlayCircle, "DebugDrawCircle", "Draw a debug circle (center, rad, vRgb, a, ztest, duration)" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_OverlayLine_vCol, "DebugDrawLine_vCol", "Draw a debug line using color vec (start, end, vRgb, a, ztest, duration)" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_OverlayBoxDirection, "DebugDrawBoxDirection", "Draw a debug forward box (cent, min, max, forward, vRgb, a, duration)" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_OverlayClear, "DebugDrawClear", "Try to clear all the debug overlay info" );

				ScriptRegisterFunctionNamed( g_pScriptVM, CSpeechScriptBridge::Script_AddDecisionRule, "rr_AddDecisionRule", "Add a rule to the decision database." );
				ScriptRegisterFunctionNamed( g_pScriptVM, CSpeechScriptBridge::Script_FindBestResponse, "rr_QueryBestResponse", "Params: (entity, query) : tests 'query' against entity's response system and returns the best response found (or null if none found)." );
				ScriptRegisterFunctionNamed( g_pScriptVM, CSpeechScriptBridge::Script_CommitAIResponse, "rr_CommitAIResponse", "Commit the result of QueryBestResponse back to the given entity to play. Call with params (entity, airesponse)" );
				ScriptRegisterFunctionNamed( g_pScriptVM, CSpeechScriptBridge::Script_GetExpressers, "rr_GetResponseTargets", "Retrieve a table of all available expresser targets, in the form { name : handle, name: handle }." );

				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetCurrentFlowDistanceForPlayer, "GetCurrentFlowDistanceForPlayer", "Gets the distance of how far the given player has made it to the goal." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetCurrentFlowPercentForPlayer, "GetCurrentFlowPercentForPlayer", "Gets the percentage of how far the given player has made it to the goal." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetFlowDistanceForPosition, "GetFlowDistanceForPosition", "Gets distance from the start of the map for a given position." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetFlowPercentForPosition, "GetFlowPercentForPosition", "Gets the percent of where in the flow a given position is." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetMaxFlowDistance, "GetMaxFlowDistance", "Gets the max flow distance for the entire map." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetAverageSurvivorFlowDistance, "GetAverageSurvivorFlowDistance", "Gets the average flow distance of all the survivors." );
#ifdef TERROR
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_HUDManageTimers, "HUDManageTimers", "Manage the system timers");
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_HUDReadTimer, "HUDReadTimer", "Read value from a system timer");
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_HUDSetLayout, "HUDSetLayout", "Pass the HUD definition table for your mode" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_HUDPlace, "HUDPlace", "Place the HUD element for Slot at X,Y,W,H" );

				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetInvTable, "GetInvTable", "Put Player's inventory data into a passed in table" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_RestoreTable, "RestoreTable", "Put saved data back into the passed in table" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_SaveTable, "SaveTable", "Save the passed in table" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_ClearSavedTables, "ClearSavedTables", "Remove all saved tables" );
#endif

				ScriptRegisterFunctionNamed( g_pScriptVM, Script_PickupObject, "PickupObject", "Have a player pickup a nearby named entity" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_DropSpit, "DropSpit", "Drop a spit pool from the specified location" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_DropFire, "DropFire", "Drop a fire pool from the specified location" );

				ScriptRegisterFunctionNamed( g_pScriptVM, Script_StringToFile, "StringToFile", "Store a string to a file for later reading" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_FileToString, "FileToString", "Reads a string from a file to send to script" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_LoadMOTD, "ReloadMOTD", "Reloads the MotD file" );

				ScriptRegisterFunctionNamed( g_pScriptVM, Script_TraceLine, "TraceLine", "Pass table - Inputs: start, end, mask, ignore  -- outputs: pos, fraction, hit, enthit, startsolid" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_CommandABot, "CommandABot", "Pass table - Inputs: bot, target, pos, cmd -- cmd BOT_CMD_MOVE, _ATTACK, _RETREAT, _RESET" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_ReapplyInfectedFlags, "ReapplyInfectedFlags", "Apply passed flags to passed infected or all commons if 2nd param is null" );

				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetFrameCount, "GetFrameCount", "Returns the engines current frame count" );

#ifdef TERROR // @TODO: get rid of this pattern [2/13/2009 tom]
				g_pScriptVM->RegisterInstance( TheDirector, "Director" );
				g_pScriptVM->RegisterInstance( TheTerrorNavMesh(), "NavMesh" );
#endif
				g_pScriptVM->RegisterInstance( &g_ScriptEntityIterator, "Entities" );
				g_pScriptVM->RegisterInstance( &g_ScriptConvars, "Convars" ) ;
				g_pScriptVM->RegisterInstance( &g_ScriptEntityOutputs, "EntityOutputs" );
				g_pScriptVM->RegisterInstance( &g_NetPropManager, "NetProps" );
				g_pScriptVM->RegisterInstance( &g_ScriptResponseCriteria, "ResponseCriteria" );
				g_pScriptVM->RegisterClass( GetScriptDescForClass( CRuleScriptBridge ) ) ;
				g_pScriptVM->Run( g_Script_vscript_server );
				g_VScriptGameEventListener.Init();
				VScriptServerRunScript( "mapspawn", false );

				// Initialize testbed rr decision engine from here until we think of a better place
				g_ExpresserRRScriptBridge.Init();

				return true;
			}
			else
			{
				DevWarning("VM Did not start!\n");
			}
		}
	}
	else
	{
		DevMsg("\nVSCRIPT: Scripting is disabled.\n");
	}
	g_pScriptVM = NULL;
	return false;
}

void VScriptServerTerm()
{
	if( g_pScriptVM != NULL )
	{
		if( g_pScriptVM )
		{
#ifdef TERROR // @TODO: get rid of this pattern [2/13/2009 tom]
			TheDirector->TermScripts();
			TheTerrorNavMesh()->ReleaseScriptInstances();
#endif
			g_ExpresserRRScriptBridge.Term();
			scriptmanager->DestroyVM( g_pScriptVM );
			g_pScriptVM = NULL;
		}
	}
}

HSCRIPT VScriptServerCompileScript( const char *pszScriptName, bool bWarnMissing )
{
	g_ScriptLastCompileScriptMissing = false;

	if ( !g_pScriptVM )
	{
		return NULL;
	}

	static const char *pszClearExtensions[] =
	{
		"",		// SL_NONE
		".gm",	// SL_GAMEMONKEY
		".nut",	// SL_SQUIRREL
	};

	static const char *pszEncryptedExtensions[] =
	{
		"",		// SL_NONE
		".gmc",	// SL_GAMEMONKEY
		".nuc",	// SL_SQUIRREL
	};

	const char *pszClearVMExtension = pszClearExtensions[g_pScriptVM->GetLanguage()];
	const char *pszEncryptedVMExtension = pszEncryptedExtensions[g_pScriptVM->GetLanguage()];
	const char *pszIncomingExtension = V_strrchr( pszScriptName , '.' );
	if ( pszIncomingExtension && ( V_strcmp( pszIncomingExtension, pszClearVMExtension ) != 0 ) && ( V_strcmp( pszIncomingExtension, pszEncryptedVMExtension ) != 0 ) )
	{
		Msg( "Script file type does not match VM type\n" );
		return NULL;
	}

	CFmtStr clearScriptPath;
	CFmtStr encryptedScriptPath;
	if ( pszIncomingExtension )
	{
		clearScriptPath.sprintf( "scripts/vscripts/%s", pszScriptName );
		encryptedScriptPath.sprintf( "scripts/vscripts/%s", pszScriptName );
	}
	else
	{	
		clearScriptPath.sprintf( "scripts/vscripts/%s%s", pszScriptName,  pszClearVMExtension );
		encryptedScriptPath.sprintf( "scripts/vscripts/%s%s", pszScriptName,  pszEncryptedVMExtension );
	}

	CUtlBuffer bufferScript;


	// Prefer the unencrypted form of the script if available
	bool bUseEncrypted = false;
	bool bResult = filesystem->ReadFile( clearScriptPath, "GAME", bufferScript );

	if( !bResult )
	{
		// Clear script file failed - try a compiled one
		bResult = filesystem->ReadFile( encryptedScriptPath, "GAME", bufferScript );

		if ( bResult )
		{
			// Found a compiled version of the script
			bUseEncrypted = true;
		}
		else
		{
			// No compiled one available - abort
			if ( bWarnMissing )
			{
				DevMsg( "Script not found (%s) \n", pszScriptName );
			}
			g_ScriptLastCompileScriptMissing = true;
			return NULL;
		}
	}

	const char *pBase = (const char *) bufferScript.Base();

	// empty file - set the "missing, not failed compile" flag, then return NULL
	if (bufferScript.TellPut() == 0)
	{
		g_ScriptLastCompileScriptMissing = true;
		return NULL;
	}

	// If our buffer contains an encrypted script file let's decrypt
	if ( bUseEncrypted )
	{
		// This decryption key must match the encryption key used during the creation of the steam image in makepcgamedata.pl
		UTIL_DecodeICE( (unsigned char*) bufferScript.Base(), bufferScript.TellPut(), (const unsigned char *) "SDhfi878" );
	}

	if ( !pBase || !*pBase )
	{
		return NULL;
	}

	char szFullPath[MAX_PATH];
	const char *pFullPath = filesystem->RelativePathToFullPath( (bUseEncrypted ? encryptedScriptPath.Access() : clearScriptPath.Access()), "GAME", szFullPath, ARRAYSIZE( szFullPath ) );

	if ( !pFullPath )
	{
		//The reported name affects squirrel debugging. Breakpoints will not work if the relative path does not match up here and in the squirrel project.
		//We might want to always report the clear name. There's no clearly right way to do it since I don't believe we could possibly debug an encrypted file.
		V_strncpy( szFullPath, (bUseEncrypted ? encryptedScriptPath.Access() : clearScriptPath.Access()), ARRAYSIZE( szFullPath ) );
		pFullPath = szFullPath;
	}
	
	V_FixSlashes( szFullPath, '/' ); //all scripts paths use forward slashes for standardization

	HSCRIPT hScript = g_pScriptVM->CompileScript( pBase, szFullPath );
	if ( !hScript )
	{
		DevMsg("FAILED to compile and execute script file named %s\n", pszScriptName );
	}
	return hScript;
}

static int g_ScriptServerRunScriptDepth;

bool VScriptServerRunScript( const char *pszScriptName, HSCRIPT hScope, bool bWarnMissing )
{
	if ( !g_pScriptVM )
	{
		return false;
	}

	if ( !pszScriptName || !*pszScriptName )
	{
		Msg( "Cannot run script: NULL script name\n" );
		return false;
	}

	// Prevent infinite recursion in VM
	if ( g_ScriptServerRunScriptDepth > 16 )
	{
		Warning( "IncludeScript stack overflow\n" );
		return false;
	}

	g_ScriptServerRunScriptDepth++;
	HSCRIPT	hScript = VScriptServerCompileScript( pszScriptName, bWarnMissing );
	bool bSuccess = false;
	if ( hScript )
	{
		if ( gpGlobals->maxClients == 1 )  // dota removed this, perhaps to fix a multiplayer assert?
		{
			CBaseEntity *pPlayer = UTIL_GetLocalPlayer();
			if ( pPlayer )
			{
				g_pScriptVM->SetValue( "player", pPlayer->GetScriptInstance() );
			}
		}
		bSuccess = ( g_pScriptVM->Run( hScript, hScope ) != SCRIPT_ERROR );
		if ( !bSuccess )
		{
			DevMsg( "Error running script named %s\n", pszScriptName );
		}
		g_pScriptVM->ReleaseScript( hScript );
	}
	g_ScriptServerRunScriptDepth--;
	return bSuccess;
}

bool VScriptServerReplaceClosures( const char *pszScriptName, HSCRIPT hScope, bool bWarnMissing )
{
	if ( !g_pScriptVM )
	{
		return false;
	}

	HSCRIPT hReplaceClosuresFunc = g_pScriptVM->LookupFunction( "__ReplaceClosures" );
	if ( !hReplaceClosuresFunc )
	{
		return false;
	}
	HSCRIPT hNewScript =  VScriptServerCompileScript( pszScriptName, bWarnMissing );
	if ( !hNewScript )
	{
		g_pScriptVM->ReleaseFunction( hReplaceClosuresFunc );
		return false;
	}

	g_pScriptVM->Call( hReplaceClosuresFunc, NULL, true, NULL, hNewScript, hScope );
	g_pScriptVM->ReleaseFunction( hReplaceClosuresFunc );
	g_pScriptVM->ReleaseScript( hNewScript );
	return true;
}

bool g_bVscriptGameDebugEnabled;

void VScriptServerToggleGameDebug()
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	g_bVscriptGameDebugEnabled = !g_bVscriptGameDebugEnabled;
	Msg( "script_debug %s\n", (g_bVscriptGameDebugEnabled) ? "ON" : "OFF" );
	const char *pszFunction = ( g_bVscriptGameDebugEnabled ) ? "BeginScriptDebug" : "EndScriptDebug";
	HSCRIPT hFunction = g_pScriptVM->LookupFunction( pszFunction );
	if ( !hFunction )
		return;
	g_pScriptVM->ExecuteFunction( hFunction, NULL, 0, NULL, NULL, true );
	g_pScriptVM->ReleaseFunction( hFunction );
}


CON_COMMAND_F( script, "Run the text as a script", FCVAR_CHEAT )
{
	if ( !*args[1] )
	{
		Msg( "No script specified\n");
		return;
	}

	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	const char *pszScript = args.GetCommandString();
	pszScript += 6;

	while ( *pszScript == ' ' )
	{
		pszScript++;
	}

	if ( !*pszScript )
	{
		return;
	}

	if ( *pszScript != '\"' )
	{
		g_pScriptVM->Run( pszScript );
	}
	else
	{
		pszScript++;
		const char *pszEndQuote = pszScript;
		while ( *pszEndQuote !=  '\"' )
		{
			pszEndQuote++;
		}
		if ( !*pszEndQuote )
		{
			return;
		}
		*((char *)pszEndQuote) = 0;
		g_pScriptVM->Run( pszScript );
		*((char *)pszEndQuote) = '\"';
	}
}



CON_COMMAND_F( script_execute, "Run a vscript file", FCVAR_CHEAT )
{
	if ( !*args[1] )
	{
		Msg( "No script specified\n");
		return;
	}

	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	VScriptServerRunScript( args[1], true );
}

CON_COMMAND_F( script_attach_debugger, "Connect the vscript VM to the script debugger", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}
	g_pScriptVM->ConnectDebugger();
}

CON_COMMAND_F( script_debug, "Toggle the in-game script debug features", FCVAR_CHEAT )
{
	if ( tolower(*args[1]) == 'w'/*atch*/ )
	{
		g_pScriptVM->Run( "ScriptDebugDrawWatchesEnabled = !ScriptDebugDrawWatchesEnabled" );
		return;
	}
	else if ( tolower(*args[1]) == 'm'/*essages*/ )
	{
		g_pScriptVM->Run( "ScriptDebugDrawTextEnabled = !ScriptDebugDrawTextEnabled" );
		return;
	}

	VScriptServerToggleGameDebug();
}

CON_COMMAND_F( script_add_watch, "Add a watch to the game debug overlay", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	const char *pszScript = args[1];
	g_pScriptVM->Run( CFmtStr( "ScriptDebugAddWatch( \"%s\" )", pszScript ) );
}

CON_COMMAND_F( script_remove_watch, "Remove a watch from the game debug overlay", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	const char *pszScript = args[1];
	g_pScriptVM->Run( CFmtStr( "ScriptDebugRemoveWatch( \"%s\" )", pszScript ) );
}

CON_COMMAND_F( script_add_watch_pattern, "Add a watch to the game debug overlay", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	const char *pszScript = args[1];
	g_pScriptVM->Run( CFmtStr( "ScriptDebugAddWatchPattern( \"%s\" )", pszScript ) );
}

CON_COMMAND_F( script_remove_watch_pattern, "Remove a watch from the game debug overlay", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	const char *pszScript = args[1];
	g_pScriptVM->Run( CFmtStr( "ScriptDebugRemoveWatchPattern( \"%s\" )", pszScript ) );
}

CON_COMMAND_F( script_add_debug_filter, "Add a filter to the game debug overlay", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	const char *pszScript = args[1];
	g_pScriptVM->Run( CFmtStr( "ScriptDebugAddTextFilter( \"%s\" )", pszScript ) );
}

CON_COMMAND_F( script_remove_debug_filter, "Remove a filter from the game debug overlay", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	const char *pszScript = args[1];
	g_pScriptVM->Run( CFmtStr( "ScriptDebugRemoveTextFilter( \"%s\" )", pszScript ) );
}

CON_COMMAND_F( script_trace_enable, "Turn on a particular trace output by file or function name", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	if ( !*args[1] )
	{
		Msg( "No key specified\n");
		return;
	}

	const char *pszScript = args[1];
	g_pScriptVM->Run( CFmtStr( "ScriptDebugAddTrace( \"%s\" )", pszScript ) );
}

CON_COMMAND_F( script_trace_disable, "Turn off a particular trace output by file or function name", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	if ( !*args[1] )
	{
		Msg( "No key specified\n");
		return;
	}

	const char *pszScript = args[1];
	g_pScriptVM->Run( CFmtStr( "ScriptDebugRemoveTrace( \"%s\" )", pszScript ) );
}

CON_COMMAND_F( script_trace_enable_key, "Turn on a particular trace output by table/instance", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	if ( !*args[1] )
	{
		Msg( "No key specified\n");
		return;
	}

	const char *pszScript = args[1];
	g_pScriptVM->Run( CFmtStr( "ScriptDebugAddTrace( %s )", pszScript ) );
}

CON_COMMAND_F( script_trace_disable_key, "Turn off a particular trace output by table/instance", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	if ( !*args[1] )
	{
		Msg( "No key specified\n");
		return;
	}

	const char *pszScript = args[1];
	g_pScriptVM->Run( CFmtStr( "ScriptDebugRemoveTrace( %s )", pszScript ) );
}

CON_COMMAND_F( script_trace_enable_all, "Turn on all trace output", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	g_pScriptVM->Run( "ScriptDebugTraceAll( true )" );
}

CON_COMMAND_F( script_trace_disable_all, "Turn off all trace output", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	g_pScriptVM->Run( "ScriptDebugTraceAll( false )" );
}

CON_COMMAND_F( script_clear_watches, "Clear all watches from the game debug overlay", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	g_pScriptVM->Run( "ScriptDebugClearWatches()" );
}

CON_COMMAND_F( script_find, "Find a key in the VM ", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	if ( !*args[1] )
	{
		Msg( "No key specified\n");
		return;
	}

	const char *pszFunction = "ScriptDebugDumpKeys";
	HSCRIPT hFunction = g_pScriptVM->LookupFunction( pszFunction );
	if ( !hFunction )
		return;
	g_pScriptVM->Call( hFunction, NULL, true, NULL, args[1] );
	g_pScriptVM->ReleaseFunction( hFunction );
}


CON_COMMAND_F( script_resurrect_unreachable, "Use the garbage collector to track down reference cycles", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	static int counter;

	const char *pszResurrectTo = ( *args[1] ) ? (const char *)(uintp)*args[1] : CFmtStr( "ResurrectedUnreachables%d", ++counter ).operator const char*();
	g_pScriptVM->CollectGarbage( pszResurrectTo, true );
}


CON_COMMAND_F( script_reload_code, "Execute a vscript file, replacing existing functions with the functions in the run script", FCVAR_CHEAT )
{
	if ( !*args[1] )
	{
		Msg( "No script specified\n");
		return;
	}

	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	VScriptServerReplaceClosures( args[1], NULL, true );
}

CON_COMMAND_F( script_reload_enity_code, "Execute all of this entity's VScripts, replacing existing functions with the functions in the run scripts", FCVAR_CHEAT )
{
	extern CBaseEntity *GetNextCommandEntity( CBasePlayer *pPlayer, const char *name, CBaseEntity *ent );

	const char *pszTarget = "";
	if ( *args[1] )
	{
		pszTarget = args[1];
	}

	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	CBasePlayer *pPlayer = UTIL_GetCommandClient();
	if ( !pPlayer )
		return;

	CBaseEntity *pEntity = NULL;
	while ( (pEntity = GetNextCommandEntity( pPlayer, pszTarget, pEntity )) != NULL )
	{
		if ( pEntity->m_ScriptScope.IsInitialized() && pEntity->m_iszVScripts != NULL_STRING )
		{
			char szScriptsList[255];
			Q_strcpy( szScriptsList, STRING(pEntity->m_iszVScripts) );
			CUtlStringList szScripts;
			V_SplitString( szScriptsList, " ", szScripts);

			for( int i = 0 ; i < szScripts.Count() ; i++ )
			{
				VScriptServerReplaceClosures( szScripts[i], pEntity->m_ScriptScope, true );
			}
		}
	}
}

CON_COMMAND_F( script_reload_think, "Execute an activation script, replacing existing functions with the functions in the run script", FCVAR_CHEAT )
{
	extern CBaseEntity *GetNextCommandEntity( CBasePlayer *pPlayer, const char *name, CBaseEntity *ent );

	const char *pszTarget = "";
	if ( *args[1] )
	{
		pszTarget = args[1];
	}

	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	CBasePlayer *pPlayer = UTIL_GetCommandClient();
	if ( !pPlayer )
		return;

	CBaseEntity *pEntity = NULL;
	while ( (pEntity = GetNextCommandEntity( pPlayer, pszTarget, pEntity )) != NULL )
	{
		if ( pEntity->m_ScriptScope.IsInitialized() && pEntity->m_iszScriptThinkFunction != NULL_STRING )
		{
			VScriptServerReplaceClosures( STRING(pEntity->m_iszScriptThinkFunction), pEntity->m_ScriptScope, true );
		}
	}
}

CON_COMMAND_F( script_help, "Output help for script functions, optionally with a search string", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}
	const char *pszArg1 = "*";
	if ( *args[1] )
	{
		pszArg1 = args[1];
	}

	g_pScriptVM->Run( CFmtStr( "PrintHelp( \"%s\" );", pszArg1 ) );
}

CON_COMMAND_F( script_dump_all, "Dump the state of the VM to the console", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}
	g_pScriptVM->DumpState();
}


class CVScriptGameSystem : public CAutoGameSystemPerFrame
{
public:
	// Inherited from IAutoServerSystem
	virtual void LevelInitPreEntity( void )
	{
		g_ScriptErrorScreenOverlay.Clear();
		VScriptServerInit();
		if ( g_bVscriptGameDebugEnabled )
		{
			g_bVscriptGameDebugEnabled = false;
			VScriptServerToggleGameDebug();
		}
	}

	virtual void LevelShutdownPostEntity( void )
	{
		if ( g_bVscriptGameDebugEnabled )
		{
			VScriptServerToggleGameDebug();
			g_bVscriptGameDebugEnabled = true; // set it for next server
		}
		VScriptServerTerm();
	}

	virtual void FrameUpdatePostEntityThink() 
	{ 
		if ( g_pScriptVM )
			g_pScriptVM->Frame( gpGlobals->curtime );

		g_ScriptErrorScreenOverlay.Draw();

		if ( developer.GetBool() && g_bVscriptGameDebugEnabled )
		{
			// @TODO: cache the function [6/22/2012 tom]
			CScriptScope root;
			root.Init( g_pScriptVM->GetRootTable() );
			root.Call( "ScriptDebugDraw" );
		}
	}

};

CVScriptGameSystem g_VScriptGameSystem;

static short VSCRIPT_SERVER_SAVE_RESTORE_VERSION = 2;


//-----------------------------------------------------------------------------

class CVScriptSaveRestoreBlockHandler : public CDefSaveRestoreBlockHandler
{
public:
	CVScriptSaveRestoreBlockHandler() :
		m_InstanceMap( DefLessFunc(const char *) )
	{
	}
	const char *GetBlockName()
	{
		return "VScriptServer";
	}

	//---------------------------------

	void Save( ISave *pSave )
	{
		pSave->StartBlock();

		int temp = g_pScriptVM != NULL;
		pSave->WriteInt( &temp );
		if ( g_pScriptVM )
		{
			temp = g_pScriptVM->GetLanguage();
			pSave->WriteInt( &temp );
			CUtlBuffer buffer;
			g_pScriptVM->WriteState( &buffer );
			temp = buffer.TellPut();
			pSave->WriteInt( &temp );
			if ( temp > 0 )
			{
				pSave->WriteData( (const char *)buffer.Base(), temp );
			}
		}

		pSave->EndBlock();
	}

	//---------------------------------

	void WriteSaveHeaders( ISave *pSave )
	{
		pSave->WriteShort( &VSCRIPT_SERVER_SAVE_RESTORE_VERSION );
	}

	//---------------------------------

	void ReadRestoreHeaders( IRestore *pRestore )
	{
		// No reason why any future version shouldn't try to retain backward compatability. The default here is to not do so.
		short version;
		pRestore->ReadShort( &version );
		m_fDoLoad = ( version == VSCRIPT_SERVER_SAVE_RESTORE_VERSION );
	}

	//---------------------------------

	void Restore( IRestore *pRestore, bool createPlayers )
	{
		if ( !m_fDoLoad && g_pScriptVM )
		{
			return;
		}
		CBaseEntity *pEnt = gEntList.FirstEnt();
		while ( pEnt )
		{
			if ( pEnt->m_iszScriptId != NULL_STRING )
			{
				g_pScriptVM->RegisterClass( pEnt->GetScriptDesc() );
				m_InstanceMap.Insert( STRING( pEnt->m_iszScriptId ), pEnt );
			}
			pEnt = gEntList.NextEnt( pEnt );
		}

		pRestore->StartBlock();
		if ( pRestore->ReadInt() && pRestore->ReadInt() == g_pScriptVM->GetLanguage() )
		{
			int nBytes = pRestore->ReadInt();
			if ( nBytes > 0 )
			{
				CUtlBuffer buffer;
				buffer.EnsureCapacity( nBytes );
				pRestore->ReadData( (char *)buffer.AccessForDirectRead( nBytes ), nBytes, 0 );
				g_pScriptVM->ReadState( &buffer );
			}
		}
		pRestore->EndBlock();
	}

	void PostRestore( void )
	{
		for ( int i = m_InstanceMap.FirstInorder(); i != m_InstanceMap.InvalidIndex(); i = m_InstanceMap.NextInorder( i ) )
		{
			CBaseEntity *pEnt = m_InstanceMap[i];
			if ( pEnt->m_hScriptInstance )
			{
				ScriptVariant_t variant;
				if ( g_pScriptVM->GetValue( STRING(pEnt->m_iszScriptId), &variant ) && variant.GetType() == FIELD_HSCRIPT )
				{
					pEnt->m_ScriptScope.Init( variant, CScriptScope::DONT_ADDREF );
				}
			}
			else
			{
				// Script system probably has no internal references
				pEnt->m_iszScriptId = NULL_STRING;
			}
		}
		m_InstanceMap.Purge();
	}


	CUtlMap<const char *, CBaseEntity *> m_InstanceMap;

private:
	bool m_fDoLoad;
};

//-----------------------------------------------------------------------------

CVScriptSaveRestoreBlockHandler g_VScriptSaveRestoreBlockHandler;

//-------------------------------------

ISaveRestoreBlockHandler *GetVScriptSaveRestoreBlockHandler()
{
	return &g_VScriptSaveRestoreBlockHandler;
}

//-----------------------------------------------------------------------------

bool CBaseEntityScriptInstanceHelper::ToString( void *p, char *pBuf, int bufSize )	
{
	CBaseEntity *pEntity = (CBaseEntity *)p;
	if ( pEntity->GetEntityName() != NULL_STRING )
	{
		V_snprintf( pBuf, bufSize, "([%d] %s: %s)", pEntity->entindex(), STRING(pEntity->m_iClassname), STRING( pEntity->GetEntityName() ) );
	}
	else
	{
		V_snprintf( pBuf, bufSize, "([%d] %s)", pEntity->entindex(), STRING(pEntity->m_iClassname) );
	}
	return true; 
}

void *CBaseEntityScriptInstanceHelper::BindOnRead( HSCRIPT hInstance, void *pOld, const char *pszId )
{
	int iEntity = g_VScriptSaveRestoreBlockHandler.m_InstanceMap.Find( pszId );
	if ( iEntity != g_VScriptSaveRestoreBlockHandler.m_InstanceMap.InvalidIndex() )
	{
		CBaseEntity *pEnt = g_VScriptSaveRestoreBlockHandler.m_InstanceMap[iEntity];
		pEnt->m_hScriptInstance = hInstance;
		return pEnt;
	}
	return NULL;
}


CBaseEntityScriptInstanceHelper g_BaseEntityScriptInstanceHelper;


