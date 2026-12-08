//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
//=============================================================================//

#ifndef _SMOKER_ASSAULT_H_
#define _SMOKER_ASSAULT_H_

#include "zombiebot/infected/infected.h"


//----------------------------------------------------------------------------------------------
/**
 * Attack!
 */
class SmokerAssault : public Action< Smoker >
{
public:
	SmokerAssault( void );
	virtual ~SmokerAssault() { }

	virtual ActionResult< Smoker > OnStart( Smoker *me, Action< Smoker > *priorAction );
	virtual ActionResult< Smoker > Update( Smoker *me, float interval );

	virtual EventDesiredResult< Smoker > OnInjured( Smoker *me, const CTakeDamageInfo &info );
	virtual EventDesiredResult< Smoker > OnContact( Smoker *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Smoker > OnShoved( Smoker *me, CBaseEntity *pusher );

	virtual const char *GetName( void ) const	{ return "SmokerAssault"; }

private:
	CHandle< CTerrorPlayer > m_victim;
	DirectChasePath m_chasePath;
};


#endif // _SMOKER_ASSAULT_H_
