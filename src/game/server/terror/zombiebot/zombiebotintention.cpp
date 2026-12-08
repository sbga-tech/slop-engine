// InfectedIntention.cpp
// Implementation of the common infected behavior
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"
#include "tier0/vprof.h"

#include "zombiebot/infected/infected.h"
#include "zombiebot/infected/infectedexecaction.h"
#include "zombiebot/infected/infectedbehavior.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//------------------------------------------------------------------------------------------
InfectedIntention::InfectedIntention( INextBot *bot ) : IIntention( bot )
{
	m_nextBot = NULL;
	m_behavior = NULL;
}


//------------------------------------------------------------------------------------------
InfectedIntention::~InfectedIntention()
{
	if ( m_behavior )
	{
		delete m_behavior;
	}
}


//------------------------------------------------------------------------------------------
/**
 * Reset to initial state
 */
void InfectedIntention::Reset( void )
{
	m_nextBot = static_cast< Infected * >( GetBot()->GetEntity() );

	if ( m_behavior )
	{
		delete m_behavior;
	}

	// start our behavior
	m_behavior = new Behavior< Infected >( InitialAction() );
}


//------------------------------------------------------------------------------------------
/**
 * Update internal state
 */
void InfectedIntention::Update( void )
{
	VPROF_BUDGET( "ZombieBotIntention::Update", "NextBot" );

	if ( m_behavior )
	{
		m_behavior->Update( m_nextBot, GetUpdateInterval() );
	}
}


//------------------------------------------------------------------------------------------
/**
 * Return the action to initiate when this bot spawns
 */
ZombieAction *InfectedIntention::InitialAction( void ) const
{
	return new InfectedExecAction;
}


//------------------------------------------------------------------------------------------
/**
 * If any sub-action can't block, this bot can't block
 */
bool InfectedIntention::IsAbleToBlockMovementOf( const INextBot *botInMotion ) const
{
	return false;

	/*
	ZombieAction *action = m_behavior;
	
	while( action )
	{
		if ( !action->IsAbleToBlockMovementOf( botInMotion ) )
		{
			// can't block their movement
			return false;
		}

		action = action->GetActiveChildAction();
	}
	
	// can block them
	return true;
	*/
}
