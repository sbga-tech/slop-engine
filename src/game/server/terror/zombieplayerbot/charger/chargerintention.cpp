//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "tier0/vprof.h"

#include "charger.h"
#include "chargerintention.h"
#include "chargerbehavior/chargerbehavior.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"



//------------------------------------------------------------------------------------------
ChargerIntention::ChargerIntention( INextBot *bot ) : IIntention( bot )
{
	m_charger = NULL;
	m_behavior = NULL;
}


//------------------------------------------------------------------------------------------
ChargerIntention::~ChargerIntention()
{
	if ( m_behavior )
	{
		delete m_behavior;
	}	
	m_behavior = NULL;
}


//------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------
void ChargerIntention::Reset( void )
{
	m_charger = static_cast< Charger * >( GetBot()->GetEntity() );

	if ( m_behavior )
	{
		delete m_behavior;
	}	

	// start our behavior
	m_behavior = new Behavior< Charger >( new ChargerBehavior );
}


//------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------
void ChargerIntention::Update( void )
{
	VPROF_BUDGET( "ChargerIntention::Update", "NextBot" );

	if ( m_behavior )
	{
		m_behavior->Update( m_charger, GetUpdateInterval() );
	}
}

