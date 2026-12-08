// SurvivorEscapeLadderAmbush.h
// We are on a ladder and being attacked! Get off the ladder so we can fight!
// Author: Michael Booth, August 2008

#ifndef _SURVIVOR_ESCAPE_LADDER_AMBUSH_H_
#define _SURVIVOR_ESCAPE_LADDER_AMBUSH_H_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
/**
 * We are on a ladder and being attacked! Get off the ladder so we can fight!
 */
class SurvivorEscapeLadderAmbush : public SurvivorAction
{
public:
	virtual SurvivorAction *InitialContainedAction( SurvivorBot *me );

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );

	virtual const char *GetName( void ) const	{ return "SurvivorEscapeLadderAmbush"; }
};


#endif // _SURVIVOR_ESCAPE_LADDER_AMBUSH_H_
