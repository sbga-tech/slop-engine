// SurvivorLegsWait.h
// Don't move
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_LEGS_WAIT_H_
#define _SURVIVOR_LEGS_WAIT_H_

#include "survivorbot/survivorbot.h"

//----------------------------------------------------------------------------------------------
/**
 * Dont' move
 */
class SurvivorLegsWait : public SurvivorAction
{
public:
	SurvivorLegsWait( float duration = 0.0f );
	virtual ~SurvivorLegsWait() { }

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual SurvivorActionResult OnSuspend( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual SurvivorEventDesiredResult OnCommandPause( SurvivorBot *me, float duration );
	virtual SurvivorEventDesiredResult OnCommandResume( SurvivorBot *me );

	virtual const char *GetName( void ) const	{ return "SurvivorLegsWait"; }

private:
	float m_duration;
	CountdownTimer m_waitTimer;
};

#endif // _SURVIVOR_LEGS_WAIT_H_
