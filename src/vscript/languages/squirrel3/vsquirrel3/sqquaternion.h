//========== Copyright © 2008, Valve Corporation, All rights reserved. ========
//
// Purpose:
//
//=============================================================================

#ifndef RESPONSETEST_SCRIPT_QUATERNION_H
#define RESPONSETEST_SCRIPT_QUATERNION_H

#if defined( _WIN32 )
#pragma once
#endif

#define TYPETAG_QUATERNION ((SQUserPointer)2)

SQInteger QuatRelease( SQUserPointer p, SQInteger size );

SQInteger QuatConstruct( HSQUIRRELVM hVM );

SQInteger QuatGet( HSQUIRRELVM hVM );

SQInteger QuatSet( HSQUIRRELVM hVM );

SQInteger QuatIterate( HSQUIRRELVM hVM );

SQInteger QuatToString( HSQUIRRELVM hVM );

SQInteger QuatTypeOf( HSQUIRRELVM hVM );

SQInteger QuatToKeyValueString( HSQUIRRELVM hVM );

SQInteger QuatAdd( HSQUIRRELVM hVM );

SQInteger QuatSubtract( HSQUIRRELVM hVM );

SQInteger QuatScale( HSQUIRRELVM hVM );

SQInteger QuatCross( HSQUIRRELVM hVM );

SQInteger QuatDot( HSQUIRRELVM hVM );

SQInteger QuatNorm( HSQUIRRELVM hVM );
#ifdef TODO_SQUIRREL3_PORT
SQInteger QuatPitch( HSQUIRRELVM hVM );

SQInteger QuatYaw( HSQUIRRELVM hVM );

SQInteger QuatRoll( HSQUIRRELVM hVM );

SQInteger QuatForward( HSQUIRRELVM hVM );

SQInteger QuatLeft( HSQUIRRELVM hVM );

SQInteger QuatUp( HSQUIRRELVM hVM );
#endif
extern SQRegFunction g_QuatFuncs[];

bool RegisterQuat( HSQUIRRELVM hVM );

#endif // RESPONSETEST_SCRIPT
