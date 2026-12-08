//========= Copyright © 1996-2010, Valve Corporation, All rights reserved. ============//
//
// Purpose: Minigun attack behavior
//
// $NoKeywords: $
//=====================================================================================//

#ifndef _L4D1_SURVIVOR_MINIGUN_ATTACK_H_
#define _L4D1_SURVIVOR_MINIGUN_ATTACK_H_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
class L4D1SurvivorMinigunAttack : public SurvivorAction
{
public:
	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );
	virtual SurvivorActionResult OnSuspend( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual SurvivorEventDesiredResult OnContact( SurvivorBot *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual SurvivorEventDesiredResult OnShoved( SurvivorBot *me, CBaseEntity *pusher );
	virtual SurvivorEventDesiredResult OnThreatChanged( SurvivorBot *me, CBaseEntity *threat );

	virtual QueryResultType	ShouldHurry( const INextBot *me ) const;							// are we in a hurry?
	virtual QueryResultType IsHindrance( const INextBot *me, CBaseEntity *blocker ) const;				// return true if we should wait for 'blocker' that is across our path somewhere up ahead.

	virtual const char *GetName( void ) const	{ return "L4D1SurvivorMinigunAttack"; }

private:
	CountdownTimer m_saccadeTimer;		// for updating aim
	CountdownTimer m_safeTimer;			// a grace period after will kill our attacker before we give up attacking

	CBaseCombatCharacter *SelectTarget( SurvivorBot *me );
	CHandle< CBaseCombatCharacter > m_target;
	int m_targetFrame;

	void AimWeapon( SurvivorBot *me );
	bool FireWeapon( SurvivorBot *me );

	CountdownTimer m_sideStepTimer;
	bool m_sideStepLeft;				// when friend is blocking LOS to target

	bool IsBlindedByVomit( SurvivorBot *me ) const;	// true if we're blinded from Boomer vomit

	CountdownTimer m_meleeTimer;
};


#endif // _L4D1_SURVIVOR_MINIGUN_ATTACK_H_
