// HunterAttack.h
// The Hunter is attacking
// Author: Michael Booth, June 2008

#ifndef _HUNTER_ATTACK_H_
#define _HUNTER_ATTACK_H_

#include "../hunter.h"
#include "zombiebot/infected/infected.h"


//----------------------------------------------------------------------------------------------
/**
 * Attack!
 */
class HunterAttack : public Action< Hunter >
{
public:
	HunterAttack( void );
	virtual ~HunterAttack() { }

	virtual ActionResult< Hunter > OnStart( Hunter *me, Action< Hunter > *priorAction );
	virtual ActionResult< Hunter > Update( Hunter *me, float interval );

	virtual EventDesiredResult< Hunter > OnInjured( Hunter *me, const CTakeDamageInfo &info );
	virtual EventDesiredResult< Hunter > OnContact( Hunter *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Hunter > OnShoved( Hunter *me, CBaseEntity *pusher );
	virtual EventDesiredResult< Hunter > OnCommandAttack( Hunter *me, CBaseEntity *victim );		// ordered to attack something
	virtual EventDesiredResult< Hunter > OnCommandApproach( Hunter *me, const Vector &pos, float range = 0.0f );
	virtual EventDesiredResult< Hunter > OnCommandAssault( Hunter *me );

	virtual const char *GetName( void ) const	{ return "HunterAttack"; }
	
private:
	CHandle< CTerrorPlayer > m_victim;
	DirectChasePath m_chasePath;
};


#endif // _HUNTER_ATTACK_H_
