// SurvivorLegsMoveUp.h
// "move up" to a good spot
// Author: Michael Booth, December 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_LEGS_MOVE_UP_H_
#define _SURVIVOR_LEGS_MOVE_UP_H_

#include "survivorbot/survivorbot.h"

//----------------------------------------------------------------------------------------------
/**
 * "Move up" to a good spot
 */
class SurvivorLegsMoveUp : public SurvivorAction
{
public:
	SurvivorLegsMoveUp( void );
	virtual ~SurvivorLegsMoveUp() { }

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual SurvivorEventDesiredResult OnMoveToFailure( SurvivorBot *actor, const Path *path, MoveToFailureType reason );
	virtual SurvivorEventDesiredResult OnContact( SurvivorBot *me, CBaseEntity *other, CGameTrace *result = NULL );

	virtual const Path *QueryCurrentPath( const INextBot *me ) const	{ return &m_path; }

	virtual const char *GetName( void ) const	{ return "SurvivorLegsMoveUp"; }

private:
	EHANDLE m_friend;
	PathFollower m_path;
	CountdownTimer m_waitTimer;
};

#endif // _SURVIVOR_LEGS_MOVE_UP_H_
