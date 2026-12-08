// LawRocket.cpp
// Implementation of the Law Rocket missile
// Author: Michael Booth, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#include "weapon_csbase.h"
#include "gamerules.h"
#include "explode.h"
#include "vstdlib/random.h"
#include "ieffects.h"
#include "tier0/vprof.h"

#include "smoke_trail.h"

#include "terrorplayer.h"
#include "lawrocket.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


BEGIN_DATADESC( CLawRocket )

	DEFINE_ENTITYFUNC( RocketTouch ),
	
END_DATADESC()

LINK_ENTITY_TO_CLASS( law_rocket, CLawRocket );
PRECACHE_WEAPON_REGISTER( law_rocket );


ConVar LawRocketDamage( "law_rocket_damage", "1000", FCVAR_CHEAT );
ConVar LawRocketDamageRadius( "law_rocket_damage_radius", "400", FCVAR_CHEAT );
ConVar LawRocketSpeed( "law_rocket_speed", "1000", FCVAR_CHEAT );
ConVar LawRocketConcussionForce( "law_rocket_concussion_force", "3.5", FCVAR_CHEAT );



//--------------------------------------------------------------------------------------------------------
/**
 * Create a rocket
 */
CLawRocket *CLawRocket::Create( const Vector &origin, const QAngle &angles, CTerrorPlayer *owner )
{
	CLawRocket *rocket = (CLawRocket *)CBaseEntity::CreateNoSpawn( "law_rocket", origin, angles, owner );

	rocket->SetDamage( LawRocketDamage.GetFloat() );
	rocket->SetThrower( owner );
	rocket->ChangeTeam( owner->GetTeamNumber() );

	rocket->Spawn();

	return rocket;
}


//--------------------------------------------------------------------------------------------------------
void CLawRocket::Precache( void )
{
	BaseClass::Precache();
	
	PrecacheModel( "models/weapons/w_missile.mdl" );

	PrecacheScriptSound( "LawRocket.Launch" );
	PrecacheScriptSound( "LawRocket.Loop" );
	PrecacheScriptSound( "LawRocket.Explode" );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Put the rocket into the environment
 */
void CLawRocket::Spawn( void )
{
	Precache( );

	// motor
	SetSolid( SOLID_BBOX );
	SetMoveType( MOVETYPE_FLY, MOVECOLLIDE_FLY_CUSTOM );
	// TODO: SetEffects( EF_LIGHT );

	SetModel( "models/weapons/w_missile.mdl" );
	
	SetSize( Vector( 0, 0, 0), Vector( 0, 0, 0 ) );
	//UTIL_SetOrigin( this, GetAbsOrigin() );
	
	SetCollisionGroup( COLLISION_GROUP_PROJECTILE );

	SetTouch( &CLawRocket::RocketTouch );

	EmitSound( "LawRocket.Loop" );

	Vector forward;
	AngleVectors( BodyAngles(), &forward );
	
	SetAbsVelocity( LawRocketSpeed.GetFloat() * forward );

	SetGravity( 0.0f );

	SetMoveType( MOVETYPE_FLY, MOVECOLLIDE_DEFAULT );

	// start the rocket trail
	RocketTrail *trail = NULL;
	if ((trail = RocketTrail::CreateRocketTrail()) != NULL)
	{
		trail->m_Opacity = 0.75f; // 0.2f;
		trail->m_SpawnRate = 100; // 10; // 100;

		trail->m_ParticleLifetime = 3.0f;
		trail->m_StartSize = 12;
		trail->m_EndSize = 32; // 64;
		trail->m_SpawnRadius = 700;
		trail->m_StartColor.Init( 0.8f, 0.8f , 0.9f );
		trail->m_EndColor.Init( 0.0, 0.0, 0.0 );

		trail->m_MinSpeed = 0;
		trail->m_MaxSpeed = 16; //32;

		trail->SetLifetime( -1 );
		trail->FollowEntity( this, NULL );
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Called when the rocket has collided with something
 */
void CLawRocket::RocketTouch( CBaseEntity *other )
{
	StopSound( "LawRocket.Loop" );
	//ExplodeTouch( other );

	// screen shake
	const float shakeRadius = 3000.0f;
	UTIL_ScreenShake( GetAbsOrigin(), 25.0, 150.0, 1.0, shakeRadius, SHAKE_START, false );
	
	EmitSound( "LawRocket.Explode" );


	// back up in time a step so we're not in the ground
	const float deltaT = 0.033f;
	Vector pos = GetAbsOrigin() - deltaT * GetAbsVelocity();

	Vector forward = GetAbsOrigin() - pos;
	forward.NormalizeInPlace();

	// find the impact surface
	trace_t tr;
	UTIL_TraceLine( pos, 1000.0f * forward, MASK_PLAYERSOLID, this, COLLISION_GROUP_NONE, &tr );
	
	
	// Fireball sprite and sound!!
	{
		Vector fireballPos = GetAbsOrigin();
		CPVSFilter filter( fireballPos );
		te->Sprite( filter, 0, &fireballPos, g_sModelIndexFireball, 100, 150 );
	}

	{
		Vector fireballPos = GetAbsOrigin() + Vector( 
			random->RandomFloat( -512, 512 ), 
			random->RandomFloat( -512, 512 ),
			random->RandomFloat( -10, 10 ) );

		CPVSFilter filter( fireballPos );
		te->Sprite( filter, 0, &fireballPos, g_sModelIndexFireball, 100, 150 );
	}

	{
		Vector fireballPos = GetAbsOrigin() + Vector( 
			random->RandomFloat( -512, 512 ), 
			random->RandomFloat( -512, 512 ),
			random->RandomFloat( -10, 10 ) );

		CPVSFilter filter( fireballPos );
		te->Sprite( filter, 0, &fireballPos, g_sModelIndexFireball, 100, 150 );
	}

	// Decal!
	UTIL_DecalTrace( &tr, "Scorch" );



	// the concussion pushes objects away
	CBaseEntity *entity;
	float pushRadius = LawRocketDamageRadius.GetFloat();
	
	for ( CEntitySphereQuery sphere( pos, pushRadius ); (entity = sphere.GetCurrentEntity()) != NULL; sphere.NextEntity() )
	{
		Vector to = entity->WorldSpaceCenter() - pos;
		float range = to.NormalizeInPlace();

		if (range > pushRadius)
			continue;

		// can explosion "see" this entity
		UTIL_TraceLine( pos, entity->WorldSpaceCenter(), MASK_SOLID_BRUSHONLY, this, COLLISION_GROUP_NONE, &tr );

		if (tr.fraction == 1.0f)
		{
			// push entity
			float amount = range / pushRadius;
			//amount *= amount;
			amount = 1.0f - amount;

			// tip push vector up a bit
			to.z += 0.5f;
			to.NormalizeInPlace();

			Vector force = amount * to;

			CTakeDamageInfo damage( this, GetThrower(), force, pos, LawRocketDamage.GetFloat() * amount, DMG_BLAST );

			Vector dir = force;
			VectorNormalize( dir );
			CalculateExplosiveDamageForce( &damage, dir, pos, LawRocketConcussionForce.GetFloat()	/* explosion scale! */ );

			entity->TakeDamage( damage );
		}
	}
	
	UTIL_Remove( this );
}
