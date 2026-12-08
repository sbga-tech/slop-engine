// JockeyLocomotion.cpp
// Implementation of Jockey locomotion

#include "cbase.h"
#include "func_break.h"
#include "terrornav.h"

#include "jockey.h"
#include "jockeylocomotion.h"
#include "abilities/baseability.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------------------------------
JockeyLocomotion::JockeyLocomotion( INextBot *bot ) : PlayerLocomotion( bot ) 
{ 
}


//-----------------------------------------------------------------------------------------------------
/**
 * Reset to initial state
 */
void JockeyLocomotion::Reset( void )
{

}


//-----------------------------------------------------------------------------------------------------
/**
 * Update internal state
 */
void JockeyLocomotion::Update( void )
{
	PlayerLocomotion::Update();
}


//-----------------------------------------------------------------------------------------------------
bool JockeyLocomotion::IsAreaTraversable( const CNavArea *baseArea ) const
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
bool JockeyLocomotion::IsEntityTraversable( CBaseEntity *obstacle, TraverseWhenType when ) const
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


