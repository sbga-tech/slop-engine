//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//
#pragma once
#ifndef SPITTERLOCOMOTION_H
#define SPITTERLOCOMOTION_H

#include "nextbotplayerlocomotion.h"

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
class SpitterLocomotion : public PlayerLocomotion
{
public:
	SpitterLocomotion( INextBot *bot );
	virtual ~SpitterLocomotion() { }

	virtual void Reset( void );							
	virtual void Update( void );						

	virtual bool IsAreaTraversable( const CNavArea *baseArea ) const;	
	virtual bool IsEntityTraversable( CBaseEntity *obstacle, TraverseWhenType when = EVENTUALLY ) const;
};


#endif//SPITTERLOCOMOTION_H