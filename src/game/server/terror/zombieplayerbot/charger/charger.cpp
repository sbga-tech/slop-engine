//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: The "Charging" special infected that knocks survivors down.
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "nav_mesh.h"
#include "team.h"

#include "checkpoint.h"
#include "nextbot.h"
#include "charger.h"
#include "chargerbehavior/chargerbehavior.h"
#include "terror/terrorfunctorutils.h"
#include "particle_parse.h"
#include "in_buttons.h"
#include "abilities/baseability.h"
#include "terror/weapons/terrorweapon.h"
#include "collisionutils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ZombieClassType g_ZombieClass;

// We have this special brush that charger AI won't charge through. It's really a func brush
// but we need a unique classname for it.
LINK_ENTITY_TO_CLASS( func_block_charge, CFuncBrush );

LINK_ENTITY_TO_CLASS( charger, Charger );
PRECACHE_REGISTER( charger );

BEGIN_DATADESC( Charger )
END_DATADESC()

IMPLEMENT_SERVERCLASS_ST( Charger, DT_Charger )
END_SEND_TABLE()

ConVar z_charger_pound_dmg("z_charger_pound_dmg", "15", FCVAR_CHEAT );

//-----------------------------------------------------------------------------------------------------
Charger::Charger( void )
{
	m_intention = new ChargerIntention( this );
	m_locomotor = new ChargerLocomotion( this );
	m_body = new PlayerBody( this );
	m_vision = new ZombieBotVision( this );
}


//-----------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------
Charger::~Charger()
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
// Allocate a Charger class and bind it to the edict
//-----------------------------------------------------------------------------------------------------
CBasePlayer *Charger::AllocatePlayerEntity( edict_t *edict, const char *playerName )
{
	CBasePlayer::s_PlayerEdict = edict;
	return static_cast< CBasePlayer * >( CreateEntityByName( "charger" ) );
}


//-----------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------
int Charger::OnTakeDamage( const CTakeDamageInfo &info )
{
	CTakeDamageInfo changedInfo = info;

	if( IsCustomAbilityActive() )
	{
		changedInfo.ScaleDamage( 0.333f );
	}
	return BaseClass::OnTakeDamage( changedInfo );
}

ConVar z_charger_allow_shove( "z_charger_allow_shove", "0", FCVAR_CHEAT, "0 = Cannot be shoved, 1 = Can be shoved" );

//-----------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------
bool Charger::CanBeShoved( CBaseEntity *pAttacker ) const
{
	if( !GetCustomAbility() )
		return true;

	return( z_charger_allow_shove.GetBool() );

	// No shoving a charger who is charging.
	return( !GetCustomAbility()->IsActive() );
}

//-----------------------------------------------------------------------------------------------------
// Make sure this charge wouldn't pass through any func_block_charge brushes.
//-----------------------------------------------------------------------------------------------------
bool Charger::IsChargeBlocked( const Vector &vecSrc, const Vector &vecDest )
{
	Ray_t ray;
	ray.Init( vecSrc, vecDest );

	Vector vecMins, vecMaxs;

	for( int i = 0 ; i < m_ListChargeBlockers.Count() ; i++ )
	{
		CBaseEntity *pBlocker = m_ListChargeBlockers[ i ].Get();

		if( pBlocker != NULL )
		{
			pBlocker->CollisionProp()->WorldSpaceAABB( &vecMins, &vecMaxs );
			if( IsRayIntersectingOBB( ray, vec3_origin, QAngle(0,0,0), vecMins, vecMaxs ) )
			{
				//NDebugOverlay::Box( vec3_origin, vecMins, vecMaxs, 255, 0, 0, 128, 5.0f );
				return true;
			}
		}
	}

	return false;
}

//-----------------------------------------------------------------------------------------------------
void Charger::Spawn( void )
{
	g_ZombieClass = ZOMBIE_CHARGER;
	GetBodyInterface()->SetArousal( IBody::INTENSE );

	if( RandomInt( 1, 100 ) < 50 )
	{
		TryToAmbush( true );
	}

	// Go and collect all charge blocker brushes.
	CBaseEntity *pSeek = gEntList.FindEntityByClassname( NULL, "func_block_charge" );
	while( pSeek != NULL )
	{
		m_ListChargeBlockers.AddToTail( pSeek );
		pSeek = gEntList.FindEntityByClassname( pSeek, "func_block_charge" );
	}

	BaseClass::Spawn();
}


//-----------------------------------------------------------------------------------------------------
void Charger::Precache( void )
{
	VPROF_BUDGET( "Charger::Precache", "ZOMBIE" );

	// extend
	BaseClass::Precache();

	// If our classname is "player", we've already started spawning in once.
	if ( FClassnameIs( this, "player" ) )
	{
		return;
	}

	PrecacheParticleSystem("charger_wall_impact");

	// Sounds
	PrecacheScriptSound( "Zombie.Punch" );// For charges that fail
	PrecacheScriptSound( "ChargerZombie.Stagger" );
	PrecacheScriptSound( "ChargerZombie.HitPerson" );
	PrecacheScriptSound( "ChargerZombie.Alert" );
	PrecacheScriptSound( "ChargerZombie.Warn" );
	PrecacheScriptSound( "ChargerZombie.Voice" );
	PrecacheScriptSound( "ChargerZombie.Pain" );
	PrecacheScriptSound( "ChargerZombie.Death" );
	PrecacheScriptSound( "ChargerZombie.Recognize" );
	PrecacheScriptSound( "ChargerZombie.Charge" );
	PrecacheScriptSound( "ChargerZombie.ChargeEnd" );
	PrecacheScriptSound( "ChargerZombie.Melee");
	PrecacheScriptSound("ChargerZombie.Pummel");
	PrecacheScriptSound("ChargerZombie.VocalizePummel");

	PrecacheScriptSound( "ChargerZombie.ImpactHard" );// Hit something hard like a car 
}
//--------------------------------------------------------------------------------------------------------
const char *Charger::GetFootstepSound( const char *baseSound, bool rightFoot, float speed, bool jumping ) const
{
	static char s_footstepSound[64];
	V_snprintf( s_footstepSound, sizeof( s_footstepSound ), "Charger.Default.%s", ( rightFoot ? "RunRight" : "RunLeft" ) );

	return s_footstepSound;	

}
