// SurvivorFinaleEscapeToVehicle.h
// Get to the chopper!
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_FINALE_ESCAPE_TO_VEHICLE_
#define _SURVIVOR_FINALE_ESCAPE_TO_VEHICLE_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
/**
 * Get to the chopper!
 */
class SurvivorFinaleEscapeToVehicle : public SurvivorAction
{
public:
	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );
	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual const char *GetName( void ) const	{ return "SurvivorFinaleEscapeToVehicle"; }
};


#endif // _SURVIVOR_FINALE_ESCAPE_TO_VEHICLE_
