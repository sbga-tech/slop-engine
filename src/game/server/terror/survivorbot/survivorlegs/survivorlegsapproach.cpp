// SurvivorLegsApproach.cpp	
// Author: Michael Booth, December 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivorlegsapproach.h"
#include "survivorbot/survivorlegs/survivorlegsapproach.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------------------------------------------
SurvivorLegsApproach::SurvivorLegsApproach( CBaseEntity *goal )
{
	m_goal = goal;
	m_goalPos = vec3_origin;
	m_isGoalObject = true;
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorLegsApproach::SurvivorLegsApproach( const Vector &goal )
{
	m_goal = NULL;
	m_goalPos = goal;
	m_isGoalObject = false;
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsApproach::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	m_path.Invalidate();
	m_chasePath.Invalidate();
	m_forceRepathTimer.Start( 2.0f );

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
/**
 * Legs must be a slave to the main behavior, and can only stop Approaching when told
 */
SurvivorActionResult SurvivorLegsApproach::Update( SurvivorBot *me, float interval )
{
	// pay attention to threat areas as we move
	switch( me->GetPace() )
	{
		case SurvivorBot::STOP:
			// wait until we clear some areas before moving on
			return Continue();

		case SurvivorBot::WALK:
			me->PressWalkButton();
			break;
	}

	// periodically repath in case bot gets in a pathological situation
	if ( m_forceRepathTimer.IsElapsed() && !me->GetLocomotionInterface()->IsScrambling() )
	{
		m_path.Invalidate();
		m_chasePath.Invalidate();
		m_forceRepathTimer.Reset();
	}

	if ( m_isGoalObject )
	{
		// if we're approaching ourself, just hold still
		if ( m_goal && m_goal->entindex() != me->entindex() )
		{
			SurvivorBotPathCost cost( me );
			m_chasePath.Update( me, m_goal, cost );
		}
	}
	else
	{
		if ( !m_path.IsValid() )
		{
			ComputePath( me );
		}

		// approach goal position
		m_path.Update( me );
	}
		
	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
/**
 * Compute a path from us to our goal
 */
void SurvivorLegsApproach::ComputePath( SurvivorBot *me )
{
	// throttle repath rate
	if ( !m_minRepathTimer.IsElapsed() )
	{
		return;
	}

	m_minRepathTimer.Start( 0.5f );

	SurvivorBotPathCost cost( me );
	m_path.Compute( me, m_goalPos, cost );
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsApproach::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	m_path.Invalidate();
	m_chasePath.Invalidate();

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLegsApproach::OnStuck( SurvivorBot *me )
{
	// we're stuck - warp us to our goal
	me->ResolveStuckSituation( &m_path );

	return TryToSustain( RESULT_TRY );
}


//-----------------------------------------------------------------------------------------------------------------
const Path *SurvivorLegsApproach::QueryCurrentPath( const INextBot *me ) const
{
	if ( m_isGoalObject )
	{
		return &m_chasePath;
	}

	return &m_path;
}

