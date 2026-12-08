// InfectedAlert.h
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _INFECTED_ALERT_H_
#define _INFECTED_ALERT_H_

#include "infected.h"


//----------------------------------------------------------------------------------------------
/**
 * Something happened that shook the infected out of his haze.  Look for threats.
 */
class InfectedAlert : public ZombieAction
{
public:
	enum AlertCauseType
	{
		HEARD_NOISE, WAS_INJURED
	};
	InfectedAlert( const Vector &interestingSpot, AlertCauseType cause );

	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );
	virtual ZombieActionResult OnResume( Infected *me, ZombieAction *interruptingAction );
	
	virtual ZombieEventDesiredResult OnShoved( Infected *me, CBaseEntity *pusher );
	virtual ZombieEventDesiredResult OnBlinded( Infected *me, CBaseEntity *blinder );
	virtual ZombieEventDesiredResult OnContact( Infected *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual ZombieEventDesiredResult OnAnimationActivityComplete( Infected *me, int activity );
	virtual ZombieEventDesiredResult OnPostureChanged( Infected *me );
	virtual ZombieEventDesiredResult OnInjured( Infected *me, const CTakeDamageInfo &info );	// when bot is damaged by something
	virtual ZombieEventDesiredResult OnOtherKilled( Infected *me, CBaseCombatCharacter *victim, const CTakeDamageInfo &info );
	virtual ZombieEventDesiredResult OnSound( Infected *me, CBaseEntity *source, const Vector &pos, KeyValues *keys );

	virtual ZombieEventDesiredResult OnCommandAttack( Infected *me, CBaseEntity *victim );		// ordered to attack something

	virtual bool IsAbleToBlockMovementOf( const INextBot *botInMotion ) const	{ return false; }

	virtual const char *GetName( void ) const	{ return "InfectedAlert"; }

private:
	Vector m_interestingSpot;			// source of event that caused us to become alert
	AlertCauseType m_cause;				// what made us become alert

	CountdownTimer m_maxAlertTimer;
	CountdownTimer m_acquireTimer;		// how long it takes us to 'acquire' a victim once we notice him
	CountdownTimer m_rageTimer;
	CountdownTimer m_attendTimer;		// minimum attend time before we look at a new threat
	bool IsAcquiring( void ) const;
	
	bool LookTowardsDisturbance( Infected *me );
	CountdownTimer m_reorientTimer;		// to simulate reaction times
};


inline bool InfectedAlert::IsAcquiring( void ) const
{
	return m_acquireTimer.HasStarted();
}


#endif // _INFECTED_ALERT_H_
