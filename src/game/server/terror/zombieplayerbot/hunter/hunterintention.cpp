// HunterIntention.cpp
// Implementation of Hunter behavior
// Author: Michael Booth, June 2008

#include "cbase.h"
#include "tier0/vprof.h"

#include "hunter.h"
#include "hunterintention.h"
#include "hunterbehavior/hunterbehavior.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//------------------------------------------------------------------------------------------
HunterIntention::HunterIntention( INextBot *bot ) : IIntention( bot )
{
	m_hunter = NULL;
	m_behavior = NULL;
}


//------------------------------------------------------------------------------------------
HunterIntention::~HunterIntention()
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
void HunterIntention::Reset( void )
{
	m_hunter = static_cast< Hunter * >( GetBot()->GetEntity() );

	if ( m_behavior )
	{
		delete m_behavior;
	}	

	// start our behavior
	m_behavior = new Behavior< Hunter >( new HunterBehavior );
}


//------------------------------------------------------------------------------------------
/**
 * Update internal state
 */
void HunterIntention::Update( void )
{
	VPROF_BUDGET( "HunterIntention::Update", "NextBot" );

	if ( m_behavior )
	{
		m_behavior->Update( m_hunter, GetUpdateInterval() );
	}
}

