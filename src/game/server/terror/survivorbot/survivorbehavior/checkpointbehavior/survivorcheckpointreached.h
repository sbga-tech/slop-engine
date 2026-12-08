// SurvivorCheckpointReached.h
// We're in the checkpoint waiting for the rest of the team to arrive
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_CHECKPOINT_REACHED_H_
#define _SURVIVOR_CHECKPOINT_REACHED_H_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
/**
 * We're in the checkpoint waiting for the rest of the team to arrive
 */
class SurvivorCheckpointReached : public SurvivorAction
{
public:
	virtual SurvivorAction *InitialContainedAction( SurvivorBot *me );

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );
	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual QueryResultType ShouldPickUp( const INextBot *me, CBaseEntity *item ) const;

	virtual const char *GetName( void ) const	{ return "SurvivorCheckpointReached"; }

private:
	const Checkpoint *m_goalCheckpoint;
	CountdownTimer m_moveTimer;
	CountdownTimer m_closeDoorTimer;
};


#endif // _SURVIVOR_CHECKPOINT_REACHED_H_
