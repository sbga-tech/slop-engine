// SurvivorUseObject.h
// Move to and use the given object
// Author: Michael Booth, December 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_REVIVE_FRIEND_H_
#define _SURVIVOR_REVIVE_FRIEND_H_

#include "survivorbot/survivorbehavior/survivoruseobject.h"


//-----------------------------------------------------------------------------------------------------------------
/**
 * Extend basic use behavior to monitor conditions for revive
 */
class SurvivorReviveFriend : public SurvivorUseObject
{
public:
	DECLARE_CLASS( SurvivorReviveFriend, SurvivorUseObject );

	SurvivorReviveFriend( CTerrorPlayer *teammate );
	virtual ~SurvivorReviveFriend() { }

	virtual SurvivorAction *InitialContainedAction( SurvivorBot *me );

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );

	virtual SurvivorEventDesiredResult OnInjured( SurvivorBot *me, const CTakeDamageInfo &info );
	virtual SurvivorEventDesiredResult OnThreatChanged( SurvivorBot *me, CBaseEntity *threat );

	virtual const char *GetName( void ) const	{ return "SurvivorReviveFriend"; }

	virtual float GetUseRange( SurvivorBot *me, CBaseEntity *object ) const;				// return max range where we can use the given object
	virtual const Vector &GetUsePoint( SurvivorBot *me, CBaseEntity *object ) const;		// return position on object where we can use it

	virtual void OnStartUse( SurvivorBot *me );				// (EXTEND) when we start using the object
	virtual bool ShouldGiveUp( SurvivorBot *me ) const;		// return true if circumstances have changed and we need to give up
	virtual bool IsUseFinished( SurvivorBot *me ) const;	// return true when we have finished using the object

	virtual QueryResultType ShouldHurry( const INextBot *me ) const;		// are we in a hurry?

private:
	mutable Vector m_usePoint;
};


#endif // _SURVIVOR_REVIVE_FRIEND_H_
