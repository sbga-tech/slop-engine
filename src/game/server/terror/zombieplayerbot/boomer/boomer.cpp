// Boomer.cpp
// The Boomer boss infected
// Author: Michael Booth, June 2008

#include "cbase.h"
#include "func_break.h"
#include "nav_mesh.h"
#include "team.h"

#include "checkpoint.h"
#include "nextbot.h"
#include "boomer.h"
#include "boomerbehavior/boomerbehavior.h"

#include "abilities/baseability.h"

#include "terror/terrorfunctorutils.h"
#include "in_buttons.h"

#include "effects/inferno.h"

#include "particle_parse.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieSpawnHeight;
extern ZombieClassType g_ZombieClass;

ConVar BoomerLeakerChance( "boomer_leaker_chance", "0", FCVAR_CHEAT );


LINK_ENTITY_TO_CLASS( boomer, Boomer );
PRECACHE_REGISTER( boomer );

BEGIN_DATADESC( Boomer )
END_DATADESC()

IMPLEMENT_SERVERCLASS_ST( Boomer, DT_Boomer )
END_SEND_TABLE()


//-----------------------------------------------------------------------------------------------------
Boomer::Boomer( void )
{
	m_intention = new BoomerIntention( this );
	m_locomotor = new BoomerLocomotion( this );
	m_body = new PlayerBody( this );
	m_vision = new ZombieBotVision( this );
}


//-----------------------------------------------------------------------------------------------------
Boomer::~Boomer()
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
 * Allocate a Boomer class and bind it to the edict
 */
CBasePlayer *Boomer::AllocatePlayerEntity( edict_t *edict, const char *playerName )
{
	CBasePlayer::s_PlayerEdict = edict;
	return static_cast< CBasePlayer * >( CreateEntityByName( "boomer" ) );
}

void Boomer::DoBloodEffect( float flDamage, const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr )
{
	BaseClass::DoBloodEffect( flDamage, info, vecDir, ptr );

	if( !(info.GetDamageType() & DMG_BULLET) || !m_leakTimer.IsElapsed() )
	{
		return;
	}

	m_leakTimer.Start( RandomFloat( 0.2f, 0.7f) );

	const char *pszBellyLeakAttachments[] =
	{
		"leak_belly_tl",
		"leak_belly_bl",
		"leak_belly_tr",
		"leak_belly_br",
	};
	const char *pszChestLeakAttachments[] =
	{
		"leak_chest"
	};
	const char *pszHeadLeakAttachments[] =
	{
		"leak_head_l",
		"leak_head_r"
	};

	if( GetVariantType() == VARIANT_BOOMER_LEAKER )
	{
		switch( ptr->hitgroup )
		{
		case HITGROUP_HEAD:
			DispatchParticleEffect( "blood_impact_arterial_spray", PATTACH_POINT_FOLLOW, this, LookupAttachment( pszHeadLeakAttachments[ RandomInt(0,ARRAYSIZE(pszHeadLeakAttachments)-1) ] ) );
			break;
		case HITGROUP_CHEST:
			DispatchParticleEffect( "blood_impact_arterial_spray", PATTACH_POINT_FOLLOW, this, LookupAttachment( pszChestLeakAttachments[ RandomInt(0,ARRAYSIZE(pszChestLeakAttachments)-1) ] ) );
			break;

		case HITGROUP_STOMACH:
			DispatchParticleEffect( "blood_impact_arterial_spray", PATTACH_POINT_FOLLOW, this, LookupAttachment( pszBellyLeakAttachments[ RandomInt(0,ARRAYSIZE(pszBellyLeakAttachments)-1) ] ) );
			break;
		}
	}
}

//-----------------------------------------------------------------------------------------------------
void Boomer::Spawn( void )
{
	g_ZombieClass = ZOMBIE_BOOMER;
	GetBodyInterface()->SetArousal( IBody::INTENSE );

	if( RandomInt( 1, 100) <= BoomerLeakerChance.GetFloat() )
	{
		SetVariantType( VARIANT_BOOMER_LEAKER );
	}

	BaseClass::Spawn();

	m_leakTimer.Start( 0.1f );

	Vocalize( "BoomerZombie.Groan", RandomFloat( 2.0f, 3.0f ) );
}

//-----------------------------------------------------------------------------------------------------
void Boomer::Precache( void )
{
	VPROF_BUDGET( "Boomer::Precache", "ZOMBIE" );

	// extend
	BaseClass::Precache();

	// If our classname is "player", we've already started spawning in once.  Precaching is moot now.
	if ( FClassnameIs( this, "player" ) )
	{
		return;
	}

	PrecacheParticleSystem("blood_impact_arterial_spray");

	PrecacheScriptSound( "BoomerZombie.Groan" );
	PrecacheScriptSound( "BoomerZombie.Voice" );
	PrecacheScriptSound( "BoomerZombie.Gurgle" );
	PrecacheScriptSound( "BoomerZombie.Rage" );
	PrecacheScriptSound( "BoomerZombie.Attack" );
	PrecacheScriptSound( "BoomerZombie.Detonate" );
//	PrecacheScriptSound( "BoomerZombie.Splatter" );
	PrecacheScriptSound( "BoomerZombie.Fall" );
//	PrecacheScriptSound( "BoomerZombie.Alert" );
	PrecacheScriptSound( "BoomerZombie.Warn" );
}


//-----------------------------------------------------------------------------------------------------
bool Boomer::IsAbleToBreak( const CBaseEntity *object ) const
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


//-----------------------------------------------------------------------------------------------------
// Returns true if the Director says we should back off and give the survivors a break
bool Boomer::ShouldBackOff( void ) const
{
	if ( TheDirector->SpecialsShouldRetreatToCover() )
		return true;

	if( TheDirector->IsFinale() )
		return false;

	// We need to back off in Easy/Normal difficulties if the Director is in Relax mode and nobody is trying to bypass the tank
	return TheDirector->IsTempoRelaxing() &&
		GetDifficulty() <= DIFFICULTY_NORMAL &&
		!TheDirector->IsAnySurvivorBypassingTank();
}

bool Boomer::CanBeShoved( CBaseEntity *pAttacker ) const
{
	// Can't shove a leaker that's already committed to explode.
	if( GetVariantType() == VARIANT_BOOMER_LEAKER && GetCustomAbility()->IsActive() )
		return false;

	return BaseClass::CanBeShoved( pAttacker );
}

int Boomer::OnTakeDamage( const CTakeDamageInfo &info )
{
	if( GetVariantType() == VARIANT_BOOMER_LEAKER )
	{
		if( info.GetAttacker() && info.GetAttacker() == this )
			return BaseClass::OnTakeDamage( info );
		else
			return 0;
	}

	return BaseClass::OnTakeDamage( info );
}
