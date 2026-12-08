// SurvivorCheckpointLeaving.h
// We're healing up and getting ready to press on
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_CHECKPOINT_LEAVING_H_
#define _SURVIVOR_CHECKPOINT_LEAVING_H_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
/**
 * We're healing up and getting ready to press on
 */
class SurvivorCheckpointLeaving : public SurvivorAction
{
public:
	virtual SurvivorAction *InitialContainedAction( SurvivorBot *me );

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );
	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual SurvivorEventDesiredResult OnPickUp( SurvivorBot *me, CBaseEntity *item, CBaseCombatCharacter *giver );
	virtual SurvivorEventDesiredResult OnContact( SurvivorBot *me, CBaseEntity *other, CGameTrace *result = NULL );

	virtual QueryResultType ShouldPickUp( const INextBot *me, CBaseEntity *item ) const;	// if the desired item was available right now, should we pick it up?

	virtual const char *GetName( void ) const	{ return "SurvivorCheckpointLeaving"; }

private:
	bool m_tookMyKit;
	CountdownTimer m_moveTimer;
	CountdownTimer m_delayTimer;
	CNavArea *m_wanderArea;
	Vector m_wanderAreaSpot;
};


#endif // _SURVIVOR_CHECKPOINT_LEAVING_H_
