// InfectedWander.h
// Common infected wandering behavior
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _INFECTED_WANDER_H_
#define _INFECTED_WANDER_H_

#include "nextbotbehavior.h"
#include "nextbotcomponentinterface.h"
#include "infected.h"


//----------------------------------------------------------------------------------------------
/**
 * Wander around in a daze, occasionally sitting or lying down.
 */
class InfectedWander : public ZombieAction
{
public:
	InfectedWander( ZombieAction *initialAction = NULL );

	virtual ZombieAction *InitialContainedAction( Infected *me );

	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );
	virtual ZombieActionResult OnResume( Infected *me, ZombieAction *interruptingAction );

	virtual ZombieEventDesiredResult OnInjured( Infected *me, const CTakeDamageInfo &info );	// when bot is damaged by something
	virtual ZombieEventDesiredResult OnContact( Infected *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual ZombieEventDesiredResult OnShoved( Infected *me, CBaseEntity *pusher );
	virtual ZombieEventDesiredResult OnOtherKilled( Infected *me, CBaseCombatCharacter *victim, const CTakeDamageInfo &info );
	virtual ZombieEventDesiredResult OnSound( Infected *me, CBaseEntity *source, const Vector &pos, KeyValues *keys );
	virtual ZombieEventDesiredResult OnBlinded( Infected *me, CBaseEntity *blinder );

	virtual ZombieEventDesiredResult OnCommandAttack( Infected *me, CBaseEntity *victim );		// ordered to attack something
	virtual ZombieEventDesiredResult OnCommandString( Infected *me, const char *command );

	virtual const char *GetName( void ) const	{ return "InfectedWander"; }

private:
	ZombieAction *m_initialAction;			// optional initial action for debugging

	CountdownTimer m_breatheTimer;

	void BecomeAlert( Infected *me, const Vector &interestingSpot );	// become alert after a short reaction time delay
	bool IsAlerted( void ) const;			// return true if something has already alerted me and I'm waiting for the reaction delay to expire

	CountdownTimer m_alertTimer;			// to simulate reaction time
	Vector m_interestingSpot;

	CountdownTimer m_ignoreFriendsTimer;
	CountdownTimer m_ignoreFriendContactTimer;

	float GetAttentionModifier( Infected *me ) const;
};


inline bool InfectedWander::IsAlerted( void ) const
{
	return m_alertTimer.HasStarted();
}


#endif // _INFECTED_WANDER_H_
