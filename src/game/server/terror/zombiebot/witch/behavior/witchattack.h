// WitchAttack.h
// The Witch is attacking
// Author: Michael Booth, September 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _WITCH_ATTACK_H_
#define _WITCH_ATTACK_H_

#include "nextbotbehavior.h"
#include "nextbotcomponentinterface.h"
#include "zombiebot/witch/witch.h"

#include "nextbotchasepath.h"

//----------------------------------------------------------------------------------------------
/**
 * Attack!
 */
class WitchAttack : public ZombieAction
{
public:
	// if a duration is given, give up the attack after that amount of time has passed
	WitchAttack( CBaseEntity *victim );

	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );
	virtual void OnEnd( Infected *me, ZombieAction *nextAction );

	virtual ZombieEventDesiredResult OnInjured( Infected *me, const CTakeDamageInfo &info );
	virtual ZombieEventDesiredResult OnContact( Infected *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual ZombieEventDesiredResult OnShoved( Infected *me, CBaseEntity *pusher );

	virtual ZombieEventDesiredResult OnAnimationEvent( Infected *me, animevent_t *event );

	virtual ZombieEventDesiredResult OnMoveToSuccess( Infected *me, const Path *path );		///< invoked when an bot reaches the end of the given Path
	virtual ZombieEventDesiredResult OnMoveToFailure( Infected *me, const Path *path, MoveToFailureType reason );

	virtual ZombieEventDesiredResult OnCommandAttack( Infected *me, CBaseEntity *victim );		// ordered to attack something

	virtual ZombieEventDesiredResult OnSound( Infected *me, CBaseEntity *source, const Vector &pos, KeyValues *keys );

	virtual const char *GetName( void ) const	{ return "WitchAttack"; }

	static bool IsValidEnemy( CBaseEntity *pEntity );
	
private:
	CHandle< CBaseEntity > m_victimEntity;
	SurvivorCharacterType m_victimCharacter;	// track the character that we hate, in case the actual entity changes (ie: bot replacement exploit)

	CBaseEntity *GetVictim( void ) const;
	void SetVictim( CBaseEntity *victim );

	InfectedChasePath m_chasePath;
	CountdownTimer m_vocalTimer;
	IntervalTimer m_attackTimer;		// how long have we been in this state

	CUtlVector<EHANDLE> m_previousStaggers;
	IntervalTimer m_changeVictimTimer;
};


#endif // _WITCH_ATTACK_H_
