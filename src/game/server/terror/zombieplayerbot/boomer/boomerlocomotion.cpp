// BoomerLocomotion.cpp
// Implementation of Boomer locomotion
// Author: Michael Booth, June 2008

#include "cbase.h"
#include "func_break.h"
#include "terrornav.h"

#include "boomer.h"
#include "boomerlocomotion.h"
#include "abilities/baseability.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------------------------------
BoomerLocomotion::BoomerLocomotion( INextBot *bot ) : PlayerLocomotion( bot ) 
{ 
}


//-----------------------------------------------------------------------------------------------------
/**
 * Reset to initial state
 */
void BoomerLocomotion::Reset( void )
{

}


//-----------------------------------------------------------------------------------------------------
/**
 * Update internal state
 */
void BoomerLocomotion::Update( void )
{
	PlayerLocomotion::Update();
}


//-----------------------------------------------------------------------------------------------------
bool BoomerLocomotion::IsAreaTraversable( const CNavArea *baseArea ) const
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
/**
 * Return true if the given entity can be ignored during locomotion
 */
bool BoomerLocomotion::IsEntityTraversable( CBaseEntity *obstacle, TraverseWhenType when ) const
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


