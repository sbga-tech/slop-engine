 //========== Copyright © 2008, Valve Corporation, All rights reserved. ========
/*! \file
	Contains CSquirrelVM implementation.
 */
//=============================================================================


#ifndef VSCRIPT_VSQUIRRELVM_H
#define VSCRIPT_VSQUIRRELVM_H

#if defined( _WIN32 )
#pragma once
#endif

#include "sqvector2d.h"
#include "sqvector.h"
#include "sqvector4d.h"
#include "sqquaternion.h"
#include "sqqangle.h"
#include "tier0/stacktools.h"


DECLARE_LOGGING_CHANNEL( LOG_VSCRIPT );

#define PRINTF_FORMAT_STRING // Squirrel3 port

#ifdef VSQUIRREL_DEBUG_SERIALIZATION
static SQObjectType lastType;
#endif

#ifdef USE_MEM_TRACKING
#define MEM_ALLOC_CREDIT_SPRINTF( fmtstr, p1 ) \
	char memallocfmtstr[128]; \
	V_snprintf( memallocfmtstr, sizeof(memallocfmtstr), fmtstr, p1 ); \
	MEM_ALLOC_CREDIT_( memallocfmtstr )

#define MEM_ALLOC_CREDIT_OVERRIDE_ROOT_SPRINTF( fmtstr, p1 ) \
	char memallocfmtstr[128]; \
	V_snprintf( memallocfmtstr, sizeof(memallocfmtstr), fmtstr, p1 ); \
	MEM_ALLOC_CREDIT_OVERRIDE_ROOT( memallocfmtstr )
#else  // USE_MEM_TRACKING
#define MEM_ALLOC_CREDIT_SPRINTF( fmtstr, p1 ) (void(0))
#define MEM_ALLOC_CREDIT_OVERRIDE_ROOT_SPRINTF( fmtstr, p1 ) (void(0))
#endif // USE_MEM_TRACKING

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
#ifdef TODO_SQUIRREL3_PORT
class CStack_Squirrel_VM_Segment_Marker : public IStack_VM_Segment_Marker
{
public:
	CStack_Squirrel_VM_Segment_Marker( const CCallStackMarker &stackMarker, HSQUIRRELVM hVM );
	virtual int StitchVMSegment( void **pTraceArray, int nCurrentEntryCount, int nMaxEntryCount, int nMarkerFoundAtIndex );

private:
	HSQUIRRELVM m_hVM;
	SQInteger m_nCallStackSizeAtCreation;	
};
#endif
//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------


inline bool operator==( const HSQOBJECT &lhs, const HSQOBJECT &rhs ) { COMPILE_TIME_ASSERT( sizeof(lhs._unVal) == sizeof(lhs._unVal.pTable) ); return ( lhs._type == rhs._type && lhs._unVal.pTable == rhs._unVal.pTable ); }
inline bool operator!=( const HSQOBJECT &lhs, const HSQOBJECT &rhs ) { return !operator==( lhs, rhs ); }

const HSQOBJECT INVALID_HSQOBJECT = { (SQObjectType)-1, (SQTable *)-1 };

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------

inline bool IsTableOrInstance( HSCRIPT hScope )
{
	if ( hScope == INVALID_HSCRIPT )
	{
		return false;
	}

	if ( *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT )
	{
		return false;
	}

	const HSQOBJECT &object = _realval( *((HSQOBJECT *)hScope) );
	return ( sq_istable( object ) || sq_isinstance( object ) );
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------

class CSquirrelVM : public IScriptVM
{
public:
	CSquirrelVM( HSQUIRRELVM hVM = NULL );

	virtual bool Init();
	bool Frame( float simTime );
	virtual void Shutdown();

	ScriptLanguage_t GetLanguage();
	virtual const char *GetLanguageName();

	virtual void AddSearchPath( const char *pszSearchPath );
	
	inline HSQUIRRELVM GetVM()
	{
		return m_hVM;
	}
	virtual void *GetInternalVM() { return GetVM(); }

	bool ConnectDebugger();
	void DisconnectDebugger();

	// defined at bottom
	bool ForwardConsoleCommand( const CCommandContext &ctx, const CCommand &args );

	ScriptStatus_t Run( const char *pszScript, bool bWait = true );
	HSCRIPT CompileScript( const char *pszScript, const char *pszId = NULL );
	HSCRIPT ReferenceScope( HSCRIPT hScript );
	void ReleaseScript( HSCRIPT hScript );
	ScriptStatus_t Run( HSCRIPT hScript, HSCRIPT hScope = NULL, bool bWait = true );
	ScriptStatus_t Run( HSCRIPT hScript, bool bWait );
	
	HSCRIPT CreateScope( const char *pszScope, HSCRIPT hParent = NULL );
	void ReleaseScope( HSCRIPT hScript );
	HSQOBJECT LookupObject( const char *pszObject, HSCRIPT hScope = NULL, bool bAddRef = true, bool bNoDelegation = false );
	HSQOBJECT LookupObject( int nIndex, HSCRIPT hScope = NULL, bool bAddRef = true, bool bNoDelegation = false );
	HSCRIPT LookupFunction( const char *pszFunction, HSCRIPT hScope = NULL, bool bNoDelegation = false );
	void ReleaseFunction( HSCRIPT hScript );
	ScriptStatus_t ExecuteFunction( HSCRIPT hFunction, ScriptVariant_t *pArgs, int nArgs, ScriptVariant_t *pReturn, HSCRIPT hScope = NULL, bool bWait = true );
	void RegisterFunction( ScriptFunctionBinding_t *pScriptFunction );
	bool RegisterClass( ScriptClassDesc_t *pClassDesc );
	bool CreateNativeInstance( ScriptClassDesc_t *pDesc, SQUserPointer ud,SQRELEASEHOOK hook );
	HSCRIPT RegisterInstance( ScriptClassDesc_t *pDesc, void *pInstance );
	void SetInstanceUniqeId( HSCRIPT hInstance, const char *pszId );
	void RemoveInstance( HSCRIPT hInstance );
	void *GetInstanceValue( HSCRIPT hInstance, ScriptClassDesc_t *pExpectedType );
	bool IsClassDerivedFrom( const ScriptClassDesc_t *pDerivedClass, const ScriptClassDesc_t *pBaseClass );
	
	bool GenerateUniqueKey( const char *pszRoot, char *pBuf, int nBufSize );
	virtual bool ValueExists(  HSCRIPT hScope, const char *pszKey );
	bool SetValue( HSCRIPT hScope, const char *pszKey, const char *pszValue );
	bool SetValue( HSCRIPT hScope, const char *pszKey, const ScriptVariant_t &value );
	bool SetValue( HSCRIPT hScope, int nKey, const ScriptVariant_t &value );
	void CreateTable( ScriptVariant_t &Table );
	bool IsTable( HSCRIPT hScope );

	/// returns the number of elements in the table
	/// @param hScope	the table
	/// @return			the number of elements in the table
	int	GetNumTableEntries( HSCRIPT hScope );

	/// @brief Gets a key / value pair from the table
	/// @param hScope		the table
	/// @param nInterator	the current location inside of the table.  NOTE this is not a linear representation
	///	@param pKey			(output) the key entry
	///	@param pValue		(output) the value entry
	/// @returns	the next iterator spot, otherwise -1 if error or end of table
	virtual int GetKeyValue( HSCRIPT hScope, int nIterator, ScriptVariant_t *pKey, ScriptVariant_t *pValue );
	virtual int GetKeyValue2( HSCRIPT hScope, int nIterator, ScriptVariant_t *pKey, ScriptVariant_t *pValue );

	bool GetValue( HSCRIPT hScope, const char *pszKey, ScriptVariant_t *pValue );
	bool GetValue( HSCRIPT hScope, int nKey, ScriptVariant_t *pValue );
	bool ClearValue( HSCRIPT hScope, const char *pszKey );

	virtual bool GetScalarValue( HSCRIPT hScope, ScriptVariant_t *pValue ) ; ///< assumes the scope is actually an instance of a script object, rather than a table, and returns it as a value.

	void CreateArray( ScriptVariant_t &Array );
	bool IsArray( HSCRIPT hScope );
	int GetArrayCount( HSCRIPT hScope );
	virtual int ArrayAddToTail( HSCRIPT hScope, const ScriptVariant_t &value );

	virtual void ReleaseValue( ScriptVariant_t &value );
	virtual bool RaiseException( const char *pszExceptionText );
	
	virtual HSCRIPT GetRootTable();

	virtual HSCRIPT CopyHandle( HSCRIPT h );
	virtual int GetIdentity( HSCRIPT h );
	virtual void DumpState();
	virtual void WriteState( CUtlBuffer *pBuffer);
	virtual void ReadState( CUtlBuffer *pBuffer );
	virtual void CollectGarbage( const char *pszResurrected = NULL, bool bWarnResurrected = false );
	virtual void SetOutputCallback( ScriptOutputFunc_t pFunc );
	virtual void SetErrorCallback( ScriptErrorFunc_t pFunc );

	/// returns true if set successfully; false if the hook could not
	/// be set, ie because another debug hook was already in place.
	bool SetDebugHook( SQDEBUGHOOK pfnHook );

	/// you need to pass in the function that you want to unhook,
	/// because it might actually not be the one registered.
	bool ClearDebugHook( SQDEBUGHOOK pfnHook );

protected:

	/// interface hiding for the squirrel metamethod machinery -- don't call these directly,
	/// but instead try to use the constructor and dtor of the CSquirrelGetMethodRAII
	/// instead. That'll automatically clean up after itself when it goes out of scope.
	virtual CSquirrelMetamethodDelegateImpl *MakeSquirrelMetamethod_Get(
		HSCRIPT &hParentObject,  ///< the instance or class in which you want to register this metamethod
		const char *pszSlotName, ///< the name of the slot in the instance which will delegate to this metamethod. (eg, if you use "foo" here, then any call to instance.foo.x will result in a Get() call to your delegate with key 'x').
		ISquirrelMetamethodDelegate *pDelegate, ///< your implementation of the delegate class, which has a Get() providing dictionary semantics
		bool bDeleteDelegateWhenIAmDeleted
		) ;
	/// calls delete on the given pointer, and does other important cleanup work as well.
	virtual void DestroySquirrelMetamethod_Get( CSquirrelMetamethodDelegateImpl * pMetaMethodImpl ) ;

private:
	struct InstanceContext_t
	{
		void *pInstance;
		ScriptClassDesc_t *pClassDesc;
		SQObjectPtr name;
	};

	//---------------------------------------------------------
	// Callbacks
	//---------------------------------------------------------
	static void PrintFunc(HSQUIRRELVM m_hVM,PRINTF_FORMAT_STRING const SQChar* s,...);
	static void ErrorFunc(HSQUIRRELVM m_hVM,PRINTF_FORMAT_STRING const SQChar* s,...);
	static SQInteger ReleaseHook( SQUserPointer p, SQInteger size );
	static SQInteger ExternalInstanceReleaseHook( SQUserPointer p, SQInteger size );
	static SQInteger GetFunctionSignature( HSQUIRRELVM hVM );
	static SQInteger MakeNamespace( HSQUIRRELVM hVM );
	static SQInteger GetDeveloper( HSQUIRRELVM hVM );
	static SQInteger CallConstructor( HSQUIRRELVM hVM );
	static SQInteger TranslateCall( HSQUIRRELVM hVM );
	static int QueryBreak( HSQUIRRELVM hVM );
	static SQInteger InstanceToString( HSQUIRRELVM hVM );
	static SQInteger InstanceIsValid( HSQUIRRELVM hVM );
	static SQInteger IsWeakref( HSQUIRRELVM hVM );
	static SQInteger DumpObject( HSQUIRRELVM hVM );

	HSQOBJECT CreateClass( ScriptClassDesc_t *pDesc );
	void RegisterFunctionGuts( ScriptFunctionBinding_t *pScriptFunction, ScriptClassDesc_t *pClassDesc = NULL );
	void ReleaseScriptObject( HSCRIPT hScript );
	void PushVariant( const ScriptVariant_t &value, bool bCopy = false );
	static bool ConvertToVariant( HSQUIRRELVM hVM, HSQOBJECT object, ScriptVariant_t *pReturn );

	//-------------------------------------------------------------
	// Experimental skunkworks (nothing here should hang around more than a week
	//-------------------------------------------------------------
	bool Experimental_ReplaceAFunctionInSourceFileAtLine( CSquirrelVM &sideVM, 
		const char *pszSourceName, const int linenum );

	//-------------------------------------------------------------------------
	// Serialization
	//-------------------------------------------------------------------------
#ifdef TODO_SQUIRREL3_SERIALIZATION
	enum
	{
		SAVEVERSION = 2
	};

	void WriteObject( const SQObjectPtr &object );
	void WriteVM( SQVM *pVM );
	void WriteArray( SQArray *pArray );
	void WriteTable( SQTable *pTable );
	void WriteClass( SQClass *pClass );
	void WriteInstance( SQInstance *pInstance );
	void WriteGenerator( SQGenerator *pGenerator );
	void WriteClosure( SQClosure *pClosure );
	void WriteNativeClosure( SQNativeClosure *pNativeClosure );
	void WriteUserData( SQUserData *pUserData );
	void WriteUserPointer( SQUserPointer pUserPointer );
	static SQInteger SqWriteFunc(SQUserPointer up,SQUserPointer data, SQInteger size);

	void WriteFuncProto( SQFunctionProto *pFuncProto );
	void WriteWeakRef( SQWeakRef *pWeakRef );
	template <typename T>
	bool BeginRead( T **ppOld, T **ppNew );
	void MapPtr( void *pOld, void *pNew );
	bool ReadObject( SQObjectPtr &objectOut, const char *pszName = NULL );
	SQVM *ReadVM();
	void ReadVM( SQVM *pVM );
	SQTable *ReadTable();
	SQArray *ReadArray();
	SQClass *ReadClass();
	SQInstance *ReadInstance();
	SQGenerator *ReadGenerator();
	SQClosure *ReadClosure();
	SQNativeClosure *ReadNativeClosure();
	SQUserData *ReadUserData();
	SQUserPointer *ReadUserPointer();
	static SQInteger SqReadFunc(SQUserPointer up,SQUserPointer data, SQInteger size);
	SQFunctionProto *ReadFuncProto();
	SQWeakRef *ReadWeakRef( );
	bool FindKeyForObject( const SQObjectPtr &table, void *p, SQObjectPtr &key );
#endif // TODO_SQUIRREL3_SERIALIZATION

	//-------------------------------------------------------------------------
	// 
	//-------------------------------------------------------------------------

	HSQUIRRELVM		m_hVM;
	HSQREMOTEDBG	m_hDbg;
	HSQOBJECT		m_hOnCreateScopeFunc;
	HSQOBJECT		m_hOnReleaseScopeFunc;
	HSQOBJECT		m_hClassVector2D;
	HSQOBJECT		m_hClassVector;
	HSQOBJECT		m_hClassVector4D;
	HSQOBJECT		m_hClassQuaternion;
	HSQOBJECT		m_hClassQAngle;
	SQObjectPtr		m_ErrorString;
	int64			m_iUniqueIdSerialNumber;
	float			m_TimeStartExecute;

	ScriptOutputFunc_t m_pfnOutput;
	ScriptErrorFunc_t m_pfnError;

#ifdef VSQUIRREL_TEST
	ConVar			developer;
#else
	ConVarRef		developer;
#endif

	CUtlHashFast<SQClass *, CUtlHashFastGenericHash> m_TypeMap;
	friend class CVSquirrelSerializer;

	// Serialization support
	CUtlBuffer *m_pBuffer;
	CUtlMap<void *, void *> m_PtrMap;

	friend class CSquirrelMetamethodDelegateImpl;
};



#endif