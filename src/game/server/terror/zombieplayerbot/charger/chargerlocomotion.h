//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//
#pragma once
#ifndef CHARGERLOCOMOTION_H
#define CHARGERLOCOMOTION_H

#include "nextbotplayerlocomotion.h"

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
class ChargerLocomotion : public PlayerLocomotion
{
public:
	ChargerLocomotion( INextBot *bot );
	virtual ~ChargerLocomotion() { }

	virtual void Reset( void );							
	virtual void Update( void );						

	virtual bool IsAreaTraversable( const CNavArea *baseArea ) const;	
	virtual bool IsEntityTraversable( CBaseEntity *obstacle, TraverseWhenType when = EVENTUALLY ) const;
};


#endif//CHARGERLOCOMOTION_H