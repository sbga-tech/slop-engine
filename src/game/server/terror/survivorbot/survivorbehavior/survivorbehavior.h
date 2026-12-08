// SurvivorBehavior.h
// Basic Survivor behavior
// Author: Michael Booth, November 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_BEHAVIOR_H_
#define _SURVIVOR_BEHAVIOR_H_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
/**
 * Move towards the next checkpoint, staying with the team, and attacking all threats
 */
class SurvivorBehavior : public SurvivorAction
{
public:
	virtual SurvivorAction *InitialContainedAction( SurvivorBot *me );

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );

	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual SurvivorEventDesiredResult OnInjured( SurvivorBot *me, const CTakeDamageInfo &info );
	virtual SurvivorEventDesiredResult OnIgnite( SurvivorBot *me );
	virtual SurvivorEventDesiredResult OnEnteredSpit( SurvivorBot *me );
	virtual SurvivorEventDesiredResult OnContact( SurvivorBot *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual SurvivorEventDesiredResult OnShoved( SurvivorBot *me, CBaseEntity *pusher );
	virtual SurvivorEventDesiredResult OnOtherKilled( SurvivorBot *me, CBaseCombatCharacter *victim, const CTakeDamageInfo &info );
	virtual SurvivorEventDesiredResult OnThreatChanged( SurvivorBot *me, CBaseEntity *threat );
	virtual SurvivorEventDesiredResult OnPickUp( SurvivorBot *me, CBaseEntity *item, CBaseCombatCharacter *giver );
	virtual SurvivorEventDesiredResult OnSight( SurvivorBot *me, CBaseEntity *subject );
	virtual SurvivorEventDesiredResult OnSpokeConcept( SurvivorBot *me, CBaseCombatCharacter *who, AIConcept_t concept, AI_Response *response );
	virtual SurvivorEventDesiredResult OnNavAreaChanged( SurvivorBot *me, CNavArea *newArea, CNavArea *oldArea );	// when bot enters a new navigation area

	virtual SurvivorEventDesiredResult OnCommandApproach( SurvivorBot *me, const Vector &pos, float range );

	virtual QueryResultType IsHindrance( const INextBot *me, CBaseEntity *blocker ) const;			// return true if we should wait for 'blocker' that is across our path somewhere up ahead.
	virtual QueryResultType	ShouldHurry( const INextBot *me ) const;								// are we in a hurry?
	virtual Vector			SelectTargetPoint( const INextBot *me, const CBaseCombatCharacter *subject ) const;		// given a subject, return the world space position we should aim at
	virtual CBaseCombatCharacter *SelectMoreDangerousThreat( const INextBot *me, 
															 const CBaseCombatCharacter *subject,
															 CBaseCombatCharacter *threat1, 
															 CBaseCombatCharacter *threat2 ) const;		// return the more dangerous of the two threats, or NULL if we have no opinion

	virtual const char *GetName( void ) const	{ return "SurvivorBehavior"; }

private:
	CountdownTimer m_timer;
	mutable CountdownTimer m_ignoreHindranceTimer;			// when our patience has run out

	CountdownTimer m_lookAtSoundTimer;
	float m_lastSoundRange;

	const Checkpoint *m_goalCheckpoint;

	// attention system
	CBaseCombatCharacter *SelectCloserThreat( const CTerrorPlayer *subject, CBaseCombatCharacter *threat1, CBaseCombatCharacter *threat2 ) const;

	CountdownTimer m_hurryTimer;		// hurry for awhile after human told us to
	bool m_didLeaveCheckpoint;

	CHandle< CBasePropDoor > m_doorToClose;
	CountdownTimer m_closeDoorTimer;
};


//----------------------------------------------------------------------------------------------
/**
 * Move to the given position, for debugging
 */
class SurvivorDebugApproach : public SurvivorAction
{
public:
	SurvivorDebugApproach( const Vector &pos );

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );

	virtual SurvivorEventDesiredResult OnCommandApproach( SurvivorBot *me, const Vector &pos, float range );
	virtual SurvivorEventDesiredResult OnCommandApproach( SurvivorBot *me, CBaseEntity *leader );

	virtual QueryResultType IsHindrance( const INextBot *me, CBaseEntity *blocker ) const;			// return true if we should wait for 'blocker' that is across our path somewhere up ahead.
	virtual QueryResultType	ShouldHurry( const INextBot *me ) const;								// are we in a hurry?

	virtual const char *GetName( void ) const	{ return "SurvivorDebugApproach"; }

private:
	Vector m_pos;
	CountdownTimer m_timer;
};


#endif // _SURVIVOR_BEHAVIOR_H_
