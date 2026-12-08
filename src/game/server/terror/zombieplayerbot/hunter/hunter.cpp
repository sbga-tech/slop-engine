// Hunter.cpp
// The Hunter boss infected
// Author: Michael Booth, June 2008

#include "cbase.h"
#include "func_break.h"
#include "nav_mesh.h"
#include "team.h"

#include "checkpoint.h"
#include "nextbot.h"
#include "hunter.h"
#include "hunterbehavior/hunterbehavior.h"

#include "terror/terrorfunctorutils.h"
#include "in_buttons.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieSpawnHeight;
extern ZombieClassType g_ZombieClass;


LINK_ENTITY_TO_CLASS( hunter, Hunter );
PRECACHE_REGISTER( hunter );

BEGIN_DATADESC( Hunter )
END_DATADESC()

IMPLEMENT_SERVERCLASS_ST( Hunter, DT_Hunter )
END_SEND_TABLE()


//-----------------------------------------------------------------------------------------------------
Hunter::Hunter( void )
{
	m_intention = new HunterIntention( this );
	m_locomotor = new HunterLocomotion( this );
	m_body = new PlayerBody( this );
	m_vision = new ZombieBotVision( this );
}


//-----------------------------------------------------------------------------------------------------
Hunter::~Hunter()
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
 * Allocate a Hunter class and bind it to the edict
 */
CBasePlayer *Hunter::AllocatePlayerEntity( edict_t *edict, const char *playerName )
{
	CBasePlayer::s_PlayerEdict = edict;
	return static_cast< CBasePlayer * >( CreateEntityByName( "hunter" ) );
}


//-----------------------------------------------------------------------------------------------------
void Hunter::Spawn( void )
{
	g_ZombieClass = ZOMBIE_HUNTER;
	GetBodyInterface()->SetArousal( IBody::INTENSE );

	BaseClass::Spawn();
}


//-----------------------------------------------------------------------------------------------------
void Hunter::Precache( void )
{
	VPROF_BUDGET( "Hunter::Precache", "ZOMBIE" );

	// extend
	BaseClass::Precache();

	// If our classname is "player", we've already started spawning in once.  Precaching is moot now.
	if ( FClassnameIs( this, "player" ) )
	{
		return;
	}

	PrecacheScriptSound( "HunterZombie.LungeLand" );
	PrecacheScriptSound( "HunterZombie.Pounce" );
	PrecacheScriptSound( "HunterZombie.Lunge" );
	PrecacheScriptSound( "HunterZombie.Pounce.Cancel" );
	PrecacheScriptSound( "HunterZombie.Pounce.FlyLoop" );
	PrecacheScriptSound( "HunterZombie.Pounce.Miss" );
	PrecacheScriptSound( "HunterZombie.Growl" );
	PrecacheScriptSound( "HunterZombie.Warn" );
	PrecacheScriptSound( "HunterZombie.Alert" );
	PrecacheScriptSound( "HunterZombie.Pain" );
}


//-----------------------------------------------------------------------------------------------------
bool Hunter::IsAbleToBreak( const CBaseEntity *object ) const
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
