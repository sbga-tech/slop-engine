// InfectedDying.h
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _INFECTED_DYING_H_
#define _INFECTED_DYING_H_

#include "infected.h"

//----------------------------------------------------------------------------------------------
/**
 * Dying
 */
class InfectedDying : public ZombieAction
{
public:
	InfectedDying( const CTakeDamageInfo& info );
	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );

	virtual ZombieEventDesiredResult OnAnimationActivityComplete( Infected *me, int activity );
	virtual ZombieEventDesiredResult OnAnimationEvent( Infected *me, animevent_t *event );
	virtual ZombieEventDesiredResult OnContact( Infected *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual ZombieEventDesiredResult OnShoved( Infected *me, CBaseEntity *other );

	virtual bool IsAbleToBlockMovementOf( const INextBot *botInMotion ) const	{ return false; }

	virtual const char *GetName( void ) const	{ return "InfectedDying"; }

protected:
	CTakeDamageInfo m_info;						// damage that killed us

	void BecomeRagdoll( Infected *me );
	bool TryToStartDeathThroes( Infected *me );
	void ComputeShoveForce( Infected *me, const Vector& source );
	
	float m_curve;								// amount of curve to add to stagger run death
	
	int m_whichEnd;								// which optional ending to choose

	bool IsStumbling( Infected *me ) const;
};


#endif // _INFECTED_DYING_H_
