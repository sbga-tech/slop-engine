// InfectedSitDown.cpp	
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"
#include "vprof.h"

#include "infected.h"
#include "infectedsitdown.h"

#include "infectedchangeposture.h"
#include "infectedliedown.h"
#include "infectedstanddazed.h"

#include "director_session.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieMustWander;

//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedSitDown::OnStart( Infected *me, ZombieAction *priorAction )
{
	ZombieBotBody *body = me->GetBodyInterface();

	// don't sit in water
	if ( ( enginetrace->GetPointContents( me->GetPosition(), MASK_WATER ) & MASK_WATER ) != 0 )
	{
		return ChangeTo( new InfectedStandDazed, "I don't want to sit in the water here - standing instead" );
	}

	// verify there is room to sit down.
	const float size = 30.0f;
	if ( !me->IsGroundLevel( size ) )
	{
		// no space to sit down here
		return ChangeTo( new InfectedStandDazed, "No room to sit down - standing instead" );
	}

	m_timer.Start( RandomFloat( 10.0f, 30.0f ) );

	if ( !body->IsActualPosture( IBody::SIT ) )
	{
		// sit down
		return SuspendFor( new InfectedChangePosture( IBody::SIT ) );
	}

	// already sitting
	return Continue();
}


//---------------------------------------------------------------------------------
ZombieActionResult InfectedSitDown::Update( Infected *me, float interval )
{
	VPROF_BUDGET( "InfectedSitDown::Update", "NextBot" );

	// z_must_wander 1 forces us standing
	// we can't sit down if there are low violence clients
	if ( ZombieMustWander.GetInt() > 0 || TheDirector->GetSessionManager()->AreAnyLowViolenceClientsConnected() )
	{
		return ChangeTo( new InfectedStandDazed, "Low-violence mode enabled" );
	}

	if ( m_timer.IsElapsed() )
	{
		// z_must_wander -1 forces us to not stand
		if ( ZombieMustWander.GetInt() < 0 )
		{
			return ChangeTo( new InfectedLieDown );
		}

		int value = RandomInt( 0, 100 );

		if ( me->IsOutside() )
		{
			// prefer to stagger around outdoors
			if ( value < 25 )
			{
				return ChangeTo( new InfectedLieDown );
			}
		}
		else
		{
			// prefer to lie down indoors
			if ( value < 50 )
			{
				return ChangeTo( new InfectedLieDown );
			}
		}

		return ChangeTo( new InfectedStandDazed );
	}

	return Continue();
}
