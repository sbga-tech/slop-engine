// SurvivorLegsWait.cpp	
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivorlegswait.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------------------------------------------
SurvivorLegsWait::SurvivorLegsWait( float duration )
{
	m_duration = duration;
}

//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsWait::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	if ( m_duration <= 0.0f )
	{
		// prevent infinite waits
		m_duration = 10.0f;
	}

	if ( m_duration > 0.0f )
	{
		m_waitTimer.Start( m_duration );
	}

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsWait::Update( SurvivorBot *me, float interval )
{
	if ( m_waitTimer.HasStarted() && m_waitTimer.IsElapsed() )
	{
		return Done( "Wait duration elapsed" );
	}

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsWait::OnSuspend( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	// superseded by something
	return Done();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLegsWait::OnCommandPause( SurvivorBot *me, float duration )
{
	// continue to wait
	if ( m_waitTimer.GetRemainingTime() < duration )
	{
		m_waitTimer.Start( duration );
	}

	return TryToSustain();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLegsWait::OnCommandResume( SurvivorBot *me )
{
	// done waiting
	return TryDone( RESULT_CRITICAL );
}


