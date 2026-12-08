//========== Copyright © 2008, Valve Corporation, All rights reserved. ========
//
// Purpose:
//
//=============================================================================

#ifndef RESPONSETEST_SCRIPT_VECTOR2D_H
#define RESPONSETEST_SCRIPT_VECTOR2D_H

#if defined( _WIN32 )
#pragma once
#endif

#define TYPETAG_VECTOR2D ((SQUserPointer)4)

SQInteger Vector2DRelease( SQUserPointer p, SQInteger size );

SQInteger Vector2DConstruct( HSQUIRRELVM hVM );

SQInteger Vector2DGet( HSQUIRRELVM hVM );

SQInteger Vector2DSet( HSQUIRRELVM hVM );

SQInteger Vector2DIterate( HSQUIRRELVM hVM );

SQInteger Vector2DToString( HSQUIRRELVM hVM );

SQInteger Vector2DTypeOf( HSQUIRRELVM hVM );

SQInteger Vector2DToKeyValueString( HSQUIRRELVM hVM );

SQInteger Vector2DAdd( HSQUIRRELVM hVM );

SQInteger Vector2DSubtract( HSQUIRRELVM hVM );

SQInteger Vector2DScale( HSQUIRRELVM hVM );

SQInteger Vector2DLength( HSQUIRRELVM hVM );

SQInteger Vector2DLengthSqr( HSQUIRRELVM hVM );

SQInteger Vector2DDot( HSQUIRRELVM hVM );

SQInteger Vector2DNorm( HSQUIRRELVM hVM );

extern SQRegFunction g_Vector2DFuncs[];

bool RegisterVector2D( HSQUIRRELVM hVM );

#endif // RESPONSETEST_SCRIPT_VECTOR2D_H
