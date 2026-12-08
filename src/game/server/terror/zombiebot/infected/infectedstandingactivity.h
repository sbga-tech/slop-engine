// InfectedStandingActivity.h
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _INFECTED_STANDING_ACTIVITY_H_
#define _INFECTED_STANDING_ACTIVITY_H_

#include "infected.h"

//----------------------------------------------------------------------------------------------
/**
 * Utility for simple states that play an animation and exit.
 * If 'maxDuration' is specified, the action will exit at that time
 * even if the animation has not yet finished.
 */
class InfectedStandingActivity : public ZombieAction
{
public:
	//---------------------------------------------------------------------------------
	InfectedStandingActivity( Activity act, float maxDuration = -1.0f, ZombieAction *nextAction = NULL )
	{
		m_activity = act;
		m_nextAction = nextAction;
		m_isDone = false;

		if ( maxDuration > 0.0f )
		{
			m_timer.Start( maxDuration );
		}
	}


	//---------------------------------------------------------------------------------
	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction )
	{
		me->GetBodyInterface()->StartActivity( m_activity, IBody::MOTION_CONTROLLED_XY );

		return Continue();
	}


	//---------------------------------------------------------------------------------
	virtual ZombieActionResult Update( Infected *me, float interval )
	{
		if ( m_timer.HasStarted() && m_timer.IsElapsed() )
		{
			// timed out
			m_isDone = true;
		}

		if ( m_isDone )
		{
			// change to "next" Action if we have one
			if ( m_nextAction )
			{
				ZombieAction *next = m_nextAction;

				// clear the pointer since it is becoming active
				m_nextAction = NULL;

				return ChangeTo( next );
			}

			return Done();
		}

		return Continue();
	}


	//---------------------------------------------------------------------------------
	virtual ZombieEventDesiredResult OnAnimationActivityComplete( Infected *me, int activity )
	{
		if ( activity == m_activity )
		{
			m_isDone = true;
		}
		
		return TryContinue();
	}

	virtual const char *GetName( void ) const	{ return "InfectedStandingActivity"; }

private:
	Activity m_activity;
	CountdownTimer m_timer;
	ZombieAction *m_nextAction;
	bool m_isDone;
};


#endif // _INFECTED_STANDING_ACTIVITY_H_
