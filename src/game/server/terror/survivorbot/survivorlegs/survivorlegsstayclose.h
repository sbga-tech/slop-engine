// SurvivorLegsStayClose.h
// Stay close to your teammates
// Author: Michael Booth, December 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_LEGS_STAY_CLOSE_H_
#define _SURVIVOR_LEGS_STAY_CLOSE_H_

#include "survivorbot/survivorbot.h"

//----------------------------------------------------------------------------------------------
/**
 * Stay close to your teammates
 */
class SurvivorLegsStayClose : public SurvivorAction
{
public:
	SurvivorLegsStayClose( void );
	virtual ~SurvivorLegsStayClose() { }

	virtual SurvivorAction *InitialContainedAction( SurvivorBot *me );

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual SurvivorEventDesiredResult OnStuck( SurvivorBot *me );
	virtual SurvivorEventDesiredResult OnNavAreaChanged( SurvivorBot *me, CNavArea *newArea, CNavArea *oldArea );	// when bot enters a new navigation area

	virtual SurvivorEventDesiredResult OnCommandRetreat( SurvivorBot *me, CBaseEntity *threat, float range );
	virtual SurvivorEventDesiredResult OnCommandPause( SurvivorBot *me, float duration );

	virtual const char *GetName( void ) const	{ return "SurvivorLegsStayClose"; }

private:
	IntervalTimer m_checkpointTimer;
	CountdownTimer m_checkVantageInterval;		// in case there is no vantage point, we don't want to freeze
};

#endif // _SURVIVOR_LEGS_STAY_CLOSE_H_
