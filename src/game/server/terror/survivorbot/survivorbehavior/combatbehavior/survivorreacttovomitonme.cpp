// SurvivorReactToVomitOnMe.cpp	
// A Boomer has puked on me!
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivorreacttovomitonme.h"
#include "terrorfunctorutils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorReactToVomitOnMe::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	return Continue();
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorReactToVomitOnMe::Update( SurvivorBot *me, float interval )
{
	return Continue();
}


//----------------------------------------------------------------------------------------------
void SurvivorReactToVomitOnMe::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorReactToVomitOnMe::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	return Continue();
}


