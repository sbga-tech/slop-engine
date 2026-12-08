// SurvivorFinalePreparation.h
// Lock and load - they are coming
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_FINALE_PREPARATION_
#define _SURVIVOR_FINALE_PREPARATION_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
/**
 * Lock and load - they are coming
 */
class SurvivorFinalePreparation : public SurvivorAction
{
public:
	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );
	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual const char *GetName( void ) const	{ return "SurvivorFinalePreparation"; }
};


#endif // _SURVIVOR_FINALE_PREPARATION_
