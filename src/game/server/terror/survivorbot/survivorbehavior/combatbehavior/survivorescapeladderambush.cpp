// SurvivorEscapeLadderAmbush.cpp	
// We are on a ladder and being attacked! Get off the ladder so we can fight!
// Author: Michael Booth, August 2008

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivorescapeladderambush.h"
#include "survivorbot/survivorbehavior/combatbehavior/survivorattack.h"
#include "survivorbot/survivorlegs/survivorlegswait.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//----------------------------------------------------------------------------------------------
SurvivorAction *SurvivorEscapeLadderAmbush::InitialContainedAction( SurvivorBot *me )
{
	return new SurvivorAttack;
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorEscapeLadderAmbush::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	// push a new leg behavior so when we leave this behavior the legs will repath
	me->GetIntentionInterface()->PushLegsStack( new SurvivorLegsWait );

	return Continue();
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorEscapeLadderAmbush::Update( SurvivorBot *me, float interval )
{
	me->PressJumpButton();
	me->PressBackwardButton();

	if ( !me->IsOnLadder() )
	{
		return Done( "I'm off of the ladder" );
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
void SurvivorEscapeLadderAmbush::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
	me->GetIntentionInterface()->PopLegsStack();
}



