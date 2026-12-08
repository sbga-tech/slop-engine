// InfectedBehavior.h
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _INFECTED_BEHAVIOR_H_
#define _INFECTED_BEHAVIOR_H_

#include "infected.h"

//----------------------------------------------------------------------------------------------
/**
 * Common reactions for all Infected (death, burning, etc)
 */
class InfectedBehavior : public ZombieAction
{
public:
	InfectedBehavior( void );
	virtual ~InfectedBehavior() { }

	virtual ZombieAction *InitialContainedAction( Infected *me );
	virtual ZombieActionResult Update( Infected *me, float interval );

	virtual ZombieEventDesiredResult OnIgnite( Infected *me );
	virtual ZombieEventDesiredResult OnInjured( Infected *me, const CTakeDamageInfo &info );
	virtual ZombieEventDesiredResult OnKilled( Infected *me, const CTakeDamageInfo &info );
	virtual ZombieEventDesiredResult OnShoved( Infected *me, CBaseEntity *pusher );
	virtual ZombieEventDesiredResult OnCommandApproach( Infected *me, const Vector &pos, float range );
	virtual ZombieEventDesiredResult OnCommandApproach( Infected *me, CBaseEntity *pGoal );

	virtual const char *GetName( void ) const	{ return "InfectedBehavior"; }

private:
	int m_meleeStruckCount;				// how many times have we been struck by a melee hit
};

#endif // _INFECTED_BEHAVIOR_H_
