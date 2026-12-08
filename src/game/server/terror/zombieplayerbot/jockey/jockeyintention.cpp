// JockeyIntention.cpp
// Implementation of Jockey behavior

#include "cbase.h"
#include "tier0/vprof.h"

#include "jockey.h"
#include "jockeyintention.h"
#include "jockeybehavior/jockeybehavior.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//------------------------------------------------------------------------------------------
JockeyIntention::JockeyIntention( INextBot *bot ) : IIntention( bot )
{
	m_jockey = NULL;
	m_behavior = NULL;
}


//------------------------------------------------------------------------------------------
JockeyIntention::~JockeyIntention()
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
void JockeyIntention::Reset( void )
{
	m_jockey = static_cast< Jockey * >( GetBot()->GetEntity() );

	if ( m_behavior )
	{
		delete m_behavior;
	}	

	// start our behavior
	m_behavior = new Behavior< Jockey >( new JockeyBehavior );
}


//------------------------------------------------------------------------------------------
/**
 * Update internal state
 */
void JockeyIntention::Update( void )
{
	VPROF_BUDGET( "JockeyIntention::Update", "NextBot" );

	if ( m_behavior )
	{
		m_behavior->Update( m_jockey, GetUpdateInterval() );
	}
}

