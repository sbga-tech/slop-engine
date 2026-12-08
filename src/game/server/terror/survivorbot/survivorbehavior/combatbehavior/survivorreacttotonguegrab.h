// SurvivorReactToTongueGrab.h
// A Smoker has grabbed me with his tongue!
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_REACT_TO_TONGUE_GRAB_H_
#define _SURVIVOR_REACT_TO_TONGUE_GRAB_H_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
/**
 * A Smoker has grabbed me with his tongue!
 */
class SurvivorReactToTongueGrab : public SurvivorAction
{
public:
	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );
	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual const char *GetName( void ) const	{ return "SurvivorReactToTongueGrab"; }
};


#endif // _SURVIVOR_REACT_TO_TONGUE_GRAB_H_
