// WitchWander.h
// Author: Michael Booth, September 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _WITCH_WANDER_H_
#define _WITCH_WANDER_H_

#include "nextbotpathfollow.h"

//----------------------------------------------------------------------------------------------
/**
 * Can't reach our harasser, so retreat out of sight.
 */
class WitchWander : public ZombieAction
{
public:
	virtual ~WitchWander() { }

	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );
	virtual ZombieActionResult OnSuspend( Infected *me, ZombieAction *interruptingAction );
	virtual ZombieActionResult OnResume( Infected *me, ZombieAction *interruptingAction );
	virtual void OnEnd( Infected *me, ZombieAction *nextAction );

	virtual ZombieEventDesiredResult OnInjured( Infected *me, const CTakeDamageInfo &info );
	virtual ZombieEventDesiredResult OnContact( Infected *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual ZombieEventDesiredResult OnShoved( Infected *me, CBaseEntity *pusher );
	virtual ZombieEventDesiredResult OnSound( Infected *me, CBaseEntity *source, const Vector &pos, KeyValues *keys );
	virtual ZombieEventDesiredResult OnHitByVomitJar( Infected *me, CBaseEntity *attacker );

	virtual ZombieEventDesiredResult OnAnimationEvent( Infected *me, animevent_t *event );

	virtual ZombieEventDesiredResult OnMoveToSuccess( Infected *me, const Path *path );
	virtual ZombieEventDesiredResult OnMoveToFailure( Infected *me, const Path *path, MoveToFailureType reason );

	virtual ZombieEventDesiredResult OnCommandAttack( Infected *me, CBaseEntity *victim );		// ordered to attack something

	virtual const char *GetName( void ) const	{ return "WitchWander"; }
	
private:
	CountdownTimer m_vocalTimer;
	PathFollower m_wanderPath;
	Vector m_vecLastPosition;
	IntervalTimer	m_musicTimer;


	CountdownTimer	m_retryTimer;
	int m_nNumFailures;
	
	CNavArea *FindWanderArea( Infected *me ) const;
	bool BuildWanderPath( Infected *me );

	CountdownTimer	m_NearbySurvivorTimer;

	EHANDLE	m_hAggressionTarget;
};


#endif // _WITCH_WANDER_H_
