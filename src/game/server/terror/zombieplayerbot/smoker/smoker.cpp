// Smoker.cpp
// The Smoker boss infected
// Author: Michael Booth, June 2008

#include "cbase.h"
#include "func_break.h"
#include "nav_mesh.h"
#include "team.h"

#include "checkpoint.h"
#include "nextbot.h"
#include "smoker.h"
#include "smokerbehavior/smokerbehavior.h"

#include "terror/terrorfunctorutils.h"
#include "in_buttons.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ZombieClassType g_ZombieClass;


LINK_ENTITY_TO_CLASS( smoker, Smoker );
PRECACHE_REGISTER( smoker );

BEGIN_DATADESC( Smoker )
END_DATADESC()

IMPLEMENT_SERVERCLASS_ST( Smoker, DT_Smoker )
END_SEND_TABLE()


//-----------------------------------------------------------------------------------------------------
Smoker::Smoker( void )
{
	m_intention = new SmokerIntention( this );
	m_locomotor = new SmokerLocomotion( this );
	m_body = new PlayerBody( this );
	m_vision = new ZombieBotVision( this );
}


//-----------------------------------------------------------------------------------------------------
Smoker::~Smoker()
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
 * Allocate a Smoker class and bind it to the edict
 */
CBasePlayer *Smoker::AllocatePlayerEntity( edict_t *edict, const char *playerName )
{
	CBasePlayer::s_PlayerEdict = edict;
	return static_cast< CBasePlayer * >( CreateEntityByName( "smoker" ) );
}


//-----------------------------------------------------------------------------------------------------
void Smoker::Spawn( void )
{
	g_ZombieClass = ZOMBIE_SMOKER;
	GetBodyInterface()->SetArousal( IBody::INTENSE );

	BaseClass::Spawn();
}


//-----------------------------------------------------------------------------------------------------
void Smoker::Precache( void )
{
	VPROF_BUDGET( "Smoker::Precache", "ZOMBIE" );

	// extend
	BaseClass::Precache();

	// If our classname is "player", we've already started spawning in once.  Precaching is moot now.
	if ( FClassnameIs( this, "player" ) )
	{
		return;
	}

	PrecacheScriptSound( "SmokerZombie.Recognize" );
	PrecacheScriptSound( "SmokerZombie.Attack" );
	PrecacheScriptSound( "SmokerZombie.Breathe" );
	PrecacheScriptSound( "SmokerZombie.Death" );
	PrecacheScriptSound( "SmokerZombie.Explode" );
}


//-----------------------------------------------------------------------------------------------------
bool Smoker::IsAbleToBreak( const CBaseEntity *object ) const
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

