// SurvivorReactToVomitOnMe.h
// A Boomer has puked on me!
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_REACT_TO_VOMIT_ON_ME_
#define _SURVIVOR_REACT_TO_VOMIT_ON_ME_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
/**
 * A Boomer has puked on me!
 */
class SurvivorReactToVomitOnMe : public SurvivorAction
{
public:
	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );
	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual const char *GetName( void ) const	{ return "SurvivorReactToVomitOnMe"; }
};


#endif // _SURVIVOR_REACT_TO_VOMIT_ON_ME_
