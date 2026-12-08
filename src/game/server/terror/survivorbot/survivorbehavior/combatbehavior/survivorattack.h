// SurvivorAttack.h
// Attack threats
// Author: Michael Booth, December 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_ATTACK_H_
#define _SURVIVOR_ATTACK_H_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
class SurvivorAttack : public SurvivorAction
{
public:
	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );
	virtual SurvivorActionResult OnSuspend( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual SurvivorEventDesiredResult OnInjured( SurvivorBot *me, const CTakeDamageInfo &info );
	virtual SurvivorEventDesiredResult OnContact( SurvivorBot *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual SurvivorEventDesiredResult OnShoved( SurvivorBot *me, CBaseEntity *pusher );
	virtual SurvivorEventDesiredResult OnThreatChanged( SurvivorBot *me, CBaseEntity *threat );

	virtual QueryResultType	ShouldHurry( const INextBot *me ) const;							// are we in a hurry?
	virtual QueryResultType IsHindrance( const INextBot *me, CBaseEntity *blocker ) const;				// return true if we should wait for 'blocker' that is across our path somewhere up ahead.

	virtual const char *GetName( void ) const	{ return "SurvivorAttack"; }

private:
	bool m_triggerToggle;

	void EquipBestWeapon( SurvivorBot *me ) const;
	CountdownTimer m_saccadeTimer;		// for updating aim
	CountdownTimer m_safeTimer;			// a grace period after will kill our attacker before we give up attacking

	CBaseCombatCharacter *SelectTarget( SurvivorBot *me );
	CHandle< CBaseCombatCharacter > m_target;
	int m_targetFrame;

	void AimWeapon( SurvivorBot *me );
	bool FireWeapon( SurvivorBot *me );

	CountdownTimer m_sideStepTimer;
	bool m_sideStepLeft;				// when friend is blocking LOS to target

	int m_injuredCount;
	CountdownTimer m_injuredDecayTimer;
	bool IsBeingBeatenOn( void ) const;	// true if we're getting hit rapidly or by a lot of enemies
	bool IsBlindedByVomit( SurvivorBot *me ) const;	// true if we're blinded from Boomer vomit

	CountdownTimer m_meleeTimer;

	bool m_bChasing;
};


inline bool SurvivorAttack::IsBeingBeatenOn( void ) const
{
	return ( m_injuredCount > 2 );
}


#endif // _SURVIVOR_ATTACK_H_
