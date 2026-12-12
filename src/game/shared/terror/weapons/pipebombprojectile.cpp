// PipeBombProjectile.h
// Implementation of the PipeBomb projectile for Terror
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#ifdef GAME_DLL
#include "namedpoints.h"
#endif

#include "pipebombprojectile.h"
#include "particle_parse.h"

#ifdef CLIENT_DLL
#include "c_cs_player.h"
#else
#include "effect_dispatch_data.h"
#include "te_effect_dispatch.h"
#include "soundent.h"
#include "cs_player.h"
#include "keyvalues.h"
#include "gamematerial.h"
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


#ifdef CLIENT_DLL

IMPLEMENT_CLIENTCLASS_DT( C_PipeBombProjectile, DT_PipeBombProjectile, CPipeBombProjectile )
END_RECV_TABLE()


//--------------------------------------------------------------------------------------------------------
void C_PipeBombProjectile::OnNewParticleEffect( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect )
{
	if ( FStrEq( pszParticleName, "weapon_pipebomb_fuse" ) )
	{
		m_fuseParticleEffect = pNewParticleEffect;
	}
	if ( FStrEq( pszParticleName, "weapon_pipebomb_blinking_light" ) )
	{
		m_blinkinglightParticleEffect = pNewParticleEffect;
	}
	
}


//--------------------------------------------------------------------------------------------------------
void C_PipeBombProjectile::OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect )
{
	if ( m_fuseParticleEffect == pParticleEffect )
	{
		m_fuseParticleEffect = NULL;
	}
	if ( m_blinkinglightParticleEffect == pParticleEffect )
	{
		m_blinkinglightParticleEffect = NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
bool C_PipeBombProjectile::Simulate( void )
{
	if ( !m_fuseParticleEffect.IsValid() )
	{
		if ( gpGlobals->curtime - m_flSpawnTime < 1.0f )
		{
			C_CSPlayer *pPlayer = ToCSPlayer( GetThrower() );
			if ( pPlayer )
			{
				if ( !pPlayer->m_PlayerAnimState->IsThrowingGrenade() && pPlayer->GetPlayerAnimState()->ShouldHideWeapon() )
				{
					DispatchParticleEffect( "weapon_pipebomb_fuse", PATTACH_POINT_FOLLOW, this, "fuse" );
					DispatchParticleEffect( "weapon_pipebomb_blinking_light", PATTACH_POINT_FOLLOW, this, "pipebomb_light" );
				}
			}
		}
	}
	else
	{
		m_fuseParticleEffect->SetSortOrigin( GetAbsOrigin() );
		m_fuseParticleEffect->SetNeedsBBoxUpdate( true );
	}

	BaseClass::Simulate();
	return true;
}


#else // GAME_DLL


//--------------------------------------------------------------------------------------------------------
#define GRENADE_MODEL "models/w_models/Weapons/w_eq_pipebomb.mdl"

ConVar PipeBombShakeAmplitude( "pipe_bomb_shake_amplitude", "50" );
ConVar PipeBombShakeRadius( "pipe_bomb_shake_radius", "750" );
ConVar PipeBombTimerDuration( "pipe_bomb_timer_duration", "6" );
ConVar PipeBombInitialBeepInterval( "pipe_bomb_initial_beep_interval", "0.5" );
ConVar PipeBombBeepIntervalDelta( "pipe_bomb_beep_interval_delta", "0.025" );
ConVar PipeBombBeepMinInterval( "pipe_bomb_beep_min_interval", "0.1" );

LINK_ENTITY_TO_CLASS( pipe_bomb_projectile, CPipeBombProjectile );
PRECACHE_WEAPON_REGISTER( pipe_bomb_projectile );

IMPLEMENT_SERVERCLASS_ST( CPipeBombProjectile, DT_PipeBombProjectile )
END_SEND_TABLE()


//--------------------------------------------------------------------------------------------------------
CPipeBombProjectile* CPipeBombProjectile::Create( 
	const Vector &input_position,
	const QAngle &input_angles,
	const Vector &input_velocity,
	const AngularImpulse &input_angVelocity,
	CBaseCombatCharacter *pOwner, 
	float timer )
{
	auto runOriginal = [&]( const Vector &position, const QAngle &angles, const Vector &velocity,
		const AngularImpulse &angVelocity ) -> CPipeBombProjectile*
	{
	CPipeBombProjectile *pGrenade = (CPipeBombProjectile*)CBaseEntity::Create( "pipe_bomb_projectile", position, angles, pOwner );
	UTIL_LogPrintf( "Pipe bomb projectile spawned at %f %f %f, velocity %f %f %f\n", position.x, position.y, position.z, velocity.x, velocity.y, velocity.z );

	// Set the timer for 1 second less than requested. We're going to issue a SOUND_DANGER
	// one second before detonation.

	pGrenade->SetDetonateTimerLength( PipeBombTimerDuration.GetFloat() );
	pGrenade->SetAbsVelocity( velocity );
	pGrenade->SetupInitialTransmittedGrenadeVelocity( velocity );
	pGrenade->SetThrower( pOwner ); 

	pGrenade->SetGravity( BaseClass::GetGrenadeGravity() );
	pGrenade->SetFriction( BaseClass::GetGrenadeFriction() );
	pGrenade->SetElasticity( BaseClass::GetGrenadeElasticity() );

	pGrenade->m_flDamage = 25;
	pGrenade->m_DmgRadius = 400.0f;
	if ( pOwner )
	{
		pGrenade->ChangeTeam( pOwner->GetTeamNumber() );
	}
	pGrenade->ApplyLocalAngularVelocityImpulse( angVelocity );	

	// make NPCs afraid of it while in the air
	pGrenade->SetThink( &CPipeBombProjectile::DangerSoundThink );
	pGrenade->SetNextThink( gpGlobals->curtime );

	pGrenade->SetContextThink( &CPipeBombProjectile::BeepThink, gpGlobals->curtime, "BEEP_CONTEXT" );

	return pGrenade;
	};
#ifdef GAME_DLL
	if ( Named::CPipeBombProjectile_Create.m_Listener )
	{
		Vector position = input_position;
		QAngle angles = input_angles;
		Vector velocity = input_velocity;
		AngularImpulse angVelocity = input_angVelocity;
		return Named::CPipeBombProjectile_Create.Invoke( [&]() { return runOriginal( position, angles, velocity,
			angVelocity ); },
			nullptr, position, angles, velocity, angVelocity, pOwner, timer );
	}
#endif
	return runOriginal( input_position, input_angles, input_velocity, input_angVelocity );
}


//--------------------------------------------------------------------------------------------------------
void CPipeBombProjectile::Spawn( void )
{
	SetModel( GRENADE_MODEL );

	m_beepInterval = PipeBombInitialBeepInterval.GetFloat();
	m_nextBeepTime = gpGlobals->curtime;

	BaseClass::Spawn();
}


//--------------------------------------------------------------------------------------------------------
void CPipeBombProjectile::Precache( void )
{
	PrecacheModel( GRENADE_MODEL );

	PrecacheScriptSound( "PipeBomb.Bounce" );
	PrecacheScriptSound( "PipeBomb.TimerBeep" );

	PrecacheParticleSystem( "weapon_pipebomb" );
	PrecacheParticleSystem( "weapon_pipebomb_dirt" );
	PrecacheParticleSystem( "weapon_pipebomb_water" );
	PrecacheParticleSystem( "weapon_pipebomb_water_splash" );
	PrecacheParticleSystem( "weapon_pipebomb_fuse" );
	PrecacheParticleSystem( "weapon_pipebomb_blinking_light" );

	BaseClass::Precache();
}


//--------------------------------------------------------------------------------------------------------
void CPipeBombProjectile::BeepThink( void )
{
	if ( !IsMarkedForDeletion() )
	{
		EmitSound( "PipeBomb.TimerBeep", m_nextBeepTime );	// emit at the exact time (important when beep interval is short)

		m_beepInterval -= PipeBombBeepIntervalDelta.GetFloat();
		if ( m_beepInterval < PipeBombBeepMinInterval.GetFloat() )
		{
			m_beepInterval = PipeBombBeepMinInterval.GetFloat();
		}

		m_nextBeepTime += m_beepInterval;
		SetContextThink( &CPipeBombProjectile::BeepThink, gpGlobals->curtime + m_beepInterval, "BEEP_CONTEXT" );
	}
}


//--------------------------------------------------------------------------------------------------------
void CPipeBombProjectile::BounceSound( void )
{
	EmitSound( "PipeBomb.Bounce" );
}


//--------------------------------------------------------------------------------------------------------
float CPipeBombProjectile::GetShakeAmplitude( void )
{
	return PipeBombShakeAmplitude.GetFloat();
}



//--------------------------------------------------------------------------------------------------------
float CPipeBombProjectile::GetShakeRadius( void )
{
	return PipeBombShakeRadius.GetFloat();
}


//--------------------------------------------------------------------------------------------------------
void CPipeBombProjectile::BounceTouch( CBaseEntity *pOther )
{
	const trace_t &hitTrace = GetTouchTrace();
	if ( hitTrace.m_pEnt && hitTrace.m_pEnt->MyCombatCharacterPointer() )
	{
		// don't break if we hit an actor - wait until we hit the environment
		return;
	}

	BaseClass::BounceTouch( pOther );
}


//--------------------------------------------------------------------------------------------------------
void CPipeBombProjectile::Detonate( void )
{
#ifdef GAME_DLL
	return Named::CPipeBombProjectile_Detonate.Invoke( [&]() -> void
	{
#endif
	Vector start = GetAbsOrigin();

	Vector end = start + Vector( 0, 0, -128.0f );
	trace_t trace;
	UTIL_TraceLine( start, end, MASK_SHOT_HULL, this, COLLISION_GROUP_NONE, &trace );

	if ( enginetrace->GetPointContents( trace.endpos, MASK_WATER ) & (CONTENTS_WATER|CONTENTS_SLIME) )
	{
		trace_t waterTrace;
		UTIL_TraceLine( trace.endpos, start + Vector( 0, 0, 512.0f ), (CONTENTS_WATER|CONTENTS_SLIME), this, COLLISION_GROUP_NONE, &waterTrace );

		if( waterTrace.allsolid != 1 )
		{
			if ( waterTrace.fractionleftsolid > 0.0f && waterTrace.fractionleftsolid < 1.0f )
			{
				DispatchParticleEffect( "weapon_pipebomb_water", waterTrace.startpos, vec3_angle );
				DispatchParticleEffect( "weapon_pipebomb_water_splash", waterTrace.startpos, vec3_angle );
			}
			else
			{
				DispatchParticleEffect( "weapon_pipebomb_water", waterTrace.endpos, vec3_angle );
				DispatchParticleEffect( "weapon_pipebomb_water_splash", waterTrace.endpos, vec3_angle );
			}
		}
		else
		{
			DispatchParticleEffect( "weapon_pipebomb_water", trace.endpos, vec3_angle );
		}
	}
	else if ( trace.fraction < 1.0f )
	{
		surfacedata_t *data = physprops->GetSurfaceData( trace.surface.surfaceProps );
		if ( data )
		{
			switch ( data->game.material )
			{
			case CHAR_TEX_DIRT:
			case CHAR_TEX_MUD:
			case CHAR_TEX_LEAVES:
				DispatchParticleEffect( "weapon_pipebomb_dirt", trace.endpos, vec3_angle );
				break;
			default:
				DispatchParticleEffect( "weapon_pipebomb", trace.endpos, vec3_angle );
			}
		}
		else
		{
			DispatchParticleEffect( "weapon_pipebomb", start, vec3_angle );
		}
	}
	else
	{
		DispatchParticleEffect( "weapon_pipebomb", start, vec3_angle );
	}

	CEffectData data;
	data.m_vOrigin = start;
	data.m_flRadius = PipeBombShakeRadius.GetFloat();

	// unfortunately the client scales all of the forces with some separate tuning.  So we need to scale the inputs here.
	data.m_flMagnitude = 100.0f;
	DispatchEffect( "ExplosionForce", data );

	BaseClass::Detonate();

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
#ifdef GAME_DLL
	}, this );
#endif
}


//--------------------------------------------------------------------------------------------------------
void CPipeBombProjectile::ResolveFlyCollisionCustom( trace_t &trace, Vector &vecVelocity )
{
	if ( trace.m_pEnt && trace.m_pEnt->MyCombatCharacterPointer() )
	{
		// pass through actors
		return;
	}
	else
	{
		BaseClass::ResolveFlyCollisionCustom( trace, vecVelocity );
	}
}

#endif // GAME_DLL
