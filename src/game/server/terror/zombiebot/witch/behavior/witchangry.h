// WitchAngry.h
// Something is irritating the Witch...
// Author: Michael Booth, September 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _WITCH_ANGRY_H_
#define _WITCH_ANGRY_H_

#include "nextbotbehavior.h"
#include "nextbotcomponentinterface.h"
#include "zombiebot/witch/witch.h"


//----------------------------------------------------------------------------------------------
/**
 * Something is/was irritating us. Scale rage up/down as appropriate.
 */
class WitchAngry : public ZombieAction
{
public:
	WitchAngry( float vocalDelay = 0.0f );

	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );
	virtual void OnEnd( Infected *me, ZombieAction *nextAction );

	virtual ZombieActionResult OnSuspend( Infected *me, ZombieAction *interruptingAction );
	virtual ZombieActionResult OnResume( Infected *me, ZombieAction *interruptingAction );

	virtual ZombieEventDesiredResult OnInjured( Infected *me, const CTakeDamageInfo &info );	///< when bot is damaged by something
	virtual ZombieEventDesiredResult OnContact( Infected *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual ZombieEventDesiredResult OnShoved( Infected *me, CBaseEntity *pusher );
	virtual ZombieEventDesiredResult OnBlinded( Infected *me, CBaseEntity *blinder );
	virtual ZombieEventDesiredResult OnHitByVomitJar( Infected *me, CBaseEntity *attacker );

	virtual ZombieEventDesiredResult OnCommandAttack( Infected *me, CBaseEntity *victim );		// ordered to attack something

	virtual const char *GetName( void ) const	{ return "WitchAngry"; }

private:
	CountdownTimer m_minAngryTimer;

	void Growl( Witch *me );
	CountdownTimer m_vocalTimer;
	float m_lastRage;
};


#endif // _WITCH_ANGRY_H_
