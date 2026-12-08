// WitchIdle.h
// The Witch is sobbing in despair
// Author: Michael Booth, September 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _WITCH_IDLE_H_
#define _WITCH_IDLE_H_

#include "nextbotbehavior.h"
#include "nextbotcomponentinterface.h"
#include "zombiebot/witch/witch.h"


//----------------------------------------------------------------------------------------------
/**
 * Sit on the ground and quietly sob
 * Rage is zero in this state
 */
class WitchIdle : public ZombieAction
{
public:
	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );
	virtual ZombieActionResult OnResume( Infected *me, ZombieAction *interruptingAction );
	virtual void OnEnd( Infected *me, ZombieAction *nextAction );

	virtual ZombieEventDesiredResult OnInjured( Infected *me, const CTakeDamageInfo &info );	// when bot is damaged by something
	virtual ZombieEventDesiredResult OnContact( Infected *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual ZombieEventDesiredResult OnShoved( Infected *me, CBaseEntity *pusher );
	virtual ZombieEventDesiredResult OnBlinded( Infected *me, CBaseEntity *blinder );
	virtual ZombieEventDesiredResult OnSound( Infected *me, CBaseEntity *source, const Vector &pos, KeyValues *keys );
	virtual ZombieEventDesiredResult OnHitByVomitJar( Infected *me, CBaseEntity *attacker );

	virtual ZombieEventDesiredResult OnCommandAttack( Infected *me, CBaseEntity *victim );		// ordered to attack something

	virtual const char *GetName( void ) const	{ return "WitchIdle"; }

private:
	CountdownTimer m_vocalTimer;

	CountdownTimer m_gunfireReactionTimer;
	CHandle< CTerrorPlayer > m_gunman;
};


#endif // _WITCH_IDLE_H_
