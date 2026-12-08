//========== Copyright © 2008, Valve Corporation, All rights reserved. ========
/*! \file
	\brief Contain some implementation of vector4Ds as Squirrel objects.
 */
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
#include "tier1/functors.h"
#include "tier1/utlvector.h"
#include "tier1/utlhash.h"
#include "tier1/utlbuffer.h"
#include "tier1/fmtstr.h"
#include "tier1/convar.h"
#include "mathlib/vector4d.h"
#include "vstdlib/random.h"

#include "vscript/ivscript.h"
#include "sqplushelpers.h"
#include "vsquirrelvm.h"

#include "memdbgon.h"

SQInteger Vector4DRelease( SQUserPointer p, SQInteger size )
{
	delete (Vector4D *)p;
	return 0;
}

SQInteger Vector4DConstruct( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector4D *pVector4D = new Vector4D;

	int i;
	for ( i = 0; i < 4 && i < sa.GetParamCount() - 1; i++ )
	{
		(*pVector4D)[i] = sa.GetFloat(i + 2);
	}

	for ( ; i < 4 ; i++ )
	{
		(*pVector4D)[i] = 0;
	}

	sq_setinstanceup( hVM, 1, pVector4D );
	sq_setreleasehook( hVM, 1, &Vector4DRelease );
	return 0;
}

SQInteger Vector4DGet( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector4D *pVector4D = (Vector4D *)sa.GetInstanceUp(1,0);
	if ( !pVector4D )
	{
		sq_throwerror( hVM, "null vector4D" );
		return SQ_ERROR;
	}

	const char *pszKey = sa.GetString( 2 );
	if ( pszKey && *pszKey && !*(pszKey + 1) )
	{
		int index = ( *pszKey == 'w' ) ? 3 : *pszKey - 'x';
		if ( index >=0 && index <= 3 )
		{
			sq_pushfloat( hVM, (*pVector4D)[index] );
			return 1;
		}
	}
	return SQ_ERROR;
}

SQInteger Vector4DSet( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector4D *pVector4D = (Vector4D *)sa.GetInstanceUp(1,0);
	if ( !pVector4D )
	{
		sq_throwerror( hVM, "null vector4D" );
		return SQ_ERROR;
	}

	const char *pszKey = sa.GetString( 2 );
	if ( pszKey && *pszKey && !*(pszKey + 1) )
	{
		int index = ( *pszKey == 'w' ) ? 3 : *pszKey - 'x';
		if ( index >=0 && index <= 3 )
		{
			(*pVector4D)[index] = sa.GetFloat(3);
			sq_pushfloat( hVM, (*pVector4D)[index] );
			return 0;
		}
	}
	return SQ_ERROR;
}

SQInteger Vector4DIterate( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	static const char *results[] =
	{
		"x", "y", "z", "w"
	};

	if ( sa.GetType( 2 ) == OT_NULL )
	{
		sa.Return( "x" );
		return 1;
	}

	const char *pszKey = sa.GetString( 2 );
	if ( pszKey && *pszKey && !*(pszKey + 1) )
	{
		int index = ( *pszKey == 'w' ) ? 3 : *pszKey - 'x';
		index += 1;
		if ( index >=0 && index <= 3 )
		{
			sa.Return( results[index] );
			return 1;
		}
		sq_pushnull( hVM );
		return 1;
	}
	return SQ_ERROR;
}

SQInteger Vector4DToString( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector4D *pVector4D = (Vector4D *)sa.GetInstanceUp(1,0);
	if ( !pVector4D )
	{
		sq_throwerror( hVM, "null vector4D" );
		return SQ_ERROR;
	}

	sa.Return( (static_cast<const char *>(CFmtStr("(vector4D : (%f, %f, %f, %f))", pVector4D->x, pVector4D->y, pVector4D->z, pVector4D->w))) );
	return 1;
}

SQInteger Vector4DTypeOf( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	sa.Return( "Vector4D" );
	return 1;
}

SQInteger Vector4DToKeyValueString( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector4D *pVector4D = (Vector4D *)sa.GetInstanceUp(1,0);
	if ( !pVector4D )
	{
		sq_throwerror( hVM, "null vector4D" );
		return SQ_ERROR;
	}

	sa.Return( (static_cast<const char *>(CFmtStr("%f %f %f %f))", pVector4D->x, pVector4D->y, pVector4D->z, pVector4D->w))) );
	return 1;
}

SQInteger Vector4DAdd( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector4D *pVector4DSrc = (Vector4D *)sa.GetInstanceUp(1,0);
	Vector4D *pVector4DAdd = (Vector4D *)sa.GetInstanceUp(2,0);

	if ( !pVector4DSrc || !pVector4DAdd )
	{
		sq_throwerror( hVM, "null vector4D" );
		return SQ_ERROR;
	}

	Vector4D *pResult = new Vector4D;

	*pResult = *pVector4DSrc + *pVector4DAdd;

	sq_getclass( hVM, -1 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &Vector4DRelease );
	sq_remove( hVM, -2 );

	return 1;
}

SQInteger Vector4DSubtract( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector4D *pVector4DSrc = (Vector4D *)sa.GetInstanceUp(1,0);
	Vector4D *pVector4DAdd = (Vector4D *)sa.GetInstanceUp(2,0);

	if ( !pVector4DSrc || !pVector4DAdd )
	{
		sq_throwerror( hVM, "null vector4D" );
		return SQ_ERROR;
	}

	Vector4D *pResult = new Vector4D;

	*pResult = *pVector4DSrc - *pVector4DAdd;

	sq_getclass( hVM, -1 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &Vector4DRelease );
	sq_remove( hVM, -2 );

	return 1;
}

SQInteger Vector4DScale( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector4D *pVector4DSrc = (Vector4D *)sa.GetInstanceUp(1,0);

	if ( !pVector4DSrc )
	{
		sq_throwerror( hVM, "null vector4D" );
		return SQ_ERROR;
	}

	float scale = sa.GetFloat( 2 );
	Vector4D *pResult = new Vector4D;

	*pResult = *pVector4DSrc * scale;

	sq_getclass( hVM, -2 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &Vector4DRelease );
	sq_remove( hVM, -2 );

	return 1;
}

SQInteger Vector4DLength( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector4D *pVector4D = (Vector4D *)sa.GetInstanceUp(1,0);

	if ( !pVector4D )
	{
		sq_throwerror( hVM, "null vector4D" );
		return SQ_ERROR;
	}

	float flLength = pVector4D->Length();
	sa.Return( flLength );

	return 1;
}

SQInteger Vector4DLengthSqr( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector4D *pVector4D = (Vector4D *)sa.GetInstanceUp(1,0);

	if ( !pVector4D )
	{
		sq_throwerror( hVM, "null vector4D" );
		return SQ_ERROR;
	}

	float flLength = pVector4D->LengthSqr();
	sa.Return( flLength );

	return 1;
}

SQInteger Vector4DDot( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector4D *pVector4DSrc = (Vector4D *)sa.GetInstanceUp(1,0);
	Vector4D *pVector4DAdd = (Vector4D *)sa.GetInstanceUp(2,0);

	if ( !pVector4DSrc || !pVector4DAdd )
	{
		sq_throwerror( hVM, "null vector4D" );
		return SQ_ERROR;
	}

	float flResult = (*pVector4DSrc).Dot( *pVector4DAdd );
	sa.Return( flResult );

	return 1;
}

SQInteger Vector4DNorm( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector4D *pVector4D = (Vector4D *)sa.GetInstanceUp(1,0);

	if ( !pVector4D )
	{
		sq_throwerror( hVM, "null vector4D" );
		return SQ_ERROR;
	}

	float flLength = Vector4DNormalize( *pVector4D );
	sa.Return( flLength );

	return 1;
}


SQRegFunction g_Vector4DFuncs[] =
{
	{ "constructor",	Vector4DConstruct,	0, NULL },
	{ "_get",			Vector4DGet,		2, ".." },
	{ "_set",			Vector4DSet,		3, "..n" },
	{ "_tostring",		Vector4DToString,	0, NULL },
	{ "_typeof",		Vector4DTypeOf,		0, NULL },
	{ "_nexti",			Vector4DIterate,	0, NULL },
	{ "_add",			Vector4DAdd,		2, NULL },
	{ "_sub",			Vector4DSubtract,	2, NULL },
	{ "_mul",			Vector4DScale,		2, NULL },
	{ "ToKVString",		Vector4DToKeyValueString, 0, NULL },
	{ "Length",			Vector4DLength,		0, NULL },
	{ "LengthSqr",		Vector4DLengthSqr,	0, NULL },
	{ "Dot",			Vector4DDot,		2, NULL },
	{ "Norm",			Vector4DNorm,		0, NULL },
};


bool RegisterVector4D( HSQUIRRELVM hVM )
{
	int top = sq_gettop( hVM );

	sq_pushroottable(hVM);
	sq_pushstring(hVM,"Vector4D",-1);

	if (SQ_FAILED(sq_newclass(hVM,0))) 
	{
		sq_settop(hVM,top);
		return false;
	}
	HSQOBJECT hClass;
	sq_getstackobj(hVM,-1, &hClass);
	sq_settypetag(hVM,-1,TYPETAG_VECTOR4D);
	sq_createslot(hVM,-3);

	sq_pushobject( hVM, hClass );
	for ( int i = 0; i < ARRAYSIZE(g_Vector4DFuncs); i++ )
	{
		sq_pushstring(hVM,g_Vector4DFuncs[i].name,-1);
		sq_newclosure(hVM,g_Vector4DFuncs[i].f,0);
		if ( g_Vector4DFuncs[i].nparamscheck )
			sq_setparamscheck(hVM,g_Vector4DFuncs[i].nparamscheck,g_Vector4DFuncs[i].typemask);
		sq_setnativeclosurename(hVM,-1,g_Vector4DFuncs[i].name);
		sq_createslot(hVM,-3);
	}

	sq_pop(hVM,1);

	sq_settop( hVM, top );
	return true;
}