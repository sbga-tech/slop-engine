//========== Copyright © 2008, Valve Corporation, All rights reserved. ========
/*! \file
	\brief Contain some implementation of vectors as Squirrel objects.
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
#include "mathlib/vector.h"
#include "vstdlib/random.h"

#include "vscript/ivscript.h"
#include "sqplushelpers.h"
#include "vsquirrelvm.h"

#include "memdbgon.h"

SQInteger VectorRelease( SQUserPointer p, SQInteger size )
{
	delete (Vector *)p;
	return 0;
}

SQInteger VectorConstruct( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = new Vector;

	int i;
	for ( i = 0; i < 3 && i < sa.GetParamCount() - 1; i++ )
	{
		(*pVector)[i] = sa.GetFloat(i + 2);
	}

	for ( ; i < 3 ; i++ )
	{
		(*pVector)[i] = 0;
	}

	sq_setinstanceup(hVM, 1, pVector);
	sq_setreleasehook( hVM, 1, &VectorRelease );
	return 0;
}

SQInteger VectorGet( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,0);
	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	const char *pszKey = sa.GetString( 2 );
	if ( pszKey && *pszKey && !*(pszKey + 1) )
	{
		int index = *pszKey - 'x';
		if ( index >=0 && index <= 2)
		{
			sq_pushfloat( hVM, (*pVector)[index] );
			return 1;
		}
	}

	sq_throwerror( hVM, CFmtStr("the index '%.50s' does not exist", ( pszKey ) ? pszKey : "<null>" ) );
	return SQ_ERROR;
}

SQInteger VectorSet( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,0);
	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	const char *pszKey = sa.GetString( 2 );
	if ( pszKey && *pszKey && !*(pszKey + 1) )
	{
		int index = *pszKey - 'x';
		if ( index >=0 && index <= 2)
		{
			(*pVector)[index] = sa.GetFloat(3);
			sq_pushfloat( hVM, (*pVector)[index] );
			return 0;
		}
	}

	sq_throwerror( hVM, CFmtStr("the index '%.50s' does not exist", ( pszKey ) ? pszKey : "<null>" ) );
	return SQ_ERROR;
}

SQInteger VectorIterate( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	static const char *results[] =
	{
		"x", "y", "z"
	};
	const char *pszKey = (sa.GetType( 2 ) == OT_NULL ) ? "w" : sa.GetString( 2 );
	if ( pszKey && *pszKey && !*(pszKey + 1) )
	{
		int index = (*pszKey - 'x' ) + 1;
		if ( index >=0 && index <= 2)
		{
			sa.Return( results[index] );
			return 1;
		}
		sq_pushnull( hVM );
		return 1;
	}
	return SQ_ERROR;
}

SQInteger VectorToString( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,0);
	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	sa.Return( (static_cast<const char *>(CFmtStr("(vector : (%f, %f, %f))", pVector->x, pVector->y, pVector->z))) );
	return 1;
}

SQInteger VectorTypeOf( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	sa.Return( "Vector" );
	return 1;
}

SQInteger VectorToKeyValueString( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,0);
	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	sa.Return( (static_cast<const char *>(CFmtStr("%f %f %f))", pVector->x, pVector->y, pVector->z))) );
	return 1;
}

SQInteger VectorAdd( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVectorSrc = (Vector *)sa.GetInstanceUp(1,0);
	Vector *pVectorAdd = (Vector *)sa.GetInstanceUp(2,0);

	if ( !pVectorSrc || !pVectorAdd )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	Vector *pResult = new Vector;

	*pResult = *pVectorSrc + *pVectorAdd;

	sq_getclass( hVM, -1 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &VectorRelease );
	sq_remove( hVM, -2 );

	return 1;
}

SQInteger VectorSubtract( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVectorSrc = (Vector *)sa.GetInstanceUp(1,0);
	Vector *pVectorAdd = (Vector *)sa.GetInstanceUp(2,0);

	if ( !pVectorSrc || !pVectorAdd )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	Vector *pResult = new Vector;

	*pResult = *pVectorSrc - *pVectorAdd;

	sq_getclass( hVM, -1 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &VectorRelease );
	sq_remove( hVM, -2 );

	return 1;
}

SQInteger VectorScale( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVectorSrc = (Vector *)sa.GetInstanceUp(1,0);

	if ( !pVectorSrc )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float scale = sa.GetFloat( 2 );
	Vector *pResult = new Vector;

	*pResult = *pVectorSrc * scale;

	sq_getclass( hVM, -2 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &VectorRelease );
	sq_remove( hVM, -2 );

	return 1;
}

SQInteger VectorLength( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,0);

	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float flLength = pVector->Length();
	sa.Return( flLength );

	return 1;
}

SQInteger VectorLengthSqr( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,0);

	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float flLength = pVector->LengthSqr();
	sa.Return( flLength );

	return 1;
}

SQInteger VectorLength2D( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,0);

	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float flLength = pVector->Length2D();
	sa.Return( flLength );

	return 1;
}

SQInteger VectorLength2DSqr( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,0);

	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float flLength = pVector->Length2DSqr();
	sa.Return( flLength );

	return 1;
}

SQInteger VectorCross( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVectorSrc = (Vector *)sa.GetInstanceUp(1,0);
	Vector *pVectorAdd = (Vector *)sa.GetInstanceUp(2,0);

	if ( !pVectorSrc || !pVectorAdd )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	Vector *pResult = new Vector;

	*pResult = (*pVectorSrc).Cross( *pVectorAdd );

	sq_getclass( hVM, -1 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &VectorRelease );
	sq_remove( hVM, -2 );

	return 1;
}

SQInteger VectorDot( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVectorSrc = (Vector *)sa.GetInstanceUp(1,0);
	Vector *pVectorAdd = (Vector *)sa.GetInstanceUp(2,0);

	if ( !pVectorSrc || !pVectorAdd )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float flResult = (*pVectorSrc).Dot( *pVectorAdd );
	sa.Return( flResult );

	return 1;
}

SQInteger VectorNorm( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,0);

	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float flLength = pVector->NormalizeInPlace();
	sa.Return( flLength );

	return 1;
}


SQRegFunction g_VectorFuncs[] =
{
	{ "constructor",	VectorConstruct,	0, NULL },
	{ "_get",			VectorGet,			2, ".." },
	{ "_set",			VectorSet,			3, "..n" },
	{ "_tostring",		VectorToString,		0, NULL },
	{ "tostring",		VectorToString,		0, NULL },
	{ "_typeof",		VectorTypeOf,		0, NULL },
	{ "_nexti",			VectorIterate,		0, NULL },
	{ "_add",			VectorAdd,			2, NULL },
	{ "_sub",			VectorSubtract,		2, NULL },
	{ "_mul",			VectorScale,		2, NULL },
	{ "ToKVString",		VectorToKeyValueString, 0, NULL },
	{ "Length",			VectorLength,		0, NULL },
	{ "LengthSqr",		VectorLengthSqr,	0, NULL },
	{ "Length2D",		VectorLength2D,		0, NULL },
	{ "Length2DSqr",	VectorLength2DSqr,	0, NULL },
	{ "Dot",			VectorDot,			2, NULL },
	{ "Cross",			VectorCross,		2, NULL },
	{ "Norm",			VectorNorm,			0, NULL },
	{ "Scale",			VectorScale,		2, NULL },
};


bool RegisterVector( HSQUIRRELVM hVM )
{
	int top = sq_gettop( hVM );

	sq_pushroottable(hVM);
	sq_pushstring(hVM,"Vector",-1);

	if (SQ_FAILED(sq_newclass(hVM,0))) 
	{
		sq_settop(hVM,top);
		return false;
	}
	HSQOBJECT hClass;
	sq_getstackobj(hVM,-1, &hClass);
	sq_settypetag(hVM,-1,TYPETAG_VECTOR);
	sq_createslot(hVM,-3);

	sq_pushobject( hVM, hClass );
	for ( int i = 0; i < ARRAYSIZE(g_VectorFuncs); i++ )
	{
		sq_pushstring(hVM,g_VectorFuncs[i].name,-1);
		sq_newclosure(hVM,g_VectorFuncs[i].f,0);
		if ( g_VectorFuncs[i].nparamscheck )
			sq_setparamscheck(hVM,g_VectorFuncs[i].nparamscheck,g_VectorFuncs[i].typemask);
		sq_setnativeclosurename(hVM,-1,g_VectorFuncs[i].name);
		sq_createslot(hVM,-3);
	}

	sq_pop(hVM,1);

	sq_settop( hVM, top );
	return true;
}