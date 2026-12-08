// SurvivorBody.cpp
// Body interface for SurvivorBots
// Author: Michael Booth, August 2008

#include "cbase.h"

#include "survivorbot.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar SurvivorBotNormalSaccadeSpeed( "sb_normal_saccade_speed", "350", FCVAR_CHEAT );
ConVar SurvivorBotCombatSaccadeSpeed( "sb_combat_saccade_speed", "1000", FCVAR_CHEAT );


//-----------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------
SurvivorBody::SurvivorBody( INextBot *bot ) : PlayerBody( bot )
{
}


//-----------------------------------------------------------------------------------------------
SurvivorBody::~SurvivorBody()
{
}


//-----------------------------------------------------------------------------------------------
/**
 * Lightweight update guaranteed to occur every server tick
 */
void SurvivorBody::Upkeep( void )
{
	CTerrorPlayer *me = ToTerrorPlayer( GetBot()->GetEntity() );

	if ( me->GetViewEntity() != me && me->GetViewEntity() != NULL )
	{
		// an intro/outro is playing - dont look around
		return;
	}

	BaseClass::Upkeep();
}


//-----------------------------------------------------------------------------------------------
/**
 * Return max turn rate of head in degrees/second
 */
float SurvivorBody::GetMaxHeadAngularVelocity( void ) const
{
	SurvivorBot *me = (SurvivorBot *)GetBot();

	if ( me->IsInCombat() )
	{
		return SurvivorBotCombatSaccadeSpeed.GetFloat();
	}
	
	return SurvivorBotNormalSaccadeSpeed.GetFloat();
}