// BoomerAttack.h
// The Boomer is attacking
// Author: Michael Booth, June 2008

#ifndef _BOOMER_ATTACK_H_
#define _BOOMER_ATTACK_H_

#include "../boomer.h"
#include "zombiebot/infected/infected.h"


//----------------------------------------------------------------------------------------------
/**
 * Attack!
 */
class BoomerAttack : public Action< Boomer >
{
public:
	BoomerAttack( void );
	virtual ~BoomerAttack() { }

	virtual ActionResult< Boomer > OnStart( Boomer *me, Action< Boomer > *priorAction );
	virtual ActionResult< Boomer > Update( Boomer *me, float interval );

	virtual EventDesiredResult< Boomer > OnInjured( Boomer *me, const CTakeDamageInfo &info );
	virtual EventDesiredResult< Boomer > OnContact( Boomer *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Boomer > OnShoved( Boomer *me, CBaseEntity *pusher );
	virtual EventDesiredResult< Boomer > OnCommandAttack( Boomer *me, CBaseEntity *victim );		// ordered to attack something
	virtual EventDesiredResult< Boomer > OnCommandApproach( Boomer *me, const Vector &pos, float range = 0.0f );
	virtual EventDesiredResult< Boomer > OnCommandAssault( Boomer *me );

	virtual const char *GetName( void ) const	{ return "BoomerAttack"; }
	
private:
	CHandle< CTerrorPlayer > m_victim;
	DirectChasePath m_chasePath;
	IntervalTimer m_exposedTimer;			// how long we have been visible to the Survivors
	CountdownTimer m_inhibitRetreatTimer;	// throttle how often we try
};


#endif // _BOOMER_ATTACK_H_
