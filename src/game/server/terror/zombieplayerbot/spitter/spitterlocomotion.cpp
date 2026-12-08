//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "terrornav.h"

#include "spitter.h"
#include "spitterlocomotion.h"
#include "abilities/baseability.h"
#include "func_break.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------
SpitterLocomotion::SpitterLocomotion( INextBot *bot ) : PlayerLocomotion( bot ) 
{ 
}


//-----------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------
void SpitterLocomotion::Reset( void )
{

}


//-----------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------
void SpitterLocomotion::Update( void )
{
	PlayerLocomotion::Update();
}


//-----------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------
bool SpitterLocomotion::IsAreaTraversable( const CNavArea *baseArea ) const
{
	const TerrorNavArea *area = (TerrorNavArea *)baseArea;

	if ( area->GetAttributes() & TerrorNavArea::NAV_TANK_ONLY )
	{
		return false;
	}

	if ( area->GetAttributes() & TerrorNavArea::NAV_MOB_ONLY )
	{
		return true;
	}

	if ( area->IsBlocked( TEAM_ZOMBIE ) )
	{
		return false;
	}

	return true;
}


//----------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------
bool SpitterLocomotion::IsEntityTraversable( CBaseEntity *obstacle, TraverseWhenType when ) const
{
	if ( obstacle->GetSpawnFlags() & SF_BREAK_HULK_ONLY )
	{
		return false;
	}

	if ( obstacle->GetSpawnFlags() & SF_BREAK_MOB_ONLY )
	{
		return true;
	}

	// ignore "flimsy" obstacles
	if ( IsFlimsy( obstacle ) )
	{
		return true;
	}

	return ILocomotion::IsEntityTraversable( obstacle, when );
}


