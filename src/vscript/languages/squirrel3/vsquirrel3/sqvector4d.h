//========== Copyright © 2008, Valve Corporation, All rights reserved. ========
//
// Purpose:
//
//=============================================================================

#ifndef RESPONSETEST_SCRIPT_VECTOR4D_H
#define RESPONSETEST_SCRIPT_VECTOR4D_H

#if defined( _WIN32 )
#pragma once
#endif

#define TYPETAG_VECTOR4D ((SQUserPointer)3)

SQInteger Vector4DRelease( SQUserPointer p, SQInteger size );

SQInteger Vector4DConstruct( HSQUIRRELVM hVM );

SQInteger Vector4DGet( HSQUIRRELVM hVM );

SQInteger Vector4DSet( HSQUIRRELVM hVM );

SQInteger Vector4DIterate( HSQUIRRELVM hVM );

SQInteger Vector4DToString( HSQUIRRELVM hVM );

SQInteger Vector4DTypeOf( HSQUIRRELVM hVM );

SQInteger Vector4DToKeyValueString( HSQUIRRELVM hVM );

SQInteger Vector4DAdd( HSQUIRRELVM hVM );

SQInteger Vector4DSubtract( HSQUIRRELVM hVM );

SQInteger Vector4DScale( HSQUIRRELVM hVM );

SQInteger Vector4DLength( HSQUIRRELVM hVM );

SQInteger Vector4DLengthSqr( HSQUIRRELVM hVM );

SQInteger Vector4DDot( HSQUIRRELVM hVM );

SQInteger Vector4DNorm( HSQUIRRELVM hVM );

extern SQRegFunction g_Vector4DFuncs[];

bool RegisterVector4D( HSQUIRRELVM hVM );

#endif // RESPONSETEST_SCRIPT_VECTOR4D_H
