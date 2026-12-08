// WitchBehavior.h
// Author: Michael Booth, September 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _WITCH_BEHAVIOR_H_
#define _WITCH_BEHAVIOR_H_

#include "zombiebot/witch/witch.h"
#include "zombiebot/infected/infectedbehavior.h"

//----------------------------------------------------------------------------------------------
/**
 * Overrides for Witch
 */
class WitchBehavior : public ZombieAction
{
public:
	virtual ~WitchBehavior() { }

	virtual ZombieAction *InitialContainedAction( Infected *me );

	virtual ZombieActionResult Update( Infected *me, float interval );

	virtual ZombieEventDesiredResult OnIgnite( Infected *me );
	virtual ZombieEventDesiredResult OnInjured( Infected *me, const CTakeDamageInfo &info );
	virtual ZombieEventDesiredResult OnKilled( Infected *me, const CTakeDamageInfo &info );

	virtual const char *GetName( void ) const	{ return "WitchBehavior"; }
};

#endif // _WITCH_BEHAVIOR_H_
