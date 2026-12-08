//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Special infected what spits wads of nasty at the Survivors
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "nav_mesh.h"
#include "team.h"

#include "checkpoint.h"
#include "nextbot.h"
#include "spitter.h"
//#include "spitterbehavior/spitterbehavior.h"
#include "terror/terrorfunctorutils.h"
#include "particle_parse.h"
#include "in_buttons.h"
#include "abilities/baseability.h"

#include "effects/inferno.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ZombieClassType g_ZombieClass;

LINK_ENTITY_TO_CLASS( spitter, Spitter );
PRECACHE_REGISTER( spitter );

BEGIN_DATADESC( Spitter )
END_DATADESC()

IMPLEMENT_SERVERCLASS_ST( Spitter, DT_Spitter )
END_SEND_TABLE()


//-----------------------------------------------------------------------------------------------------
Spitter::Spitter( void )
{
	m_pIntention = new SpitterIntention( this );
	m_pLocomotor = new SpitterLocomotion( this );
	m_pBody = new PlayerBody( this );
	m_pVision = new ZombieBotVision( this );
}


//-----------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------
Spitter::~Spitter()
{
	if ( m_pLocomotor )
	{
		delete m_pLocomotor;
		m_pLocomotor = NULL;
	}

	if ( m_pBody )
	{
		delete m_pBody;
		m_pBody = NULL;
	}

	if ( m_pIntention )
	{
		delete m_pIntention;
		m_pIntention = NULL;
	}

	if ( m_pVision )
	{
		delete m_pVision;
		m_pVision = NULL;
	}
}


//-----------------------------------------------------------------------------------------------------
// Allocate a Spitter class and bind it to the edict
//-----------------------------------------------------------------------------------------------------
CBasePlayer *Spitter::AllocatePlayerEntity( edict_t *edict, const char *playerName )
{
	CBasePlayer::s_PlayerEdict = edict;
	return static_cast< CBasePlayer * >( CreateEntityByName( "Spitter" ) );
}

//-----------------------------------------------------------------------------------------------------
void Spitter::Spawn( void )
{
	g_ZombieClass = ZOMBIE_SPITTER;
	GetBodyInterface()->SetArousal( IBody::INTENSE );

	BaseClass::Spawn();
}


//-----------------------------------------------------------------------------------------------------
void Spitter::Precache( void )
{
	VPROF_BUDGET( "Spitter::Precache", "ZOMBIE" );

	// extend
	BaseClass::Precache();

	// If our classname is "player", we've already started spawning in once.
	if ( FClassnameIs( this, "player" ) )
	{
		return;
	}

	PrecacheParticleSystem("spitter_bugged");
	PrecacheParticleSystem("spitter_projectile");
	PrecacheParticleSystem("spitter_areaofdenial");

	// Sounds
	PrecacheScriptSound( "SpitterZombie.Voice" );
//	PrecacheScriptSound( "SpitterZombie.Idle" ); // not used
//	PrecacheScriptSound( "SpitterZombie.Attack" ); // not used
	PrecacheScriptSound( "SpitterZombie.Pain" );
	PrecacheScriptSound( "SpitterZombie.PainShort" );
	PrecacheScriptSound( "SpitterZombie.Recognize" );
	PrecacheScriptSound( "SpitterZombie.Alert" );
//	PrecacheScriptSound( "SpitterZombie.Warn" ); // not used
	PrecacheScriptSound( "SpitterZombie.Death" );
	PrecacheScriptSound( "SpitterZombie.Spit" );

}
