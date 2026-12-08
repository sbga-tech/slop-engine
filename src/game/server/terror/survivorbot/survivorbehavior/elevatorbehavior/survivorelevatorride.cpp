// SurvivorElevatorRide.cpp	
// Wait for the elevator to stop
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "func_elevator.h"

#include "survivorbot/survivorbot.h"
#include "terrorfunctorutils.h"

#include "survivorelevatorride.h"

#include "survivorbot/survivorbehavior/combatbehavior/survivorattack.h"
#include "survivorbot/survivorlegs/survivorlegswait.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//----------------------------------------------------------------------------------------------
SurvivorAction *SurvivorElevatorRide::InitialContainedAction( SurvivorBot *me )
{
	return new SurvivorAttack;
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorElevatorRide::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	me->GetIntentionInterface()->PushLegsStack( new SurvivorLegsWait );
	return Continue();
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorElevatorRide::Update( SurvivorBot *me, float interval )
{
	if ( !me->GetMovingPlatform() )
	{
		// we have left the elevator
		return Done( "No longer on an elevator" );
	}

	if ( !me->IsOnMovingPlatformInMotion() )
	{
		// the elevator has stopped, move on - the nav mesh will take us out
		return Done( "The elevator stopped at its destination" );
	}

	// TODO: Need versions of behavior fragments that are restricted to friends/items on the elevator

	// if someone is in big trouble, help them
	PERFORM( SaveFriendsInImmediateTrouble );

	// keep team healthy
	PERFORM( UseHealingItems );

	// help friends who cant help themselves
	PERFORM( RescueImmobilizedFriends );

	return Continue();
}


//----------------------------------------------------------------------------------------------
void SurvivorElevatorRide::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
	me->GetIntentionInterface()->PopLegsStack();
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorElevatorRide::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	return Continue();
}


