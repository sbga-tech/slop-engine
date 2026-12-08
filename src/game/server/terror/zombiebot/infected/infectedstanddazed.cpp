// InfectedStandDazed.cpp	
// Stand in a daze
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "infected.h"
#include "infectedstanddazed.h"

#include "infectedchangeposture.h"
#include "infectedstandingactivity.h"
#include "infectedstaggeraround.h"
#include "infectedliedown.h"
#include "infectedsitdown.h"
#include "world.h"
#include "director_session.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieMustWander;
extern ConVar ZombieStandStill;


//----------------------------------------------------------------------------------------------
/**
 * Stand around in a daze for a bit.
 */
ZombieActionResult InfectedStandDazed::OnStart( Infected *me, ZombieAction *priorAction )
{
	ZombieBotBody *body = me->GetBodyInterface();
	if ( body && ( body->IsActualPosture( IBody::SIT ) || body->IsActualPosture( IBody::LIE ) ) )
	{
		// don't relax again if we were just doing so
		m_canRelax = false;

		// stand up
		return SuspendFor( new InfectedChangePosture( IBody::STAND ) );
	}
	else
	{
		m_canRelax = true;
	}

	// randomly change facing
	if ( ZombieStandStill.GetInt( ) == 0 && //z_stand_still prevents facing changes
	     RandomFloat( 0, 100 ) < 50.0f )
	{
		int which = RandomInt( 0, 100 );
		Activity act;

		if ( which < 33 )
		{
			act = ACT_TERROR_FACE_LEFT_NEUTRAL;
		}
		else if ( which < 66 )
		{
			act = ACT_TERROR_FACE_RIGHT_NEUTRAL;
		}
		else
		{
			act = ACT_TERROR_ABOUT_FACE_NEUTRAL;
		}	

		return SuspendFor( new InfectedStandingActivity( act, RandomFloat( 3.0f, 15.0f ) ), "Starting with random facing" );
	}

	// already standing	
	body->StartActivity( ACT_TERROR_IDLE_NEUTRAL, IBody::MOTION_CONTROLLED_XY );

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedStandDazed::OnResume( Infected *me, ZombieAction *interruptingAction )
{
	me->GetBodyInterface()->StartActivity( ACT_TERROR_IDLE_NEUTRAL, IBody::MOTION_CONTROLLED_XY );

	return Continue();
}


//----------------------------------------------------------------------------------------------
/**
 * Current activity has finished, select another
 */
ZombieEventDesiredResult InfectedStandDazed::OnAnimationActivityComplete( Infected *me, int activity )
{
	if ( ZombieStandStill.GetInt( ) > 0 ) //z_stand_still prevents sit/lie down/stagger.
	{
		return TryChangeTo( new InfectedStandDazed );
	}

	// z_must_wander 1 forces us standing
	// we can't sit down if there are low violence clients
	if ( ZombieMustWander.GetInt() > 0 || TheDirector->GetSessionManager()->AreAnyLowViolenceClientsConnected() || IsTimeOfDayBetween( TIME_MORNING, TIME_DUSK ) )
	{
		return TryChangeTo( new InfectedStaggerAround );
	}

	// z_must_wander -1 forces us to not stand
	if ( ZombieMustWander.GetInt() < 0 )
	{
		int value = RandomInt( 0, 10 );
		if ( value < 5 )
		{
			return TryChangeTo( new InfectedLieDown );
		}
		else
		{
			return TryChangeTo( new InfectedSitDown );
		}
	}

	if ( CanRelax() )
	{
		int value = RandomInt( 0, 100 );

		if ( me->IsOutside() )
		{
			// prefer to stagger around outside
			if ( value < 5 )
			{
				return TryChangeTo( new InfectedLieDown );
			}
			else if ( value < 10 )
			{
				return TryChangeTo( new InfectedSitDown );
			}
		}
		else
		{
			// prefer to lie down inside
			if ( value < 15 )
			{
				return TryChangeTo( new InfectedLieDown );
			}
			else if ( value < 30 )
			{
				return TryChangeTo( new InfectedSitDown );
			}
		}
	}

	return TryChangeTo( new InfectedStaggerAround );
}


//----------------------------------------------------------------------------------------------
/**
 * Is allowed to sit or lie down
 */
bool InfectedStandDazed::CanRelax( void ) const
{
	return ( !ZombieMustWander.GetBool() && !UTIL_IsLowViolence() && m_canRelax && !IsTimeOfDayBetween( TIME_MORNING, TIME_DUSK ) );
}

