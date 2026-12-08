// SurvivorCloseDoor.h
// Close the given door
// Author: Michael Booth, September 2008

#ifndef _SURVIVOR_CLOSE_DOOR_H_
#define _SURVIVOR_CLOSE_DOOR_H_

#include "survivorbot/survivorbot.h"
#include "basepropdoor.h"


//----------------------------------------------------------------------------------------------
/**
 * Close the given door
 */
class SurvivorCloseDoor : public SurvivorAction
{
public:
	SurvivorCloseDoor( CBasePropDoor *door );
	virtual ~SurvivorCloseDoor() { }

	virtual SurvivorAction *InitialContainedAction( SurvivorBot *me );

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );
	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual const char *GetName( void ) const	{ return "SurvivorCloseDoor"; }

private:
	CHandle< CBasePropDoor > m_door;
	CountdownTimer m_giveUpTimer;
};


#endif // _SURVIVOR_CLOSE_DOOR_H_
