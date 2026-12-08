// SurvivorTankAttacking.cpp	
// The Tank is attacking!
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivortankattacking.h"
#include "terrorfunctorutils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorTankAttacking::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	return Continue();
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorTankAttacking::Update( SurvivorBot *me, float interval )
{
	return Continue();
}


//----------------------------------------------------------------------------------------------
void SurvivorTankAttacking::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorTankAttacking::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	return Continue();
}


