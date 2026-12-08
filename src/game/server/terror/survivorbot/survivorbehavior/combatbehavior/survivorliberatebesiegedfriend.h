// SurvivorLiberateBesiegedFriend.h
// Move near and kill all enemies attacking your friend
// Author: Michael Booth, August 2008

#ifndef _SURVIVOR_LIBERATE_BESIEGED_FRIEND_H_
#define _SURVIVOR_LIBERATE_BESIEGED_FRIEND_H_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
class SurvivorLiberateBesiegedFriend : public SurvivorAction
{
public:
	SurvivorLiberateBesiegedFriend( CTerrorPlayer *captive, SurvivorAction *postLiberationAction = NULL );

	virtual SurvivorAction *InitialContainedAction( SurvivorBot *me );

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );

	virtual SurvivorEventDesiredResult OnInjured( SurvivorBot *me, const CTakeDamageInfo &info );
	virtual SurvivorEventDesiredResult OnContact( SurvivorBot *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual SurvivorEventDesiredResult OnShoved( SurvivorBot *me, CBaseEntity *pusher );
	virtual SurvivorEventDesiredResult OnThreatChanged( SurvivorBot *me, CBaseEntity *threat );

	virtual QueryResultType	ShouldHurry( const INextBot *me ) const;							// are we in a hurry?
	virtual QueryResultType IsHindrance( const INextBot *me, CBaseEntity *blocker ) const;				// return true if we should wait for 'blocker' that is across our path somewhere up ahead.

	// override threat selection to focus on captive's molesters
	virtual CBaseCombatCharacter *	SelectMoreDangerousThreat( const INextBot *me, 
															   const CBaseCombatCharacter *subject,
															   CBaseCombatCharacter *threat1, 
															   CBaseCombatCharacter *threat2 ) const;	// return the more dangerous of the two threats to 'subject', or NULL if we have no opinion

	virtual const char *GetName( void ) const	{ return "SurvivorLiberateBesiegedFriend"; }

private:
	CHandle< CTerrorPlayer > m_captive;			// the friend I am freeing
	CountdownTimer m_timer;
	SurvivorAction *m_postLiberationAction;		// what we should do once we liberate our friend
	bool m_isMoving;
};

//----------------------------------------------------------------------------------------------
// An extra-strength behavior that focuses the bot's attention strictly on killing this enemy.
// Presently does no pathfinding.
//----------------------------------------------------------------------------------------------
class SurvivorDispatchEnemy : public SurvivorAction
{
public:
	SurvivorDispatchEnemy( CBaseCombatCharacter *pTarget )	{ m_hVictim.Set( pTarget ); }

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );

	SurvivorActionResult UpdateWeaponReady( SurvivorBot *me, float interval );
	SurvivorActionResult UpdateWeaponNotReady( SurvivorBot *me, float interval );

	virtual const char *GetName( void ) const	{ return "SurvivorDispatchEnemy"; }

private:
	CHandle< CBaseCombatCharacter >m_hVictim;
	CountdownTimer m_giveUpTimer;
	bool m_bReleaseFireButton;
	bool m_bWeaponIsReady;
};

#endif // _SURVIVOR_LIBERATE_BESIEGED_FRIEND_H_
