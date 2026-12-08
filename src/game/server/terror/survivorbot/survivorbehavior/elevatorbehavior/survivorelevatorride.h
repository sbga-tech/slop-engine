// SurvivorElevatorRide.h
// Wait for the elevator to stop
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_ELEVATOR_RIDE_H_
#define _SURVIVOR_ELEVATOR_RIDE_H_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
/**
 * Wait for the elevator to stop
 */
class SurvivorElevatorRide : public SurvivorAction
{
public:
	virtual SurvivorAction *InitialContainedAction( SurvivorBot *me );

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );
	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual const char *GetName( void ) const	{ return "SurvivorElevatorRide"; }
};


#endif // _SURVIVOR_ELEVATOR_RIDE_H_
