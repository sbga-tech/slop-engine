//--------------------------------------------------------------------------------------------------------
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "survivorposition.h"

#ifdef GAME_DLL
#include "terrorplayer.h"
#else
#include "clientterrorplayer.h"
#include "engine/ivdebugoverlay.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


#ifdef GAME_DLL

//--------------------------------------------------------------------------------------------------------
BEGIN_DATADESC( CSurvivorPosition )

	DEFINE_INPUTFUNC( FIELD_STRING, "SetViewControl", InputSetViewControl ),

 	DEFINE_KEYFIELD( m_order, FIELD_INTEGER, "Order" ),
 	DEFINE_KEYFIELD( m_iszSurvivorName, FIELD_STRING, "SurvivorName" ),
	DEFINE_KEYFIELD( m_iszSurvivorIntroSequence, FIELD_STRING, "SurvivorIntroSequence" ),
	DEFINE_KEYFIELD( m_iszGameMode, FIELD_STRING, "GameMode" ),
	DEFINE_KEYFIELD( m_iszSurvivorConcept, FIELD_STRING, "SurvivorConcept" ),
	DEFINE_KEYFIELD( m_bHideWeapons, FIELD_BOOLEAN, "HideWeapons" ),

END_DATADESC()

LINK_ENTITY_TO_CLASS( info_survivor_position, CSurvivorPosition );

//--------------------------------------------------------------------------------------------------------
CSurvivorPosition::CSurvivorPosition( void )
{
	m_hPlayer = NULL;
	m_bHideWeapons = false;
}


//--------------------------------------------------------------------------------------------------------
CSurvivorPosition::~CSurvivorPosition()
{
}


//--------------------------------------------------------------------------------------------------------
void CSurvivorPosition::Spawn( void )
{
	BaseClass::Spawn();
}


//--------------------------------------------------------------------------------------------------------
void CSurvivorPosition::Precache( void )
{
	BaseClass::Precache();
}


//----------------------------------------------------------------------------------------------------
int CSurvivorPosition::UpdateTransmitState( void )
{
	// ALWAYS transmit to all clients.
	return SetTransmitState( FL_EDICT_ALWAYS );
}


//----------------------------------------------------------------------------------------------------
void CSurvivorPosition::InputSetViewControl( inputdata_t &inputdata )
{
	if ( !m_hPlayer )
		return;

	CBaseEntity *camera = gEntList.FindEntityByName( NULL, inputdata.value.String() );
	if ( camera )
	{
		variant_t dummy;
		camera->AcceptInput( "Enable", m_hPlayer, NULL, dummy, 0 );
	}
}


//----------------------------------------------------------------------------------------------------
const char *CSurvivorPosition::GetSurvivorName( void )
{
	if ( !m_iszSurvivorName )
		return NULL;

	return STRING( m_iszSurvivorName );
}

const char *CSurvivorPosition::GetSurvivorIntroSequence( void )
{
	if ( !m_iszSurvivorIntroSequence )
		return NULL;

	return STRING( m_iszSurvivorIntroSequence );
}

const char *CSurvivorPosition::GetSurvivorConcept( void )
{
	if ( !m_iszSurvivorConcept )
		return NULL;

	return STRING( m_iszSurvivorConcept );
}

const char *CSurvivorPosition::GetGameMode( void )
{
	if ( !m_iszGameMode )
		return NULL;

	return STRING( m_iszGameMode );
}

bool CSurvivorPosition::ShouldHideWeapons( void )
{
	return m_bHideWeapons;
}

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_SERVERCLASS_ST(CSurvivorPosition, DT_SurvivorPosition)
 	SendPropInt( SENDINFO(m_order), 4, SPROP_UNSIGNED )
END_SEND_TABLE()

#else // Client.dll below

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT(C_SurvivorPosition, DT_SurvivorPosition, CSurvivorPosition)
 	RecvPropInt( RECVINFO(m_order) )
END_RECV_TABLE()

//-----------------------------------------------------------------------------------------------
void C_SurvivorPosition::Spawn( void )
{
	// Uncomment to debug these ents.
//	SetNextClientThink( CLIENT_THINK_ALWAYS );
}

//--------------------------------------------------------------------------------------------------------
void C_SurvivorPosition::ClientThink()
{
	debugoverlay->AddBoxOverlay( GetAbsOrigin(), Vector( -10,-10,-10 ), Vector( 10,10,10 ), GetAbsAngles(), 255, 50, 50, 255, 0.01f );
}


#endif

//--------------------------------------------------------------------------------------------------------
