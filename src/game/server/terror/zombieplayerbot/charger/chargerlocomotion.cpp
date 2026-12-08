//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "terrornav.h"

#include "charger.h"
#include "chargerlocomotion.h"
#include "abilities/baseability.h"
#include "func_break.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------
ChargerLocomotion::ChargerLocomotion( INextBot *bot ) : PlayerLocomotion( bot ) 
{ 
}


//-----------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------
void ChargerLocomotion::Reset( void )
{

}


//-----------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------
void ChargerLocomotion::Update( void )
{
	PlayerLocomotion::Update();
}


//-----------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------
bool ChargerLocomotion::IsAreaTraversable( const CNavArea *baseArea ) const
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
bool ChargerLocomotion::IsEntityTraversable( CBaseEntity *obstacle, TraverseWhenType when ) const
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


