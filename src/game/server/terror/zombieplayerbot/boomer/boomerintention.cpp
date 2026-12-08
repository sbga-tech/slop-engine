// BoomerIntention.cpp
// Implementation of Boomer behavior
// Author: Michael Booth, June 2008

#include "cbase.h"
#include "tier0/vprof.h"

#include "boomer.h"
#include "boomerintention.h"
#include "boomerbehavior/boomerbehavior.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//------------------------------------------------------------------------------------------
BoomerIntention::BoomerIntention( INextBot *bot ) : IIntention( bot )
{
	m_boomer = NULL;
	m_behavior = NULL;
}


//------------------------------------------------------------------------------------------
BoomerIntention::~BoomerIntention()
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
void BoomerIntention::Reset( void )
{
	m_boomer = static_cast< Boomer * >( GetBot()->GetEntity() );

	if ( m_behavior )
	{
		delete m_behavior;
	}	

	// start our behavior
	m_behavior = new Behavior< Boomer >( new BoomerBehavior );
}


//------------------------------------------------------------------------------------------
/**
 * Update internal state
 */
void BoomerIntention::Update( void )
{
	VPROF_BUDGET( "BoomerIntention::Update", "NextBot" );

	if ( m_behavior )
	{
		m_behavior->Update( m_boomer, GetUpdateInterval() );
	}
}

