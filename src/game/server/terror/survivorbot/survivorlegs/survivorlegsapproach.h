// SurvivorLegsApproach.h
// Approaching an object or position
// Author: Michael Booth, December 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_LEGS_APPROACH_H_
#define _SURVIVOR_LEGS_APPROACH_H_

#include "survivorbot/survivorbot.h"
#include "nextbotchasepath.h"

//----------------------------------------------------------------------------------------------
/**
 * Approach an object or position and maintain a given range from it.
 */
class SurvivorLegsApproach : public SurvivorAction
{
public:
	SurvivorLegsApproach( CBaseEntity *goal );
	SurvivorLegsApproach( const Vector &goal );
	virtual ~SurvivorLegsApproach() { }

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual SurvivorEventDesiredResult OnStuck( SurvivorBot *me );

	virtual const Path *QueryCurrentPath( const INextBot *me ) const;

	virtual const char *GetName( void ) const	{ return "SurvivorLegsApproach"; }

private:
	EHANDLE m_goal;
	Vector m_goalPos;
	bool m_isGoalObject;

	DirectChasePath m_chasePath;			// for entity goals
	PathFollower m_path;					// for static position goals

	CountdownTimer m_minRepathTimer;
	CountdownTimer m_forceRepathTimer;
	void ComputePath( SurvivorBot *me );
};

#endif // _SURVIVOR_LEGS_APPROACH_H_
