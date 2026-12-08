//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Ambient mob behavior, for 'decorative' mobs that run in down times.
//
// $NoKeywords: $
//=====================================================================================//

#ifndef _INFECTED_AMBIENT_MOB_H_
#define _INFECTED_AMBIENT_MOB_H_

#include "infected.h"


//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
class InfectedAmbientMob : public ZombieAction
{
public:
	InfectedAmbientMob( CBaseEntity *pGoalEntity );

	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );

	virtual const char *GetName( void ) const	{ return "InfectedAmbientMob"; }

private:
	CountdownTimer	m_timer;
	CBaseEntity		*m_pGoalEntity;
	PathFollower	m_path;
};


#endif // _INFECTED_AMBIENT_MOB_H_
