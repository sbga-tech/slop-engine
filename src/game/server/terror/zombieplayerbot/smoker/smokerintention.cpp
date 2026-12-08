// SmokerIntention.cpp
// Implementation of Smoker behavior
// Author: Michael Booth, June 2008

#include "cbase.h"
#include "tier0/vprof.h"

#include "smoker.h"
#include "smokerintention.h"
#include "smokerbehavior/smokerbehavior.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//------------------------------------------------------------------------------------------
SmokerIntention::SmokerIntention( INextBot *bot ) : IIntention( bot )
{
	m_smoker = NULL;
	m_behavior = NULL;
}


//------------------------------------------------------------------------------------------
SmokerIntention::~SmokerIntention()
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
void SmokerIntention::Reset( void )
{
	m_smoker = static_cast< Smoker * >( GetBot()->GetEntity() );

	if ( m_behavior )
	{
		delete m_behavior;
	}	

	// start our behavior
	m_behavior = new Behavior< Smoker >( new SmokerBehavior );
}


//------------------------------------------------------------------------------------------
/**
 * Update internal state
 */
void SmokerIntention::Update( void )
{
	VPROF_BUDGET( "SmokerIntention::Update", "NextBotSpiky" );

	if ( m_behavior )
	{
		m_behavior->Update( m_smoker, GetUpdateInterval() );
	}
}

