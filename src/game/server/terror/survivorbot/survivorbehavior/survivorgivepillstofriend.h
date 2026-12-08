// SurvivorGivePillsToFriend.h
// Author: Michael Booth, January 2007

#ifndef _SURVIVOR_GIVE_PILLS_TO_FRIEND_H_
#define _SURVIVOR_GIVE_PILLS_TO_FRIEND_H_

#include "survivorbot/survivorbehavior/survivoruseobject.h"


/**
 * Extend basic use behavior to monitor conditions for giving an item to a friend
 */
class SurvivorGivePillsToFriend : public SurvivorUseObject
{
public:
	DECLARE_CLASS( SurvivorGivePillsToFriend, SurvivorUseObject );

	SurvivorGivePillsToFriend( CTerrorPlayer *teammate );
	virtual ~SurvivorGivePillsToFriend() { }

	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );

	virtual void OnStartUse( SurvivorBot *me );				// (EXTEND) when we start using the object

	virtual const char *GetName( void ) const	{ return "SurvivorGivePillsToFriend"; }
};



#endif // _SURVIVOR_GIVE_PILLS_TO_FRIEND_H_
