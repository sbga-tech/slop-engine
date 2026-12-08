// InfectedBackOff.h
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _INFECTED_BACK_OFF_H_
#define _INFECTED_BACK_OFF_H_

#include "vprof.h"

#include "infected.h"


//----------------------------------------------------------------------------------------------
/**
 * If we bump a friend while following a path, this action
 * will step back for a moment to help loosen up logjams and 
 * give those in front of us room to move.
 */
class InfectedBackOff : public ZombieAction
{
public:
	InfectedBackOff( CBaseCombatCharacter *who );

	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );

	virtual const char *GetName( void ) const	{ return "InfectedBackOff"; }

private:
	CountdownTimer m_timer;
	CountdownTimer m_backupTimer;
	CBaseCombatCharacter *m_who;
	Vector m_way;
};


//----------------------------------------------------------------------------------------------
inline InfectedBackOff::InfectedBackOff( CBaseCombatCharacter *who )
{
	m_who = who;
}


//----------------------------------------------------------------------------------------------
inline ZombieActionResult InfectedBackOff::OnStart( Infected *me, ZombieAction *priorAction )
{
	ILocomotion *mover = me->GetLocomotionInterface();

	// don't back off if we're on a ladder
	if ( mover && mover->IsUsingLadder() )
	{
		return Done();
	}

	m_way = me->GetAbsOrigin() - m_who->GetAbsOrigin();
	m_way.NormalizeInPlace();
	
	Vector forward, right, up;
	me->GetVectors( &forward, &right, &up );
	
	float dot = DotProduct( forward, m_way );
	
	float waitTime;
	if ( dot < 0.0f )
	{
		// we are behind - wait for a bit after we back off
		const float minWaitTime = 0.2f;
		const float maxWaitTime = 0.3f;		// 0.5f
		waitTime = minWaitTime + ( maxWaitTime - minWaitTime ) * dot;
	}
	else
	{
		// we are in front - they will back off
		return Done();
	}
	
	float backupTime = RandomFloat( 0.2f, 0.4f );
	
	m_timer.Start( waitTime + backupTime );
	m_backupTimer.Start( backupTime );
	
	// shift a bit to the side as well
	m_way += 3.0f * RandomFloat( -1.0f, 1.0f ) * right;
	
	if ( mover )
	{
		mover->Walk();
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
inline ZombieActionResult InfectedBackOff::Update( Infected *me, float interval )
{
	VPROF_BUDGET( "InfectedBackOff::Update", "NextBot" );

	if ( m_timer.IsElapsed() )
	{
		ILocomotion *mover = me->GetLocomotionInterface();
		if ( mover )
		{
			mover->Run();
		}
		return Done();
	}
	
	if ( !m_backupTimer.IsElapsed() )
	{
		ILocomotion *mover = me->GetLocomotionInterface();
		if ( mover )
		{
			mover->Approach( me->GetPosition() + 100.0f * m_way );
		}
	}
	
	return Continue();
}


#endif // _INFECTED_BACK_OFF_H_

