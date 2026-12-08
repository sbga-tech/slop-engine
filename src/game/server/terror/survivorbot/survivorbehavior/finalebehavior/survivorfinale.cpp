// SurvivorFinale.cpp	
// Finale behavior
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivorfinale.h"
#include "terrorfunctorutils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorFinale::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	return Continue();
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorFinale::Update( SurvivorBot *me, float interval )
{
	return Continue();
}


//----------------------------------------------------------------------------------------------
void SurvivorFinale::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorFinale::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	return Continue();
}


