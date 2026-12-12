// MolotovProjectile.cpp
// Implementation of the actual flying Molotov for Terror
// Author: Michael Booth, October 2005
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#ifdef GAME_DLL
#include "namedpoints.h"
#endif

#include "weapons/molotovprojectile.h"

#ifdef CLIENT_DLL
#include "particle_parse.h"
#include "c_cs_player.h"
#else
#include "cs_player.h"
#include "smoke_trail.h"
#include "effects/inferno.h"
#include "terrorplayer.h"
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


#ifdef CLIENT_DLL


IMPLEMENT_CLIENTCLASS_DT( C_MolotovProjectile, DT_MolotovProjectile, CMolotovProjectile )
END_RECV_TABLE()


//--------------------------------------------------------------------------------------------------------
void C_MolotovProjectile::OnNewParticleEffect( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect )
{
	if ( FStrEq( pszParticleName, "weapon_molotov_thrown" ) )
	{
		m_molotovParticleEffect = pNewParticleEffect;
	}
}


//--------------------------------------------------------------------------------------------------------
void C_MolotovProjectile::OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect )
{
	if ( m_molotovParticleEffect == pParticleEffect )
	{
		m_molotovParticleEffect = NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
bool C_MolotovProjectile::Simulate( void )
{
	if ( !m_molotovParticleEffect.IsValid() )
	{
		DispatchParticleEffect( "weapon_molotov_thrown", PATTACH_POINT_FOLLOW, this, "Wick" );
	}
	else
	{
		m_molotovParticleEffect->SetSortOrigin( GetAbsOrigin() );
		m_molotovParticleEffect->SetNeedsBBoxUpdate( true );
	}

	BaseClass::Simulate();
	return true;
}


#else // GAME_DLL


//--------------------------------------------------------------------------------------------------------
#define MOLOTOV_MODEL "models/w_models/weapons/w_eq_molotov.mdl"


LINK_ENTITY_TO_CLASS( molotov_projectile, CMolotovProjectile );
PRECACHE_WEAPON_REGISTER( molotov_projectile );

IMPLEMENT_SERVERCLASS_ST( CMolotovProjectile, DT_MolotovProjectile )
END_SEND_TABLE()

//-------------------------------------------------------------------------------------------------------------
/**
 * Create a molotov projectile
 */
CMolotovProjectile *CMolotovProjectile::Create( const Vector &input_position, const QAngle &input_angles,
												const Vector &input_velocity, const AngularImpulse &input_angVelocity,
												CBaseCombatCharacter *owner )
{
	auto runOriginal = [&]( const Vector &position, const QAngle &angles, const Vector &velocity,
		const AngularImpulse &angVelocity ) -> CMolotovProjectile *
	{
	CMolotovProjectile *molotov = (CMolotovProjectile *)CBaseEntity::Create( "molotov_projectile", position, angles, owner );
	UTIL_LogPrintf( "Molotov projectile spawned at %f %f %f, velocity %f %f %f\n", position.x, position.y, position.z, velocity.x, velocity.y, velocity.z );

	molotov->SetDetonateTimerLength( 1.5 );
	molotov->SetAbsVelocity( velocity );
	molotov->SetupInitialTransmittedGrenadeVelocity( velocity );
	molotov->SetThrower( owner ); 

	molotov->SetGravity( BaseClass::GetGrenadeGravity() );
	molotov->SetFriction( BaseClass::GetGrenadeFriction() );
	molotov->SetElasticity( BaseClass::GetGrenadeElasticity() );

	molotov->SetTouch( &CMolotovProjectile::BounceTouch );
	molotov->SetThink( &CMolotovProjectile::DetonateThink );
	molotov->SetNextThink( gpGlobals->curtime + 2.0f );

	molotov->m_flDamage = 200;
	molotov->m_DmgRadius = 300.0f;
	molotov->ChangeTeam( owner ? owner->GetTeamNumber() : TEAM_SURVIVOR );
	molotov->ApplyLocalAngularVelocityImpulse( angVelocity );	

	molotov->EmitSound( "Molotov.Throw" );
	molotov->EmitSound( "Molotov.Loop" );

	IGameEvent *event = gameeventmanager->CreateEvent( "molotov_thrown" );
	if ( event && ToTerrorPlayer( owner ) )
	{
		event->SetInt( "userid", ToTerrorPlayer( owner )->GetUserID() );
		gameeventmanager->FireEvent( event );
	}

	return molotov;
	};
#ifdef GAME_DLL
	if ( Named::CMolotovProjectile_Create.m_Listener )
	{
		Vector position = input_position;
		QAngle angles = input_angles;
		Vector velocity = input_velocity;
		AngularImpulse angVelocity = input_angVelocity;
		return Named::CMolotovProjectile_Create.Invoke( [&]() { return runOriginal( position, angles, velocity,
			angVelocity ); },
			nullptr, position, angles, velocity, angVelocity, owner );
	}
#endif
	return runOriginal( input_position, input_angles, input_velocity, input_angVelocity );
}


//-------------------------------------------------------------------------------------------------------------
void CMolotovProjectile::Spawn( void )
{
	m_stillTimer.Invalidate();
	SetModel( MOLOTOV_MODEL );
	BaseClass::Spawn();
}


//-------------------------------------------------------------------------------------------------------------
void CMolotovProjectile::Precache( void )
{
	PrecacheModel( MOLOTOV_MODEL );

	PrecacheScriptSound( "Molotov.Throw" );
	PrecacheScriptSound( "Molotov.Loop" );
	PrecacheParticleSystem( "weapon_molotov_thrown" );
	PrecacheParticleSystem( "weapon_molotov_held" );

	BaseClass::Precache();
}


//-------------------------------------------------------------------------------------------------------------
void CMolotovProjectile::BounceTouch( CBaseEntity *other )
{
	if ( other->IsSolidFlagSet( FSOLID_TRIGGER | FSOLID_VOLUME_CONTENTS ) )
		return;

	// don't hit the guy that launched this grenade
	if ( other == GetThrower() )
		return;

	if( FClassnameIs( other, "func_breakable" ) )
	{
		return;
	}

	if( FClassnameIs( other, "func_breakable_surf" ) )
	{
		return;
	}

	// Deal car alarms direct damage to set them off - flames won't do so
	if ( FClassnameIs( other, "prop_car_alarm" ) || FClassnameIs( other, "prop_car_glass" ) )
	{
		CTakeDamageInfo info( this, GetThrower(), 10, DMG_GENERIC );
		other->OnTakeDamage( info );
	}

	const trace_t &hitTrace = GetTouchTrace();
	if ( hitTrace.m_pEnt && hitTrace.m_pEnt->MyCombatCharacterPointer() )
	{
		// don't break if we hit an actor - wait until we hit the environment
		return;
	}
	else
	{
		if ( hitTrace.plane.normal.z <= 0.0f )
		{
			// we hit the bottom of something.  Drop down?
			Vector vel( GetAbsVelocity() );
			vel *= 0.5f;
			vel.z = -10.0f;
			SetAbsVelocity( vel );
		}
		else
		{
			Detonate();
		}
	}
}


//-------------------------------------------------------------------------------------------------------------
void CMolotovProjectile::BounceSound( void )
{
	EmitSound( "GlassBottle.ImpactHard" );
}


//-------------------------------------------------------------------------------------------------------------
void CMolotovProjectile::DetonateThink( void )
{
	if ( GetAbsVelocity().IsLengthGreaterThan( 5.0f ) )
	{
		m_stillTimer.Invalidate();
	}
	else if ( !m_stillTimer.HasStarted() )
	{
		m_stillTimer.Start();
	}

	const float StillDetonateTime = 0.5f;
	if ( m_stillTimer.HasStarted() && m_stillTimer.GetElapsedTime() > StillDetonateTime )
	{
		Detonate();
	}
	else
	{
		SetNextThink( gpGlobals->curtime + 0.1f );
	}
}


//-------------------------------------------------------------------------------------------------------------
void CMolotovProjectile::Detonate( void )
{
#ifdef GAME_DLL
	return Named::CMolotovProjectile_Detonate.Invoke( [&]() -> void
	{
#endif
	//BaseClass::Detonate();

	const trace_t &hitTrace = GetTouchTrace();
	if ( hitTrace.surface.flags & SURF_SKY )
		return;

	// tell the bots an HE grenade has exploded
	CCSPlayer *player = ToCSPlayer(GetThrower());
	if ( player )
	{
		IGameEvent * event = gameeventmanager->CreateEvent( "hegrenade_detonate" );
		if ( event )
		{
			event->SetInt( "userid", player->GetUserID() );
			event->SetFloat( "x", GetAbsOrigin().x );
			event->SetFloat( "y", GetAbsOrigin().y );
			event->SetFloat( "z", GetAbsOrigin().z );
			gameeventmanager->FireEvent( event );
		}
	}

	Vector burnPos, splashNormal;
	
	if ( !hitTrace.DidHitWorld() )
	{
		// hit an object or player - find the world normal they are standing on and use it
		// find the ground and surface normal
		trace_t tr;
		UTIL_TraceLine( GetAbsOrigin() + Vector( 0, 0, 10 ), GetAbsOrigin() + Vector( 0, 0, -999999.9f ), MASK_SOLID, this, COLLISION_GROUP_NONE, &tr );

		if ( tr.surface.flags & SURF_SKY )
		{
			return;
		}
		
		burnPos = tr.endpos;
		splashNormal = tr.plane.normal;
	}
	else
	{
		// hit the world
		burnPos = hitTrace.endpos;
		splashNormal = hitTrace.plane.normal;
	}
	
	CInferno *inferno = (CInferno *)CBaseEntity::Create( "inferno", burnPos, QAngle( 0, 0, 0 ), GetThrower() );
	Vector vBurnDir = m_vInitialVelocity;
	vBurnDir.NormalizeInPlace();
	vBurnDir *= GetAbsVelocity().Length();
	inferno->StartBurning( burnPos, splashNormal, vBurnDir );
	
	StopSound( "Molotov.Loop" );
	
	UTIL_Remove( this );
#ifdef GAME_DLL
	}, this );
#endif
}

#endif // GAME_DLL
