//========== Copyright © 2008, Valve Corporation, All rights reserved. ========
/*! \file
	\brief Contain some implementation of qangles as Squirrel objects.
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

SQInteger QAngleRelease( SQUserPointer p, SQInteger size )
{
	delete (QAngle *)p;
	return 0;
}

SQInteger QAngleConstruct( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	QAngle *pQAngle = new QAngle;

	int i;
	for ( i = 0; i < 3 && i < sa.GetParamCount() - 1; i++ )
	{
		(*pQAngle)[i] = sa.GetFloat(i + 2);
	}

	for ( ; i < 3 ; i++ )
	{
		(*pQAngle)[i] = 0;
	}

	sq_setinstanceup(hVM, 1, pQAngle);
	sq_setreleasehook( hVM, 1, &QAngleRelease );
	return 0;
}

SQInteger QAngleGet( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	QAngle *pQAngle = (QAngle *)sa.GetInstanceUp(1,0);
	if ( !pQAngle )
	{
		sq_throwerror( hVM, "null qangle" );
		return SQ_ERROR;
	}

	const char *pszKey = sa.GetString( 2 );
	if ( pszKey && *pszKey && !*(pszKey + 1) )
	{
		int index = *pszKey - 'x';
		if ( index >=0 && index <= 2)
		{
			sq_pushfloat( hVM, (*pQAngle)[index] );
			return 1;
		}
	}
	return SQ_ERROR;
}

SQInteger QAngleSet( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	QAngle *pQAngle = (QAngle *)sa.GetInstanceUp(1,0);
	if ( !pQAngle )
	{
		sq_throwerror( hVM, "null qangle" );
		return SQ_ERROR;
	}

	const char *pszKey = sa.GetString( 2 );
	if ( pszKey && *pszKey && !*(pszKey + 1) )
	{
		int index = *pszKey - 'x';
		if ( index >=0 && index <= 2)
		{
			(*pQAngle)[index] = sa.GetFloat(3);
			sq_pushfloat( hVM, (*pQAngle)[index] );
			return 0;
		}
	}
	return SQ_ERROR;
}

SQInteger QAngleIterate( HSQUIRRELVM hVM )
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

SQInteger QAngleToString( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	QAngle *pQAngle = (QAngle *)sa.GetInstanceUp(1,0);
	if ( !pQAngle )
	{
		sq_throwerror( hVM, "null qangle" );
		return SQ_ERROR;
	}

	sa.Return( (static_cast<const char *>(CFmtStr("(qangle : (%f, %f, %f))", pQAngle->x, pQAngle->y, pQAngle->z))) );
	return 1;
}

SQInteger QAngleTypeOf( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	sa.Return( "QAngle" );
	return 1;
}

SQInteger QAngleToKeyValueString( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	QAngle *pQAngle = (QAngle *)sa.GetInstanceUp(1,0);
	if ( !pQAngle )
	{
		sq_throwerror( hVM, "null qangle" );
		return SQ_ERROR;
	}

	sa.Return( (static_cast<const char *>(CFmtStr("%f %f %f))", pQAngle->x, pQAngle->y, pQAngle->z))) );
	return 1;
}

SQInteger QAngleAdd( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	QAngle *pQAngleSrc = (QAngle *)sa.GetInstanceUp(1,0);
	QAngle *pQAngleAdd = (QAngle *)sa.GetInstanceUp(2,0);

	if ( !pQAngleSrc || !pQAngleAdd )
	{
		sq_throwerror( hVM, "null qangle" );
		return SQ_ERROR;
	}

	QAngle *pResult = new QAngle;

	*pResult = *pQAngleSrc + *pQAngleAdd;

	sq_getclass( hVM, -1 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &QAngleRelease );
	sq_remove( hVM, -2 );

	return 1;
}

SQInteger QAngleSubtract( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	QAngle *pQAngleSrc = (QAngle *)sa.GetInstanceUp(1,0);
	QAngle *pQAngleAdd = (QAngle *)sa.GetInstanceUp(2,0);

	if ( !pQAngleSrc || !pQAngleAdd )
	{
		sq_throwerror( hVM, "null qangle" );
		return SQ_ERROR;
	}

	QAngle *pResult = new QAngle;

	*pResult = *pQAngleSrc - *pQAngleAdd;

	sq_getclass( hVM, -1 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &QAngleRelease );
	sq_remove( hVM, -2 );

	return 1;
}

SQInteger QAngleScale( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	QAngle *pQAngleSrc = (QAngle *)sa.GetInstanceUp(1,0);

	if ( !pQAngleSrc )
	{
		sq_throwerror( hVM, "null qangle" );
		return SQ_ERROR;
	}

	float scale = sa.GetFloat( 2 );
	QAngle *pResult = new QAngle;

	*pResult = *pQAngleSrc * scale;

	sq_getclass( hVM, -2 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &QAngleRelease );
	sq_remove( hVM, -2 );

	return 1;
}


SQInteger QAnglePitch( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	QAngle *pQAngle = (QAngle *)sa.GetInstanceUp(1,0);

	if ( !pQAngle )
	{
		sq_throwerror( hVM, "null qangle" );
		return SQ_ERROR;
	}

	float flPitch = pQAngle->x;
	sa.Return( flPitch );

	return 1;
}

SQInteger QAngleYaw( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	QAngle *pQAngle = (QAngle *)sa.GetInstanceUp(1,0);

	if ( !pQAngle )
	{
		sq_throwerror( hVM, "null qangle" );
		return SQ_ERROR;
	}

	float flYaw = pQAngle->y;
	sa.Return( flYaw );

	return 1;
}

SQInteger QAngleRoll( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	QAngle *pQAngle = (QAngle *)sa.GetInstanceUp(1,0);

	if ( !pQAngle )
	{
		sq_throwerror( hVM, "null qangle" );
		return SQ_ERROR;
	}

	float flRoll = pQAngle->z;
	sa.Return( flRoll );

	return 1;
}

SQInteger QAngleForward( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	QAngle *pQAngle = (QAngle *)sa.GetInstanceUp(1,0);

	if ( !pQAngle )
	{
		sq_throwerror( hVM, "null qangle" );
		return SQ_ERROR;
	}

	Vector *pResult = new Vector;
	AngleVectors( *pQAngle, pResult );
	sa.Return( pResult );

	return 1;
}

SQInteger QAngleLeft( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	QAngle *pQAngle = (QAngle *)sa.GetInstanceUp(1,0);

	if ( !pQAngle )
	{
		sq_throwerror( hVM, "null qangle" );
		return SQ_ERROR;
	}

	Vector vForward, vUp;
	Vector *pResult = new Vector;
	AngleVectors( *pQAngle, &vForward, pResult, &vUp );
	sa.Return( pResult );

	return 1;
}

SQInteger QAngleUp( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	QAngle *pQAngle = (QAngle *)sa.GetInstanceUp(1,0);

	if ( !pQAngle )
	{
		sq_throwerror( hVM, "null qangle" );
		return SQ_ERROR;
	}

	Vector vForward, vLeft;
	Vector *pResult = new Vector;
	AngleVectors( *pQAngle, &vForward, &vLeft, pResult );
	sa.Return( pResult );

	return 1;
}

SQInteger QAngleToQuat( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	QAngle *pQAngle = (QAngle *)sa.GetInstanceUp(1,0);

	if ( !pQAngle )
	{
		sq_throwerror( hVM, "null qangle" );
		return SQ_ERROR;
	}

	Quaternion *pResult = new Quaternion;
	AngleQuaternion( *pQAngle, *pResult );
	sa.Return( pResult );

	return 1;
}

SQRegFunction g_QAngleFuncs[] =
{
	{ "constructor",	QAngleConstruct,	0, NULL },
	{ "_get",			QAngleGet,			2, ".." },
	{ "_set",			QAngleSet,			3, "..n" },
	{ "_tostring",		QAngleToString,		0, NULL },
	{ "_typeof",		QAngleTypeOf,		0, NULL },
	{ "_nexti",			QAngleIterate,		0, NULL },
	{ "_add",			QAngleAdd,			2, NULL },
	{ "_sub",			QAngleSubtract,		2, NULL },
	{ "_mul",			QAngleScale,		2, NULL },
	{ "ToKVString",		QAngleToKeyValueString, 0, NULL },
	{ "Pitch",			QAnglePitch,		0, NULL },
	{ "Yaw",			QAngleYaw,			0, NULL },
	{ "Roll",			QAngleRoll,			0, NULL },
	{ "Forward",		QAngleForward,		0, NULL },
	{ "Left",			QAngleLeft,			0, NULL },
	{ "Up",				QAngleUp,			0, NULL },
	{ "ToQuat",			QAngleToQuat,		0, NULL },
};


bool RegisterQAngle( HSQUIRRELVM hVM )
{
	int top = sq_gettop( hVM );

	sq_pushroottable(hVM);
	sq_pushstring(hVM,"QAngle",-1);

	if (SQ_FAILED(sq_newclass(hVM,0))) 
	{
		sq_settop(hVM,top);
		return false;
	}
	HSQOBJECT hClass;
	sq_getstackobj(hVM,-1, &hClass);
	sq_settypetag(hVM,-1,TYPETAG_QANGLE);
	sq_createslot(hVM,-3);

	sq_pushobject( hVM, hClass );
	for ( int i = 0; i < ARRAYSIZE(g_QAngleFuncs); i++ )
	{
		sq_pushstring(hVM,g_QAngleFuncs[i].name,-1);
		sq_newclosure(hVM,g_QAngleFuncs[i].f,0);
		if ( g_QAngleFuncs[i].nparamscheck )
			sq_setparamscheck(hVM,g_QAngleFuncs[i].nparamscheck,g_QAngleFuncs[i].typemask);
		sq_setnativeclosurename(hVM,-1,g_QAngleFuncs[i].name);
		sq_createslot(hVM,-3);
	}

	sq_pop(hVM,1);

	sq_settop( hVM, top );
	return true;
}