// SurvivorWitchAttacking.h
// The Witch is attacking!
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_WITCH_ATTACKING_H_
#define _SURVIVOR_WITCH_ATTACKING_H_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
/**
 * The Witch is attacking!
 */
class SurvivorWitchAttacking : public SurvivorAction
{
public:
	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );
	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual const char *GetName( void ) const	{ return "SurvivorWitchAttacking"; }
};


#endif // _SURVIVOR_WITCH_ATTACKING_H_
