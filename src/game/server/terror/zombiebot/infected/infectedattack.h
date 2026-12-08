// InfectedAttack.h
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _INFECTED_ATTACK_H_
#define _INFECTED_ATTACK_H_

#include "infected.h"
#include "nextbotchasepath.h"

//----------------------------------------------------------------------------------------------
/**
 * Enraged and attacking
 */
class InfectedAttack : public ZombieAction
{
public:
	InfectedAttack( CBaseEntity *victim );

	virtual ZombieAction *InitialContainedAction( Infected *me );

	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );
	virtual ZombieActionResult OnSuspend( Infected *me, ZombieAction *interruptingAction );

	virtual ZombieEventDesiredResult OnShoved( Infected *me, CBaseEntity *pusher );
	virtual ZombieEventDesiredResult OnBlinded( Infected *me, CBaseEntity *blinder );
	virtual ZombieEventDesiredResult OnContact( Infected *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual ZombieEventDesiredResult OnInjured( Infected *me, const CTakeDamageInfo &info );
	virtual ZombieEventDesiredResult OnLeaveGround( Infected *me, CBaseEntity *ground );
	virtual ZombieEventDesiredResult OnLandOnGround( Infected *me, CBaseEntity *ground );
	virtual ZombieEventDesiredResult OnSound( Infected *me, CBaseEntity *source, const Vector &pos, KeyValues *keys );				// when an entity emits a sound. "pos" is world coordinates of sound. "keys" are from sound's GameData

	virtual const char *GetName( void ) const	{ return "InfectedAttack"; }

	void OnPunch( Infected *me, CBaseEntity *victim );

	CBaseEntity *GetVictim( void ) const;
	CBaseEntity *ChangeVictim( CBaseEntity *newVictim );

	static bool IsValidEnemy( CBaseEntity *pEntity );
	
private:
	bool IsUnderground( Infected *me ) const;

	CHandle< CBaseEntity > m_victim;
	CountdownTimer m_rageTimer;
	bool m_didAttackPlayer;
};


inline CBaseEntity *InfectedAttack::GetVictim( void ) const
{
	return m_victim;
}

inline CBaseEntity *InfectedAttack::ChangeVictim( CBaseEntity *newVictim )
{
	m_victim = newVictim;
	return newVictim;
}


#endif // _INFECTED_ATTACK_H_
