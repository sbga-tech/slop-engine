//========== Copyright © 2008, Valve Corporation, All rights reserved. ========
//
// Purpose:
//
//=============================================================================

#ifndef RESPONSETEST_SCRIPT_QANGLE_H
#define RESPONSETEST_SCRIPT_QANGLE_H

#if defined( _WIN32 )
#pragma once
#endif

#define TYPETAG_QANGLE ((SQUserPointer)5)

SQInteger QAngleRelease( SQUserPointer p, SQInteger size );

SQInteger QAngleConstruct( HSQUIRRELVM hVM );

SQInteger QAngleGet( HSQUIRRELVM hVM );

SQInteger QAngleSet( HSQUIRRELVM hVM );

SQInteger QAngleIterate( HSQUIRRELVM hVM );

SQInteger QAngleToString( HSQUIRRELVM hVM );

SQInteger QAngleTypeOf( HSQUIRRELVM hVM );

SQInteger QAngleToKeyValueString( HSQUIRRELVM hVM );

SQInteger QAngleAdd( HSQUIRRELVM hVM );

SQInteger QAngleSubtract( HSQUIRRELVM hVM );

SQInteger QAngleScale( HSQUIRRELVM hVM );

extern SQRegFunction g_QAngleFuncs[];

bool RegisterQAngle( HSQUIRRELVM hVM );

#endif // RESPONSETEST_SCRIPT_QANGLE_H
