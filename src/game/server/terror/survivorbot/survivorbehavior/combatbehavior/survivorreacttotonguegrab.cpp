// SurvivorReactToTongueGrab.cpp	
// A Smoker has grabbed me with his tongue!
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivorreacttotonguegrab.h"
#include "terrorfunctorutils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorReactToTongueGrab::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	return Continue();
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorReactToTongueGrab::Update( SurvivorBot *me, float interval )
{
	return Continue();
}


//----------------------------------------------------------------------------------------------
void SurvivorReactToTongueGrab::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorReactToTongueGrab::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	return Continue();
}


