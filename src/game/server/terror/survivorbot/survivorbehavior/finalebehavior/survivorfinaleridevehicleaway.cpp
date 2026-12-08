// SurvivorFinaleRideVehicleAway.cpp	
// Ride off to safety
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivorfinaleridevehicleaway.h"
#include "terrorfunctorutils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorFinaleRideVehicleAway::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	return Continue();
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorFinaleRideVehicleAway::Update( SurvivorBot *me, float interval )
{
	return Continue();
}


//----------------------------------------------------------------------------------------------
void SurvivorFinaleRideVehicleAway::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorFinaleRideVehicleAway::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	return Continue();
}


