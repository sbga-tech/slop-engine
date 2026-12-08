// SurvivorElevatorEnter.h
// Get into the elevator and wait for a quorum of friends before going up
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_ELEVATOR_ENTER_H_
#define _SURVIVOR_ELEVATOR_ENTER_H_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
/**
 * Get into the elevator and wait for a quorum of friends before going up
 */
class SurvivorElevatorEnter : public SurvivorAction
{
public:
	virtual SurvivorAction *InitialContainedAction( SurvivorBot *me );

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );
	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual const char *GetName( void ) const	{ return "SurvivorElevatorEnter"; }

private:
	IntervalTimer m_inElevatorTimer;
};


#endif // _SURVIVOR_ELEVATOR_ENTER_H_
