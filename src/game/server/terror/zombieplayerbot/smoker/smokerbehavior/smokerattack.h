// SmokerAttack.h
// The Smoker is attacking
// Author: Michael Booth, June 2008

#ifndef _SMOKER_ATTACK_H_
#define _SMOKER_ATTACK_H_

#include "../smoker.h"
#include "zombiebot/infected/infected.h"


//----------------------------------------------------------------------------------------------
/**
 * Attack!
 */
class SmokerAttack : public Action< Smoker >
{
public:
	SmokerAttack( void );
	virtual ~SmokerAttack() { }

	virtual ActionResult< Smoker > OnStart( Smoker *me, Action< Smoker > *priorAction );
	virtual ActionResult< Smoker > Update( Smoker *me, float interval );

	virtual EventDesiredResult< Smoker > OnInjured( Smoker *me, const CTakeDamageInfo &info );
	virtual EventDesiredResult< Smoker > OnContact( Smoker *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Smoker > OnShoved( Smoker *me, CBaseEntity *pusher );
	virtual EventDesiredResult< Smoker > OnCommandAttack( Smoker *me, CBaseEntity *victim );		// ordered to attack something
	virtual EventDesiredResult< Smoker > OnCommandApproach( Smoker *me, const Vector &pos, float range = 0.0f );
	virtual EventDesiredResult< Smoker > OnCommandAssault( Smoker *me );

	virtual const char *GetName( void ) const	{ return "SmokerAttack"; }

private:
	CHandle< CTerrorPlayer > m_victim;
	DirectChasePath m_chasePath;
};


#endif // _SMOKER_ATTACK_H_
