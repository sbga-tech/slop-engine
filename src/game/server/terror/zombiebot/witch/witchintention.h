// WitchIntention.h
// Witch intentional thinking
// Author: Michael Booth, September 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _WITCH_INTENTION_H_
#define _WITCH_INTENTION_H_

#include "zombiebot/zombiebotintention.h"
#include "zombiebot/witch/behavior/witchexecaction.h"

class Witch;


//----------------------------------------------------------------------------------------------------------------
/**
 * The interface for intentional thinking by the Witch
 */
class WitchIntention : public InfectedIntention 
{
public:
	WitchIntention( INextBot *bot ) : InfectedIntention( bot ) { }

	virtual ZombieAction *InitialAction( void ) const		///< return the action to initiate when this bot spawns
	{
		return new WitchExecAction;
	}

	virtual bool IsAbleToBlockMovementOf( const INextBot *botInMotion ) const
	{
		return true;
	}
};


#endif // _WITCH_INTENTION_H_
