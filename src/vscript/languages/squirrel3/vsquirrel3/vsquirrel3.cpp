 //========== Copyright © 2008, Valve Corporation, All rights reserved. ========
//
// Purpose:
//
//=============================================================================

#define _HAS_EXCEPTIONS 0
#include <string>

#include "platform.h"

#pragma warning(push, 3)
#include "squirrel.h"
#include "sqstdstring.h"
#include "sqstdaux.h"
#include "sqstdmath.h"
#include "sqrdbg.h"
#include "../squirrel/sqstate.h"
#include "../squirrel/sqvm.h"
#include "../squirrel/sqobject.h"
#include "../squirrel/sqstring.h"
#include "../squirrel/sqarray.h"
#include "../squirrel/sqtable.h"
#include "../squirrel/squserdata.h"
#include "../squirrel/sqfuncproto.h"
#include "../squirrel/sqclass.h"
#include "../squirrel/sqclosure.h"
#include "sqdbgserver.h"
#pragma warning(pop)

#include "tier1/utlmap.h"

#include "datamap.h"
#include "tier1/functors.h"
#include "tier1/utlvector.h"
#include "tier1/utlhash.h"
#include "tier1/utlbuffer.h"
#include "tier1/fmtstr.h"
#include "tier1/convar.h"
#include "mathlib/vector.h"
#include "vstdlib/random.h"
#include "mathlib/mathlib.h"
#ifdef TODO_SQUIRREL3_PORT
#include "tier1/utlstringtoken.h"
#endif
#include "vscript/ivscript.h"

#include "tier0/vprof.h"
#include "filesystem.h"

#include "init_nut.h"
#include "sqplushelpers.h"

#include "tier0/stacktools.h"
#include "vsquirrelvm.h"

#include "memdbgon.h"

DEFINE_LOGGING_CHANNEL_NO_TAGS( LOG_VSCRIPT, "VScript" );

// Squirrel3 port
#define MEM_ALLOC_CREDIT_OVERRIDE_ROOT(x) 
#define VPROF_BUDGETGROUP_SCRIPT			_T("Script")

#ifdef VSQUIRREL_DEBUG_SERIALIZATION
static SQObjectType lastType;
#endif

SQObjectPtr SQ_NULL;

Color ScriptMsgColor( 81, 185, 255, 255 );

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------

IScriptVM *ScriptCreateSquirrelVM()
{
	return new CSquirrelVM;
}

void ScriptDestroySquirrelVM( IScriptVM *pVM )
{
	CSquirrelVM *pSquirrelVM = assert_cast<CSquirrelVM *>( pVM );
	delete pSquirrelVM;
}



//-----------------------------------------------------------------------------
// Stub out unwanted features
//-----------------------------------------------------------------------------
extern "C" 
{

	SQRESULT sqstd_register_iolib(HSQUIRRELVM)
	{
		return SQ_OK;
	}

	SQRESULT sqstd_loadfile(HSQUIRRELVM,const SQChar *,SQBool)
	{
		return SQ_ERROR;
	}

}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------

const char *FieldTypeToString( int type )
{
	switch( type )
	{
	case FIELD_VOID:		return "void";
	case FIELD_EHANDLE:		return "ehandle";
	case FIELD_UTLSTRINGTOKEN: return "utlstringtoken";
	case FIELD_FLOAT:		return "float";
	case FIELD_CSTRING:		return "string";
	case FIELD_VECTOR2D:	return "Vector2D";
	case FIELD_VECTOR:		return "Vector";
#ifdef TODO_SQUIRREL3_PORT
	case FIELD_VECTOR4D:	return "Vector4D";
#endif
	case FIELD_QANGLE:		return "QAngle";
	case FIELD_QUATERNION:	return "Quaternion";
	case FIELD_INTEGER:		return "int";
	case FIELD_BOOLEAN:		return "bool";
	case FIELD_CHARACTER:	return "char";
	case FIELD_HSCRIPT:		return "handle";
	default:				return "<unknown>";
	}
}

const char *SQTypeToString( SQObjectType sqType )
{
	switch( sqType )
	{
	case OT_EHANDLE:		return "EHANDLE";
	case OT_UTLSTRINGTOKEN: return "UTLSTRINGTOKEN";
	case OT_FLOAT:			return "FLOAT";
	case OT_INTEGER:		return "INTEGER";
	case OT_BOOL:			return "BOOL";
	case OT_STRING:			return "STRING";
	case OT_NULL:			return "NULL";
	case OT_TABLE:			return "TABLE";
	case OT_ARRAY:			return "ARRAY";
	case OT_CLOSURE:		return "CLOSURE";
	case OT_NATIVECLOSURE:	return "NATIVECLOSURE";
	case OT_USERDATA:		return "USERDATA";
	case OT_GENERATOR:		return "GENERATOR";
	case OT_THREAD:			return "THREAD";
	case OT_USERPOINTER:	return "USERPOINTER";
	case OT_CLASS:			return "CLASS";
	case OT_INSTANCE:		return "INSTANCE";
	case OT_WEAKREF:		return "WEAKREF";
	}
	return "<unknown>";
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
struct CScopedIterator : public CSQStateIterator
{
	CScopedIterator( HSQUIRRELVM hVM )
	{
		indent = 0;
		m_hVM = hVM;
		m_bKey = false;
	}

	void Indent()
	{
		for ( int i = 0; i < indent; i++)
		{
			Msg( "  " );
		}
	}

	virtual void PsuedoKey( const char *pszPsuedoKey )
	{
		Indent();
		Msg( "%s: ", pszPsuedoKey );
		m_bKey = true;
	}

	virtual void Key( const SQObjectPtr &key )
	{
		Indent();
		SQObjectPtr res;
		m_hVM->ToString( key, res );
		Msg( "%s: ", res._unVal.pString->_val );
		m_bKey = true;
	}

	virtual void Value( const SQObjectPtr &value )
	{
		if ( !m_bKey )
		{
			Indent();
		}
		m_bKey = false;
		SQObjectPtr res;
		m_hVM->ToString( value, res );
		if ( ISREFCOUNTED(value._type) )
			Msg( "%s [%d]\n", res._unVal.pString->_val, value._unVal.pRefCounted->_uiRef );
		else
			Msg( "%s\n", res._unVal.pString->_val );
	}

	virtual bool BeginContained()
	{
		if ( m_bKey )
		{
			Msg( "\n" );
		}
		m_bKey = false;
		Indent();
		Msg( "{\n" );
		indent++;
		return true;
	}

	virtual void EndContained()
	{
		indent--;
		Indent();
		Msg( "}\n" );
	}

	int indent;
	HSQUIRRELVM m_hVM;
	bool m_bKey;
};

struct CSortableIterator : public CSQStateIterator
{
	CSortableIterator( HSQUIRRELVM hVM )
	{
		m_hVM = hVM;
		m_pLastKey = "";
		m_bKeyPrinted = false;
	}

	void Prefix()
	{
		for ( int i = 0; i < m_NameStack.Count(); i++ )
		{
			Msg( "%s.", m_NameStack[i] );
		}
	}

	virtual void PsuedoKey( const char *pszPsuedoKey )
	{
		m_bKeyPrinted = true;
		Prefix();
		Msg( "%s: ", pszPsuedoKey );
		m_pLastKey = pszPsuedoKey;
	}

	virtual void Key( const SQObjectPtr &key )
	{
		m_bKeyPrinted = true;
		Prefix();
		SQObjectPtr res;
		m_hVM->ToString( key, res );
		Msg( "%s = ", res._unVal.pString->_val );
		m_pLastKey = res._unVal.pString->_val;
	}

	virtual void Value( const SQObjectPtr &value )
	{
		if ( !m_bKeyPrinted )
			Prefix();
		m_bKeyPrinted = false;
		SQObjectPtr res;
		m_hVM->ToString( value, res );
		if ( ISREFCOUNTED(value._type) )
			Msg( "%s [%d]\n", res._unVal.pString->_val, value._unVal.pRefCounted->_uiRef );
		else
			Msg( "%s\n", res._unVal.pString->_val );
	}

	virtual bool BeginContained()
	{
		m_NameStack.AddToTail( m_pLastKey );
		return true;
	}

	virtual void EndContained()
	{
		m_NameStack.RemoveMultipleFromTail( 1 );
	}

	CUtlVector<const char *> m_NameStack;
	const char *m_pLastKey;
	HSQUIRRELVM m_hVM;
	bool m_bKeyPrinted;
};

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
#ifdef TODO_SQUIRREL3_PORT
class CSquirrelVirtualMachineCallStackTranslationEncoder : public CVirtualMachineCallStackTranslationEncoder
{
public:
	CSquirrelVirtualMachineCallStackTranslationEncoder( void ) : CVirtualMachineCallStackTranslationEncoder( "VSquirrel" ) { };
};
static CSquirrelVirtualMachineCallStackTranslationEncoder s_SquirrelCallStackTranslationEncoder;


CStack_Squirrel_VM_Segment_Marker::CStack_Squirrel_VM_Segment_Marker( const CCallStackMarker &stackMarker, HSQUIRRELVM hVM )
	: IStack_VM_Segment_Marker( stackMarker ), m_hVM( hVM )
{
	m_nCallStackSizeAtCreation = hVM->_callsstacksize;
}

int CStack_Squirrel_VM_Segment_Marker::StitchVMSegment( void **pTraceArray, int nCurrentEntryCount, int nMaxEntryCount, int nMarkerFoundAtIndex )
{	
	nMarkerFoundAtIndex -= 3;	//rather than editing the squirrel source code to get the stitching marker closer to the actual VM entry, we just shift it artificially.
								//the shift of -3 jumps over sq_call(), SQVM::Call(), and SQVM::Execute()
	
	if ( nMarkerFoundAtIndex < 0 ) //stitching marker not found
		return nCurrentEntryCount;

	//copy post-stitch addresses to a temp buffer as we're about to overwrite them
	int nPostStitchAddresses = nCurrentEntryCount - nMarkerFoundAtIndex;
	void **pPostStitchAddresses = (void **)stackalloc( nPostStitchAddresses * sizeof( void * ) );
	memcpy( pPostStitchAddresses, &pTraceArray[nMarkerFoundAtIndex], nPostStitchAddresses * sizeof( void * ) );

	nCurrentEntryCount = nMarkerFoundAtIndex;

	//stitch in VM entries
	SQInteger stackFramesCreatedSinceMarked = m_hVM->_callsstacksize - m_nCallStackSizeAtCreation;

	char szExpandedRelativePath[MAX_PATH];
	char *pExpandedRelativePathWrite = szExpandedRelativePath;
	if ( stackFramesCreatedSinceMarked > 1 )
	{
		V_strcpy( szExpandedRelativePath, "scripts/vscripts/" );
		pExpandedRelativePathWrite = szExpandedRelativePath + V_strlen( "scripts/vscripts/" );
	}

	for ( SQInteger i = 1; i < stackFramesCreatedSinceMarked; ++i )
	{
		if ( nCurrentEntryCount >= nMaxEntryCount )
			return nCurrentEntryCount; //return buffer maxed out

		SQStackInfos stackInfo;
		SQFunctionInfo functionInfo;
		if( SQ_SUCCEEDED(sq_stackinfos( m_hVM, i, &stackInfo )) )
		{
			if ( stackInfo.source != NULL )
			{
				if ( V_strcmp( stackInfo.source, "unnamed" ) == 0 )
				{
					stackInfo.source = NULL;
				}
				else
				{
					V_strcpy( pExpandedRelativePathWrite, stackInfo.source );
					stackInfo.source = szExpandedRelativePath;
				}
			}

			pTraceArray[nCurrentEntryCount] = s_SquirrelCallStackTranslationEncoder.EncodeAsNativePointer( stackInfo.funcname, stackInfo.source, stackInfo.line );
		}
		else if ( SQ_SUCCEEDED(sq_getfunctioninfo( m_hVM, i, &functionInfo )) )
		{
			if ( functionInfo.source != NULL )
			{
				if ( V_strcmp( functionInfo.source, "unnamed" ) == 0 )
				{
					stackInfo.source = NULL;
				}
				else
				{
					V_strcpy( pExpandedRelativePathWrite, stackInfo.source );
					stackInfo.source = szExpandedRelativePath;
				}
			}

			pTraceArray[nCurrentEntryCount] = s_SquirrelCallStackTranslationEncoder.EncodeAsNativePointer( functionInfo.name, functionInfo.source, 0 );
		}
		else
		{
			pTraceArray[nCurrentEntryCount] = s_SquirrelCallStackTranslationEncoder.EncodeAsNativePointer( NULL, NULL, 0 );
		}
		++nCurrentEntryCount;
	}

	//append post-stitch entries
	{
		if ( (nCurrentEntryCount + nPostStitchAddresses) >= nMaxEntryCount )
		{
			nPostStitchAddresses = nMaxEntryCount - nCurrentEntryCount;
		}

		if ( nPostStitchAddresses > 0 )
		{
			memcpy( &pTraceArray[nCurrentEntryCount], pPostStitchAddresses, nPostStitchAddresses * sizeof( void * ) );
			nCurrentEntryCount += nPostStitchAddresses;
		}
	}

	return nCurrentEntryCount;
}
#endif

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------

CSquirrelVM::CSquirrelVM( HSQUIRRELVM hVM /*= NULL */ ) :	m_hVM( hVM ), m_hDbg( NULL ), m_PtrMap( DefLessFunc(void *) ), m_iUniqueIdSerialNumber( 0 )
#ifndef VSQUIRREL_TEST
	, developer( "developer", true )	// Squirrel can be started in contexts where the 'developer' ConVar doesn't exist (resourcecompiler.exe via modelprocessing.dll, for example)
#else
	, developer( "developer", "1" )
#endif
{
	m_hOnCreateScopeFunc = SQ_NULL;
	m_hOnReleaseScopeFunc = SQ_NULL;
	m_hClassVector2D = SQ_NULL;
	m_hClassVector = SQ_NULL;
	m_hClassVector4D = SQ_NULL;
	m_hClassQAngle = SQ_NULL;
	m_hClassQuaternion = SQ_NULL;
	m_ErrorString = SQ_NULL;
	m_pfnOutput = NULL;
	m_pfnError = NULL;
}

bool CSquirrelVM::Init()
{
	MEM_ALLOC_CREDIT_FUNCTION();
	m_hVM = sq_open(1024);

	m_hVM->_sharedstate->m_pOwnerData = this;
	m_hVM->SetQueryBreakFn( &QueryBreak );
	// Need to make this conditional on convar or commandline [2/11/2008 tom]
	sq_enabledebuginfo( m_hVM, true );

	sq_setprintfunc( m_hVM, &PrintFunc, &ErrorFunc );
	sq_pushroottable(m_hVM);
	sqstd_register_mathlib(m_hVM);
	sqstd_register_stringlib(m_hVM);
	sqstd_seterrorhandlers(m_hVM);
	sq_pop(m_hVM,1);
	if ( IsDebug() || developer.GetInt() > 0 )
	{
		sq_enabledebuginfo( m_hVM, SQTrue );
	}
	sq_pushroottable( m_hVM);

	sq_pushstring( m_hVM, "developer", -1 );
	sq_newclosure( m_hVM, &GetDeveloper, 0 );
	sq_setnativeclosurename(m_hVM, -1, "developer" );
	sq_createslot( m_hVM, -3 );

	sq_pushstring( m_hVM, "IsWeakref", -1 );
	sq_newclosure( m_hVM, &IsWeakref, 0 );
	sq_setnativeclosurename(m_hVM, -1, "IsWeakref" );
	sq_createslot( m_hVM, -3 );

	sq_pushstring( m_hVM, "DumpObject", -1 );
	sq_newclosure( m_hVM, &DumpObject, 0 );
	sq_setnativeclosurename(m_hVM, -1, "DumpObject" );
	sq_createslot( m_hVM, -3 );

	sq_pushstring( m_hVM, "GetFunctionSignature", -1 );
	sq_newclosure( m_hVM, &GetFunctionSignature, 0 );
	sq_setnativeclosurename(m_hVM, -1, "GetFunctionSignature" );
	sq_createslot( m_hVM, -3 );

	sq_pushstring( m_hVM, "MakeNamespace", -1 );
	sq_newclosure( m_hVM, &MakeNamespace, 0 );
	sq_setnativeclosurename(m_hVM, -1, "MakeNamespace" );
	sq_createslot( m_hVM, -3 );

	sq_pop( m_hVM, 1 );

	{
		MEM_ALLOC_CREDIT_OVERRIDE_ROOT( "CSquirrelVM::m_TypeMap" );
		m_TypeMap.Init( 256 );
	}

	RegisterVector( m_hVM );
	RegisterQuat( m_hVM );
	RegisterVector4D( m_hVM );
	RegisterVector2D( m_hVM );
	RegisterQAngle( m_hVM );

	sq_pushroottable(m_hVM );
	sq_pushstring( m_hVM, "Vector", -1 );
	sq_get(m_hVM,-2); //get the function from the root table
	sq_getstackobj(m_hVM,-1,&m_hClassVector);
	sq_addref(m_hVM,&m_hClassVector);
	sq_pop(m_hVM, 2);

	sq_pushroottable(m_hVM );
	sq_pushstring( m_hVM, "Quaternion", -1 );
	sq_get(m_hVM,-2); //get the function from the root table
	sq_getstackobj(m_hVM,-1,&m_hClassQuaternion);
	sq_addref(m_hVM,&m_hClassQuaternion);
	sq_pop(m_hVM, 2);

	sq_pushroottable(m_hVM );
	sq_pushstring( m_hVM, "Vector4D", -1 );
	sq_get(m_hVM,-2); //get the function from the root table
	sq_getstackobj(m_hVM,-1,&m_hClassVector4D);
	sq_addref(m_hVM,&m_hClassVector4D);
	sq_pop(m_hVM, 2);

	sq_pushroottable(m_hVM );
	sq_pushstring( m_hVM, "Vector2D", -1 );
	sq_get(m_hVM,-2); //get the function from the root table
	sq_getstackobj(m_hVM,-1,&m_hClassVector2D);
	sq_addref(m_hVM,&m_hClassVector2D);
	sq_pop(m_hVM, 2);

	sq_pushroottable(m_hVM );
	sq_pushstring( m_hVM, "QAngle", -1 );
	sq_get(m_hVM,-2); //get the function from the root table
	sq_getstackobj(m_hVM,-1,&m_hClassQAngle);
	sq_addref(m_hVM,&m_hClassQAngle);
	sq_pop(m_hVM, 2);

	// Initialization scripts & hookup
	Run( (const char *)g_Script_init, "init.nut" );

	m_hOnCreateScopeFunc = LookupObject( "VSquirrel_OnCreateScope" );
	m_hOnReleaseScopeFunc = LookupObject( "VSquirrel_OnReleaseScope" );

	return true;
}

bool CSquirrelVM::Frame( float simTime )
{

	if ( m_hDbg )
	{
		sq_rdbg_update( m_hDbg );
		if ( !m_hDbg->IsConnected() )
			DisconnectDebugger();
	}
	return false;
}

void CSquirrelVM::Shutdown()
{
	if ( m_hVM ) 
	{
		sq_collectgarbage( m_hVM );
		sq_pushnull(m_hVM);
		sq_setroottable(m_hVM);
		DisconnectDebugger();
		sq_close( m_hVM );
		m_hVM = NULL;
	}
	{
		MEM_ALLOC_CREDIT_OVERRIDE_ROOT( "CSquirrelVM::m_TypeMap" );
		m_TypeMap.Purge();
	}
}

ScriptLanguage_t CSquirrelVM::GetLanguage()
{
	return SL_SQUIRREL;
}

const char * CSquirrelVM::GetLanguageName()
{
	return "Squirrel";
}

void CSquirrelVM::AddSearchPath( const char *pszSearchPath )
{

}

bool CSquirrelVM::ConnectDebugger()
{
	Log_Msg( LOG_VSCRIPT,  "Initializing script debugger.\n" );
	if ( !m_hDbg )
	{
		m_hDbg = sq_rdbg_init( m_hVM, 1234, SQTrue);
	}

	if ( !m_hDbg )
	{
		return false;
	}
	Log_Msg( LOG_VSCRIPT,  "\tClient debugger initialized, waiting for connection from Visual Studio...\n" );
	
#if defined( PLATFORM_WINDOWS_PC ) //launch the squirrel debugger automatically
	WinExec( "visualstudioautomation.exe -debugger_go vscripts.sqproj", SW_HIDE ); //find a visual studio instance with "vscripts.sqproj" loaded, then run it.
#endif

	//!! SUSPENDS THE APP UNTIL THE DEBUGGER CLIENT CONNECTS
	bool bResult = SQ_SUCCEEDED(sq_rdbg_waitforconnections(m_hDbg));
	Log_Msg( LOG_VSCRIPT, bResult ?  "\tConnected!\n" : "\tfailed to connect.\n" );
	return bResult;
}

void CSquirrelVM::DisconnectDebugger()
{
	if ( m_hDbg )
	{
		sq_rdbg_shutdown( m_hDbg );
		m_hDbg = NULL;
	}
}

ScriptStatus_t CSquirrelVM::Run( const char *pszScript, bool bWait /*= true */ )
{
	Assert( bWait );
	if(SQ_SUCCEEDED(sq_compilebuffer(m_hVM,pszScript,(int)V_strlen(pszScript)*sizeof(SQChar),"unnamed",1))) 
	{
		HSQOBJECT hScript;
		sq_getstackobj(m_hVM,-1, &hScript);
		sq_addref(m_hVM, &hScript );
		sq_pop(m_hVM,1);

		ScriptStatus_t result = CSquirrelVM::ExecuteFunction( (HSCRIPT)(&hScript), NULL, 0, NULL, NULL, bWait );

		sq_release( m_hVM, &hScript );

		return result;
	}
	return SCRIPT_ERROR;
}

ScriptStatus_t CSquirrelVM::Run( HSCRIPT hScript, HSCRIPT hScope /*= NULL*/, bool bWait /*= true */ )
{
	return CSquirrelVM::ExecuteFunction( hScript, NULL, 0, NULL, hScope, bWait );
}

ScriptStatus_t CSquirrelVM::Run( HSCRIPT hScript, bool bWait )
{
	Assert( bWait );
	return CSquirrelVM::Run( hScript, (HSCRIPT)NULL, bWait );
}
HSCRIPT CSquirrelVM::CompileScript( const char *pszScript, const char *pszId /*= NULL */ )
{
	MEM_ALLOC_CREDIT_SPRINTF( "CSquirrelVM::CompileScript %s", pszId );

	if ( !pszScript || !*pszScript )
	{
		return NULL;
	}

	if(SQ_SUCCEEDED(sq_compilebuffer(m_hVM,pszScript,(int)V_strlen(pszScript)*sizeof(SQChar),(pszId) ? pszId : "unnamed",1))) 
	{
		HSQOBJECT *pRet = new HSQOBJECT;
		sq_getstackobj(m_hVM,-1,pRet);
		sq_addref(m_hVM, pRet);
		sq_pop(m_hVM,1);
		return (HSCRIPT)pRet;
	}
	return NULL;
}

void CSquirrelVM::ReleaseScript( HSCRIPT hScript )
{
	ReleaseScriptObject( hScript );
}

HSCRIPT CSquirrelVM::CreateScope( const char *pszScope, HSCRIPT hParent /*= NULL */ )
{
	if ( !hParent )
	{
		hParent = (HSCRIPT)&m_hVM->_roottable;
	}

	HSQOBJECT result;
	sq_pushobject( m_hVM, m_hOnCreateScopeFunc );
	sq_pushroottable( m_hVM );
	sq_pushstring( m_hVM, pszScope, -1 );
	sq_pushobject( m_hVM, *((HSQOBJECT *)hParent) );
	if ( sq_call( m_hVM, 3, true, SQ_CALL_RAISE_ERROR ) == SQ_OK )
	{
		sq_getstackobj(m_hVM,-1,&result);
		sq_pop(m_hVM,2);
	}
	else
	{
		result = SQ_NULL;
		sq_pop(m_hVM,1);
	}

	if ( sq_isnull( result ) )
	{
		return NULL;
	}

	sq_addref(m_hVM, &result);
	HSQOBJECT *pRet = new HSQOBJECT;
	*pRet = result;
	return (HSCRIPT)pRet;
}

//-------------------------------------------------------------
//
//-------------------------------------------------------------
HSCRIPT CSquirrelVM::ReferenceScope( HSCRIPT hScript )
{
	if ( hScript == INVALID_HSCRIPT || hScript == NULL )
	{
		return NULL;
	}
	HSQOBJECT &o = *((HSQOBJECT *)hScript);
	sq_addref(m_hVM, &o);
	HSQOBJECT *pRet = new HSQOBJECT;
	*pRet = o;
	return (HSCRIPT)pRet;
}

//-------------------------------------------------------------
//
//-------------------------------------------------------------
void CSquirrelVM::ReleaseScope( HSCRIPT hScript )
{
	if ( !IsTableOrInstance( hScript ) )
	{
		return;
	}
	HSQOBJECT &o = *((HSQOBJECT *)hScript);
	if ( sq_istable(o) && ValueExists( hScript, "__vrefs" ) ) // @TODO: Optimize this, at least cache __vrefs as stringobj, maybe think of a different way to handle that problem [6/29/2009 tom]
	{
		sq_pushobject( m_hVM, m_hOnReleaseScopeFunc );
		sq_pushroottable( m_hVM );
		sq_pushobject(m_hVM, o );
		sq_call( m_hVM, 2, false, SQ_CALL_RAISE_ERROR );
		sq_pop(m_hVM,1);
	}

	ReleaseScriptObject( hScript );
}

HSQOBJECT CSquirrelVM::LookupObject( const char *pszObject, HSCRIPT hScope /*= NULL*/, bool bAddRef /*= true */, bool bNoDelegation /*= false*/ )
{
	HSQOBJECT result = { OT_NULL, NULL };
	if ( !hScope )
	{
		sq_pushroottable( m_hVM );
	}
	else
	{
		if ( !IsTableOrInstance( hScope ) )
		{
			return SQ_NULL;
		}
		sq_pushobject( m_hVM, _realval( *((HSQOBJECT *)hScope) ) );
	}
	sq_pushstring( m_hVM, pszObject, -1 );
	SQRESULT getGesult = ( bNoDelegation ) ? sq_rawget( m_hVM, -2 ) : sq_get( m_hVM, -2 );
	sq_reseterror( m_hVM );
	if ( getGesult == SQ_OK )
	{
		sq_getstackobj(m_hVM,-1,&result);
		if ( bAddRef )
			sq_addref(m_hVM, &result);
		sq_pop(m_hVM,1);
	}
	sq_pop(m_hVM,1);
	return result;
}

HSQOBJECT CSquirrelVM::LookupObject( int nKey, HSCRIPT hScope /*= NULL*/, bool bAddRef /*= true */, bool bNoDelegation /*= false*/ )
{
	HSQOBJECT result = { OT_NULL, NULL };
	if ( !hScope )
	{
		sq_pushroottable( m_hVM );
	}
	else
	{
		if ( !( IsArray( hScope ) || IsTableOrInstance( hScope ) ) )
		{
			return SQ_NULL;
		}
		sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
	}
	sq_pushinteger( m_hVM, nKey );
	SQRESULT getGesult = ( bNoDelegation ) ? sq_rawget( m_hVM, -2 ) : sq_get( m_hVM, -2 );
	sq_reseterror( m_hVM );
	if ( getGesult == SQ_OK )
	{
		sq_getstackobj(m_hVM,-1,&result);
		if ( bAddRef )
			sq_addref(m_hVM, &result);
		sq_pop(m_hVM,1);
	}
	sq_pop(m_hVM,1);
	return result;
}

HSCRIPT CSquirrelVM::LookupFunction( const char *pszFunction, HSCRIPT hScope /*= NULL */, bool bNoDelegation /*= false */ )
{
	HSQOBJECT result = LookupObject( pszFunction, hScope, true, bNoDelegation );
	if ( !sq_isnull( result ) )
	{
		if ( sq_isclosure(result) )
		{
			HSQOBJECT *pResult = new HSQOBJECT;
			*pResult = result;
			return (HSCRIPT)pResult;
		}
		sq_release( m_hVM, &result );
	}
	return NULL;
}

void CSquirrelVM::ReleaseFunction( HSCRIPT hScript )
{
	ReleaseScriptObject( hScript );
}

ScriptStatus_t CSquirrelVM::ExecuteFunction( HSCRIPT hFunction, ScriptVariant_t *pArgs, int nArgs, ScriptVariant_t *pReturn, HSCRIPT hScope /*= NULL*/, bool bWait /*= true */ )
{
	if ( hScope == INVALID_HSCRIPT )
	{
		DevWarning( "Invalid scope handed to script VM\n" );
		return SCRIPT_ERROR;
	}
	if ( m_hDbg )
	{
		extern bool g_bSqDbgTerminateScript;
		if ( g_bSqDbgTerminateScript )
		{
			DisconnectDebugger();
			g_bSqDbgTerminateScript = false;
		}
	}

	Assert( bWait );
	if ( hFunction )
	{
		HSQOBJECT &o = *((HSQOBJECT *)hFunction);
		Assert( bWait );
#ifdef DBGFLAG_ASSERT
		int oldTop = m_hVM->_top; 
#endif
		VPROF_1( "CSquirrelVM::ExecuteFunction", VPROF_BUDGETGROUP_SCRIPT, false, 0 );

		{	// custom vprof node for tracking specifically the variant-pushing part of this op
			VPROF_2( "CSquirrelVM::ExecuteFunction PushParams", VPROF_BUDGETGROUP_SCRIPT, false, 0 );

			sq_pushobject( m_hVM, o);
			if ( hScope ) 
			{
				if ( !IsTableOrInstance( hScope ) )
				{
					sq_pop(m_hVM,1);
					return SCRIPT_ERROR;
				}
				sq_pushobject( m_hVM, _realval( *((HSQOBJECT *)hScope) ) );
			}
			else
			{
				sq_pushroottable( m_hVM );
			}

			for ( int i = 0; i < nArgs; i++ )
			{
				PushVariant( pArgs[i], true );
			}
		}

		m_TimeStartExecute = Plat_FloatTime();
		if ( m_hDbg )
		{
			VPROF_2( "CSquirrelVM::ExecuteFunction m_hDbg->ResumeExecution", VPROF_BUDGETGROUP_SCRIPT, false, 0 );
			m_hDbg->ResumeExecution();
		}

#ifdef TODO_SQUIRREL3_PORT
		CStack_Squirrel_VM_Segment_Marker squirrelVMSegment( CCallStackMarker(), m_hVM );
#endif
		if (SQ_SUCCEEDED(sq_call(m_hVM,1+nArgs, ( pReturn != NULL ),SQ_CALL_RAISE_ERROR))) 
		{
			VPROF_2( "CSquirrelVM::ExecuteFunction post call", VPROF_BUDGETGROUP_SCRIPT, false, 0 );
			m_TimeStartExecute = 0.0f;
			if ( pReturn )
			{
				HSQOBJECT ret;
				sq_getstackobj(m_hVM,-1,&ret);
				if ( !ConvertToVariant( m_hVM, ret, pReturn ) )
				{
					DevMsg( "Script function returned unsupported type\n" );
				}
				sq_addref( m_hVM, &ret );
				sq_pop(m_hVM,2);
			}
			else
			{
				sq_pop(m_hVM,1);
			}
			Assert( m_hVM->_top == oldTop );
			if ( !sq_isnull( m_ErrorString ) )
			{
				VPROF("CSquirrelVM::ExecuteFunction sq_throwerror");
				if ( sq_isstring( m_ErrorString ) )
				{
					sq_throwerror( m_hVM, m_ErrorString._unVal.pString->_val );
				}
				else
				{
					sq_throwerror( m_hVM, "Internal error" );
				}
				m_ErrorString = SQ_NULL;
				return SCRIPT_ERROR;
			}
			return SCRIPT_DONE;
		}
		m_TimeStartExecute = 0.0f;
		sq_pop(m_hVM,1);
	}

	if ( pReturn )
	{
		pReturn->m_type = FIELD_VOID;
	}
	return SCRIPT_ERROR;
}

void CSquirrelVM::RegisterFunction( ScriptFunctionBinding_t *pScriptFunction )
{
	sq_pushroottable( m_hVM );
	RegisterFunctionGuts( pScriptFunction );
	sq_pop( m_hVM, 1 );
}

bool CSquirrelVM::RegisterClass( ScriptClassDesc_t *pClassDesc )
{
	MEM_ALLOC_CREDIT_OVERRIDE_ROOT_SPRINTF( "CSquirrelVM::RegisterClass %s", pClassDesc->m_pszClassname );
	COMPILE_TIME_ASSERT( sizeof(pClassDesc) == sizeof(uintp) );
	if ( m_TypeMap.Find( (uintp)pClassDesc ) != m_TypeMap.InvalidHandle() )
	{
		return true;
	}

	sq_pushroottable( m_hVM );
	sq_pushstring( m_hVM, pClassDesc->m_pszScriptName, -1 );
	if ( sq_get( m_hVM, -2 ) == SQ_OK )
	{
		sq_pop( m_hVM, 2 );
		return false;
	}
	sq_pop( m_hVM, 1 );
	sq_reseterror( m_hVM );

	if ( pClassDesc->m_pBaseDesc )
	{
		CSquirrelVM::RegisterClass( pClassDesc->m_pBaseDesc );
	}

	int top = sq_gettop(m_hVM);

	HSQOBJECT newClass;
	newClass = CreateClass( pClassDesc );
	if ( newClass != INVALID_HSQOBJECT )
	{
		sq_pushobject( m_hVM, newClass );
		if ( pClassDesc->m_pfnConstruct )
		{
			Assert( pClassDesc->m_pfnDestruct ); // ReleaseHook needs to call destructor
			sq_pushstring( m_hVM, "constructor", -1 );
			void **pUserData = (void **)sq_newuserdata(m_hVM, sizeof(void *));
			*pUserData = pClassDesc;
			sq_newclosure( m_hVM, &CallConstructor, 1 );
			sq_createslot( m_hVM, -3 );
		}

		sq_pushstring( m_hVM, "_tostring", -1 );
		sq_newclosure( m_hVM, &InstanceToString, 0 );
		sq_createslot( m_hVM, -3 );

		sq_pushstring( m_hVM, "IsValid", -1 );
		sq_newclosure( m_hVM, &InstanceIsValid, 0 );
		sq_createslot( m_hVM, -3 );

		for ( int i = 0; i < pClassDesc->m_FunctionBindings.Count(); i++ )
		{
			RegisterFunctionGuts( &pClassDesc->m_FunctionBindings[i], pClassDesc );
		}

		sq_pop( m_hVM, 1 );

		// more setup required for inheritance?
	}
	sq_settop(m_hVM, top);
	{
		MEM_ALLOC_CREDIT_OVERRIDE_ROOT( "CSquirrelVM::m_TypeMap" );
		m_TypeMap.Insert( (uintp)pClassDesc, newClass._unVal.pClass );
	}
	return true;
}

bool CSquirrelVM::CreateNativeInstance( ScriptClassDesc_t *pDesc, SQUserPointer ud,SQRELEASEHOOK hook )
{
	sq_pushobject( m_hVM, SQObjectPtr(m_TypeMap[m_TypeMap.Find((uintp)pDesc)]) );
	if(SQ_FAILED(sq_createinstance(m_hVM,-1))) 
	{
		sq_pop( m_hVM, 1 );
		return false;
	}
	sq_remove(m_hVM,-2); //removes the class
	if(SQ_FAILED(sq_setinstanceup(m_hVM,-1,ud))) 
	{
		return false;
	}
	sq_setreleasehook(m_hVM,-1,hook);
	return TRUE;
}

HSCRIPT CSquirrelVM::RegisterInstance( ScriptClassDesc_t *pDesc, void *pInstance )
{
	MEM_ALLOC_CREDIT_OVERRIDE_ROOT_SPRINTF( "CSquirrelVM::RegisterInstance %s", pDesc->m_pszScriptName );
	if ( !CSquirrelVM::RegisterClass( pDesc ) )
	{
		return NULL;
	}

	InstanceContext_t *pInstanceContext = new InstanceContext_t;
	pInstanceContext->pInstance = pInstance;
	pInstanceContext->pClassDesc = pDesc;
	pInstanceContext->name = SQ_NULL;

	if ( !CreateNativeInstance( pDesc, pInstanceContext, &ExternalInstanceReleaseHook ) )
	{
		delete pInstanceContext;
		return NULL;
	}

	HSQOBJECT hObject;
	sq_getstackobj(m_hVM,-1,&hObject);
	sq_addref( m_hVM, &hObject );
	sq_pop( m_hVM, 1 );

	HSQOBJECT *pResult = new HSQOBJECT;
	*pResult = hObject;
	return (HSCRIPT)pResult;
}

void CSquirrelVM::RemoveInstance( HSCRIPT hInstance )
{
	HSQOBJECT *pInstance = (HSQOBJECT *)hInstance;
	Assert( pInstance->_type == OT_INSTANCE );
	if ( pInstance->_type == OT_INSTANCE )
		((InstanceContext_t *)(pInstance->_unVal.pInstance->_userpointer))->pInstance = NULL;
	ReleaseScriptObject( hInstance );
}

void CSquirrelVM::SetInstanceUniqeId( HSCRIPT hInstance, const char *pszId )
{
	HSQOBJECT *pInstance = (HSQOBJECT *)hInstance;
	Assert( pInstance->_type == OT_INSTANCE );
	if ( pInstance->_type == OT_INSTANCE )
		((InstanceContext_t *)(pInstance->_unVal.pInstance->_userpointer))->name = SQString::Create( _ss(m_hVM), pszId );
}

void * CSquirrelVM::GetInstanceValue( HSCRIPT hInstance, ScriptClassDesc_t *pExpectedType )
{
	HSQOBJECT *pInstance = (HSQOBJECT *)hInstance;
	if ( pInstance->_type == OT_INSTANCE && pInstance->_unVal.pInstance->_userpointer )
	{
		InstanceContext_t *pContext = ((InstanceContext_t *)(pInstance->_unVal.pInstance->_userpointer));
		if ( !pExpectedType || pContext->pClassDesc == pExpectedType || IsClassDerivedFrom( pContext->pClassDesc, pExpectedType ) )
			return pContext->pInstance;
	}
	return NULL;
}

bool CSquirrelVM::IsClassDerivedFrom( const ScriptClassDesc_t *pDerivedClass, const ScriptClassDesc_t *pBaseClass )
{
	const ScriptClassDesc_t* pType = pDerivedClass->m_pBaseDesc;
	while ( pType )
	{
		if ( pType == pBaseClass )
			return true;

		pType = pType->m_pBaseDesc;
	}

	return false;
}

bool CSquirrelVM::GenerateUniqueKey( const char *pszRoot, char *pBuf, int nBufSize )
{
	Assert( V_strlen(pszRoot) + 32 <= nBufSize );
	V_snprintf( pBuf, nBufSize, "_%x%llx_%s", RandomInt(0, 0xfff), m_iUniqueIdSerialNumber++, pszRoot ); // random to limit key compare when serial number gets large
	return true;
}

bool CSquirrelVM::ValueExists( HSCRIPT hScope, const char *pszKey )
{
	return !sq_isnull( LookupObject( pszKey, hScope, false ) );
}

bool CSquirrelVM::SetValue( HSCRIPT hScope, const char *pszKey, const char *pszValue )
{
	if ( !hScope )
	{
		sq_pushroottable( m_hVM );
	}
	else
	{
		if ( !IsTableOrInstance( hScope ) )
		{
			return false;
		}
		sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
	}

	sq_pushstring( m_hVM, pszKey, -1 );
	sq_pushstring( m_hVM, pszValue, -1 );

	if ( !sq_isinstance( *((HSQOBJECT *)hScope) ) )
	{
		sq_createslot( m_hVM, -3 );
	}
	else
	{
		sq_set( m_hVM, -3 );
	}
	sq_pop( m_hVM, 1 );

	return true;
}

bool CSquirrelVM::SetValue( HSCRIPT hScope, const char *pszKey, const ScriptVariant_t &value )
{
	if ( !hScope )
	{
		sq_pushroottable( m_hVM );
	}
	else
	{
		if ( !IsTableOrInstance( hScope ) )
		{
			sq_throwerror( m_hVM, "Invalid type specified for SetValue" );
			return false;
		}
		sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
	}

	sq_pushstring( m_hVM, pszKey, -1 );
	if ( value.m_type == FIELD_HSCRIPT && value.m_hScript )
	{
		HSQOBJECT hObject = *((HSQOBJECT *)value.m_hScript);
		if ( sq_isinstance( hObject ) )
		{
			SQInstance *pInstance = hObject._unVal.pInstance;
			if ( pInstance->_class->_typetag && 
				( pInstance->_class->_typetag != TYPETAG_VECTOR ) && 
				( pInstance->_class->_typetag != TYPETAG_QUATERNION ) && 
				( pInstance->_class->_typetag != TYPETAG_QANGLE ) && 
				( pInstance->_class->_typetag != TYPETAG_VECTOR2D ) && 
				( pInstance->_class->_typetag != TYPETAG_VECTOR4D ) )
			{
				InstanceContext_t *pContext = (InstanceContext_t *)pInstance->_userpointer;
				if ( sq_isnull( pContext->name ) )
				{
					pContext->name = m_hVM->_stack[m_hVM->_top - 1];
				}
			}
		}
	}
	PushVariant( value, true );
	if ( !hScope || !sq_isinstance( *((HSQOBJECT *)hScope) ) )
	{
		sq_createslot( m_hVM, -3 );
	}
	else
	{
		sq_set( m_hVM, -3 );
	}
	sq_pop(m_hVM,1);

	return true;
}

bool CSquirrelVM::SetValue( HSCRIPT hScope, int nKey, const ScriptVariant_t &value )
{
	if ( !hScope )
	{
		sq_pushroottable( m_hVM );
	}
	else
	{
		if ( !( IsArray( hScope ) || IsTableOrInstance( hScope ) ) )
		{
			sq_throwerror( m_hVM, "Invalid type specified for SetValue" );
			return false;
		}
		sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
	}

	sq_pushinteger( m_hVM, nKey );
	if ( value.m_type == FIELD_HSCRIPT && value.m_hScript )
	{
		HSQOBJECT hObject = *((HSQOBJECT *)value.m_hScript);
		if ( sq_isinstance( hObject ) )
		{
			SQInstance *pInstance = hObject._unVal.pInstance;
			if ( pInstance->_class->_typetag && 
				( pInstance->_class->_typetag != TYPETAG_VECTOR ) && 
				( pInstance->_class->_typetag != TYPETAG_QUATERNION ) && 
				( pInstance->_class->_typetag != TYPETAG_QANGLE ) && 
				( pInstance->_class->_typetag != TYPETAG_VECTOR2D ) && 
				( pInstance->_class->_typetag != TYPETAG_VECTOR4D ) )
			{
				InstanceContext_t *pContext = (InstanceContext_t *)pInstance->_userpointer;
				if ( sq_isnull( pContext->name ) )
				{
					pContext->name = m_hVM->_stack[m_hVM->_top - 1];
				}
			}
		}
	}
	PushVariant( value, true );
	if ( !hScope || !( IsArray( hScope ) || sq_isinstance( *((HSQOBJECT *)hScope) ) ) )
	{
		sq_createslot( m_hVM, -3 );
	}
	else
	{
		sq_set( m_hVM, -3 );
	}
	sq_pop(m_hVM,1);

	return true;
}


void CSquirrelVM::CreateTable( ScriptVariant_t &Table )
{
	HSQOBJECT hObject;

	sq_newtable( m_hVM );
	sq_getstackobj(m_hVM, -1, &hObject );
	sq_addref( m_hVM, &hObject );

	ConvertToVariant( m_hVM, hObject, &Table );
	sq_pop( m_hVM, 1 );
}

bool CSquirrelVM::IsTable( HSCRIPT hScope )
{
	if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !sq_istable( *((HSQOBJECT *)hScope) ) )
	{
		return false;
	}

	return true;
}

int CSquirrelVM::GetNumTableEntries( HSCRIPT hScope )
{
	if ( !hScope )
	{
		sq_pushroottable( m_hVM );
	}
	else
	{
		if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !sq_istable( *((HSQOBJECT *)hScope) ) )
		{
			return 0;
		}
		sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
	}

	int nCount = sq_getsize( m_hVM, -1 );

	sq_pop( m_hVM , 1 );

	return nCount;
}

int CSquirrelVM::GetKeyValue( HSCRIPT hScope, int nIterator, ScriptVariant_t *pKey, ScriptVariant_t *pValue )
{
	HSQOBJECT KeyResult = { OT_NULL, NULL };
	HSQOBJECT ValueResult = { OT_NULL, NULL };

	if ( !hScope )
	{
		sq_pushroottable( m_hVM );
	}
	else
	{
		if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !( sq_istable( *((HSQOBJECT *)hScope) ) || sq_isinstance( *((HSQOBJECT *)hScope) ) || sq_isarray( *((HSQOBJECT *)hScope) ) ) )
		{
			return -1;
		}
		sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
	}

	SQInteger nReturnValue;

	sq_pushinteger(m_hVM, nIterator);

	if ( SQ_SUCCEEDED(sq_next(m_hVM,-2) ) )
	{
		sq_getstackobj(m_hVM,-2, &KeyResult );
		sq_getstackobj(m_hVM,-1, &ValueResult );
		sq_addref( m_hVM,&KeyResult );
		sq_addref( m_hVM,&ValueResult );

		ConvertToVariant( m_hVM, KeyResult, pKey );
		ConvertToVariant( m_hVM, ValueResult, pValue );

		sq_pop(m_hVM,2); //pops key and val before the nex iteration

		sq_getinteger(m_hVM, -1, &nReturnValue);
	}
	else
	{
		nReturnValue = -1;
	}
	sq_pop( m_hVM, 1 ); //pops the null iterator
	sq_pop( m_hVM, 1 );

	return nReturnValue;
}

int CSquirrelVM::GetKeyValue2( HSCRIPT hScope, int nIterator, ScriptVariant_t *pKey, ScriptVariant_t *pValue )
{
	HSQOBJECT KeyResult = { OT_NULL, NULL };
	HSQOBJECT ValueResult = { OT_NULL, NULL };

	if ( !hScope )
	{
		sq_pushroottable( m_hVM );
	}
	else
	{
		if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !( sq_istable( *((HSQOBJECT *)hScope) ) || sq_isinstance( *((HSQOBJECT *)hScope) ) || sq_isarray( *((HSQOBJECT *)hScope) ) ) )
		{
			return -1;
		}
		sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
	}

	HSQOBJECT valueClass = { OT_NULL, NULL };
	if ( SQ_SUCCEEDED( sq_getclass( m_hVM, -1 ) ) )
	{
		sq_getstackobj(m_hVM,-1, &valueClass );
	}

	SQInteger nReturnValue;

	sq_pushinteger(m_hVM, nIterator);

	if ( SQ_SUCCEEDED(sq_next(m_hVM,-2) ) )
	{
		sq_getstackobj(m_hVM,-2, &KeyResult );
		sq_getstackobj(m_hVM,-1, &ValueResult );
		sq_addref( m_hVM,&KeyResult );
		sq_addref( m_hVM,&ValueResult );

		ConvertToVariant( m_hVM, KeyResult, pKey );
		ConvertToVariant( m_hVM, ValueResult, pValue );

		sq_pop(m_hVM,2); //pops key and val before the nex iteration

		sq_getinteger(m_hVM, -1, &nReturnValue);
	}
	else
	{
		nReturnValue = -1;
	}
	sq_pop( m_hVM, 1 ); //pops the null iterator
	sq_pop( m_hVM, 1 );

	return nReturnValue;
}

#include "serverhooks.h"
EXPORT_SERVER_REGISTRY()

static ServerHooks::CNamedPoint s_GetValue( "CSquirrelVM::GetValue", ServerHooks::Type::Address,
	ServerHooks::Type::Bool, ServerHooks::CParameter{ ServerHooks::Type::Address, ServerHooks::Pass::Pointer },
	ServerHooks::CParameter{ ServerHooks::Type::String, ServerHooks::Pass::Pointer },
	ServerHooks::CParameter{ ServerHooks::Type::Object, ServerHooks::Pass::Pointer } );

bool CSquirrelVM::GetValue( HSCRIPT hScope, const char *pszKey, ScriptVariant_t *pValue )
{
	return s_GetValue.Invoke( [&]() -> bool
	{
	HSQOBJECT result = LookupObject( pszKey, hScope );
	if ( ConvertToVariant( m_hVM, result, pValue ) && !sq_isnull( result ) )
	{
		return true;
	}
	__Release( result._type, result._unVal );
	return false;
	}, this, hScope, pszKey, pValue );
}

bool CSquirrelVM::GetValue( HSCRIPT hScope, int nKey, ScriptVariant_t *pValue )
{
	HSQOBJECT result = LookupObject( nKey, hScope );
	if ( ConvertToVariant( m_hVM, result, pValue ) && !sq_isnull( result ) )
	{
		return true;
	}
	__Release( result._type, result._unVal );
	return false;
}

bool CSquirrelVM::GetScalarValue( HSCRIPT hScope, ScriptVariant_t *pValue ) 
{
	HSQOBJECT *pHsq = (HSQOBJECT *)hScope;
	if (!pHsq)
	{
		*pValue = ScriptVariant_t();
		return false;
	}

	return ( ConvertToVariant( m_hVM, *pHsq, pValue ) );
}

bool CSquirrelVM::ClearValue( HSCRIPT hScope, const char *pszKey )
{
	if ( !hScope )
	{
		sq_pushroottable( m_hVM );
	}
	else
	{
		if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !sq_istable( *((HSQOBJECT *)hScope) ) )
		{
			return false;
		}
		sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
	}
	sq_pushstring( m_hVM, pszKey, -1 );
	sq_deleteslot( m_hVM, -2, false );
	sq_pop(m_hVM,1);
	return false;
}

void CSquirrelVM::ReleaseValue( ScriptVariant_t &value )
{
	if ( value.m_type == FIELD_HSCRIPT )
	{
		if ( value.m_hScript && value.m_hScript != INVALID_HSCRIPT )
		{
			sq_release( m_hVM, (HSQOBJECT *)value.m_hScript );
			delete ((HSQOBJECT *)value.m_hScript);
		}
		value.m_type = FIELD_VOID;
		value.m_int64 = 0LL;
	}
	else
	{
		value.Free();
	}
}

bool CSquirrelVM::RaiseException( const char *pszExceptionText )
{
	m_ErrorString = SQString::Create( m_hVM->_sharedstate, pszExceptionText );
	return true;
}

void CSquirrelVM::CreateArray( ScriptVariant_t &Array )
{
	HSQOBJECT hObject;

	sq_newarray( m_hVM, 0 );
	sq_getstackobj(m_hVM, -1, &hObject );
	sq_addref( m_hVM, &hObject );

	ConvertToVariant( m_hVM, hObject, &Array );
	sq_pop( m_hVM, 1 );
}

bool CSquirrelVM::IsArray( HSCRIPT hScope )
{
	if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !sq_isarray( *((HSQOBJECT *)hScope) ) )
	{
		return false;
	}

	return true;
}

int CSquirrelVM::GetArrayCount( HSCRIPT hScope )
{
	if ( !IsArray( hScope ) )
	{
		return 0;
	}

	sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );

	int nCount = sq_getsize( m_hVM, -1 );

	sq_pop( m_hVM , 1 );

	return nCount;
}

int CSquirrelVM::ArrayAddToTail( HSCRIPT hScope, const ScriptVariant_t &value )
{
	if ( !hScope || !IsArray( hScope ) )
	{
		sq_throwerror( m_hVM, "Invalid type specified for SetValue" );
		return -1;
	}

	sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );

	if ( value.m_type == FIELD_HSCRIPT && value.m_hScript )
	{
		HSQOBJECT hObject = *((HSQOBJECT *)value.m_hScript);
		if ( sq_isinstance( hObject ) )
		{
			SQInstance *pInstance = hObject._unVal.pInstance;
			if ( pInstance->_class->_typetag && 
				( pInstance->_class->_typetag != TYPETAG_VECTOR ) && 
				( pInstance->_class->_typetag != TYPETAG_QUATERNION ) && 
				( pInstance->_class->_typetag != TYPETAG_QANGLE ) && 
				( pInstance->_class->_typetag != TYPETAG_VECTOR2D ) && 
				( pInstance->_class->_typetag != TYPETAG_VECTOR4D ) )
			{
				InstanceContext_t *pContext = (InstanceContext_t *)pInstance->_userpointer;
				if ( sq_isnull( pContext->name ) )
				{
					pContext->name = m_hVM->_stack[m_hVM->_top - 1];
				}
			}
		}
	}

	PushVariant( value, true );

	sq_arrayappend( m_hVM, -2 );
	sq_pop( m_hVM, 1 );

	return true;
}

HSCRIPT CSquirrelVM::GetRootTable()
{
	sq_addref( m_hVM, &m_hVM->_roottable );
	HSQOBJECT *pRet = new HSQOBJECT;
	*pRet = m_hVM->_roottable;
	return (HSCRIPT)pRet;
}

HSCRIPT CSquirrelVM::CopyHandle( HSCRIPT h )
{
	HSQOBJECT *pRet = new HSQOBJECT;
	*pRet = *((HSQOBJECT *)h);
	sq_addref( m_hVM, pRet );
	return (HSCRIPT)pRet;
}

int CSquirrelVM::GetIdentity( HSCRIPT h )
{
	HSQOBJECT *pObj = (HSQOBJECT*)h;
	if ( pObj && !sq_isnull( *pObj ) )
	{
		return (int)pObj->_unVal.nInteger;
	}
	return 0;
}

void CSquirrelVM::DumpState()
{
	CScopedIterator iter( m_hVM );
	m_hVM->_sharedstate->Iterate( m_hVM, &iter );
}

void CSquirrelVM::ReadState( CUtlBuffer *pBuffer )
{
#ifdef TODO_SQUIRREL3_SERIALIZATION
#ifdef VSQUIRREL_DEBUG_SERIALIZATION
#ifdef VSQUIRREL_DEBUG_SERIALIZATION_HEAPCHK
	g_pMemAlloc->CrtCheckMemory();
	int flags = g_pMemAlloc->CrtSetDbgFlag( _CRTDBG_REPORT_FLAG );
	g_pMemAlloc->CrtSetDbgFlag( flags | _CRTDBG_DELAY_FREE_MEM_DF | _CRTDBG_CHECK_ALWAYS_DF | _CRTDBG_CHECK_CRT_DF );
#endif
	Msg( "BEGIN READ\n" );
#endif

	if ( pBuffer->GetInt() != SAVEVERSION )
	{
		DevMsg( "Incompatible script version\n" );
		return;
	}
	sq_collectgarbage( m_hVM );
	m_hVM->_sharedstate->_gc_disableDepth++;
	m_pBuffer = pBuffer;
	int64 uniqueIdSerialNumber = m_pBuffer->GetInt64();
	m_iUniqueIdSerialNumber = MAX( m_iUniqueIdSerialNumber, uniqueIdSerialNumber );
	Verify( pBuffer->GetInt() == OT_THREAD );
	m_PtrMap.Insert( pBuffer->GetPtr(), m_hVM );
	ReadVM( m_hVM );
	m_pBuffer = NULL;
	m_PtrMap.Purge();
	m_hVM->_sharedstate->_gc_disableDepth--;
	sq_collectgarbage( m_hVM );

#ifdef VSQUIRREL_DEBUG_SERIALIZATION_HEAPCHK
	g_pMemAlloc->CrtSetDbgFlag( flags );
#endif
#endif
}

void CSquirrelVM::CollectGarbage( const char *pszResurrected, bool bWarnResurrected )
{
	if ( !pszResurrected )
	{
		sq_collectgarbage( m_hVM );
	}
	else
	{
		sq_pushroottable( m_hVM );
		sq_pushstring( m_hVM, pszResurrected, -1 );
		sq_resurrectunreachable( m_hVM );
		if ( sq_gettype( m_hVM, sq_gettop( m_hVM ) ) != OT_NULL )
		{
			sq_createslot( m_hVM, -3 );
			sq_pop( m_hVM, 1 );

			if ( bWarnResurrected )
			{
				Run( CFmtStr( "FindCircularReferences( %s )", pszResurrected ) );
			}
		}
		else
		{
			sq_pop( m_hVM, 3 );
		}
	}
}

void CSquirrelVM::SetOutputCallback( ScriptOutputFunc_t pFunc )
{
	m_pfnOutput = pFunc;
}

void CSquirrelVM::SetErrorCallback( ScriptErrorFunc_t pFunc )
{
	m_pfnError = pFunc;
}

bool CSquirrelVM::SetDebugHook( SQDEBUGHOOK pfnHook )
{
	if ( m_hVM->_debughook )
	{
		AssertMsg( false, CFmtStr( "Tried to set debughook %p to vm %p|%p but %p was already registered.",
			pfnHook, m_hVM, m_hVM->_debughook_native, &m_hVM->_debughook_closure ).Access() );
		return false;
	}
	else
	{
		sq_setnativedebughook( m_hVM, pfnHook );
		return true;
	}
}

bool CSquirrelVM::ClearDebugHook( SQDEBUGHOOK pfnHook )
{
	AssertMsg( m_hVM->_debughook , CFmtStr( "Tried to clear squirrel debughook on vm %p but none is registered.", m_hVM ).Access() );
	if ( m_hVM->_debughook && m_hVM->_debughook_native == pfnHook )
	{
		sq_setnativedebughook( m_hVM, NULL );
		return true;
	}
	else
		return false;
}

void CSquirrelVM::PrintFunc( HSQUIRRELVM m_hVM,const SQChar* s,... )
{
	char string[2048];
	va_list		argptr;
	va_start (argptr,s);
	V_vsnprintf (string,sizeof(string),s,argptr);
	va_end (argptr);

	char szCleanString[2048];
	V_RemoveFormatSpecifications( string, szCleanString, ARRAYSIZE( szCleanString ) );

	// commenting out because it doesnt handle embedded \n's or non-trailing \n's on previous calls at all
	// which makes the output a mess - we should go back and add \n parsing and header insertion after
	// but im not going to do that now   - dc
// 	char szOutputString[2048];
// 	V_snprintf( szOutputString, ARRAYSIZE( szOutputString ), "VSCRIPT: %s", szCleanString );

	Log_Msg( LOG_VSCRIPT, ScriptMsgColor, "%s", szCleanString );

	if ( ((CSquirrelVM *)(m_hVM->_sharedstate->m_pOwnerData))->m_pfnOutput )
	{
		(*(((CSquirrelVM *)(m_hVM->_sharedstate->m_pOwnerData))->m_pfnOutput))( szCleanString );
	}
}

void CSquirrelVM::ErrorFunc( HSQUIRRELVM m_hVM,const SQChar* s,... )
{
	char string[2048];
	va_list		argptr;
	va_start (argptr,s);
	V_vsnprintf (string,sizeof(string),s,argptr);
	va_end (argptr);

	char szCleanString[2048];
	V_RemoveFormatSpecifications( string, szCleanString, ARRAYSIZE( szCleanString ) );

	Log_Warning( LOG_VSCRIPT, "%s", szCleanString );

#ifdef TODO_SQUIRREL3_PORT
	if (Plat_IsInTestMode())
	{	// dont just print if we are a test...
		AssertMsg1(0,"Testmode Script fail: \"%s\"", string);
	}
#endif
	if ( ((CSquirrelVM *)(m_hVM->_sharedstate->m_pOwnerData))->m_pfnError )
	{
		(*(((CSquirrelVM *)(m_hVM->_sharedstate->m_pOwnerData))->m_pfnError))( SCRIPT_LEVEL_ERROR, szCleanString );
	}
}

SQInteger CSquirrelVM::ReleaseHook( SQUserPointer p, SQInteger size )
{
	InstanceContext_t *pInstanceContext = (InstanceContext_t *)p;
	pInstanceContext->pClassDesc->m_pfnDestruct( pInstanceContext->pInstance );
	delete pInstanceContext;
	return 0;
}

SQInteger CSquirrelVM::ExternalInstanceReleaseHook( SQUserPointer p, SQInteger size )
{
	InstanceContext_t *pInstanceContext = (InstanceContext_t *)p;
	if ( pInstanceContext->pClassDesc->m_pfnDestruct )
	{
		pInstanceContext->pClassDesc->m_pfnDestruct( pInstanceContext->pInstance );
	}
	delete pInstanceContext;
	return 0;
}

SQInteger CSquirrelVM::GetFunctionSignature( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	if ( sa.GetParamCount() != 3 )
	{
		return 0;
	}

	HSQOBJECT hFunction = sa.GetObjectHandle( 2 );
	if ( !sq_isclosure( hFunction ) )
	{
		return 0;
	}

	std::string result;
	const char *pszName = sa.GetString( 3 );
	SQClosure *pClosure = hFunction._unVal.pClosure;
	SQFunctionProto *pProto = pClosure->_function;

	result += "function ";
	if ( pszName && *pszName )
	{
		result += pszName;
	}
	else if ( sq_isstring( pProto->_name ) )
	{
		result += pProto->_name._unVal.pString->_val;
	}
	else
	{
		result += "<unnamed>";
	}
	result += "(";

	for ( int i = 1; i < pProto->_nparameters; i++ )
	{
		if ( i != 1 )
			result += ", ";
		if ( sq_isstring( pProto->_parameters[i] ) )
		{
			result += pProto->_parameters[i]._unVal.pString->_val;
		}
		else
		{
			result += "arg";
		}
	}
	result += ")";

	sa.Return( result.c_str() );

	return 1;
}

SQInteger CSquirrelVM::MakeNamespace( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	if ( sa.GetParamCount() != 2 )
	{
		return 0;
	}

	HSQOBJECT hTable = sa.GetObjectHandle( 2 );
	if ( !sq_istable( hTable ) )
	{
		return 0;
	}

	_table(hTable)->MakeNamespace();

	return 1;
}

SQInteger CSquirrelVM::GetDeveloper( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	sa.Return( ((CSquirrelVM *)hVM->_sharedstate->m_pOwnerData)->developer.GetInt() );
	return 1;
}

SQInteger CSquirrelVM::CallConstructor( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	int nActualParams = sa.GetParamCount();
	ScriptClassDesc_t *pClassDesc = *((ScriptClassDesc_t **)sa.GetUserData( nActualParams ));
	InstanceContext_t *pInstanceContext = new InstanceContext_t;
	pInstanceContext->pInstance = pClassDesc->m_pfnConstruct();
	pInstanceContext->pClassDesc = pClassDesc;
	sq_setinstanceup(hVM, 1, pInstanceContext);
	sq_setreleasehook( hVM, 1, &ReleaseHook );
	return 0;
}

SQInteger CSquirrelVM::TranslateCall( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	int nActualParams = sa.GetParamCount();
	ScriptFunctionBinding_t *pVMScriptFunction = *((ScriptFunctionBinding_t **)sa.GetUserData( nActualParams ));
	int nFormalParams = pVMScriptFunction->m_desc.m_Parameters.Count();
	CUtlVectorFixed<ScriptVariant_t, 14> params;
	ScriptVariant_t returnValue;
	bool bCallFree = false;

	params.SetCount( nFormalParams );

	int i = 0;

	if ( nActualParams )
	{
		int iLimit = MIN( nActualParams, nFormalParams );
		ScriptDataType_t *pCurParamType = pVMScriptFunction->m_desc.m_Parameters.Base();
		for ( i = 0; i < iLimit; i++, pCurParamType++ )
		{
			switch ( *pCurParamType )
			{
			case FIELD_FLOAT:		params[i] = sa.GetFloat( i + 2 ); break;
			case FIELD_CSTRING:		params[i] = sa.GetString( i + 2 ); break;	
			case FIELD_VECTOR2D:		
				{
					Vector2D *pVector = (Vector2D *)sa.GetInstanceUp( i + 2, TYPETAG_VECTOR2D );
					if ( pVector )
					{
						params[i] = pVector;
						break;
					}
					else
					{
						sq_throwerror( hVM, "Vector2D argument expected" );
						return SQ_ERROR;
					}
				}
			case FIELD_VECTOR:		
				{
					Vector *pVector = (Vector *)sa.GetInstanceUp( i + 2, TYPETAG_VECTOR );
					if ( pVector )
					{
						params[i] = pVector;
						break;
					}
					else
					{
						sq_throwerror( hVM, "Vector argument expected" );
						return SQ_ERROR;
					}
				}
#ifdef TODO_SQUIRREL3_PORT
			case FIELD_VECTOR4D:		
				{
					Vector4D *pVector = (Vector4D *)sa.GetInstanceUp( i + 2, TYPETAG_VECTOR4D );
					if ( pVector )
					{
						params[i] = pVector;
						break;
					}
					else
					{
						sq_throwerror( hVM, "Vector4D argument expected" );
						return SQ_ERROR;
					}
				}
#endif
			case FIELD_QANGLE:		
				{
					QAngle *pQAngle = (QAngle *)sa.GetInstanceUp( i + 2, TYPETAG_QANGLE );
					if ( pQAngle )
					{
						params[i] = pQAngle;
						break;
					}
					else
					{
						sq_throwerror( hVM, "QAngle argument expected" );
						return SQ_ERROR;
					}
				}
			case FIELD_QUATERNION:		
				{
					Quaternion *pQuaternion = (Quaternion *)sa.GetInstanceUp( i + 2, TYPETAG_QUATERNION );
					if ( pQuaternion )
					{
						params[i] = pQuaternion;
						break;
					}
					else
					{
						sq_throwerror( hVM, "Quaternion argument expected" );
						return SQ_ERROR;
					}
				}
			case FIELD_EHANDLE:		params[i] = CBaseHandle::UnsafeFromIndex( ( int )sa.GetEHandle( i + 2 ).handle ); break;
#ifdef TODO_SQUIRREL3_PORT
			case FIELD_UTLSTRINGTOKEN: 
				if ( sa.GetType( i + 2 ) == OT_STRING )
				{
					params[i] = MakeStringToken( sa.GetString( i + 2 ) ); 
				}
				else
				{
					CUtlStringToken t;
					t.m_nHashCode = sa.GetUtlStringToken( i + 2 ).hash;
					params[i] = t;
				}
				break;
#endif
			case FIELD_INTEGER:		params[i] = (int)sa.GetInt( i + 2 ); break;
			case FIELD_BOOLEAN:		params[i] = sa.GetBool( i + 2 ); break;
			case FIELD_CHARACTER:	params[i] = sa.GetString( i + 2 )[0]; break;
			case FIELD_POSITIVEINTEGER_OR_NULL:
				{
					int iValue = (int)sa.GetInt( i + 2 );
					params[i] = MAX( iValue, 0 );
					break;
				}
			case FIELD_HSCRIPT:
				{
					HSQOBJECT object = sa.GetObjectHandle( i+2 );
					if ( object._type == OT_NULL)
					{
						params[i] = (HSCRIPT)NULL;
					}
					else
					{
						HSQOBJECT *pObject = ( HSQOBJECT * )malloc( sizeof( HSQOBJECT ) );
						*pObject = object;
						params[i] = (HSCRIPT)pObject;
						params[i].m_flags |= SV_FREE;
						bCallFree = true;
					}
					break;
				}
			case FIELD_VARIANT:
				{
					HSQOBJECT object = sa.GetObjectHandle( i+2 );
					ConvertToVariant( hVM, object, &params[i] );
					break;
				}

			default:				
				Assert( 0 );
				break;
			}
		}
	}

#ifdef _DEBUG
	for ( ; i < nFormalParams; i++ )
	{
		Assert( params[i].IsNull() );
	}
#endif

	InstanceContext_t *pContext;
	void *pObject;

	if ( pVMScriptFunction->m_flags & SF_MEMBER_FUNC )
	{
		pContext = (InstanceContext_t *)sa.GetInstanceUp(1,0);

		if ( !pContext )
		{
			sq_throwerror( hVM, "Accessed null instance" );
			return SQ_ERROR;
		}

		pObject = pContext->pInstance;

		if ( !pObject )
		{
			sq_throwerror( hVM, "Accessed null instance" );
			return SQ_ERROR;
		}

		if ( pContext->pClassDesc->pHelper )
		{
			pObject = pContext->pClassDesc->pHelper->GetProxied( pObject, pVMScriptFunction );
		}

		if ( !pObject )
		{
			sq_throwerror( hVM, "Accessed null instance" );
			return SQ_ERROR;
		}
	}
	else
	{
		pObject = NULL;
	}

	{
		// make a node with the called function's name
		VPROF_2( pVMScriptFunction->m_desc.m_pszFunction, VPROF_BUDGETGROUP_SCRIPT, false, 0 );
		(*pVMScriptFunction->m_pfnBinding)( pVMScriptFunction->m_pFunction, pObject, params.Base(), params.Count(), ( pVMScriptFunction->m_desc.m_ReturnType != FIELD_VOID ) ? &returnValue : NULL );
	}


	switch ( pVMScriptFunction->m_desc.m_ReturnType )
	{
	case FIELD_VOID:
		break;
	case FIELD_POSITIVEINTEGER_OR_NULL:
		{
			int iReturnValueToScript = (int)returnValue;
			if ( iReturnValueToScript > 0 )
				sa.Return( iReturnValueToScript );
			else
				sq_pushnull( hVM );
			break;
		}
	default:
		switch ( returnValue.m_type )
		{
		case FIELD_FLOAT:		sa.Return( (float)returnValue ); break;
		case FIELD_CSTRING:		sa.Return( (const char *)returnValue ); break;
		case FIELD_VECTOR2D:		
			{
				sq_pushobject( hVM, ((CSquirrelVM *)hVM->_sharedstate->m_pOwnerData)->m_hClassVector2D );
				sq_createinstance( hVM, -1 );
				sq_setinstanceup( hVM, -1, (SQUserPointer)returnValue.m_pData );
				sq_setreleasehook( hVM, -1, &Vector2DRelease );
				sq_remove( hVM, -2 );
				break;
			}
		case FIELD_VECTOR:		
			{
				sq_pushobject( hVM, ((CSquirrelVM *)hVM->_sharedstate->m_pOwnerData)->m_hClassVector );
				sq_createinstance( hVM, -1 );
				sq_setinstanceup( hVM, -1, (SQUserPointer)returnValue.m_pVector );
				sq_setreleasehook( hVM, -1, &VectorRelease );
				sq_remove( hVM, -2 );
				break;
			}
#ifdef TODO_SQUIRREL3_PORT
		case FIELD_VECTOR4D:		
			{
				sq_pushobject( hVM, ((CSquirrelVM *)hVM->_sharedstate->m_pOwnerData)->m_hClassVector4D );
				sq_createinstance( hVM, -1 );
				sq_setinstanceup( hVM, -1, (SQUserPointer)returnValue.m_pData );
				sq_setreleasehook( hVM, -1, &Vector4DRelease );
				sq_remove( hVM, -2 );
				break;
			}
#endif
		case FIELD_QANGLE:		
			{
				sq_pushobject( hVM, ((CSquirrelVM *)hVM->_sharedstate->m_pOwnerData)->m_hClassQAngle );
				sq_createinstance( hVM, -1 );
				sq_setinstanceup( hVM, -1, (SQUserPointer)returnValue.m_pData );
				sq_setreleasehook( hVM, -1, &QAngleRelease );
				sq_remove( hVM, -2 );
				break;
			}
		case FIELD_QUATERNION:		
			{
				sq_pushobject( hVM, ((CSquirrelVM *)hVM->_sharedstate->m_pOwnerData)->m_hClassQuaternion );
				sq_createinstance( hVM, -1 );
				sq_setinstanceup( hVM, -1, (SQUserPointer)returnValue.m_pData );
				sq_setreleasehook( hVM, -1, &QuatRelease );
				sq_remove( hVM, -2 );
				break;
			}
		case FIELD_INTEGER:		sa.Return( (int)returnValue ); break;
		case FIELD_BOOLEAN:		sa.Return( (bool)returnValue ); break;
		case FIELD_CHARACTER:	Assert( 0 ); sq_pushnull( hVM ); break;
		case FIELD_EHANDLE:		{ SQEHandle h = { returnValue.m_hEntity }; sa.Return( h ); break; }
#ifdef TODO_SQUIRREL3_PORT
		case FIELD_UTLSTRINGTOKEN:
			{
				SQUtlStringToken t = { returnValue.m_utlStringToken }; sa.Return( t ); break;
			}
			break;
#endif 							
		case FIELD_HSCRIPT:
			{
				if ( returnValue.m_hScript )
				{
					sq_pushobject( hVM, *((HSQOBJECT *)returnValue.m_hScript) );
					if ( pVMScriptFunction->m_desc.m_ReturnType == FIELD_HSCRIPT_NEW_INSTANCE )
					{
						sq_release( hVM, ((HSQOBJECT *)returnValue.m_hScript) );
					}
				}
				else
				{
					sq_pushnull( hVM );
				}
				break;
			}
		default:				sq_pushnull( hVM ); break;
		}
	}

	if ( bCallFree )
	{
		for ( i = 0; i < params.Count(); i++ )
		{
			params[i].Free();
		}
	}

	if ( !sq_isnull( ((CSquirrelVM *)hVM->_sharedstate->m_pOwnerData)->m_ErrorString ) )
	{
		if ( sq_isstring( ((CSquirrelVM *)hVM->_sharedstate->m_pOwnerData)->m_ErrorString ) )
		{
			sq_throwerror( hVM, ((CSquirrelVM *)hVM->_sharedstate->m_pOwnerData)->m_ErrorString._unVal.pString->_val );
		}
		else
		{
			sq_throwerror( hVM, "Internal error" );
		}
		((CSquirrelVM *)hVM->_sharedstate->m_pOwnerData)->m_ErrorString = SQ_NULL;
		return SQ_ERROR;
	}

	return ( pVMScriptFunction->m_desc.m_ReturnType != FIELD_VOID );
}

int CSquirrelVM::QueryBreak( HSQUIRRELVM hVM )
{
	// This timeout is being increased because it was triggering frequent intermittent failures during unit tests.
	// This is intended as an interim solution.
	const float ARBITRARY_TIMEOUT = 0.1f;
	CSquirrelVM *pVM = ((CSquirrelVM *)hVM->_sharedstate->m_pOwnerData);
	if ( !(pVM->m_hDbg && pVM->m_hDbg->IsConnected()) && pVM->m_TimeStartExecute != 0.0f && Plat_FloatTime() - pVM->m_TimeStartExecute > ARBITRARY_TIMEOUT )
	{
		DevMsg( "Script running too long, terminating\n" );
		// @TODO: Mark the offending closure so that it won't be executed again [5/13/2008 tom]
		return SQ_QUERY_BREAK;
	}
	return SQ_QUERY_CONTINUE;
}

SQInteger CSquirrelVM::InstanceToString( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	InstanceContext_t *pContext = (InstanceContext_t *)sa.GetInstanceUp(1,0);
	char szBuf[64];

	if ( pContext && pContext->pInstance && pContext->pClassDesc->pHelper && pContext->pClassDesc->pHelper->ToString( pContext->pInstance, szBuf, ARRAYSIZE(szBuf) ) )
	{
		sa.Return( szBuf );
	}
	else
	{
		HSQOBJECT hInstance = sa.GetObjectHandle( 1 );
		sq_pushstring( hVM, CFmtStr( "(instance : 0x%p)", (void*)(size_t)_rawval(hInstance) ).Access(), -1 );
	}
	return 1;
}

SQInteger CSquirrelVM::InstanceIsValid( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	InstanceContext_t *pContext = (InstanceContext_t *)sa.GetInstanceUp(1,0);
	sq_pushbool( hVM, ( pContext && pContext->pInstance ) );
	return 1;
}

SQInteger CSquirrelVM::IsWeakref( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	if ( sa.GetParamCount() != 3 )
	{
		return 0;
	}

	HSQOBJECT hContainer = sa.GetObjectHandle( 2 );
	HSQOBJECT hKey = sa.GetObjectHandle( 3 );
	SQObjectPtr obj;
	bool result = false;

	if ( sq_istable( hContainer ) )
	{
		if ( _table(hContainer)->GetIncludingWeakref( hKey, obj) )
		{
			result = sq_isweakref( obj );
		}
	}
	else if ( sq_isarray( hContainer ) && sq_isinteger( hKey ) )
	{
		if ( _array(hContainer)->GetIncludingWeakref(_integer(hKey), obj ) )
		{
			result = sq_isweakref( obj );
		}
	}

	sa.Return( result );

	return 1;
}


SQInteger CSquirrelVM::DumpObject( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	if ( sa.GetParamCount() !=  2 )
	{
		return 0;
	}

	HSQOBJECT obj = sa.GetObjectHandle( 2 );

	CScopedIterator iterator(hVM);
	iterator.Value( obj );
	if ( sq_isrefcounted( obj ) )
	{
		iterator.BeginContained();
		_refcounted(obj)->Iterate( &iterator );
		iterator.EndContained();
	}

	SQCollectable *t = hVM->_sharedstate->_gc_chain;
	while(t) 
	{
		t->UnMark();
		t = t->_next;
	}

	return 1;
}

HSQOBJECT CSquirrelVM::CreateClass( ScriptClassDesc_t *pDesc )
{
	int oldtop = sq_gettop(m_hVM);
	sq_pushroottable(m_hVM);
	sq_pushstring(m_hVM,pDesc->m_pszScriptName,-1);
	if (pDesc->m_pBaseDesc)
	{
		sq_pushstring(m_hVM,pDesc->m_pBaseDesc->m_pszScriptName,-1);
		if (SQ_FAILED(sq_get(m_hVM,-3))) 
		{ // Make sure the base exists if specified by baseName.
			sq_settop(m_hVM,oldtop);
			return INVALID_HSQOBJECT;
		}
	}

	if (SQ_FAILED(sq_newclass(m_hVM,pDesc->m_pBaseDesc ? 1 : 0))) 
	{ // Will inherit from base class on stack from sq_get() above.
		sq_settop(m_hVM,oldtop);
		return INVALID_HSQOBJECT;
	}
	HSQOBJECT hObject;
	sq_getstackobj(m_hVM,-1, &hObject);
	sq_addref(m_hVM, &hObject);
	sq_settypetag(m_hVM,-1,pDesc);
	sq_createslot(m_hVM,-3);
	sq_pop(m_hVM,1);
	return hObject;
}

void CSquirrelVM::RegisterFunctionGuts( ScriptFunctionBinding_t *pScriptFunction, ScriptClassDesc_t *pClassDesc /*= NULL */ )
{
	char szTypeMask[64];

	if ( pScriptFunction->m_desc.m_Parameters.Count() > ARRAYSIZE(szTypeMask) - 1 )
	{
		AssertMsg( 0, CFmtStr( "Too many agruments for script function %s\n", pScriptFunction->m_desc.m_pszFunction ).Access() );
		return;
	}

	szTypeMask[0] = '.';
	char *pCurrent = &szTypeMask[1];
	for ( int i = 0; i < pScriptFunction->m_desc.m_Parameters.Count(); i++, pCurrent++ )
	{
		switch ( pScriptFunction->m_desc.m_Parameters[i] )
		{
		case FIELD_CSTRING:	
			*pCurrent = 's';
			break;

		case FIELD_FLOAT:
		case FIELD_INTEGER:
			*pCurrent = 'n';
			break;

		case FIELD_POSITIVEINTEGER_OR_NULL:
			*pCurrent = 'N';
			break;

		case FIELD_BOOLEAN:
			*pCurrent = 'b';
			break;

		case FIELD_VECTOR2D:
		case FIELD_VECTOR:
#ifdef TODO_SQUIRREL3_PORT
		case FIELD_VECTOR4D:
#endif
		case FIELD_QANGLE:
		case FIELD_QUATERNION:
			*pCurrent = 'x';
			break;

		case FIELD_HSCRIPT:
			*pCurrent = '.';
			break;

		case FIELD_EHANDLE:
			*pCurrent = 'h';
			break;

		case FIELD_UTLSTRINGTOKEN:	
			*pCurrent = 'k';
			break;

		case FIELD_VARIANT:
			*pCurrent = 'V';
			break;

		case FIELD_CHARACTER:
		default:
			*pCurrent = FIELD_VOID;
			AssertMsg( 0 , "Not supported" );
			break;
		}
	}
	Assert( pCurrent - szTypeMask < ARRAYSIZE(szTypeMask) - 1 );
	*pCurrent = 0;
	sq_pushstring( m_hVM, pScriptFunction->m_desc.m_pszScriptName, -1 );
	ScriptFunctionBinding_t **pVMScriptFunction = (ScriptFunctionBinding_t **)sq_newuserdata(m_hVM, sizeof(ScriptFunctionBinding_t *));
	*pVMScriptFunction = pScriptFunction;
	sq_newclosure( m_hVM, &TranslateCall, 1 );
	HSQOBJECT hFunction;
	sq_getstackobj( m_hVM, -1, &hFunction );
	sq_setnativeclosurename(m_hVM, -1, pScriptFunction->m_desc.m_pszScriptName );
	sq_setparamscheck( m_hVM, pScriptFunction->m_desc.m_Parameters.Count() + 1, szTypeMask );
	sq_createslot( m_hVM, -3 );

	if ( developer.GetInt() )
	{
		MEM_ALLOC_CREDIT_OVERRIDE_ROOT( "CSquirrelVM dev-only" );
		const char *pszHide = SCRIPT_HIDE;
		if ( !pScriptFunction->m_desc.m_pszDescription || *pScriptFunction->m_desc.m_pszDescription != *pszHide )
		{
			std::string name;
			std::string signature;

			if ( pClassDesc )
			{
				name += pClassDesc->m_pszScriptName;
				name += "::";
			}

			name += pScriptFunction->m_desc.m_pszScriptName;

			signature += FieldTypeToString( pScriptFunction->m_desc.m_ReturnType );
			signature += ' ';
			signature += name;
			signature += '(';
			for ( int i = 0; i < pScriptFunction->m_desc.m_Parameters.Count(); i++ )
			{
				if ( i != 0 )
				{
					signature += ", ";
				}

				signature+= FieldTypeToString( pScriptFunction->m_desc.m_Parameters[i] );
			}
			signature += ')';

			sq_pushobject( m_hVM, LookupObject( "RegisterFunctionDocumentation", NULL, false ) );
			sq_pushroottable( m_hVM );
			sq_pushobject( m_hVM, hFunction );
			sq_pushstring( m_hVM, name.c_str(), (SQInteger)name.length() );
			sq_pushstring( m_hVM, signature.c_str(), (SQInteger)signature.length() );
			sq_pushstring( m_hVM, pScriptFunction->m_desc.m_pszDescription, -1 );
			sq_call( m_hVM, 5, false, /*false*/ true );
			sq_pop( m_hVM, 1 );
		}
	}
}

void CSquirrelVM::ReleaseScriptObject( HSCRIPT hScript )
{
	if ( hScript )
	{
		HSQOBJECT *pScript = (HSQOBJECT *)hScript;
		sq_release( m_hVM, pScript );
		delete pScript;
	}
}

void CSquirrelVM::PushVariant( const ScriptVariant_t &value, bool bCopy /*= false */ )
{
	switch ( value.m_type )
	{
	case FIELD_VOID:		sq_pushnull( m_hVM ); break;
	case FIELD_FLOAT:		sq_pushfloat( m_hVM, value ); break;
	case FIELD_CSTRING:		sq_pushstring( m_hVM, value, V_strlen( value.m_pszString ) ); break;
	case FIELD_VECTOR2D:
		{
			// @TODO: should make a pool of these and reuse [4/22/2008 tom]
			sq_pushobject( m_hVM, m_hClassVector2D );
			sq_createinstance( m_hVM, -1 );
			if ( !bCopy )
			{
				sq_setinstanceup( m_hVM, -1, (SQUserPointer)value.m_pData );
			}
			else
			{
				sq_setinstanceup( m_hVM, -1, (SQUserPointer)new Vector2D( *(Vector2D*)value.m_pData ) );
				sq_setreleasehook( m_hVM, -1, &Vector2DRelease );
			}
			sq_remove( m_hVM, -2 );
			break;
		}
	case FIELD_VECTOR:
		{
			// @TODO: should make a pool of these and reuse [4/22/2008 tom]
			sq_pushobject( m_hVM, m_hClassVector );
			sq_createinstance( m_hVM, -1 );
			if ( !bCopy )
			{
				sq_setinstanceup( m_hVM, -1, (SQUserPointer)value.m_pVector );
			}
			else
			{
				sq_setinstanceup( m_hVM, -1, (SQUserPointer)new Vector( *value.m_pVector ) );
				sq_setreleasehook( m_hVM, -1, &VectorRelease );
			}
			sq_remove( m_hVM, -2 );
			break;
		}
#ifdef TODO_SQUIRREL3_PORT
	case FIELD_VECTOR4D:
		{
			// @TODO: should make a pool of these and reuse [4/22/2008 tom]
			sq_pushobject( m_hVM, m_hClassVector4D );
			sq_createinstance( m_hVM, -1 );
			if ( !bCopy )
			{
				sq_setinstanceup( m_hVM, -1, (SQUserPointer)value.m_pData );
			}
			else
			{
				sq_setinstanceup( m_hVM, -1, (SQUserPointer)new Vector4D( *(Vector4D*)value.m_pData ) );
				sq_setreleasehook( m_hVM, -1, &Vector4DRelease );
			}
			sq_remove( m_hVM, -2 );
			break;
		}
#endif
	case FIELD_QANGLE:
		{
			// @TODO: should make a pool of these and reuse [4/22/2008 tom]
			sq_pushobject( m_hVM, m_hClassQAngle );
			sq_createinstance( m_hVM, -1 );
			if ( !bCopy )
			{
				sq_setinstanceup( m_hVM, -1, (SQUserPointer)value.m_pData );
			}
			else
			{
				sq_setinstanceup( m_hVM, -1, (SQUserPointer)new QAngle( *(QAngle*)value.m_pData ) );
				sq_setreleasehook( m_hVM, -1, &QAngleRelease );
			}
			sq_remove( m_hVM, -2 );
			break;
		}
	case FIELD_QUATERNION:
		{
			// @TODO: should make a pool of these and reuse [4/22/2008 tom]
			sq_pushobject( m_hVM, m_hClassQuaternion );
			sq_createinstance( m_hVM, -1 );
			if ( !bCopy )
			{
				sq_setinstanceup( m_hVM, -1, (SQUserPointer)value.m_pData );
			}
			else
			{
				sq_setinstanceup( m_hVM, -1, (SQUserPointer)new Quaternion( *(Quaternion*)value.m_pData ) );
				sq_setreleasehook( m_hVM, -1, &QuatRelease );
			}
			sq_remove( m_hVM, -2 );
			break;
		}
	case FIELD_EHANDLE:		{ SQEHandle h = { value.m_hEntity }; sq_pushehandle( m_hVM, h ); break; }
#ifdef TODO_SQUIRREL3_PORT
	case FIELD_UTLSTRINGTOKEN: { SQUtlStringToken t = { value.m_utlStringToken }; sq_pushutlstringtoken( m_hVM, t ); break; }
#endif
	case FIELD_UINT64:		AssertMsg( sizeof(uint64) == sizeof(int), CFmtStr( "Trying to pack a %d-byte variant integer into a %d-byte script integer.\n", sizeof(uint64) , sizeof(int) ).Access() );
	case FIELD_UINT:
	case FIELD_INTEGER:		sq_pushinteger( m_hVM, value.m_int ); break;
	case FIELD_BOOLEAN:		sq_pushbool( m_hVM, value.m_bool ); break;
	case FIELD_CHARACTER:	{ char sz[2]; sz[0] = value.m_char; sz[1] = 0; sq_pushstring( m_hVM, sz, 1 ); break; }
	case FIELD_HSCRIPT:		if ( value.m_hScript ) sq_pushobject( m_hVM, *((HSQOBJECT *)value.m_hScript) ); else sq_pushnull( m_hVM ); break;
	default:
		AssertMsg( 0, CFmtStr( "PushVariant: Unknown variant type %d\n", value.m_type ).Access() );
	}
}

bool CSquirrelVM::ConvertToVariant( HSQUIRRELVM hVM, HSQOBJECT object, ScriptVariant_t *pReturn )
{
	VPROF_2( "CSquirrelVM::ConvertToVariant", VPROF_BUDGETGROUP_SCRIPT, false, 0 );
	switch ( object._type )
	{
	case OT_NULL:		pReturn->m_type = FIELD_VOID; break;
	case OT_EHANDLE:	*pReturn = CBaseHandle::UnsafeFromIndex( ( int )object._unVal.hEHandle.handle ); break;
#ifdef TODO_SQUIRREL3_PORT
	case OT_UTLSTRINGTOKEN:	
		{
			CUtlStringToken t;
			t.m_nHashCode = object._unVal.nStringToken.hash;
			*pReturn = t; 
			break;
		}
#endif
	case OT_INTEGER:	*pReturn = (int)object._unVal.nInteger; break;
	case OT_FLOAT:		*pReturn = object._unVal.fFloat; break;
	case OT_BOOL:		*pReturn = (object._unVal.nInteger != 0); break;
	case OT_STRING:		
		{ 
			int size = object._unVal.pString->_len + 1; 
			pReturn->m_type = FIELD_CSTRING;
			pReturn->m_pszString = new char[size]; 
			memcpy( (void *)pReturn->m_pszString, object._unVal.pString->_val, size ); 
			pReturn->m_flags |= SV_FREE;
		}
		break;

	case OT_INSTANCE:
		{
			SQUserPointer pVector;
			sq_pushobject( hVM, object );
			SQRESULT getResult = sq_getinstanceup( hVM, -1, &pVector, TYPETAG_VECTOR );
			if ( getResult == SQ_OK )
			{
				sq_poptop( hVM );
				pReturn->m_type = FIELD_VECTOR;
				pReturn->m_pVector = new Vector( *((Vector *)pVector) ); 
				pReturn->m_flags |= SV_FREE;
				break;
			}

			getResult = sq_getinstanceup( hVM, -1, &pVector, TYPETAG_QUATERNION );
			if ( getResult == SQ_OK )
			{
				sq_poptop( hVM );
				pReturn->m_type = FIELD_QUATERNION;
				pReturn->m_pData = new Quaternion( *((Quaternion *)pVector) ); 
				pReturn->m_flags |= SV_FREE;
				break;
			}

			getResult = sq_getinstanceup( hVM, -1, &pVector, TYPETAG_VECTOR2D );
			if ( getResult == SQ_OK )
			{
				sq_poptop( hVM );
				pReturn->m_type = FIELD_VECTOR2D;
				pReturn->m_pData = new Vector2D( *((Vector2D *)pVector) ); 
				pReturn->m_flags |= SV_FREE;
				break;
			}
#ifdef TODO_SQUIRREL3_PORT
			getResult = sq_getinstanceup( hVM, -1, &pVector, TYPETAG_VECTOR4D );
			if ( getResult == SQ_OK )
			{
				sq_poptop( hVM );
				pReturn->m_type = FIELD_VECTOR4D;
				pReturn->m_pData = new Vector4D( *((Vector4D *)pVector) ); 
				pReturn->m_flags |= SV_FREE;
				break;
			}
#endif
			getResult = sq_getinstanceup( hVM, -1, &pVector, TYPETAG_QANGLE );
			if ( getResult == SQ_OK )
			{
				sq_poptop( hVM );
				pReturn->m_type = FIELD_QANGLE;
				pReturn->m_pData = new QAngle( *((QAngle *)pVector) ); 
				pReturn->m_flags |= SV_FREE;
				break;
			}

			sq_poptop( hVM );
		}
		// fall through
	default:
		{
			pReturn->m_type = FIELD_HSCRIPT;
			HSQOBJECT *pObject = new HSQOBJECT;
			*pObject = object;
			pReturn->m_hScript = (HSCRIPT)pObject;
		}
	}
	return true;
}


void CSquirrelVM::WriteState( CUtlBuffer *pBuffer )
{
#ifdef TODO_SQUIRREL3_SERIALIZATION
#ifdef VSQUIRREL_DEBUG_SERIALIZATION
	Msg( "BEGIN WRITE\n" );
#endif
	m_pBuffer = pBuffer;
	sq_collectgarbage( m_hVM );

	m_pBuffer->PutInt( SAVEVERSION );
	m_pBuffer->PutInt64( m_iUniqueIdSerialNumber );
	WriteVM( m_hVM );

	m_pBuffer = NULL;

	SQCollectable *t = m_hVM->_sharedstate->_gc_chain;
	while(t) 
	{
		t->UnMark();
		t = t->_next;
	}

	m_PtrMap.Purge();
#endif
}


extern 	void Experimental_SearchFunctionProtoForAllSubProtosMatchingSourceAndLine( SQFunctionProto * const pfunc,
	sqvector< SQFunctionProto *> &outList, const SQChar *sourcefile, SQInteger linenum ) ;

// totally experimental hack at edit-and-continue functionality, by searching for every closure 
// in shared state that wraps a function prototype with the given source/line info, then directly
// replacing the function prototype pointer.
// This actually isn't the right way to do it; what we should do is compile a new closure for a function,
// then iterate over every handle to the closure we want to replace, and poke the handles' uiVal pointer,
// as if it had been relocated by the garbage collector (or replaced in the symbol table as in GOAL). 
// But I'm checking this in for a couple of days to test whether the whole idea is even feasible.
bool CSquirrelVM::Experimental_ReplaceAFunctionInSourceFileAtLine( CSquirrelVM &sideVM, 
	const char *pszSourceName, const int linenum )
{
#ifdef TODO_SQUIRREL3_PORT
	sqvector<SQObjectPtr> closures;
	closures.reserve(4);
	this->m_hVM->FindAllClosuresForFunctionBySourceAndLineNumber( closures, pszSourceName, linenum );
	// quick hack for testing a rebuild of that source

	CFmtStr scriptPath;
	scriptPath.sprintf( "scripts/vscripts/%s", pszSourceName );
	Msg( "Side-compiling %s (%s)\n", pszSourceName, scriptPath.operator const char *() );
	CUtlBuffer bufferScript;
	bool bResult = g_pFullFileSystem->ReadFile( scriptPath, "GAME", bufferScript );
	if( !bResult )
	{
		Log_Warning( LOG_VSCRIPT, "Script not found (%s) \n", scriptPath.operator const char *() );
		Assert( "Error running script" );
		return false;
	}


	HSCRIPT hScript = sideVM.CompileScript( (const char *)bufferScript.Base(), pszSourceName );
	HSQOBJECT &o = *((HSQOBJECT *)hScript);
	sqvector<SQFunctionProto *> sideclosures;
	sideclosures.reserve(4);

	struct CHackerator : public CSQStateIterator
	{
		CHackerator( HSQUIRRELVM hVM, sqvector< SQFunctionProto *> &outList, const SQChar *sourcefile, SQInteger linenum ) : 
	m_hVM(hVM), m_pszSourceFile( sourcefile ), m_nLine(linenum), m_outList(outList)	{}

	virtual void PsuedoKey( const char *pszPsuedoKey ) {};
	virtual void Key( SQObjectPtr &key ) {};
	virtual void Value( SQObjectPtr &value )
	{
		if ( value._type == OT_CLOSURE )
		{
			SQFunctionProto * const pfunc = value._unVal.pClosure->_function;
			Experimental_SearchFunctionProtoForAllSubProtosMatchingSourceAndLine( pfunc, m_outList, m_pszSourceFile, m_nLine );
		}
	}
	virtual bool BeginContained()
	{
		return true;
	}
	virtual void EndContained() {}


	const HSQUIRRELVM m_hVM;
	sqvector< SQFunctionProto *> &m_outList;
	const SQChar * const m_pszSourceFile;
	const SQInteger m_nLine;
	};

	CHackerator hack( sideVM.m_hVM, sideclosures, pszSourceName, linenum );

	if ( o._type == OT_CLOSURE )
		Experimental_SearchFunctionProtoForAllSubProtosMatchingSourceAndLine( o._unVal.pClosure->_function , sideclosures, pszSourceName, linenum );

	Assert ( sideclosures.size() <= 1 );
	if ( closures.size() > 0 && sideclosures.size() == 1 )
	{
		SQFunctionProto * const pFunc = sideclosures[0];
		// perform an evil, ridiculous switcheroo
		for ( uint qq = 0 ; qq < closures.size() ; ++qq )
		{
			__ObjAddRef(pFunc); 
			__ObjRelease(closures[qq]._unVal.pClosure->_function);
			closures[qq]._unVal.pClosure->_function = pFunc;
		}
		Log_Msg( LOG_VSCRIPT, "Replaced %d closures\n", closures.size() );
	}
#endif
	return true;
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------

bool CSquirrelVM::ForwardConsoleCommand( const CCommandContext &ctx, const CCommand &args ) 
{
	// argh, all these stricmps! oh well, it's just for debugging.
	// if we actually use this system for more than one or two commands,
	// we'll need a better means of enumerating or forwarding these 
	// requests.
	if ( V_stricmp( args[0], "script_guthrie" ) == 0 ) 
	{
		if ( args.ArgC() < 3 )
		{
			Log_Warning( LOG_VSCRIPT, "usage: script_guthrie <sourcename> <linenum>\n" );
			return false;
		}
		const char *pszSourceName = args[1];
		const int linenum = atoi(args[2]);

		return Experimental_ReplaceAFunctionInSourceFileAtLine( *this, pszSourceName, linenum );
	}
	else
	{
		Log_Warning( LOG_VSCRIPT, "Unknown vscript console command %s\n", args[0] );
		return false; 
	}
}

//-----------------------------------------------------------------------------
// Machinery for delegating a Squirrel table lookup to a C++ IScriptVM::ISquirrelMetamethodDelegate
// interface.
//-----------------------------------------------------------------------------

#pragma region IScriptVM::ISquirrelMetamethodDelegate machinery

/// A little convenience type to give the Squirrel stack actual stack semantics. It stores
/// the number of entries on the Squirrel stack when you come into a scope, and then makes 
/// sure that the necessary number are popped off when you leave that scope. You can Disable()
/// it if you need to, so that the destructor won't do anything.
/// you can set the ASSERTONCLEANUP bool to true if you want this to complain when it 
/// has to cleanup the stack (ie, if you're expecting to manage the stack yourself, and
/// just using this as a failsafe).
template < bool ASSERTONCLEANUP = true >
struct CSquirrelStackCleanerUpper
{
	inline CSquirrelStackCleanerUpper( HSQUIRRELVM v );
	inline ~CSquirrelStackCleanerUpper();
	inline void Enable()  { m_bEnabled = true;  }
	inline void Disable() { m_bEnabled = false; }

protected:
	bool m_bEnabled : 1;
	const int m_nStackSizeOnEntry : 31; // i'm assuming the stack isn't going to be more than 1,073,741,824 elements in size
	const HSQUIRRELVM m_vm;
};

/// Internal machinery for registering, registering, and delegating 
/// a _get metamethod from Squirrel. 
class CSquirrelMetamethodDelegateImpl
{
public:
	~CSquirrelMetamethodDelegateImpl();

	CSquirrelVM * const m_pSquirrelVM;
	HSQOBJECT m_sqParentObject; ///< the object to which I'm added as a slot. 
	IScriptVM::ISquirrelMetamethodDelegate * const m_pDelegate;
	const CUtlSymbol m_szSlotName;
	const bool m_bDeleteDelegateOnExit;

protected:
	inline bool CallDelegateGet( const ScriptVariant_t &pKey, ScriptVariant_t *pReturnValue );

private:
	/// Should only be constructed by CSquirrelVM::MakeSquirrelMetamethod_Get().
	CSquirrelMetamethodDelegateImpl( CSquirrelVM *pVM, 
		HSQOBJECT *hParentObject, const char *pszSlotName, 
		IScriptVM::ISquirrelMetamethodDelegate *pDelegate, bool bDeleteDelegateOnExit );

	/// the "global" function that goes into the Squirrel native closure; which in turn 
	/// thunks to the actual get() function.
	static SQInteger SqGetMetamethodThunk( HSQUIRRELVM v );

	friend class CSquirrelVM;
};


CSquirrelMetamethodDelegateImpl::CSquirrelMetamethodDelegateImpl( CSquirrelVM *pVM, 
	HSQOBJECT *hParentObject, const char *pszSlotName, IScriptVM::ISquirrelMetamethodDelegate *pDelegate, bool bDeleteDelegateOnExit )
	: m_pSquirrelVM( pVM )
	, m_sqParentObject( *hParentObject ) ///< we need to store our own handler to the parent object, because the pointer given us from the script framework may get deleted before the object itself does.
	, m_szSlotName( pszSlotName )
	, m_pDelegate( pDelegate )
	, m_bDeleteDelegateOnExit( bDeleteDelegateOnExit )
{
	Assert( m_pSquirrelVM );
	AssertMsg( hParentObject, "NULL HSCRIPT passed to ISquirrelMetamethodTable" );
	AssertMsg( pDelegate, CFmtStr( "NULL ISquirrelMetamethodDelegate registered for slot %s", pszSlotName ).Access() );
	sq_addref( m_pSquirrelVM->GetVM(), &m_sqParentObject );
}

CSquirrelMetamethodDelegateImpl::~CSquirrelMetamethodDelegateImpl()
{
	// blank out the slot name I've registered myself into,
	// so that the delegate table gets dereffed and killed
	// and nothing tries to call _get on a dead pointer.
	HSQUIRRELVM v = m_pSquirrelVM->GetVM();
	const char * const  RESTRICT pszSlotName = m_szSlotName.String();
	sq_pushobject( v, m_sqParentObject );

	// first remove the delegate table
	sq_pushstring( v, pszSlotName, -1 );
	if ( !SQ_SUCCEEDED(sq_get( v, -2 )) )
	{
		AssertMsg( false, CFmtStr( "Couldn't access the %s slot on a squirrel object which ought to have a C++ _get delegate.", pszSlotName ).Access() );
		sq_poptop( v );
	}
	else
	{
		sq_pushnull(v);
		sq_setdelegate( v, -2 );
		sq_poptop( v );
	}

	// then NULL out the slot I'm supposed to be in
	sq_pushstring( v, pszSlotName, -1 );
	sq_pushnull( v );
	if ( !SQ_SUCCEEDED( sq_set( v, -3 ) ) )
	{
		AssertMsg( false, CFmtStr( "Unable to reset slot %s on a squirrel object with _get delegate to C++.", pszSlotName ).Access() );
	}
	sq_pop( v, 1 );

	if ( m_bDeleteDelegateOnExit )
		delete m_pDelegate;

	sq_release( v, &m_sqParentObject );
}

SQInteger CSquirrelMetamethodDelegateImpl::SqGetMetamethodThunk( HSQUIRRELVM v )
{
	// Msg( "SqGetThunk, %d args\n", sq_gettop(v) );

	SQUserPointer pDelImplPtr;
	SQRESULT res = sq_getuserpointer( v, 3, &pDelImplPtr );
	if ( !SQ_SUCCEEDED(res) )
	{
		AssertMsg( false, CFmtStr( "Failed to get user pointer in CSquirrelMetamethodDelegateImpl::SqGetMetamethodThunk, squirrel error %d", res ).Access() );
		return sq_throwerror( v, "Bad user pointer passed to a ISquirrelMetamethodDelegate _get()" );
	}

	CSquirrelMetamethodDelegateImpl * RESTRICT pImp = static_cast< CSquirrelMetamethodDelegateImpl * >(pDelImplPtr);
	AssertMsg( pImp, "NULL pointer was passed to SqGetMetamethodThunk" );

	const SQChar *pszKey;
	if ( !SQ_SUCCEEDED( sq_getstring( v, 2, &pszKey ) ) )
	{
		AssertMsg( false, "Failed to sq_getstring in SqGetMetamethodThunk()" );
		return sq_throwerror( v, "Bad key string passed to a ISquirrelMetamethodDelegate _get()" );
	}

	// thunk to the proper C++ function.
	ScriptVariant_t variantReturnValue = VARIANT_NULL;
	AssertMsg( pImp->m_pSquirrelVM->GetVM() == v, "Script VM registered in a CSquirrelGetMethodRAII doesn't match the current running VM." );
	if ( pImp->m_pSquirrelVM->GetVM() == v && 
		pImp->CallDelegateGet( ScriptVariant_t( pszKey, false ), &variantReturnValue ) )
	{
		// we have a value to return. 
		pImp->m_pSquirrelVM->PushVariant( variantReturnValue, true );
		return 1; // 1 value returned on stack
	}
	else
	{ // no value to return, which we treat as a "key not found" error.
		return sq_throwerror( v, "key not found in _get()" );
	}
}

bool CSquirrelMetamethodDelegateImpl::CallDelegateGet( const ScriptVariant_t &pKey, ScriptVariant_t *pReturnValue )
{
	return m_pDelegate->Get( &pKey, pReturnValue );
}

template< bool ASSERTONCLEANUP >
inline CSquirrelStackCleanerUpper< ASSERTONCLEANUP >::CSquirrelStackCleanerUpper( HSQUIRRELVM v )
	: m_vm(v)
	, m_nStackSizeOnEntry( sq_gettop(v) )
	, m_bEnabled(true)
{
	AssertMsg( sq_gettop(v) < ( 1 << 30 ), CFmtStr( "Stack size of %d is too much for CSquirrelStackCleanerUpper to track", sq_gettop(v) ).Access() );
}

template< bool ASSERTONCLEANUP >
inline CSquirrelStackCleanerUpper< ASSERTONCLEANUP >::~CSquirrelStackCleanerUpper() RESTRICT
{
	if ( m_bEnabled )
	{
		const SQInteger ntop = sq_gettop(m_vm);
		if ( ntop > m_nStackSizeOnEntry )
		{
			AssertMsg( !ASSERTONCLEANUP, CFmtStr( "CSquirrelStackCleanerUpper failsafe triggered, shrinking stack from %d to %d",
				ntop, m_nStackSizeOnEntry ).Access() );
			sq_settop( m_vm, m_nStackSizeOnEntry );
		}
		else if ( ntop < m_nStackSizeOnEntry ) // if somehow the stack is *smaller* now, don't push additional crap back onto it to fill it up again!
		{
			AssertMsg( false, CFmtStr( "Stack size shrank from %d to %d over scope of a CSquirrelStackCleanerUpper -- previous stack size will not be restored.",
			ntop, m_nStackSizeOnEntry ).Access() );
		}
	}
}

CSquirrelMetamethodDelegateImpl * CSquirrelVM::MakeSquirrelMetamethod_Get( HSCRIPT &hParentObject,  const char *pszSlotName,  ISquirrelMetamethodDelegate *pDelegate, bool bDeleteDelegateWhenIAmDeleted  )
{
	HSQOBJECT * const pSqParentObject = ((HSQOBJECT *)hParentObject);
	HSQUIRRELVM v = GetVM();

	CSquirrelStackCleanerUpper<true> stackfailsafe( v );
	SQRESULT res;
	// try adding a new "get" method to the object.
	// first look up the slot in the object.
	sq_pushobject( v, *pSqParentObject );
	sq_pushstring(v, pszSlotName ,-1);
	res = sq_get( v, -2 );
	if ( !SQ_SUCCEEDED(res) )
	{
		AssertMsg( false, CFmtStr( "sq_get %p->%s failed: %d\n",	pSqParentObject, pszSlotName, res ).Access() );
		return NULL;
	}

	CSquirrelMetamethodDelegateImpl *pRet = new CSquirrelMetamethodDelegateImpl( this, pSqParentObject, pszSlotName, pDelegate, bDeleteDelegateWhenIAmDeleted );

	// now the top stack element is the table we "got"
	AssertMsg( sq_gettype( v, -1 ) == OT_TABLE, CFmtStr( "Did not get table at %s", pRet->m_szSlotName.String() ).Access() );

	// make a new table which will serve as its delegate.
	sq_newtable( v );
	// current stack (newer items at top):
	//		table: {}
	//		table: parentobject->SlotName
	//		instance: parentobject

	sq_pushstring( v, "_get", -1 ); // put "_get" onto stack
	// current stack (newer items at top):
	//		string: "_get"
	//		table: {}
	//		table: parentobject->SlotName
	//		instance: parentobject


	// make a closure out of the thunk function.
	// pass a pointer to the CSquirrelMetamethodDelegateImpl
	// as a "free parameter". Ie, the function will see three
	// params on the stack when it is called:
	// * a "this" pointer to the table that contains the _get metamethod
	// * the key parameter to the .get() call.
	// * the user pointer pushed in the line below
	sq_pushuserpointer( v, pRet ) ;
	sq_newclosure( v, CSquirrelMetamethodDelegateImpl::SqGetMetamethodThunk, 1 ); // the 1 means to bind the userpointer above into the closure.


	// current stack (newer items at top):
	//		function: plotz / SqGetThunk
	//		string: "_get"
	//		table: {}
	//		table: parentobject->SlotName
	//		instance: parentobject
	//		... 

	res = sq_newslot( v, -3, false );
	if ( !SQ_SUCCEEDED(res) )
	{
		AssertMsg( false, "sq_set failed" );
		// clean up and die
		delete pRet;
		return NULL;
	}

	// current stack (newer items at top):
	//		table: { _get : printl }
	//		table: parentobject->SlotName
	//		instance: parentobject
	//		... 

	// add a pointer to the CSquirrelMetamethodDelegateImpl *
	// to the delegate table. This isn't strictly necessary
	// (because the pointer is passed as a free parameter in
	//  the closure also), but might be useful for debugging.
	sq_pushstring( v, "cppdelegate", -1 );
	sq_pushuserpointer( v, pRet ) ;

	res = sq_newslot( v, -3, false );
	if ( !SQ_SUCCEEDED(res) )
	{
		AssertMsg( false, "sq_newslot of closure failed" );
		// clean up and die
		delete pRet;
		return NULL;
	}

	// set the table with "_get" in it as a delegate of the SlotName table
	sq_setdelegate( v, -2 );

	sq_pop( v, 2 );

	return pRet;	
}

void CSquirrelVM::DestroySquirrelMetamethod_Get( CSquirrelMetamethodDelegateImpl *pImpl )
{
	// unregister the getter from the squirrel object it's in, and deallocate it. 
	// both of these are taken care of by CSquirrelMetamethodDelegateImpl's destructor.
	delete pImpl;
}

#pragma endregion 


#ifdef TODO_SQUIRREL3_SERIALIZATION

template <typename T>
bool CSquirrelVM<T>::BeginRead( T **ppOld, T **ppNew )
{
	*ppOld = (T *)m_pBuffer->GetPtr();
	if ( *ppOld )
	{
		int iNew = m_PtrMap.Find( *ppOld );
		if ( iNew != m_PtrMap.InvalidIndex() )
		{
			*ppNew = (T*)m_PtrMap[iNew];
			return false;
		}
	}
	*ppNew = NULL;
	return true;
}

void CSquirrelVM::WriteObject( const SQObjectPtr &object )
{
	switch ( object._type )
	{
	case OT_NULL:
		m_pBuffer->PutInt( OT_NULL ); 
		break;
	case OT_INTEGER:
		m_pBuffer->PutInt( OT_INTEGER ); 
		m_pBuffer->PutInt( object._unVal.nInteger );
		break;
	case OT_FLOAT:
		m_pBuffer->PutInt( OT_FLOAT ); 
		m_pBuffer->PutFloat( object._unVal.fFloat);
		break;
	case OT_BOOL:			
		m_pBuffer->PutInt( OT_BOOL ); 
		m_pBuffer->PutInt( object._unVal.nInteger );
		break;
	case OT_STRING:			
		m_pBuffer->PutInt( OT_STRING ); 
		m_pBuffer->PutInt( object._unVal.pString->_len );
		m_pBuffer->PutString( object._unVal.pString->_val );	
		break;
	case OT_TABLE:			WriteTable( object._unVal.pTable );					break;
	case OT_ARRAY:			WriteArray( object._unVal.pArray );					break;
	case OT_USERDATA:		WriteUserData( object._unVal.pUserData );			break;
	case OT_CLOSURE:		WriteClosure( object._unVal.pClosure );				break;
	case OT_NATIVECLOSURE:	WriteNativeClosure( object._unVal.pNativeClosure );	break;
	case OT_GENERATOR:		WriteGenerator( object._unVal.pGenerator );			break;
	case OT_USERPOINTER:	WriteUserPointer( object._unVal.pUserPointer );		break;
	case OT_THREAD:			WriteVM( object._unVal.pThread );					break;
	case OT_FUNCPROTO:		WriteFuncProto( object._unVal.pFunctionProto );		break;
	case OT_CLASS:			WriteClass( object._unVal.pClass );					break;
	case OT_INSTANCE:		WriteInstance( object._unVal.pInstance );			break;
	case OT_WEAKREF:		WriteWeakRef( object._unVal.pWeakRef );				break;
	default:				Assert( 0 ); break;
	}

#ifdef VSQUIRREL_DEBUG_SERIALIZATION
	SQObjectPtr res;
	m_hVM->ToString( object, res );
	Msg( "%d: %s\n", m_pBuffer->TellPut(),  res._unVal.pString->_val );
#endif
}

void CSquirrelVM::WriteVM( SQVM *pVM )
{
	unsigned i;

	m_pBuffer->PutInt( OT_THREAD );
	m_pBuffer->PutPtr( pVM );

	if ( pVM->_uiRef & MARK_FLAG )
		return;
	pVM->_uiRef |= MARK_FLAG;

	WriteObject( pVM->_roottable );
	m_pBuffer->PutInt( pVM->_top );
	m_pBuffer->PutInt( pVM->_stackbase );
	m_pBuffer->PutUnsignedInt( pVM->_stack.size() );
	for( i = 0; i < pVM->_stack.size(); i++ ) 
	{
		WriteObject( pVM->_stack[i] );
	}
	m_pBuffer->PutUnsignedInt( pVM->_vargsstack.size() );
	for( i = 0; i < pVM->_vargsstack.size(); i++ ) 
	{
		WriteObject( pVM->_vargsstack[i] );
	}
}

void CSquirrelVM::WriteArray( SQArray *pArray )
{
	m_pBuffer->PutInt( OT_ARRAY );
	m_pBuffer->PutPtr( pArray );

	if ( pArray->_uiRef & MARK_FLAG )
		return;
	pArray->_uiRef |= MARK_FLAG;

	int len = pArray->_values.size();
	m_pBuffer->PutInt( len );
	for ( int i = 0; i < len; i++ )
		WriteObject( pArray->_values[i] );
}

void CSquirrelVM::WriteTable( SQTable *pTable )
{
	m_pBuffer->PutInt( OT_TABLE );
	m_pBuffer->PutPtr( pTable );

	if ( pTable->_uiRef & MARK_FLAG )
		return;
	pTable->_uiRef |= MARK_FLAG;

	m_pBuffer->PutInt( pTable->_delegate != NULL );
	if ( pTable->_delegate )
	{
		WriteObject( pTable->_delegate );
	}

	int len = pTable->_numofnodes;
	m_pBuffer->PutInt( len );
	for(int i = 0; i < len; i++)
	{
		WriteObject( pTable->_nodes[i].key );
		WriteObject( pTable->_nodes[i].val );
	}
}

void CSquirrelVM::WriteClass( SQClass *pClass )
{
	m_pBuffer->PutInt( OT_CLASS );
	m_pBuffer->PutPtr( pClass );

	if ( !pClass || ( pClass->_uiRef & MARK_FLAG ) )
		return;
	pClass->_uiRef |= MARK_FLAG;

	bool bIsNative = ( pClass->_typetag != NULL );
	unsigned i;
	if ( !bIsNative )
	{
		for( i = 0; i < pClass->_methods.size(); i++) 
		{
			if ( sq_isnativeclosure( pClass->_methods[i].val ) )
			{
				bIsNative = true;
				break;
			}
		}
	}
	m_pBuffer->PutInt( bIsNative );
	if ( !bIsNative )
	{
		m_pBuffer->PutInt( pClass->_base != NULL );
		if ( pClass->_base )
		{
			WriteObject( pClass->_base );
		}

		WriteObject( pClass->_members );
		WriteObject( pClass->_attributes );
		m_pBuffer->PutInt( pClass->_defaultvalues.size() );
		for( i = 0; i< pClass->_defaultvalues.size(); i++) 
		{
			WriteObject(pClass->_defaultvalues[i].val);
			WriteObject(pClass->_defaultvalues[i].attrs);
		}
		m_pBuffer->PutInt( pClass->_methods.size() );
		for( i = 0; i < pClass->_methods.size(); i++) 
		{
			WriteObject(pClass->_methods[i].val);
			WriteObject(pClass->_methods[i].attrs);
		}
		m_pBuffer->PutInt( pClass->_metamethods.size() );
		for( i = 0; i < pClass->_metamethods.size(); i++) 
		{
			WriteObject(pClass->_metamethods[i]);
		}
	}
	else
	{
		if ( pClass->_typetag )
		{
			if ( pClass->_typetag == TYPETAG_VECTOR )
			{
				m_pBuffer->PutString( "Vector" );
			}
			else
			{
				ScriptClassDesc_t *pDesc = (ScriptClassDesc_t *)pClass->_typetag;
				m_pBuffer->PutString( pDesc->m_pszScriptName );
			}
		}
		else
		{
			// Have to grovel for the name
			SQObjectPtr key;
			if ( FindKeyForObject( m_hVM->_roottable, pClass, key ) )
			{
				m_pBuffer->PutString( key._unVal.pString->_val );
			}
			else
			{
				Assert( 0 );
				m_pBuffer->PutString( "" );
			}
		}
	}
}

void CSquirrelVM::WriteInstance( SQInstance *pInstance )
{
	m_pBuffer->PutInt( OT_INSTANCE );
	m_pBuffer->PutPtr( pInstance );

	if ( pInstance->_uiRef & MARK_FLAG )
		return;
	pInstance->_uiRef |= MARK_FLAG;

	WriteObject( pInstance->_class );

	unsigned nvalues = pInstance->_class->_defaultvalues.size();
	m_pBuffer->PutInt( nvalues );
	for ( unsigned i =0; i< nvalues; i++ ) 
	{
		WriteObject( pInstance->_values[i] );
	}

	m_pBuffer->PutPtr( pInstance->_class->_typetag );

	if ( pInstance->_class->_typetag )
	{
		if ( pInstance->_class->_typetag == TYPETAG_VECTOR )
		{
			Vector *pVector = (Vector *)pInstance->_userpointer;
			m_pBuffer->PutFloat( pVector->x );
			m_pBuffer->PutFloat( pVector->y );
			m_pBuffer->PutFloat( pVector->z );
		}
		else
		{
			InstanceContext_t *pContext = ((InstanceContext_t *)pInstance->_userpointer);
			WriteObject( pContext->name );
			m_pBuffer->PutPtr( pContext->pInstance );
		}
	}
	else
	{
		WriteUserPointer( NULL );
	}
}

void CSquirrelVM::WriteGenerator( SQGenerator *pGenerator )
{
	ExecuteOnce( Msg( "Save load of generators not well tested. caveat emptor\n" ) );
	WriteObject(pGenerator->_closure);

	m_pBuffer->PutInt( OT_GENERATOR );
	m_pBuffer->PutPtr( pGenerator );

	if ( pGenerator->_uiRef & MARK_FLAG )
		return;
	pGenerator->_uiRef |= MARK_FLAG;

	WriteObject( pGenerator->_closure );
	m_pBuffer->PutInt( pGenerator->_stack.size() );
	for(SQUnsignedInteger i = 0; i < pGenerator->_stack.size(); i++) WriteObject(pGenerator->_stack[i]);
	m_pBuffer->PutInt( pGenerator->_vargsstack.size() );
	for(SQUnsignedInteger j = 0; j < pGenerator->_vargsstack.size(); j++) WriteObject(pGenerator->_vargsstack[j]);
}

void CSquirrelVM::WriteClosure( SQClosure *pClosure )
{
	m_pBuffer->PutInt( OT_CLOSURE );
	m_pBuffer->PutPtr( pClosure );
	if ( pClosure->_uiRef & MARK_FLAG )
		return;
	pClosure->_uiRef |= MARK_FLAG;

	WriteObject( pClosure->_function );
	WriteObject( pClosure->_env );

	m_pBuffer->PutInt( pClosure->_outervalues.size() );
	for(SQUnsignedInteger i = 0; i < pClosure->_outervalues.size(); i++) WriteObject(pClosure->_outervalues[i]);
	m_pBuffer->PutInt( pClosure->_defaultparams.size() );
	for(SQUnsignedInteger i = 0; i < pClosure->_defaultparams.size(); i++) WriteObject(pClosure->_defaultparams[i]);
}

void CSquirrelVM::WriteNativeClosure( SQNativeClosure *pNativeClosure )
{
	m_pBuffer->PutInt( OT_NATIVECLOSURE );
	m_pBuffer->PutPtr( pNativeClosure );

	if ( pNativeClosure->_uiRef & MARK_FLAG )
		return;
	pNativeClosure->_uiRef |= MARK_FLAG;

	WriteObject( pNativeClosure->_name );
	return;
}

void CSquirrelVM::WriteUserData( SQUserData *pUserData )
{
	m_pBuffer->PutInt( OT_USERDATA );
	m_pBuffer->PutPtr( pUserData );

	if ( pUserData->_uiRef & MARK_FLAG )
		return;
	pUserData->_uiRef |= MARK_FLAG;

	// Need to call back or something. Unsure, TBD. [4/3/2008 tom]
}

void CSquirrelVM::WriteUserPointer( SQUserPointer pUserPointer )
{
	m_pBuffer->PutInt( OT_USERPOINTER );
	// Need to call back or something. Unsure, TBD. [4/3/2008 tom]
	m_pBuffer->PutPtr( pUserPointer );
}

SQInteger CSquirrelVM::SqWriteFunc( SQUserPointer up,SQUserPointer data, SQInteger size )
{
	CSquirrelVM *pThis = (CSquirrelVM *)up;
	pThis->m_pBuffer->Put( data, size );
	return size;
}

void CSquirrelVM::WriteFuncProto( SQFunctionProto *pFuncProto )
{
	m_pBuffer->PutInt( OT_FUNCPROTO );
	m_pBuffer->PutPtr( pFuncProto );

	// Using the map to track these as they're not collectables
	if ( m_PtrMap.Find( pFuncProto ) != m_PtrMap.InvalidIndex() )
	{
		return;
	}
	m_PtrMap.Insert( pFuncProto, pFuncProto );

	pFuncProto->Save( m_hVM, this, &SqWriteFunc );
}

void CSquirrelVM::WriteWeakRef( SQWeakRef *pWeakRef )
{
	m_pBuffer->PutInt( OT_WEAKREF );
	WriteObject( pWeakRef->_obj );
}

void CSquirrelVM::MapPtr( void *pOld, void *pNew )
{
	Assert( m_PtrMap.Find( pOld ) == m_PtrMap.InvalidIndex() );
	m_PtrMap.Insert( pOld, pNew );
}

bool CSquirrelVM::ReadObject( SQObjectPtr &objectOut, const char *pszName /*= NULL */ )
{
	SQObject object;
	bool bResult = true;
	object._type = (SQObjectType)m_pBuffer->GetInt();
	if ( _RAW_TYPE(object._type) < _RT_TABLE )
	{
		switch ( object._type )
		{
		case OT_NULL:
			object._unVal.pUserPointer = 0;
			break;
		case OT_INTEGER:
			object._unVal.nInteger = m_pBuffer->GetInt();
			break;
		case OT_FLOAT:
			object._unVal.fFloat = m_pBuffer->GetFloat();
			break;
		case OT_BOOL:			
			object._unVal.nInteger = m_pBuffer->GetInt();
			break;
		case OT_STRING:
			{
				int len = m_pBuffer->GetInt();
				char *pString = (char *)stackalloc( len + 1 );
				m_pBuffer->GetString( pString, len + 1 );
				pString[len] = 0;
				object._unVal.pString = SQString::Create( m_hVM->_sharedstate, pString, len );
				break;
			}
		default:
			Assert( 0 );
			break;
		}
	}
	else
	{
		switch ( object._type )
		{
		case OT_TABLE:
			{
				object._unVal.pTable = ReadTable();
				break;
			}
		case OT_ARRAY:			
			{
				object._unVal.pArray = ReadArray();
				break;
			}
		case OT_USERDATA:
			{
				object._unVal.pUserData = ReadUserData();			
				break;
			}
		case OT_CLOSURE:
			{
				object._unVal.pClosure = ReadClosure();
				break;
			}
		case OT_NATIVECLOSURE:	
			{
				object._unVal.pNativeClosure = ReadNativeClosure();
				break;
			}
		case OT_GENERATOR:
			{
				object._unVal.pGenerator = ReadGenerator();
				break;
			}
		case OT_USERPOINTER:
			{
				object._unVal.pUserPointer = ReadUserPointer();
				break;
			}
		case OT_THREAD:			
			{
				object._unVal.pThread = ReadVM();
				break;
			}
		case OT_FUNCPROTO:
			{
				object._unVal.pFunctionProto = ReadFuncProto();
				break;
			}
		case OT_CLASS:			
			{
				object._unVal.pClass = ReadClass();			
				break;
			}
		case OT_INSTANCE:
			{
				object._unVal.pInstance = ReadInstance();
				if ( !object._unVal.pInstance )
				{
					// Look for a match in the current root table
					HSQOBJECT hExistingObject = LookupObject( pszName, NULL, false );
					if ( sq_isinstance( hExistingObject ) )
					{
						object._unVal.pInstance = hExistingObject._unVal.pInstance;	
					}
				}
				break;
			}
		case OT_WEAKREF:		
			{
				object._unVal.pWeakRef = ReadWeakRef();
				break;
			}
		default:				
			{
				object._unVal.pUserPointer = NULL;
				Assert( 0 );
			}
		}
		if ( !object._unVal.pUserPointer )
		{
			DevMsg( "Failed to restore a Squirrel object of type %s\n", SQTypeToString( object._type ) );
			object._type = OT_NULL;
			bResult = false;
		}
	}

#ifdef VSQUIRREL_DEBUG_SERIALIZATION
	lastType = object._type;
	SQObjectPtr res;
	if ( ISREFCOUNTED(object._type) )
		object._unVal.pRefCounted->_uiRef++;
	m_hVM->ToString( object, res );
	if ( ISREFCOUNTED(object._type) )
		object._unVal.pRefCounted->_uiRef--;
	Msg( "%d: %s [%d]\n", m_pBuffer->TellGet(),  res._unVal.pString->_val, ( ISREFCOUNTED(object._type) ) ? object._unVal.pRefCounted->_uiRef : -1 );
#ifdef VSQUIRREL_DEBUG_SERIALIZATION_HEAPCHK
	_heapchk();
#endif
#endif
	objectOut = object;
	return bResult;
}

SQVM * CSquirrelVM::ReadVM()
{
	SQVM *pVM = sq_newthread( m_hVM, MIN_STACK_OVERHEAD + 2 );
	m_hVM->Pop();
	return pVM;
}

void CSquirrelVM::ReadVM( SQVM *pVM )
{
	unsigned i;

	ReadObject( pVM->_roottable );
	pVM->_top = m_pBuffer->GetInt();
	pVM->_stackbase  =  m_pBuffer->GetInt();
	unsigned stackSize = m_pBuffer->GetUnsignedInt();
	pVM->_stack.resize( stackSize );
	for( i = 0; i < pVM->_stack.size(); i++ ) 
	{
		ReadObject( pVM->_stack[i] );
	}
	stackSize = m_pBuffer->GetUnsignedInt();
	for( i = 0; i < pVM->_vargsstack.size(); i++ ) 
	{
		ReadObject( pVM->_vargsstack[i] );
	}
}

SQTable * CSquirrelVM::ReadTable()
{
	SQTable *pOld;
	SQTable *pTable;

	if ( !BeginRead( &pOld, &pTable ) )
	{
		return pTable;
	}

	pTable = SQTable::Create(_ss(m_hVM), 0);

	MapPtr( pOld, pTable );

	if ( m_pBuffer->GetInt() )
	{
		SQObjectPtr delegate;
		ReadObject( delegate );
		pTable->SetDelegate( delegate._unVal.pTable );
	}
	else
	{
		pTable->_delegate = NULL;
	}
	int n = m_pBuffer->GetInt();
	while ( n-- )
	{
		SQObjectPtr key, value;
		ReadObject( key );
		if ( !ReadObject( value, ( key._type == OT_STRING ) ? key._unVal.pString->_val : NULL ) )
		{
			DevMsg( "Failed to read Squirrel table entry %s", ( key._type == OT_STRING ) ? key._unVal.pString->_val : SQTypeToString( key._type ) );
		}
		if ( key._type != OT_NULL )
		{
			pTable->NewSlot( key, value );
		}
	}
	return pTable;
}

SQArray * CSquirrelVM::ReadArray()
{
	SQArray *pOld;
	SQArray *pArray;
	if ( !BeginRead( &pOld, &pArray ) )
	{
		return pArray;
	}

	pArray = SQArray::Create(_ss(m_hVM), 0);

	MapPtr( pOld, pArray );

	int n = m_pBuffer->GetInt();
	pArray->Reserve( n );

	while ( n-- )
	{
		SQObjectPtr value;
		ReadObject( value );
		pArray->Append( value );
	}
	return pArray;
}

SQClass * CSquirrelVM::ReadClass()
{
	SQClass *pOld;
	SQClass *pClass;
	if ( !BeginRead( &pOld, &pClass ) )
	{
		return pClass;
	}

	SQClass *pBase = NULL;
	bool bIsNative = !!m_pBuffer->GetInt();
	// If it's not a C++ defined type...
	if ( !bIsNative )
	{
		if ( m_pBuffer->GetInt() )
		{
			SQObjectPtr base;
			ReadObject( base );
			pBase = base._unVal.pClass;
		}

		SQClass *pClass = SQClass::Create( _ss(m_hVM), pBase );
		MapPtr( pOld, pClass );

		SQObjectPtr members;
		ReadObject( members );
		pClass->_members->Release();
		pClass->_members = members._unVal.pTable;
		__ObjAddRef( members._unVal.pTable );

		ReadObject( pClass->_attributes );
		unsigned i, n;

		n = m_pBuffer->GetUnsignedInt();
		pClass->_defaultvalues.resize( n );
		for ( i = 0; i < n; i++ ) 
		{
			ReadObject(pClass->_defaultvalues[i].val);
			ReadObject(pClass->_defaultvalues[i].attrs);
		}

		n = m_pBuffer->GetUnsignedInt();
		pClass->_methods.resize( n );
		for ( i = 0; i < n; i++ ) 
		{
			ReadObject(pClass->_methods[i].val);
			ReadObject(pClass->_methods[i].attrs);
		}

		n = m_pBuffer->GetUnsignedInt();
		pClass->_metamethods.resize( n );
		for ( i = 0; i < n; i++ ) 
		{
			ReadObject(pClass->_metamethods[i]);
		}
		return pClass;
	}
	else
	{
		char *pszName = (char *)stackalloc( 1024 );
		m_pBuffer->GetString( pszName, 1024 );
		pszName[1023] = 0;

		SQObjectPtr value;
		if ( m_hVM->_roottable._unVal.pTable->Get( SQString::Create( _ss(m_hVM ), pszName ), value ) && sq_isclass( value ) )
		{
			MapPtr( pOld, value._unVal.pClass );
			return value._unVal.pClass;
		}
		MapPtr( pOld, NULL );
	}
	return NULL;
}

SQInstance * CSquirrelVM::ReadInstance()
{
	SQInstance *pOld;
	SQInstance *pInstance;
	if ( !BeginRead( &pOld, &pInstance ) )
	{
		return pInstance;
	}

	SQObjectPtr pClass;
	ReadObject( pClass );

	unsigned i, n;
	if ( pClass._unVal.pClass )
	{
		pInstance = SQInstance::Create( _ss(m_hVM), pClass._unVal.pClass );

		n = m_pBuffer->GetUnsignedInt();
		for ( i = 0; i < n; i++ ) 
		{
			ReadObject(pInstance->_values[i]);
		}
		m_pBuffer->GetPtr(); // ignored in this path
		if ( pInstance->_class->_typetag )
		{
			if ( pInstance->_class->_typetag == TYPETAG_VECTOR )
			{
				Vector *pValue = new Vector;
				pValue->x = m_pBuffer->GetFloat();
				pValue->y = m_pBuffer->GetFloat();
				pValue->z = m_pBuffer->GetFloat();
				pInstance->_userpointer = pValue;
			}
			else
			{
				InstanceContext_t *pContext = new InstanceContext_t;
				pContext->pInstance = NULL;
				ReadObject( pContext->name );
				pContext->pClassDesc = (ScriptClassDesc_t *)( pInstance->_class->_typetag );
				void *pOldInstance = m_pBuffer->GetPtr();
				if ( sq_isstring(pContext->name) )
				{
					char *pszName = pContext->name._unVal.pString->_val;
					if ( pContext->pClassDesc->pHelper )
					{
						HSQOBJECT *pInstanceHandle = new HSQOBJECT;
						pInstanceHandle->_type = OT_INSTANCE;
						pInstanceHandle->_unVal.pInstance = pInstance;
						pContext->pInstance = pContext->pClassDesc->pHelper->BindOnRead( (HSCRIPT)pInstanceHandle, pOldInstance, pszName );
						if ( pContext->pInstance )
						{
							pInstance->_uiRef++;
							sq_addref( m_hVM, pInstanceHandle );
							pInstance->_uiRef--;
						}
						else
						{
							delete pInstanceHandle;
						}
					}

					if ( !pContext->pInstance )
					{
						// Look for a match in the current root table
						HSQOBJECT hExistingObject = LookupObject( pszName, NULL, false );
						if ( sq_isinstance(hExistingObject) && hExistingObject._unVal.pInstance->_class == pInstance->_class )
						{
							delete pInstance;
							return hExistingObject._unVal.pInstance;	
						}

						pContext->pInstance = NULL;
					}
				}
				pInstance->_userpointer = pContext;
			}
		}
		else 
		{
			Verify( m_pBuffer->GetInt() == OT_USERPOINTER );
			pInstance->_userpointer = ReadUserPointer();
			Assert( pInstance->_userpointer == NULL );
		}

		MapPtr( pOld, pInstance );
	}
	else
	{
		MapPtr( pOld, NULL );
		n = m_pBuffer->GetUnsignedInt();
		for ( i = 0; i < n; i++ ) 
		{
			SQObjectPtr ignored;
			ReadObject(ignored);
		}
		void *pOldTypeTag = m_pBuffer->GetPtr(); // ignored in this path

		if ( pOldTypeTag )
		{
			if ( pOldTypeTag == TYPETAG_VECTOR )
			{
				m_pBuffer->GetFloat();
				m_pBuffer->GetFloat();
				m_pBuffer->GetFloat();
			}
			else
			{
				SQObjectPtr ignored;
				ReadObject( ignored );
				m_pBuffer->GetPtr();
			}
		}
		else 
		{
			Verify( m_pBuffer->GetInt() == OT_USERPOINTER );
			ReadUserPointer();
		}
		pInstance = NULL;
	}
	return pInstance;
}

SQGenerator * CSquirrelVM::ReadGenerator()
{
	SQGenerator *pOld;
	SQGenerator *pGenerator;
	if ( !BeginRead( &pOld, &pGenerator ) )
	{
		return pGenerator;
	}

	SQObjectPtr closure;
	ReadObject( closure );

	pGenerator = SQGenerator::Create( _ss(m_hVM), closure._unVal.pClosure );
	MapPtr( pOld, pGenerator );

	unsigned i, n;
	n = m_pBuffer->GetUnsignedInt();
	pGenerator->_stack.resize( n );
	for ( i = 0; i < n; i++ ) 
	{
		ReadObject(pGenerator->_stack[i]);
	}
	n = m_pBuffer->GetUnsignedInt();
	pGenerator->_vargsstack.resize( n );
	for ( i = 0; i < n; i++ ) 
	{
		ReadObject(pGenerator->_vargsstack[i]);
	}
	return pGenerator;
}

SQClosure * CSquirrelVM::ReadClosure()
{
	SQClosure *pOld;
	SQClosure *pClosure;
	if ( !BeginRead( &pOld, &pClosure ) )
	{
		return pClosure;
	}

	SQObjectPtr proto;
	ReadObject( proto );
	pClosure = SQClosure::Create( _ss(m_hVM), proto._unVal.pFunctionProto );
	MapPtr( pOld, pClosure );

	ReadObject( pClosure->_env );

	unsigned i, n;
	n = m_pBuffer->GetUnsignedInt();
	pClosure->_outervalues.resize( n );
	for ( i = 0; i < n; i++ ) 
	{
		ReadObject(pClosure->_outervalues[i]);
	}

	n = m_pBuffer->GetUnsignedInt();
	pClosure->_defaultparams.resize( n );
	for ( i = 0; i < n; i++ ) 
	{
		ReadObject(pClosure->_defaultparams[i]);
	}

	return pClosure;
}

SQNativeClosure * CSquirrelVM::ReadNativeClosure()
{
	SQNativeClosure *pOld;
	SQNativeClosure *pClosure;
	if ( !BeginRead( &pOld, &pClosure ) )
	{
		return pClosure;
	}

	SQObjectPtr name;
	ReadObject( name );
	SQObjectPtr value;
	if ( m_hVM->_roottable._unVal.pTable->Get( name, value ) && sq_isnativeclosure(value) )
	{
		MapPtr( pOld, value._unVal.pNativeClosure );
		return value._unVal.pNativeClosure;
	}
	MapPtr( pOld, NULL );
	return NULL; // @TBD [4/15/2008 tom]
}

SQUserData * CSquirrelVM::ReadUserData()
{
	m_pBuffer->GetPtr();
	return NULL; // @TBD [4/15/2008 tom]
}

SQUserPointer * CSquirrelVM::ReadUserPointer()
{
	m_pBuffer->GetPtr();
	return NULL; // @TBD [4/15/2008 tom]
}

SQInteger CSquirrelVM::SqReadFunc( SQUserPointer up,SQUserPointer data, SQInteger size )
{
	CSquirrelVM *pThis = (CSquirrelVM *)up;
	pThis->m_pBuffer->Get( data, size );
	return size;
}

SQFunctionProto * CSquirrelVM::ReadFuncProto()
{
	SQFunctionProto *pOld;
	SQFunctionProto *pResult;
	if ( !BeginRead( &pOld, &pResult ) )
	{
		return pResult;
	}

	SQObjectPtr result;
	SQFunctionProto::Load( m_hVM, this, &SqReadFunc, result );
	pResult = result._unVal.pFunctionProto;
	pResult->_uiRef++;
	result.Null();
	pResult->_uiRef--;
	MapPtr( pOld, pResult );
	return pResult;
}

SQWeakRef * CSquirrelVM::ReadWeakRef()
{
	SQObjectPtr obj;
	ReadObject( obj );
	if ( !obj._unVal.pRefCounted )
	{
		return NULL;
	}

	// Need to up ref count if read order has weak ref loading first
	Assert( ISREFCOUNTED(obj._type) );
	SQRefCounted *pRefCounted = obj._unVal.pRefCounted;
	pRefCounted->_uiRef++;

	SQWeakRef *pResult = obj._unVal.pRefCounted->GetWeakRef( obj._type );

	obj.Null();
	pRefCounted->_uiRef--;

	return pResult;
}

bool CSquirrelVM::FindKeyForObject( const SQObjectPtr &table, void *p, SQObjectPtr &key )
{
	SQTable *pTable = table._unVal.pTable;
	int len = pTable->_numofnodes;
	for(int i = 0; i < len; i++)
	{
		if ( pTable->_nodes[i].val._unVal.pUserPointer == p )
		{
			key = pTable->_nodes[i].key;
			return true;
		}
		if ( sq_istable( pTable->_nodes[i].val ) )
		{
			if ( FindKeyForObject( pTable->_nodes[i].val, p, key ) )
			{
				return true;
			}
		}
	}
	return false;
}

#endif // TODO_SQUIRREL3_SERIALIZATION
