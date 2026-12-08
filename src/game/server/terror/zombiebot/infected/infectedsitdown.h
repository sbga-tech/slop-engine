// InfectedSitDown.h
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _INFECTED_SIT_DOWN_H_
#define _INFECTED_SIT_DOWN_H_

#include "infected.h"


//----------------------------------------------------------------------------------------------
/**
 * Sit down for awhile
 */
class InfectedSitDown : public ZombieAction
{
public:
	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );

	virtual const char *GetName( void ) const	{ return "InfectedSitDown"; }

private:
	CountdownTimer m_timer;
};


#endif // _INFECTED_SIT_DOWN_H_
