//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
//=============================================================================//

#ifndef _BOOMER_ASSAULT_H_
#define _BOOMER_ASSAULT_H_

#include "../boomer.h"
#include "zombiebot/infected/infected.h"


//----------------------------------------------------------------------------------------------
/**
 * Attack!
 */
class BoomerAssault : public Action< Boomer >
{
public:
	BoomerAssault( void );
	virtual ~BoomerAssault() { }

	virtual ActionResult< Boomer > OnStart( Boomer *me, Action< Boomer > *priorAction );
	virtual ActionResult< Boomer > Update( Boomer *me, float interval );

	virtual EventDesiredResult< Boomer > OnInjured( Boomer *me, const CTakeDamageInfo &info );
	virtual EventDesiredResult< Boomer > OnContact( Boomer *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Boomer > OnShoved( Boomer *me, CBaseEntity *pusher );

	virtual const char *GetName( void ) const	{ return "BoomerAssault"; }
	
private:
	CHandle< CTerrorPlayer > m_victim;
	DirectChasePath m_chasePath;
};


#endif // _BOOMER_ASSAULT_H_
