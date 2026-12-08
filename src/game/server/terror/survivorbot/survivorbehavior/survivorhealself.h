// SurvivorHealSelf.h
// Use a First Aid Kit on ourselves
// Author: Michael Booth, January 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_HEAL_SELF_H_
#define _SURVIVOR_HEAL_SELF_H_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
/**
 * Use First Aid Kit on ourselves
 */
class SurvivorHealSelf : public SurvivorAction
{
public:
	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );

	virtual SurvivorEventDesiredResult OnInjured( SurvivorBot *me, const CTakeDamageInfo &info );
	virtual SurvivorEventDesiredResult OnShoved( SurvivorBot *me, CBaseEntity *pusher );

	virtual const char *GetName( void ) const	{ return "SurvivorHealSelf"; }

private:
	CountdownTimer m_waitTimer;
};


//----------------------------------------------------------------------------------------------
/**
 * Equip and consume Pain Pills
 */
class SurvivorTakePills : public SurvivorAction
{
public:
	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );

	virtual const char *GetName( void ) const	{ return "SurvivorTakePills"; }

private:
	CountdownTimer m_waitTimer;
};


#endif // _SURVIVOR_HEAL_SELF_H_
