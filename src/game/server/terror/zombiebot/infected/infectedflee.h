//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: Fleeing behavior for common infected
//
//=============================================================================

#ifndef _INFECTED_FLEE_H_
#define _INFECTED_FLEE_H_

#include "vprof.h"
#include "infected.h"

//----------------------------------------------------------------------------------------------
class InfectedFlee : public ZombieAction
{
public:
	InfectedFlee() {};

	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );

	virtual ZombieEventDesiredResult OnContact( Infected *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual ZombieEventDesiredResult OnShoved( Infected *me, CBaseEntity *pusher );
	virtual ZombieEventDesiredResult OnStuck( Infected *me );

	virtual const char *GetName( void ) const	{ return "InfectedFlee"; }

private:
	PathFollower m_followPath;
	CNavArea *m_pTargetArea;
	bool m_bApproachingGoal;
};

#endif // _INFECTED_FLEE_H_

