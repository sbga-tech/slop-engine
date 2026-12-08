// SurvivorFinaleRideVehicleAway.h
// Ride off to safety
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_FINALE_RIDE_VEHICLE_AWAY_
#define _SURVIVOR_FINALE_RIDE_VEHICLE_AWAY_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
/**
 * Ride off to safety
 */
class SurvivorFinaleRideVehicleAway : public SurvivorAction
{
public:
	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );
	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual const char *GetName( void ) const	{ return "SurvivorFinaleRideVehicleAway"; }
};


#endif // _SURVIVOR_FINALE_RIDE_VEHICLE_AWAY_
