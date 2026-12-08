// InfectedWander.h
// Common infected wandering behavior
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _INFECTED_STAND_DAZED_H_
#define _INFECTED_STAND_DAZED_H_

#include "infected.h"

//----------------------------------------------------------------------------------------------
/**
 * Stand around in a daze for a bit.
 */
class InfectedStandDazed : public ZombieAction
{
public:
	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult OnResume( Infected *me, ZombieAction *interruptingAction );

	virtual ZombieEventDesiredResult OnAnimationActivityComplete( Infected *me, int activity );

	virtual const char *GetName( void ) const	{ return "InfectedStandDazed"; }

private:
	bool CanRelax( void ) const;			// is allowed to sit or lie down
	bool m_canRelax;
};


#endif // _INFECTED_STAND_DAZED_H_
