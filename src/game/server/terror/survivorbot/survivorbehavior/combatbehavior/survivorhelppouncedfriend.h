// SurvivorHelpPouncedFriend.h
// A Hunter is rending a friend apart - save them!
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_HELP_POUNCED_FRIEND_H_
#define _SURVIVOR_HELP_POUNCED_FRIEND_H_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
/**
 * A Hunter is rending a friend apart - save them!
 */
class SurvivorHelpPouncedFriend : public SurvivorAction
{
public:
	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );
	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual const char *GetName( void ) const	{ return "SurvivorHelpPouncedFriend"; }
};


#endif // _SURVIVOR_HELP_POUNCED_FRIEND_H_
