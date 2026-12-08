// BoomerHide.cpp	
// Author: Michael Booth, August 2008

#include "cbase.h"

#include "../boomer.h"
#include "boomerhide.h"
#include "abilities/baseability.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//----------------------------------------------------------------------------------------
ActionResult< Boomer > BoomerHide::OnStart( Boomer *me, Action< Boomer > *priorAction )
{
	// stop moving
	me->GetLocomotionInterface()->Stop();

	m_timer.Start( RandomFloat( 4.0f, 6.0f ) );

	return Continue();
}


//----------------------------------------------------------------------------------------
ActionResult< Boomer > BoomerHide::Update( Boomer *me, float interval )
{
	bool isExposed = TheDirector->GetTacticalServices()->IsVisibleToTeam( me, TEAM_SURVIVOR, 0, 0.0f, me->GetLastKnownArea() );

	if ( isExposed )
	{
		return Done( "Exposed while hiding!" );
	}

	if ( m_timer.IsElapsed() && !me->ShouldBackOff() )
	{
		return Done( "Hiding time is up" );
	}

	return Continue();
}

