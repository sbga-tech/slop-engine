// SurvivorFinaleBattle.h
// Survive the finale
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_FINALE_BATTLE_H_
#define _SURVIVOR_FINALE_BATTLE_H_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
/**
 * Survive the finale
 */
class SurvivorFinaleBattle : public SurvivorAction
{
public:
	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );
	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual const char *GetName( void ) const	{ return "SurvivorFinaleBattle"; }
};


#endif // _SURVIVOR_FINALE_BATTLE_H_
