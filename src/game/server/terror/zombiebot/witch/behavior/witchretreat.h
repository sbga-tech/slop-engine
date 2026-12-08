// WitchRetreat.h
// Author: Michael Booth, September 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _WITCH_RETREAT_H_
#define _WITCH_RETREAT_H_

#include "nextbotpathfollow.h"

//----------------------------------------------------------------------------------------------
/**
 * Can't reach our harasser, so retreat out of sight.
 */
class WitchRetreat : public ZombieAction
{
public:
	virtual ~WitchRetreat() { }

	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );
	virtual void OnEnd( Infected *me, ZombieAction *nextAction );

	virtual ZombieEventDesiredResult OnInjured( Infected *me, const CTakeDamageInfo &info );
	virtual ZombieEventDesiredResult OnContact( Infected *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual ZombieEventDesiredResult OnShoved( Infected *me, CBaseEntity *pusher );

	virtual ZombieEventDesiredResult OnAnimationEvent( Infected *me, animevent_t *event );

	virtual ZombieEventDesiredResult OnMoveToSuccess( Infected *me, const Path *path );
	virtual ZombieEventDesiredResult OnMoveToFailure( Infected *me, const Path *path, MoveToFailureType reason );

	virtual const char *GetName( void ) const	{ return "WitchRetreat"; }
	
private:
	PathFollower m_retreatPath;
	CountdownTimer m_waitTimer;
	CountdownTimer m_vocalTimer;
	IntervalTimer m_retreatTimer;
	IntervalTimer m_outOfSightTimer;
	CountdownTimer m_repathTimer;
	CUtlVector<EHANDLE> m_previousStaggers;
	
	TerrorNavArea *FindSafeArea( Infected *me ) const;
	bool BuildRetreatPath( Infected *me );
};


#endif // _WITCH_RETREAT_H_
