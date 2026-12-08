// Jockey.cpp
// The Jockey boss infected
// Author: Michael Booth, June 2008

#include "cbase.h"
#include "func_break.h"
#include "nav_mesh.h"
#include "team.h"

#include "checkpoint.h"
#include "nextbot.h"
#include "jockey.h"
#include "jockeybehavior/jockeybehavior.h"
#include "abilities/baseability.h"

#include "terror/terrorfunctorutils.h"
#include "in_buttons.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieSpawnHeight;
extern ZombieClassType g_ZombieClass;


LINK_ENTITY_TO_CLASS( jockey, Jockey );
PRECACHE_REGISTER( jockey );

BEGIN_DATADESC( Jockey )
END_DATADESC()

IMPLEMENT_SERVERCLASS_ST( Jockey, DT_Jockey )
END_SEND_TABLE()


//-----------------------------------------------------------------------------------------------------
Jockey::Jockey( void )
{
	m_intention = new JockeyIntention( this );
	m_locomotor = new JockeyLocomotion( this );
	m_body = new PlayerBody( this );
	m_vision = new ZombieBotVision( this );
}


//-----------------------------------------------------------------------------------------------------
Jockey::~Jockey()
{
	if ( m_locomotor )
	{
		delete m_locomotor;
		m_locomotor = NULL;
	}

	if ( m_body )
	{
		delete m_body;
		m_body = NULL;
	}

	if ( m_intention )
	{
		delete m_intention;
		m_intention = NULL;
	}

	if ( m_vision )
	{
		delete m_vision;
		m_vision = NULL;
	}
}


//-----------------------------------------------------------------------------------------------------
/**
* Allocate a Jockey class and bind it to the edict
*/
CBasePlayer *Jockey::AllocatePlayerEntity( edict_t *edict, const char *playerName )
{
	CBasePlayer::s_PlayerEdict = edict;
	return static_cast< CBasePlayer * >( CreateEntityByName( "jockey" ) );
}


//-----------------------------------------------------------------------------------------------------
void Jockey::Spawn( void )
{
	g_ZombieClass = ZOMBIE_JOCKEY;
	GetBodyInterface()->SetArousal( IBody::INTENSE );

	BaseClass::Spawn();
}


//-----------------------------------------------------------------------------------------------------
void Jockey::Precache( void )
{
	VPROF_BUDGET( "Jockey::Precache", "ZOMBIE" );

	// extend
	BaseClass::Precache();

	// If our classname is "player", we've already started spawning in once.  Precaching is moot now.
	if ( FClassnameIs( this, "player" ) )
	{
		return;
	}

	PrecacheScriptSound( "JockeyZombie.Growl" );
	PrecacheScriptSound( "JockeyZombie.Warn" );  // not used
	PrecacheScriptSound( "JockeyZombie.Alert" );
	PrecacheScriptSound( "JockeyZombie.Pain" );
	PrecacheScriptSound( "JockeyZombie.PainShort" );
	PrecacheScriptSound( "JockeyZombie.Voice" ); // only one spot now
	PrecacheScriptSound( "JockeyZombie.Ride" );
	PrecacheScriptSound( "JockeyZombie.Death" );
	PrecacheScriptSound( "JockeyZombie.Recognize" );

	





	// Just a sound to use for when the jockey jumps on someone, for overwatch June '09
	PrecacheScriptSound( "Zombie.Punch" );
}


//-----------------------------------------------------------------------------------------------------
bool Jockey::IsAbleToBreak( const CBaseEntity *object ) const
{
	if ( object->GetSpawnFlags() & SF_BREAK_HULK_ONLY )
	{
		// only Tanks can break this
		return false;
	}

	if ( object->GetSpawnFlags() & SF_BREAK_MOB_ONLY )
	{
		return true;
	}

	return BaseClass::IsAbleToBreak( object );
}
