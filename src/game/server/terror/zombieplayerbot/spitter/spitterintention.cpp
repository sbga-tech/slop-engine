//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "tier0/vprof.h"

#include "spitter.h"
#include "spitterintention.h"
#include "spitterbehavior/spitterbehavior.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"



//------------------------------------------------------------------------------------------
SpitterIntention::SpitterIntention( INextBot *bot ) : IIntention( bot )
{
	m_pSpitter = NULL;
	m_pBehavior = NULL;
}


//------------------------------------------------------------------------------------------
SpitterIntention::~SpitterIntention()
{
	if ( m_pBehavior )
	{
		delete m_pBehavior;
	}	
	m_pBehavior = NULL;
}


//------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------
void SpitterIntention::Reset( void )
{
	m_pSpitter = static_cast< Spitter * >( GetBot()->GetEntity() );

	if ( m_pBehavior )
	{
		delete m_pBehavior;
	}	

	// start our behavior
	m_pBehavior = new Behavior< Spitter >( new SpitterBehavior );
}


//------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------
void SpitterIntention::Update( void )
{
	VPROF_BUDGET( "SpitterIntention::Update", "NextBot" );

	if ( m_pBehavior )
	{
		m_pBehavior->Update( m_pSpitter, GetUpdateInterval() );
	}
}

