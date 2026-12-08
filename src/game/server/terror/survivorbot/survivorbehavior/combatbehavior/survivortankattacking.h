// SurvivorTankAttacking.h
// The Tank is attacking!
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_CHECKPOINT_APPROACH_
#define _SURVIVOR_CHECKPOINT_APPROACH_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
/**
 * The Tank is attacking!
 */
class SurvivorTankAttacking : public SurvivorAction
{
public:
	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );
	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual const char *GetName( void ) const	{ return "SurvivorTankAttacking"; }
};


#endif // _SURVIVOR_CHECKPOINT_APPROACH_
