// InfectedStaggerAround.h
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _INFECTED_STAGGER_AROUND_H_
#define _INFECTED_STAGGER_AROUND_H_

#include "infected.h"


//----------------------------------------------------------------------------------------------
/**
 * Stagger around aimlessly for a bit
 */
class InfectedStaggerAround : public ZombieAction
{
public:
	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );
	virtual ZombieActionResult OnResume( Infected *me, ZombieAction *interruptingAction );

	virtual ZombieEventDesiredResult OnContact( Infected *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual ZombieEventDesiredResult OnAnimationActivityComplete( Infected *me, int activity );

	virtual const char *GetName( void ) const	{ return "InfectedStaggerAround"; }

private:
	float m_curve;
	float m_curveLimit;
	
	void StartStaggering( Infected *me );
};


//----------------------------------------------------------------------------------------------
/**
 * Lean against a wall/surface
 */
class InfectedLeanOnWall : public ZombieAction
{
public:
	InfectedLeanOnWall( CGameTrace *result );

	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );
	virtual ZombieActionResult OnResume( Infected *me, ZombieAction *interruptingAction );

	virtual const char *GetName( void ) const	{ return "InfectedLeanOnWall"; }

private:
	Vector m_wallNormal;

	float m_desiredYaw;
	Activity m_desiredActivity;

	CountdownTimer m_timer;
};


#endif // _INFECTED_STAGGER_AROUND_H_
