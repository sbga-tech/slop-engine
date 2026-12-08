//========== Copyright © 2008, Valve Corporation, All rights reserved. ========
/*! \file
	\brief Contain some implementation of quaternions as Squirrel objects.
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
#include "mathlib/mathlib.h"
#include "vstdlib/random.h"

#include "vscript/ivscript.h"
#include "sqplushelpers.h"
#include "vsquirrelvm.h"

#include "memdbgon.h"

SQInteger QuatRelease( SQUserPointer p, SQInteger size )
{
	delete (Quaternion *)p;
	return 0;
}

SQInteger QuatConstruct( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Quaternion *pQuat = new Quaternion;

	int nCount = sa.GetParamCount();
	int i;
	for ( i = 0; i < 4 && i < nCount - 1; i++ )
	{
		(*pQuat)[i] = sa.GetFloat(i + 2);
	}

	for ( ; i < 4 ; i++ )
	{
		(*pQuat)[i] = 0.0f;
	}

	if ( nCount == 1 )
	{
		(*pQuat)[3] = 1.0f;
	}

	sq_setinstanceup( hVM, 1, pQuat );
	sq_setreleasehook( hVM, 1, &QuatRelease );
	return 0;
}

SQInteger QuatGet( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Quaternion *pQuat = (Quaternion *)sa.GetInstanceUp(1,0);
	if ( !pQuat )
	{
		sq_throwerror( hVM, "null quaternion" );
		return SQ_ERROR;
	}

	const char *pszKey = sa.GetString( 2 );
	if ( pszKey && *pszKey && !*(pszKey + 1) )
	{
		int index = ( *pszKey == 'w' ) ? 3 : *pszKey - 'x';
		if ( index >=0 && index <= 3 )
		{
			sq_pushfloat( hVM, (*pQuat)[index] );
			return 1;
		}
	}
	return SQ_ERROR;
}

SQInteger QuatSet( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Quaternion *pQuat = (Quaternion *)sa.GetInstanceUp(1,0);
	if ( !pQuat )
	{
		sq_throwerror( hVM, "null quaternion" );
		return SQ_ERROR;
	}

	const char *pszKey = sa.GetString( 2 );
	if ( pszKey && *pszKey && !*(pszKey + 1) )
	{
		int index = ( *pszKey == 'w' ) ? 3 : *pszKey - 'x';
		if ( index >=0 && index <= 3 )
		{
			(*pQuat)[index] = sa.GetFloat(3);
			sq_pushfloat( hVM, (*pQuat)[index] );
			return 0;
		}
	}
	return SQ_ERROR;
}

SQInteger QuatIterate( HSQUIRRELVM hVM )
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

SQInteger QuatToString( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Quaternion *pQuat = (Quaternion *)sa.GetInstanceUp(1,0);
	if ( !pQuat )
	{
		sq_throwerror( hVM, "null quaternion" );
		return SQ_ERROR;
	}

	sa.Return( (static_cast<const char *>(CFmtStr("(quaternion : (%f, %f, %f, %f))", pQuat->x, pQuat->y, pQuat->z, pQuat->w))) );
	return 1;
}

SQInteger QuatTypeOf( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	sa.Return( "Quaternion" );
	return 1;
}

SQInteger QuatToKeyValueString( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Quaternion *pQuat = (Quaternion *)sa.GetInstanceUp(1,0);
	if ( !pQuat )
	{
		sq_throwerror( hVM, "null quaternion" );
		return SQ_ERROR;
	}

	sa.Return( (static_cast<const char *>(CFmtStr("%f %f %f %f))", pQuat->x, pQuat->y, pQuat->z, pQuat->w))) );
	return 1;
}

SQInteger QuatAdd( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Quaternion *pQuatSrc = (Quaternion *)sa.GetInstanceUp(1,0);
	Quaternion *pQuatAdd = (Quaternion *)sa.GetInstanceUp(2,0);

	if ( !pQuatSrc || !pQuatAdd )
	{
		sq_throwerror( hVM, "null quaternion" );
		return SQ_ERROR;
	}

	Quaternion *pResult = new Quaternion;

	QuaternionAdd( *pQuatSrc, *pQuatAdd, *pResult );

	sq_getclass( hVM, -1 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &QuatRelease );
	sq_remove( hVM, -2 );

	return 1;
}

SQInteger QuatSubtract( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Quaternion *pQuatSrc = (Quaternion *)sa.GetInstanceUp(1,0);
	Quaternion *pQuatSub = (Quaternion *)sa.GetInstanceUp(2,0);

	if ( !pQuatSrc || !pQuatSub )
	{
		sq_throwerror( hVM, "null quaternion" );
		return SQ_ERROR;
	}

	Quaternion *pResult = new Quaternion;

	Quaternion t;
	QuaternionConjugate( *pQuatSub, t );
	QuaternionAdd( *pQuatSrc, t, *pResult );

	sq_getclass( hVM, -1 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &QuatRelease );
	sq_remove( hVM, -2 );

	return 1;
}

SQInteger QuatScale( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Quaternion *pQuatSrc = (Quaternion *)sa.GetInstanceUp(1,0);

	if ( !pQuatSrc )
	{
		sq_throwerror( hVM, "null quaternion" );
		return SQ_ERROR;
	}

	float scale = sa.GetFloat( 2 );
	Quaternion *pResult = new Quaternion;
	QuaternionScale( *pQuatSrc, scale, *pResult );

	sq_getclass( hVM, -2 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &QuatRelease );
	sq_remove( hVM, -2 );

	return 1;
}

SQInteger QuatDot( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Quaternion *pQuatSrc = (Quaternion *)sa.GetInstanceUp(1,0);
	Quaternion *pQuatAdd = (Quaternion *)sa.GetInstanceUp(2,0);

	if ( !pQuatSrc || !pQuatAdd )
	{
		sq_throwerror( hVM, "null quaternion" );
		return SQ_ERROR;
	}

	float flResult = QuaternionDotProduct( *pQuatSrc, *pQuatAdd );
	sa.Return( flResult );

	return 1;
}

SQInteger QuatNorm( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Quaternion *pQuat = (Quaternion *)sa.GetInstanceUp(1,0);

	if ( !pQuat )
	{
		sq_throwerror( hVM, "null quaternion" );
		return SQ_ERROR;
	}

	float flLength = QuaternionNormalize( *pQuat );
	sa.Return( flLength );

	return 1;
}
#ifdef TODO_SQUIRREL3_PORT
SQInteger QuatPitch( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Quaternion *pQuat = (Quaternion *)sa.GetInstanceUp(1,0);

	if ( !pQuat )
	{
		sq_throwerror( hVM, "null quaternion" );
		return SQ_ERROR;
	}

	float flPitch = QuaternionionGetPitch( *pQuat );
	sa.Return( flPitch );

	return 1;
}

SQInteger QuatYaw( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Quaternion *pQuat = (Quaternion *)sa.GetInstanceUp(1,0);

	if ( !pQuat )
	{
		sq_throwerror( hVM, "null quaternion" );
		return SQ_ERROR;
	}

	float flYaw = QuaternionionGetYaw( *pQuat );
	sa.Return( flYaw );

	return 1;
}

SQInteger QuatRoll( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Quaternion *pQuat = (Quaternion *)sa.GetInstanceUp(1,0);

	if ( !pQuat )
	{
		sq_throwerror( hVM, "null quaternion" );
		return SQ_ERROR;
	}

	float flRoll = QuaternionionGetRoll( *pQuat );
	sa.Return( flRoll );

	return 1;
}

SQInteger QuatForward( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Quaternion *pQuat = (Quaternion *)sa.GetInstanceUp(1,0);

	if ( !pQuat )
	{
		sq_throwerror( hVM, "null quaternion" );
		return SQ_ERROR;
	}

	Vector *pResult = new Vector;
	QuaternionVectorsForward( *pQuat, pResult );
	sa.Return( pResult );

	return 1;
}

SQInteger QuatLeft( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Quaternion *pQuat = (Quaternion *)sa.GetInstanceUp(1,0);

	if ( !pQuat )
	{
		sq_throwerror( hVM, "null quaternion" );
		return SQ_ERROR;
	}

	Vector vForward, vUp;
	Vector *pResult = new Vector;
	QuaternionVectorsFLU( *pQuat, &vForward, pResult, &vUp );
	sa.Return( pResult );

	return 1;
}

SQInteger QuatUp( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Quaternion *pQuat = (Quaternion *)sa.GetInstanceUp(1,0);

	if ( !pQuat )
	{
		sq_throwerror( hVM, "null quaternion" );
		return SQ_ERROR;
	}

	Vector vForward, vLeft;
	Vector *pResult = new Vector;
	QuaternionVectorsFLU( *pQuat, &vForward, &vLeft, pResult );
	sa.Return( pResult );

	return 1;
}
#endif
SQInteger QuatToQAngle( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Quaternion *pQuat = (Quaternion *)sa.GetInstanceUp(1,0);

	if ( !pQuat )
	{
		sq_throwerror( hVM, "null quaternion" );
		return SQ_ERROR;
	}

	QAngle *pResult = new QAngle;
	QuaternionAngles( *pQuat, *pResult );
	sa.Return( pResult );

	return 1;
}

SQInteger QuatSetPitchYawRoll( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Quaternion *pQuat = (Quaternion *)sa.GetInstanceUp(1,0);

	if ( !pQuat )
	{
		sq_throwerror( hVM, "null quaternion" );
		return SQ_ERROR;
	}

	QAngle angles;
	for ( int i = 0; i < 3; ++i )
	{
		angles[i] = sa.GetFloat(i + 2);
	}

	AngleQuaternion( angles, *pQuat );
	sq_pushnull( hVM );

	return 1;
}

SQInteger QuatInvert( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Quaternion *pQuat = (Quaternion *)sa.GetInstanceUp(1,0);

	if ( !pQuat )
	{
		sq_throwerror( hVM, "null quaternion" );
		return SQ_ERROR;
	}

	Quaternion *pResult = new Quaternion;
	QuaternionInvert( *pQuat, *pResult );
	sa.Return( pResult );

	return 1;
}

SQRegFunction g_QuatFuncs[] =
{
	{ "constructor",	QuatConstruct,	0, NULL },
	{ "_get",			QuatGet,		2, ".." },
	{ "_set",			QuatSet,		3, "..n" },
	{ "_tostring",		QuatToString,	0, NULL },
	{ "_typeof",		QuatTypeOf,		0, NULL },
	{ "_nexti",			QuatIterate,	0, NULL },
	{ "_add",			QuatAdd,		2, NULL },
	{ "_sub",			QuatSubtract,	2, NULL },
	{ "_mul",			QuatScale,		2, NULL },
	{ "ToKVString",		QuatToKeyValueString, 0, NULL },
	{ "Dot",			QuatDot,		2, NULL },
	{ "Norm",			QuatNorm,		0, NULL },
#ifdef TODO_SQUIRREL3_PORT
	{ "Pitch",			QuatPitch,		0, NULL },
	{ "Yaw",			QuatYaw,		0, NULL },
	{ "Roll",			QuatRoll,		0, NULL },
	{ "Forward",		QuatForward,	0, NULL },
	{ "Left",			QuatLeft,		0, NULL },
	{ "Up",				QuatUp,			0, NULL },
#endif
	{ "ToQAngle",		QuatToQAngle,	0, NULL },
	{ "SetPitchYawRoll",QuatSetPitchYawRoll,	4, ".nnn" },
	{ "Invert",			QuatInvert,		0, NULL },
};


bool RegisterQuat( HSQUIRRELVM hVM )
{
	int top = sq_gettop( hVM );

	sq_pushroottable(hVM);
	sq_pushstring(hVM,"Quaternion",-1);

	if (SQ_FAILED(sq_newclass(hVM,0))) 
	{
		sq_settop(hVM,top);
		return false;
	}
	HSQOBJECT hClass;
	sq_getstackobj(hVM,-1, &hClass);
	sq_settypetag(hVM,-1,TYPETAG_QUATERNION);
	sq_createslot(hVM,-3);

	sq_pushobject( hVM, hClass );
	for ( int i = 0; i < ARRAYSIZE(g_QuatFuncs); i++ )
	{
		sq_pushstring(hVM,g_QuatFuncs[i].name,-1);
		sq_newclosure(hVM,g_QuatFuncs[i].f,0);
		if ( g_QuatFuncs[i].nparamscheck )
			sq_setparamscheck(hVM,g_QuatFuncs[i].nparamscheck,g_QuatFuncs[i].typemask);
		sq_setnativeclosurename(hVM,-1,g_QuatFuncs[i].name);
		sq_createslot(hVM,-3);
	}

	sq_pop(hVM,1);

	sq_settop( hVM, top );
	return true;
}