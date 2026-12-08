//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: A behavior between 'wander' and 'alert'. Shamble towards something
//			in order to figure out what it is.
//
// $NoKeywords: $
//=====================================================================================//

#ifndef _INFECTED_SHAMBLE_H_
#define _INFECTED_SHAMBLE_H_

#include "infected.h"


//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
class InfectedShamble : public ZombieAction
{
public:
	InfectedShamble();

	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );

	virtual const char *GetName( void ) const	{ return "InfectedShamble"; }

	bool FindShambleTarget( Infected *me );

private:
	CBaseEntity		*m_pShambleTarget;
	DirectChasePath	m_shambleChasePath;
};


#endif // _INFECTED_AMBIENT_MOB_H_
