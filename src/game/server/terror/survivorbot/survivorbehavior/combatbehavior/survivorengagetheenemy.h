// SurvivorEngageTheEnemy.h
// Engage threats and handle tactics
// Author: Michael Booth, July 2008

#ifndef _SURVIVOR_ENGAGE_THE_ENEMY_H_
#define _SURVIVOR_ENGAGE_THE_ENEMY_H_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
class SurvivorEngageTheEnemy : public SurvivorAction
{
public:
	virtual SurvivorAction *InitialContainedAction( SurvivorBot *me );

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );

	virtual SurvivorEventDesiredResult OnInjured( SurvivorBot *me, const CTakeDamageInfo &info );
	virtual SurvivorEventDesiredResult OnContact( SurvivorBot *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual SurvivorEventDesiredResult OnShoved( SurvivorBot *me, CBaseEntity *pusher );
	virtual SurvivorEventDesiredResult OnThreatChanged( SurvivorBot *me, CBaseEntity *threat );
	virtual SurvivorEventDesiredResult OnOtherKilled( SurvivorBot *me, CBaseCombatCharacter *victim, const CTakeDamageInfo &info );

	virtual const char *GetName( void ) const	{ return "SurvivorEngageTheEnemy"; }

private:
	CountdownTimer m_safeTimer;			// a grace period after will kill our attacker before we give up attacking
	int m_killCount;
};


#endif // _SURVIVOR_ENGAGE_THE_ENEMY_H_
