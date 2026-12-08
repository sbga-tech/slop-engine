// WitchExecAction.cpp	
// Author: Michael Booth, November 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "activitylist.h"
#include "datacache/imdlcache.h"

#include "zombiebot/witch/witch.h"
#include "witchexecaction.h"
#include "witchbehavior.h"
#include "terroractivities.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar WitchBurnTime( "z_witch_burn_time", "15", FCVAR_CHEAT );


//----------------------------------------------------------------------------------------
WitchExecAction::WitchExecAction( void )
{
}


//----------------------------------------------------------------------------------------
ZombieAction *WitchExecAction::InitialContainedAction( Infected *me )
{
	return new WitchBehavior;
}


//----------------------------------------------------------------------------------------
ZombieActionResult WitchExecAction::Update( Infected *me, float interval )
{
	// burn up when on fire
	if ( me && me->IsOnFire() && me->IsAlive() && me->GetBurningDuration() > WitchBurnTime.GetFloat() )
	{
		CTakeDamageInfo info( me, me, 9999.9f, DMG_BURN );
		me->TakeDamage( info );	
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
/**
 * When bot is damaged by something
 */
ZombieEventDesiredResult WitchExecAction::OnInjured( Infected *me, const CTakeDamageInfo &info )
{
	if ( info.IsImpactDamage() )
	{
		// flinch from injury
		me->AddGesture( ACT_TERROR_FLINCH );
	}

	return TryContinue();
}


