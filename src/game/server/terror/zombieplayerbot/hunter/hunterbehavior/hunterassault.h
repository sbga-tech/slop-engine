//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
//=============================================================================//

#ifndef _HUNTER_ASSAULT_H_
#define _HUNTER_ASSAULT_H_

#include "../hunter.h"
#include "zombiebot/infected/infected.h"


//----------------------------------------------------------------------------------------------
/**
 * Attack!
 */
class HunterAssault : public Action< Hunter >
{
public:
	HunterAssault( void );
	virtual ~HunterAssault() { }

	virtual ActionResult< Hunter > OnStart( Hunter *me, Action< Hunter > *priorAction );
	virtual ActionResult< Hunter > Update( Hunter *me, float interval );

	virtual EventDesiredResult< Hunter > OnInjured( Hunter *me, const CTakeDamageInfo &info );
	virtual EventDesiredResult< Hunter > OnContact( Hunter *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Hunter > OnShoved( Hunter *me, CBaseEntity *pusher );

	virtual const char *GetName( void ) const	{ return "HunterAssault"; }
	
private:
	CHandle< CTerrorPlayer > m_victim;
	DirectChasePath m_chasePath;
};


#endif // _HUNTER_ASSAULT_H_
