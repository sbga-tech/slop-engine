//========== Copyright © 2008, Valve Corporation, All rights reserved. ========
//
// Purpose:
//
//=============================================================================

#ifndef RESPONSETEST_SCRIPT_VECTOR_H
#define RESPONSETEST_SCRIPT_VECTOR_H

#if defined( _WIN32 )
#pragma once
#endif

#define TYPETAG_VECTOR ((SQUserPointer)1)

SQInteger VectorRelease( SQUserPointer p, SQInteger size );

SQInteger VectorConstruct( HSQUIRRELVM hVM );

SQInteger VectorGet( HSQUIRRELVM hVM );

SQInteger VectorSet( HSQUIRRELVM hVM );

SQInteger VectorIterate( HSQUIRRELVM hVM );

SQInteger VectorToString( HSQUIRRELVM hVM );

SQInteger VectorTypeOf( HSQUIRRELVM hVM );

SQInteger VectorToKeyValueString( HSQUIRRELVM hVM );

SQInteger VectorAdd( HSQUIRRELVM hVM );

SQInteger VectorSubtract( HSQUIRRELVM hVM );

SQInteger VectorScale( HSQUIRRELVM hVM );

SQInteger VectorLength( HSQUIRRELVM hVM );

SQInteger VectorLengthSqr( HSQUIRRELVM hVM );

SQInteger VectorLength2D( HSQUIRRELVM hVM );

SQInteger VectorLength2DSqr( HSQUIRRELVM hVM );

SQInteger VectorCross( HSQUIRRELVM hVM );

SQInteger VectorDot( HSQUIRRELVM hVM );

SQInteger VectorNorm( HSQUIRRELVM hVM );

extern SQRegFunction g_VectorFuncs[];

bool RegisterVector( HSQUIRRELVM hVM );

#endif // RESPONSETEST_SCRIPT
