// TankIntention.cpp
// Implementation of Tank behavior
// Author: Michael Booth, May 2008

#include "cbase.h"
#include "tier0/vprof.h"

#include "tank.h"
#include "tankintention.h"
#include "tankbehavior/tankbehavior.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//------------------------------------------------------------------------------------------
TankIntention::TankIntention( INextBot *bot ) : IIntention( bot )
{
	m_tank = NULL;
	m_behavior = NULL;
}


//------------------------------------------------------------------------------------------
TankIntention::~TankIntention()
{
	if ( m_behavior )
	{
		delete m_behavior;
	}	
	m_behavior = NULL;
}


//------------------------------------------------------------------------------------------
/**
 * Reset to initial state
 */
void TankIntention::Reset( void )
{
	m_tank = static_cast< Tank * >( GetBot()->GetEntity() );

	if ( m_behavior )
	{
		delete m_behavior;
	}	

	// start our behavior
	m_behavior = new Behavior< Tank >( new TankBehavior );
}


//------------------------------------------------------------------------------------------
/**
 * Update internal state
 */
void TankIntention::Update( void )
{
	VPROF_BUDGET( "TankIntention::Update", "NextBot" );

	if ( m_behavior )
	{
		m_behavior->Update( m_tank, GetUpdateInterval() );
	}
}

