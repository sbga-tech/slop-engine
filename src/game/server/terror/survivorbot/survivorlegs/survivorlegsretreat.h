// SurvivorLegsRetreat.h
// Author: Michael Booth, January 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_LEGS_RETREAT_H_
#define _SURVIVOR_LEGS_RETREAT_H_

#include "survivorbot/survivorbot.h"

//----------------------------------------------------------------------------------------------
/**
 * Retreat from a specific threat, or in general
 */
class SurvivorLegsRetreat : public SurvivorAction
{
public:
	SurvivorLegsRetreat( CBaseEntity *threat );
	virtual ~SurvivorLegsRetreat() { }

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual QueryResultType	ShouldHurry( const INextBot *me ) const;							// are we in a hurry?
	virtual QueryResultType IsHindrance( const INextBot *me, CBaseEntity *blocker ) const;		// return true if we should wait for 'blocker' that is across our path somewhere up ahead.

	virtual SurvivorEventDesiredResult OnCommandRetreat( SurvivorBot *me, CBaseEntity *threat, float range );

	virtual const Path *QueryCurrentPath( const INextBot *me ) const	{ return &m_path; }

	virtual const char *GetName( void ) const	{ return "SurvivorLegsRetreat"; }

private:
	PathFollower m_path;
	void ComputePath( SurvivorBot *me );
	Vector m_threatPathPos;

	CHandle< CBaseCombatCharacter > m_threat;
	IntervalTimer m_threatHiddenTimer;
};

#endif // _SURVIVOR_LEGS_RETREAT_H_
