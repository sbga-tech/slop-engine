// InfectedLieDown.cpp	
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"
#include "vprof.h"

#include "infected.h"
#include "infectedliedown.h"
#include "infectedsitdown.h"

#include "infectedchangeposture.h"
#include "infectedsitdown.h"
#include "infectedstanddazed.h"

#include "director_session.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieMustWander;

//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedLieDown::OnStart( Infected *me, ZombieAction *priorAction )
{
	ZombieBotBody *body = me->GetBodyInterface();

	// don't lie down in water
	if ( ( enginetrace->GetPointContents( me->GetPosition(), MASK_WATER ) & MASK_WATER ) != 0 )
	{
		return ChangeTo( new InfectedStandDazed, "I don't want to lie down in the water here - standing instead" );
	}

	// verify there is room to lie down.
	const float size = 50.0f;
	if ( !me->IsGroundLevel( size ) )
	{
		// no space to lie down here
		return ChangeTo( new InfectedSitDown, "No room to lie down - sitting instead" );
	}

	m_timer.Start( RandomFloat( 15.0f, 30.0f ) );

	if ( !body->IsActualPosture( IBody::LIE ) )
	{
		// lie down
		return SuspendFor( new InfectedChangePosture( IBody::LIE ) );
	}

	// already lying down
	return Continue();
}


//---------------------------------------------------------------------------------
ZombieActionResult InfectedLieDown::Update( Infected *me, float interval )
{
	VPROF_BUDGET( "InfectedLieDown::Update", "NextBot" );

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
			return ChangeTo( new InfectedSitDown );
		}

		// time to get up
		int value = RandomInt( 0, 100 );

		if ( me->IsOutside() )
		{
			// prefer to stagger around outdoors
			if ( value < 25 )
			{
				return ChangeTo( new InfectedSitDown );
			}
		}
		else
		{
			// prefer to lie down indoors
			if ( value < 75 )
			{
				return ChangeTo( new InfectedSitDown );
			}
		}

		return ChangeTo( new InfectedStandDazed );
	}

	return Continue();
}
