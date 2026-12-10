// Script access to entity fields by name ("NetProps"), as retail L4D2 exposes it. A name resolves through the
// entity's send table first (nested tables with "a.b", SendPropArray and SendPropArray3 arrays) and its datamap
// second (embedded maps with "a.b"); a trailing "[n]" selects an array element. Values are read and written in place,
// and a write marks the entity's network state changed.

#include "cbase.h"
#include "netpropmanager.h"
#include "sendproxy.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern void SendProxy_StringT_To_String( const SendProp *pProp, const void *pStruct, const void *pVarData,
	DVariant *pOut, int iElement, int objectID );

CNetPropManager g_NetPropManager;

namespace
{
enum NetPropKind_t
{
	kPropInt,
	kPropInt64,
	kPropFloat,
	kPropVector,
	kPropVectorXY,
	kPropCharArray,
	kPropStringT,
	kPropEHandle,
	kPropClassPtr,
};

struct NetProp_t
{
	NetPropKind_t m_Kind;
	char *m_pData;		// first element
	int m_nSize;		// bytes of a kPropInt element, buffer length of a kPropCharArray; 0 while unknown
	bool m_bUnsigned;
	int m_nElements;
	int m_nStride;
};

const int kMaxPropName = 256;

// Classifies a send table leaf; fails for types scripts cannot address.
bool SetSendLeaf( const SendProp *pProp, char *pData, NetProp_t &prop )
{
	prop.m_pData = pData;
	prop.m_nSize = 0;
	prop.m_bUnsigned = ( pProp->GetFlags() & SPROP_UNSIGNED ) != 0;
	prop.m_nElements = 1;
	prop.m_nStride = 0;

	switch ( pProp->GetType() )
	{
	case DPT_Int:
	{
		SendVarProxyFn fn = pProp->GetProxyFn();
		prop.m_Kind = kPropInt;
		if ( fn == SendProxy_EHandleToInt )
		{
			prop.m_Kind = kPropEHandle;
		}
		else if ( fn == g_StandardSendProxies.m_Int8ToInt32 || fn == g_StandardSendProxies.m_UInt8ToInt32 )
		{
			prop.m_nSize = 1;
		}
		else if ( fn == g_StandardSendProxies.m_Int16ToInt32 || fn == g_StandardSendProxies.m_UInt16ToInt32 )
		{
			prop.m_nSize = 2;
		}
		else if ( fn == g_StandardSendProxies.m_Int32ToInt32 || fn == g_StandardSendProxies.m_UInt32ToInt32 ||
				  fn == SendProxy_Color32ToInt32 )
		{
			prop.m_nSize = 4;
		}
		return true;
	}
	case DPT_Int64:
		prop.m_Kind = kPropInt64;
		return true;
	case DPT_Float:
		prop.m_Kind = kPropFloat;
		return true;
	case DPT_Vector:
		prop.m_Kind = kPropVector;
		return true;
	case DPT_VectorXY:
		prop.m_Kind = kPropVectorXY;
		return true;
	case DPT_String:
		prop.m_Kind = ( pProp->GetProxyFn() == SendProxy_StringT_To_String ) ? kPropStringT : kPropCharArray;
		return true;
	default:
		return false;
	}
}

// Address of a nested send table's data, or NULL when it hangs off an unset pointer.
char *SendTableBase( const SendProp *pProp, char *pBase )
{
	char *pData = pBase + pProp->GetOffset();
	if ( pProp->GetDataTableProxyFn() == SendProxy_DataTablePtrToDataTable )
	{
		return *(char **)pData;
	}
	return pData;
}

bool FindSendProp( SendTable *pTable, const char *pszName, char *pBase, NetProp_t &prop )
{
	const char *pszDot = V_strchr( pszName, '.' );
	int nLen = pszDot ? pszDot - pszName : V_strlen( pszName );

	for ( int i = 0; i < pTable->GetNumProps(); ++i )
	{
		SendProp *pProp = pTable->GetProp( i );
		if ( pProp->IsExcludeProp() || pProp->IsInsideArray() )
			continue;

		const char *pszPropName = pProp->GetName();
		if ( V_strncmp( pszPropName, pszName, nLen ) || pszPropName[nLen] )
			continue;

		if ( pProp->GetType() == DPT_DataTable )
		{
			char *pTableBase = SendTableBase( pProp, pBase );
			if ( !pTableBase )
				return false;
			SendTable *pChild = pProp->GetDataTable();
			if ( pszDot )
				return FindSendProp( pChild, pszDot + 1, pTableBase, prop );

			// Only a SendPropArray3 table names a value; its elements are props "000", "001", ...
			if ( !pProp->GetArrayProp() || !pChild->GetNumProps() )
				return false;
			const SendProp *pFirst = pChild->GetProp( 0 );
			if ( !SetSendLeaf( pFirst, pTableBase + pFirst->GetOffset(), prop ) )
				return false;
			prop.m_nElements = pChild->GetNumProps();
			prop.m_nStride = prop.m_nElements > 1 ? pChild->GetProp( 1 )->GetOffset() - pFirst->GetOffset() : 0;
			return true;
		}

		if ( pszDot )
			return false;

		if ( pProp->GetType() == DPT_Array )
		{
			const SendProp *pElement = pProp->GetArrayProp();
			if ( !SetSendLeaf( pElement, pBase + pElement->GetOffset(), prop ) )
				return false;
			prop.m_nElements = pProp->GetNumElements();
			prop.m_nStride = pProp->GetElementStride();
			return true;
		}

		return SetSendLeaf( pProp, pBase + pProp->GetOffset(), prop );
	}

	// Not at this level: look through the nested tables (baseclass, local data, ...).
	for ( int i = 0; i < pTable->GetNumProps(); ++i )
	{
		SendProp *pProp = pTable->GetProp( i );
		if ( pProp->GetType() != DPT_DataTable || pProp->IsExcludeProp() || pProp->GetArrayProp() )
			continue;

		char *pTableBase = SendTableBase( pProp, pBase );
		if ( pTableBase && FindSendProp( pProp->GetDataTable(), pszName, pTableBase, prop ) )
			return true;
	}
	return false;
}

const typedescription_t *FindDataField( datamap_t *pMap, const char *pszName, int &nOffset )
{
	const char *pszDot = V_strchr( pszName, '.' );
	int nLen = pszDot ? pszDot - pszName : V_strlen( pszName );

	for ( ; pMap; pMap = pMap->baseMap )
	{
		for ( int i = 0; i < pMap->dataNumFields; ++i )
		{
			const typedescription_t &field = pMap->dataDesc[i];
			if ( !field.fieldName || V_strncmp( field.fieldName, pszName, nLen ) || field.fieldName[nLen] )
				continue;

			if ( pszDot )
			{
				if ( field.fieldType != FIELD_EMBEDDED || !field.td )
					return NULL;
				nOffset += field.fieldOffset;
				return FindDataField( field.td, pszDot + 1, nOffset );
			}

			nOffset += field.fieldOffset;
			return &field;
		}
	}
	return NULL;
}

bool SetDataLeaf( const typedescription_t &field, char *pData, NetProp_t &prop )
{
	prop.m_pData = pData;
	prop.m_nSize = 0;
	prop.m_bUnsigned = false;
	prop.m_nElements = field.fieldSize;
	prop.m_nStride = field.fieldSize ? field.fieldSizeInBytes / field.fieldSize : 0;

	switch ( field.fieldType )
	{
	case FIELD_FLOAT:
	case FIELD_TIME:
		prop.m_Kind = kPropFloat;
		return true;
	case FIELD_VECTOR:
	case FIELD_POSITION_VECTOR:
		prop.m_Kind = kPropVector;
		return true;
	case FIELD_STRING:
	case FIELD_MODELNAME:
	case FIELD_SOUNDNAME:
		prop.m_Kind = kPropStringT;
		return true;
	case FIELD_CHARACTER:
		if ( field.fieldSize > 1 )
		{
			// A char array is one string, not an array of characters.
			prop.m_Kind = kPropCharArray;
			prop.m_nSize = field.fieldSize;
			prop.m_nElements = 1;
			prop.m_nStride = 0;
			return true;
		}
		prop.m_Kind = kPropInt;
		prop.m_nSize = 1;
		return true;
	case FIELD_BOOLEAN:
		prop.m_Kind = kPropInt;
		prop.m_nSize = 1;
		prop.m_bUnsigned = true;
		return true;
	case FIELD_SHORT:
		prop.m_Kind = kPropInt;
		prop.m_nSize = 2;
		return true;
	case FIELD_INTEGER:
	case FIELD_TICK:
	case FIELD_MODELINDEX:
	case FIELD_MATERIALINDEX:
	case FIELD_COLOR32:
		prop.m_Kind = kPropInt;
		prop.m_nSize = 4;
		return true;
	case FIELD_INTEGER64:
		prop.m_Kind = kPropInt64;
		return true;
	case FIELD_EHANDLE:
		prop.m_Kind = kPropEHandle;
		return true;
	case FIELD_CLASSPTR:
		prop.m_Kind = kPropClassPtr;
		return true;
	default:
		return false;
	}
}

// Resolves pszName on pEntity to the address of element nElement. pszName may end in "[n]", which adds n to
// nElement.
bool FindProp( CBaseEntity *pEntity, const char *pszName, int nElement, NetProp_t &prop )
{
	if ( !pEntity || !pszName )
		return false;

	char szName[kMaxPropName];
	V_strncpy( szName, pszName, sizeof( szName ) );
	char *pszBracket = V_strchr( szName, '[' );
	if ( pszBracket )
	{
		nElement += V_atoi( pszBracket + 1 );
		*pszBracket = '\0';
	}

	char *pBase = (char *)pEntity;
	bool bFound = FindSendProp( pEntity->GetServerClass()->m_pTable, szName, pBase, prop );
	if ( bFound && ( ( prop.m_Kind == kPropInt && !prop.m_nSize ) || ( prop.m_Kind == kPropCharArray ) ) )
	{
		// A custom int proxy or a char array does not tell the field's size; the datamap entry for the same field does.
		int nOffset = 0;
		const typedescription_t *pField = FindDataField( pEntity->GetDataDescMap(), szName, nOffset );
		NetProp_t dataProp;
		if ( pField && pBase + nOffset == prop.m_pData && SetDataLeaf( *pField, pBase + nOffset, dataProp ) &&
			 ( dataProp.m_Kind == prop.m_Kind || ( prop.m_Kind == kPropInt && dataProp.m_Kind == kPropEHandle ) ) )
		{
			prop.m_Kind = dataProp.m_Kind;
			prop.m_nSize = dataProp.m_nSize;
		}
		else if ( prop.m_Kind == kPropInt )
		{
			prop.m_nSize = sizeof( int );
		}
	}

	if ( !bFound )
	{
		int nOffset = 0;
		const typedescription_t *pField = FindDataField( pEntity->GetDataDescMap(), szName, nOffset );
		bFound = pField && SetDataLeaf( *pField, pBase + nOffset, prop );
	}

	if ( !bFound || nElement < 0 || nElement >= prop.m_nElements )
		return false;

	prop.m_pData += nElement * prop.m_nStride;
	return true;
}

int ReadInt( const NetProp_t &prop )
{
	switch ( prop.m_Kind )
	{
	case kPropInt:
		switch ( prop.m_nSize )
		{
		case 1:
			return prop.m_bUnsigned ? *(uint8 *)prop.m_pData : *(int8 *)prop.m_pData;
		case 2:
			return prop.m_bUnsigned ? *(uint16 *)prop.m_pData : *(int16 *)prop.m_pData;
		default:
			return *(int32 *)prop.m_pData;
		}
	case kPropInt64:
		return (int)*(int64 *)prop.m_pData;
	case kPropEHandle:
		return ( (CBaseHandle *)prop.m_pData )->ToInt();
	default:
		return 0;
	}
}

bool WriteInt( const NetProp_t &prop, int nValue )
{
	switch ( prop.m_Kind )
	{
	case kPropInt:
		switch ( prop.m_nSize )
		{
		case 1:
			*(int8 *)prop.m_pData = (int8)nValue;
			return true;
		case 2:
			*(int16 *)prop.m_pData = (int16)nValue;
			return true;
		default:
			*(int32 *)prop.m_pData = nValue;
			return true;
		}
	case kPropInt64:
		*(int64 *)prop.m_pData = nValue;
		return true;
	case kPropEHandle:
		*(CBaseHandle *)prop.m_pData = CBaseHandle::UnsafeFromIndex( nValue );
		return true;
	default:
		return false;
	}
}

CBaseEntity *ReadEntity( const NetProp_t &prop )
{
	switch ( prop.m_Kind )
	{
	case kPropEHandle:
		return gEntList.GetBaseEntity( *(CBaseHandle *)prop.m_pData );
	case kPropClassPtr:
		return *(CBaseEntity **)prop.m_pData;
	default:
		return NULL;
	}
}

const char *ReadString( const NetProp_t &prop )
{
	static char s_szValue[1024];
	switch ( prop.m_Kind )
	{
	case kPropStringT:
		return STRING( *(string_t *)prop.m_pData );
	case kPropCharArray:
	{
		// Copy so a char array without its terminator never reads past the field.
		int nSize = prop.m_nSize ? MIN( prop.m_nSize + 1, (int)sizeof( s_szValue ) ) : (int)sizeof( s_szValue );
		V_strncpy( s_szValue, prop.m_pData, nSize );
		return s_szValue;
	}
	default:
		return "";
	}
}

void MarkChanged( CBaseEntity *pEntity )
{
	pEntity->NetworkStateChanged();
}

int GetInt( HSCRIPT hEntity, const char *pszProp, int nElement )
{
	NetProp_t prop;
	return FindProp( ToEnt( hEntity ), pszProp, nElement, prop ) ? ReadInt( prop ) : 0;
}

float GetFloat( HSCRIPT hEntity, const char *pszProp, int nElement )
{
	NetProp_t prop;
	if ( !FindProp( ToEnt( hEntity ), pszProp, nElement, prop ) || prop.m_Kind != kPropFloat )
		return 0.0f;
	return *(float *)prop.m_pData;
}

const char *GetString( HSCRIPT hEntity, const char *pszProp, int nElement )
{
	NetProp_t prop;
	return FindProp( ToEnt( hEntity ), pszProp, nElement, prop ) ? ReadString( prop ) : "";
}

Vector GetVector( HSCRIPT hEntity, const char *pszProp, int nElement )
{
	NetProp_t prop;
	if ( !FindProp( ToEnt( hEntity ), pszProp, nElement, prop ) )
		return vec3_origin;

	const float *pValue = (const float *)prop.m_pData;
	switch ( prop.m_Kind )
	{
	case kPropVector:
		return Vector( pValue[0], pValue[1], pValue[2] );
	case kPropVectorXY:
		return Vector( pValue[0], pValue[1], 0.0f );
	default:
		return vec3_origin;
	}
}

HSCRIPT GetEntity( HSCRIPT hEntity, const char *pszProp, int nElement )
{
	NetProp_t prop;
	return FindProp( ToEnt( hEntity ), pszProp, nElement, prop ) ? ToHScript( ReadEntity( prop ) ) : NULL;
}

void SetInt( HSCRIPT hEntity, const char *pszProp, int nValue, int nElement )
{
	CBaseEntity *pEntity = ToEnt( hEntity );
	NetProp_t prop;
	if ( FindProp( pEntity, pszProp, nElement, prop ) && WriteInt( prop, nValue ) )
	{
		MarkChanged( pEntity );
	}
}

void SetFloat( HSCRIPT hEntity, const char *pszProp, float flValue, int nElement )
{
	CBaseEntity *pEntity = ToEnt( hEntity );
	NetProp_t prop;
	if ( FindProp( pEntity, pszProp, nElement, prop ) && prop.m_Kind == kPropFloat )
	{
		*(float *)prop.m_pData = flValue;
		MarkChanged( pEntity );
	}
}

void SetString( HSCRIPT hEntity, const char *pszProp, const char *pszValue, int nElement )
{
	CBaseEntity *pEntity = ToEnt( hEntity );
	NetProp_t prop;
	if ( !FindProp( pEntity, pszProp, nElement, prop ) )
		return;

	if ( prop.m_Kind == kPropStringT )
	{
		*(string_t *)prop.m_pData = AllocPooledString( pszValue );
	}
	else if ( prop.m_Kind == kPropCharArray && prop.m_nSize )
	{
		V_strncpy( prop.m_pData, pszValue, prop.m_nSize );
	}
	else
	{
		if ( prop.m_Kind == kPropCharArray )
		{
			Warning( "NetProps.SetPropString: %s on %s has no known buffer size\n", pszProp, pEntity->GetClassname() );
		}
		return;
	}
	MarkChanged( pEntity );
}

void SetVector( HSCRIPT hEntity, const char *pszProp, const Vector &vecValue, int nElement )
{
	CBaseEntity *pEntity = ToEnt( hEntity );
	NetProp_t prop;
	if ( !FindProp( pEntity, pszProp, nElement, prop ) )
		return;

	float *pValue = (float *)prop.m_pData;
	switch ( prop.m_Kind )
	{
	case kPropVector:
		pValue[2] = vecValue.z;
		// fall through
	case kPropVectorXY:
		pValue[0] = vecValue.x;
		pValue[1] = vecValue.y;
		MarkChanged( pEntity );
		break;
	default:
		break;
	}
}

void SetEntity( HSCRIPT hEntity, const char *pszProp, HSCRIPT hValue, int nElement )
{
	CBaseEntity *pEntity = ToEnt( hEntity );
	NetProp_t prop;
	if ( !FindProp( pEntity, pszProp, nElement, prop ) )
		return;

	CBaseEntity *pValue = ToEnt( hValue );
	switch ( prop.m_Kind )
	{
	case kPropEHandle:
		*(CBaseHandle *)prop.m_pData = pValue ? pValue->GetRefEHandle() : CBaseHandle();
		MarkChanged( pEntity );
		break;
	case kPropClassPtr:
		*(CBaseEntity **)prop.m_pData = pValue;
		MarkChanged( pEntity );
		break;
	default:
		break;
	}
}
} // namespace

int CNetPropManager::GetPropInt( HSCRIPT hEntity, const char *pszProp )
{
	return GetInt( hEntity, pszProp, 0 );
}

float CNetPropManager::GetPropFloat( HSCRIPT hEntity, const char *pszProp )
{
	return GetFloat( hEntity, pszProp, 0 );
}

const char *CNetPropManager::GetPropString( HSCRIPT hEntity, const char *pszProp )
{
	return GetString( hEntity, pszProp, 0 );
}

Vector CNetPropManager::GetPropVector( HSCRIPT hEntity, const char *pszProp )
{
	return GetVector( hEntity, pszProp, 0 );
}

HSCRIPT CNetPropManager::GetPropEntity( HSCRIPT hEntity, const char *pszProp )
{
	return GetEntity( hEntity, pszProp, 0 );
}

void CNetPropManager::SetPropInt( HSCRIPT hEntity, const char *pszProp, int nValue )
{
	SetInt( hEntity, pszProp, nValue, 0 );
}

void CNetPropManager::SetPropFloat( HSCRIPT hEntity, const char *pszProp, float flValue )
{
	SetFloat( hEntity, pszProp, flValue, 0 );
}

void CNetPropManager::SetPropString( HSCRIPT hEntity, const char *pszProp, const char *pszValue )
{
	SetString( hEntity, pszProp, pszValue, 0 );
}

void CNetPropManager::SetPropVector( HSCRIPT hEntity, const char *pszProp, const Vector &vecValue )
{
	SetVector( hEntity, pszProp, vecValue, 0 );
}

void CNetPropManager::SetPropEntity( HSCRIPT hEntity, const char *pszProp, HSCRIPT hValue )
{
	SetEntity( hEntity, pszProp, hValue, 0 );
}

int CNetPropManager::GetPropIntArray( HSCRIPT hEntity, const char *pszProp, int nElement )
{
	return GetInt( hEntity, pszProp, nElement );
}

float CNetPropManager::GetPropFloatArray( HSCRIPT hEntity, const char *pszProp, int nElement )
{
	return GetFloat( hEntity, pszProp, nElement );
}

const char *CNetPropManager::GetPropStringArray( HSCRIPT hEntity, const char *pszProp, int nElement )
{
	return GetString( hEntity, pszProp, nElement );
}

Vector CNetPropManager::GetPropVectorArray( HSCRIPT hEntity, const char *pszProp, int nElement )
{
	return GetVector( hEntity, pszProp, nElement );
}

HSCRIPT CNetPropManager::GetPropEntityArray( HSCRIPT hEntity, const char *pszProp, int nElement )
{
	return GetEntity( hEntity, pszProp, nElement );
}

void CNetPropManager::SetPropIntArray( HSCRIPT hEntity, const char *pszProp, int nValue, int nElement )
{
	SetInt( hEntity, pszProp, nValue, nElement );
}

void CNetPropManager::SetPropFloatArray( HSCRIPT hEntity, const char *pszProp, float flValue, int nElement )
{
	SetFloat( hEntity, pszProp, flValue, nElement );
}

void CNetPropManager::SetPropStringArray( HSCRIPT hEntity, const char *pszProp, const char *pszValue, int nElement )
{
	SetString( hEntity, pszProp, pszValue, nElement );
}

void CNetPropManager::SetPropVectorArray( HSCRIPT hEntity, const char *pszProp, const Vector &vecValue, int nElement )
{
	SetVector( hEntity, pszProp, vecValue, nElement );
}

void CNetPropManager::SetPropEntityArray( HSCRIPT hEntity, const char *pszProp, HSCRIPT hValue, int nElement )
{
	SetEntity( hEntity, pszProp, hValue, nElement );
}

bool CNetPropManager::HasProp( HSCRIPT hEntity, const char *pszProp )
{
	NetProp_t prop;
	return FindProp( ToEnt( hEntity ), pszProp, 0, prop );
}

const char *CNetPropManager::GetPropType( HSCRIPT hEntity, const char *pszProp )
{
	NetProp_t prop;
	if ( !FindProp( ToEnt( hEntity ), pszProp, 0, prop ) )
		return "";

	switch ( prop.m_Kind )
	{
	case kPropInt:
	case kPropInt64:
		return "integer";
	case kPropFloat:
		return "float";
	case kPropVector:
	case kPropVectorXY:
		return "vector";
	case kPropCharArray:
	case kPropStringT:
		return "string";
	default:
		return "entity";
	}
}

int CNetPropManager::GetPropArraySize( HSCRIPT hEntity, const char *pszProp )
{
	NetProp_t prop;
	return FindProp( ToEnt( hEntity ), pszProp, 0, prop ) ? prop.m_nElements : -1;
}

BEGIN_SCRIPTDESC_ROOT( CNetPropManager, SCRIPT_SINGLETON "Used to get/set entity network fields" )
	DEFINE_SCRIPTFUNC( GetPropInt, "Arguments: ( entity, propertyName )" )
	DEFINE_SCRIPTFUNC( GetPropFloat, "Arguments: ( entity, propertyName )" )
	DEFINE_SCRIPTFUNC( GetPropVector, "Arguments: ( entity, propertyName )" )
	DEFINE_SCRIPTFUNC( GetPropEntity, "Arguments: ( entity, propertyName ) - returns an entity" )
	DEFINE_SCRIPTFUNC( GetPropString, "Arguments: ( entity, propertyName )" )
	DEFINE_SCRIPTFUNC( SetPropInt, "Arguments: ( entity, propertyName, value )" )
	DEFINE_SCRIPTFUNC( SetPropFloat, "Arguments: ( entity, propertyName, value )" )
	DEFINE_SCRIPTFUNC( SetPropVector, "Arguments: ( entity, propertyName, value )" )
	DEFINE_SCRIPTFUNC( SetPropEntity, "Arguments: ( entity, propertyName, value )" )
	DEFINE_SCRIPTFUNC( SetPropString, "Arguments: ( entity, propertyName, value )" )
	DEFINE_SCRIPTFUNC( GetPropIntArray, "Arguments: ( entity, propertyName, arrayElement )" )
	DEFINE_SCRIPTFUNC( GetPropFloatArray, "Arguments: ( entity, propertyName, arrayElement )" )
	DEFINE_SCRIPTFUNC( GetPropVectorArray, "Arguments: ( entity, propertyName, arrayElement )" )
	DEFINE_SCRIPTFUNC( GetPropEntityArray, "Arguments: ( entity, propertyName, arrayElement ) - returns an entity" )
	DEFINE_SCRIPTFUNC( GetPropStringArray, "Arguments: ( entity, propertyName, arrayElement )" )
	DEFINE_SCRIPTFUNC( SetPropIntArray, "Arguments: ( entity, propertyName, value, arrayElement )" )
	DEFINE_SCRIPTFUNC( SetPropFloatArray, "Arguments: ( entity, propertyName, value, arrayElement )" )
	DEFINE_SCRIPTFUNC( SetPropVectorArray, "Arguments: ( entity, propertyName, value, arrayElement )" )
	DEFINE_SCRIPTFUNC( SetPropEntityArray, "Arguments: ( entity, propertyName, value, arrayElement )" )
	DEFINE_SCRIPTFUNC( SetPropStringArray, "Arguments: ( entity, propertyName, value, arrayElement )" )
	DEFINE_SCRIPTFUNC( GetPropArraySize, "Arguments: ( entity, propertyName )" )
	DEFINE_SCRIPTFUNC( HasProp, "Arguments: ( entity, propertyName )" )
	DEFINE_SCRIPTFUNC( GetPropType, "Arguments: ( entity, propertyName ) - return the prop type as a string" )
END_SCRIPTDESC();
