// WitchKillIncapVictim.h
// The Witch has incapacitated her victim, and will now kill them
// Author: Michael Booth, May 2008

#ifndef _WITCH_KILL_INCAP_VICTIM_H_
#define _WITCH_KILL_INCAP_VICTIM_H_

#include "nextbotbehavior.h"
#include "nextbotcomponentinterface.h"
#include "zombiebot/witch/witch.h"

//----------------------------------------------------------------------------------------------
/**
 * Slay them.
 */
class WitchKillIncapVictim : public ZombieAction
{
public:
	WitchKillIncapVictim( CBaseEntity *victim );

	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );
	virtual void OnEnd( Infected *me, ZombieAction *nextAction );

	virtual ZombieEventDesiredResult OnInjured( Infected *me, const CTakeDamageInfo &info );
	virtual ZombieEventDesiredResult OnShoved( Infected *me, CBaseEntity *pusher );
	virtual ZombieEventDesiredResult OnAnimationEvent( Infected *me, animevent_t *event );
	virtual ZombieEventDesiredResult OnCommandAttack( Infected *me, CBaseEntity *victim );		// ordered to attack something

	virtual const char *GetName( void ) const	{ return "WitchKillIncapVictim"; }
	
private:
	CHandle< CBaseEntity > m_victim;
	CountdownTimer m_vocalTimer;
	IntervalTimer m_attackTimer;		// how long have we been in this state
};


#endif // _WITCH_KILL_INCAP_VICTIM_H_
