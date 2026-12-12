/**
 * Inferno.cpp
 * An Inferno
 * Author: Michael S. Booth, February 2005
 * Copyright (c) 2005 Turtle Rock Studios, Inc. - All Rights Reserved
 */

#include "cbase.h"
#include "namedpoints.h"
#include "zoneswitches.h"
#include "inferno.h"
#include "engine/ienginesound.h"
#include "soundemittersystem/isoundemittersystembase.h"
#include <coordsize.h>
#include "tier0/vprof.h"
#include "terrorshared.h"
#include "zombiebot/infected/infected.h"
#include "particle_parse.h"
#include "entityutil.h"
#include "terrorplayer.h"
#include "terrorgamerules.h"
#include "weapons/gascan.h"
#include "func_elevator.h"
#include "collisionutils.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

ConVar z_spit_spread_delay("z_spit_spread_delay", "0.2", FCVAR_CHEAT );

IMPLEMENT_SERVERCLASS_ST( CInferno, DT_Inferno )
	SendPropArray3( SENDINFO_ARRAY3(m_fireXDelta), SendPropInt( SENDINFO_ARRAY(m_fireXDelta), COORD_INTEGER_BITS+1, 0 ) ),
	SendPropArray3( SENDINFO_ARRAY3(m_fireYDelta), SendPropInt( SENDINFO_ARRAY(m_fireYDelta), COORD_INTEGER_BITS+1, 0 ) ),
	SendPropArray3( SENDINFO_ARRAY3(m_fireZDelta), SendPropInt( SENDINFO_ARRAY(m_fireZDelta), COORD_INTEGER_BITS+1, 0 ) ),
	//SendPropArray3( SENDINFO_ARRAY3(m_BurnNormal), SendPropVector( SENDINFO_NOCHECK( m_BurnNormal ), 0, SPROP_NORMAL ) ),
	SendPropInt( SENDINFO(m_fireCount), 7, SPROP_UNSIGNED ),
END_SEND_TABLE()


BEGIN_DATADESC( CInferno )
	DEFINE_THINKFUNC( InfernoThink ),
END_DATADESC()


LINK_ENTITY_TO_CLASS( inferno, CInferno );
PRECACHE_REGISTER( inferno );

IMPLEMENT_SERVERCLASS_ST( CInsectSwarm, DT_InsectSwarm )
END_SEND_TABLE()

LINK_ENTITY_TO_CLASS( insect_swarm, CInsectSwarm );
PRECACHE_REGISTER( insect_swarm );

IMPLEMENT_SERVERCLASS_ST( CFireCrackerBlast, DT_FireCrackerBlast )
END_SEND_TABLE()

LINK_ENTITY_TO_CLASS( fire_cracker_blast, CFireCrackerBlast );
PRECACHE_REGISTER( fire_cracker_blast );

ConVar InfernoPerFlameSpawnDuration( "inferno_per_flame_spawn_duration", "5", FCVAR_CHEAT, "Duration each new flame will attempt to spawn new flames" );
ConVar InfernoInitialSpawnInterval( "inferno_initial_spawn_interval", "0.05", FCVAR_CHEAT, "Time between spawning flames for first fire" );
ConVar InfernoChildSpawnIntervalMultiplier( "inferno_child_spawn_interval_multiplier", "1", FCVAR_CHEAT, "Amount spawn interval increases for each child" );
ConVar InfernoMaxChildSpawnInterval( "inferno_max_child_spawn_interval", "1", FCVAR_CHEAT, "Largest time interval for child flame spawning" );
ConVar InfernoSpawnAngle( "inferno_spawn_angle", "45", FCVAR_CHEAT, "Angular change from parent" );
ConVar InfernoAcidSpawnAngle( "inferno_acid_spawn_angle", "120", FCVAR_CHEAT, "Angular change from parent" );
ConVar InfernoMaxFlames( "inferno_max_flames", "32", FCVAR_CHEAT, "Maximum number of flames that can be created" );
ConVar InfernoFlameSpacing( "inferno_flame_spacing", "50", FCVAR_CHEAT, "Minimum distance between separate flame spawns" );
ConVar InfernoFlameLifetime( "inferno_flame_lifetime", "15", FCVAR_CHEAT, "Average lifetime of each flame in seconds" );
ConVar InfernoFriendlyFireDuration( "inferno_friendly_fire_duration", "6", FCVAR_CHEAT, "For this long, FF is credited back to the thrower." );
ConVar InfernoDebug( "inferno_debug", "0", FCVAR_CHEAT );
ConVar InfernoDamage( "inferno_damage", "40", FCVAR_CHEAT, "Damage per second" );
ConVar InfernoMaxRange( "inferno_max_range", "500", FCVAR_CHEAT, "Maximum distance flames can spread from their initial ignition point" );
ConVar InfernoVelocityFactor( "inferno_velocity_factor", "0.003", FCVAR_CHEAT );
ConVar InfernoVelocityDecayFactor( "inferno_velocity_decay_factor", "0.2", FCVAR_CHEAT );
ConVar InfernoVelocityNormalFactor( "inferno_velocity_normal_factor", "0", FCVAR_CHEAT );
ConVar InfernoSurfaceOffset( "inferno_surface_offset", "20", FCVAR_CHEAT );
ConVar InfernoChildSpawnMaxDepth( "inferno_child_spawn_max_depth", "4", FCVAR_CHEAT );
ConVar inferno_scorch_decals( "inferno_scorch_decals", "0", FCVAR_CHEAT );
ConVar inferno_max_trace_per_tick("inferno_max_trace_per_tick", "16");
ConVar inferno_forward_reduction_factor( "inferno_forward_reduction_factor", "0.9", FCVAR_CHEAT );


#define INFERNO_MASK ((MASK_SOLID_BRUSHONLY) & (~CONTENTS_GRATE))


//------------------------------------------------------------------------------------------
CInferno::CInferno()
{
	// Set max flames to default in case the user doesn't ask for
	// more or less max flames for this inferno.
	SetMaxFlames( InfernoMaxFlames.GetInt() );
	m_iCustomDamageType = TERROR_DMG_CUSTOM_NONE;
}

//------------------------------------------------------------------------------------------
class StopSpitMusic
{
public:
	bool operator() ( CTerrorPlayer *pPlayer ) 
	{
		pPlayer->GetMusic()->OnSpitterSpitEnded();
		return true;
	}
};

//------------------------------------------------------------------------------------------
CInferno::~CInferno()
{
	for ( int i = 0; i < m_fireCount; i++ )

	{
		delete m_fire[i];
		m_fire[i] = NULL;
	}

	
	switch( GetInfernoType() )
	{
	case INFERNO_TYPE_FIRE:
		EmitSound( "Inferno.FadeOut" );
		StopSound( "Inferno.Loop" );
		break;
	case INFERNO_TYPE_FIREWORKS:
		EmitSound( "FireworksCrate.Stop" );
		StopSound( "FireworksCrate.Start" );
		break;
	case INFERNO_TYPE_ACID:
		StopSpitMusic stopMusic;
		ForEachSurvivor( stopMusic );
		EmitSound( "SpitterZombie.Acid.fadeout" );
		StopSound( "SpitterZombie.Acid" );
		break;
	}		
}


//------------------------------------------------------------------------------------------
void CInferno::Precache( void )
{
	// extend
	BaseClass::Precache();

	PrecacheScriptSound( "Inferno.Start" );
	PrecacheScriptSound( "Inferno.StartSweeten" );
	PrecacheScriptSound( "Inferno.Loop" );
	PrecacheScriptSound( "Inferno.Fire.Ignite" );
	PrecacheScriptSound( "Inferno.FadeOut" );

	PrecacheScriptSound( "SpitterZombie.Acid" );
	PrecacheScriptSound( "SpitterZombie.Acid.fadeout" );

	PrecacheScriptSound( "FireworksCrate.Start" );
	PrecacheScriptSound( "FireworksCrate.Stop" );

	if( GetParticleEffectName() != NULL )
	{
		PrecacheParticleSystem( GetParticleEffectName() );
	}

	if( GetImpactParticleEffectName() != NULL )
	{
		PrecacheParticleSystem( GetImpactParticleEffectName() );
	}
}

//------------------------------------------------------------------------------------------
void CInferno::Spawn( void )
{
	m_fireCount = 0;
	m_maxFireHalfWidth = 30.0f;
	m_maxFireHeight = 80.0f;

	const float damageRampUpTime = 2.0f;
	m_damageRampTimer.Start( damageRampUpTime );

	SetThink( &CInferno::InfernoThink );
	SetNextThink( gpGlobals->curtime );

	m_NextSpreadTimer.Start( GetFlameSpreadDelay() );

	SetInfernoType( INFERNO_TYPE_FIRE );
}

//------------------------------------------------------------------------------------------
float CInferno::GetDamagePerSecond()
{
	return InfernoDamage.GetFloat();
}

//------------------------------------------------------------------------------------------
float CInferno::GetFlameLifetime() const
{
	return InfernoFlameLifetime.GetFloat();
}


//------------------------------------------------------------------------------------------
/**
 * Start the Inferno burning
 */
void CInferno::StartBurning( const Vector &pos, const Vector &normal, const Vector &velocity, int initialDepth )
{
	if( GetInfernoType() == INFERNO_TYPE_ACID && GetParent() != NULL )
	{
		// If this spit is attached to a moving platform, make fewer puddles than
		// normal so that the survivors still have some options for getting out of
		// the danger.
		SetMaxFlames( 2 );
	}

	m_startPos.x = pos.x + InfernoSurfaceOffset.GetFloat() * normal.x;
	m_startPos.y = pos.y + InfernoSurfaceOffset.GetFloat() * normal.y;
	m_startPos.z = pos.z;

	// reflect velocity off of surface
	float splash = DotProduct( velocity, normal );
	Vector remainder = velocity - normal * splash;

	m_splashVelocity = remainder - InfernoVelocityNormalFactor.GetFloat() * normal * splash;

	QAngle splashangle;
	VectorAngles( velocity, splashangle );

	if( GetImpactParticleEffectName() != NULL )
	{
		DispatchParticleEffect( GetImpactParticleEffectName(), pos, splashangle );
	}

	if( InfernoDebug.GetBool() )
	{
		NDebugOverlay::Sphere( pos, 0.5f * m_maxFireHalfWidth, 0, 255, 0, true, 10.0f);
		NDebugOverlay::Sphere( m_startPos, 0.5f * m_maxFireHalfWidth, 255, 255, 0, true, 10.0f);
	}
	
	// create the initial bonfire that begins to spread
	if (CreateFire( m_startPos, normal, NULL, initialDepth ))
	{
		switch( GetInfernoType() )
		{
		case INFERNO_TYPE_FIRE:
			EmitSound( "Inferno.Start" );
			EmitSound( "Inferno.StartSweeten" );
			EmitSound( "Inferno.Loop" );
			break;
		case INFERNO_TYPE_FIREWORKS:
			EmitSound( "FireworksCrate.Start" );
			break;
		case INFERNO_TYPE_ACID:
			EmitSound( "SpitterZombie.Acid" );
			break;
		}

		m_startPos = m_fire[0]->m_pos;
		SetAbsOrigin( m_startPos );
	}

	m_activeTimer.Start();
}


//------------------------------------------------------------------------------------------
/**
 * Spread the flames
 */
__declspec( noinline )
void CInferno::Spread( const Vector &input_spreadVelocity )
{
	auto runOriginal = [&]( const Vector &spreadVelocity ) -> void
	{
	if( m_NextSpreadTimer.HasStarted() && !m_NextSpreadTimer.IsElapsed() )
	{
		return;
	}

	m_NextSpreadTimer.Start( GetFlameSpreadDelay() );

	for ( int i = 0; i < m_fireCount; i++ )
	{
		FireInfo *fire = m_fire[i];
		// attempt to spawn child-flames
		if ( !fire->m_spawnLifetime.IsElapsed() && fire->m_spawnTimer.IsElapsed() )
		{
			fire->m_spawnTimer.Reset();
			fire->m_spawnCount++;
		}
	}

	int traceCount = inferno_max_trace_per_tick.GetInt();
	int nextFireOffset = m_fireSpawnOffset + 1;
	for ( int i = 0; i < m_fireCount && traceCount > 0; i++ )
	{
		int fireIndex = (i + m_fireSpawnOffset) % m_fireCount;
		FireInfo *fire = m_fire[fireIndex];
		nextFireOffset = fireIndex;
		if ( !fire->m_spawnCount )
			continue;

		int depth = fire->m_treeDepth + 1;
		if ( depth >= InfernoChildSpawnMaxDepth.GetInt() )
			continue;

		fire->m_spawnCount--;

		trace_t tr;
		const int maxRetry = 4;
		for( int t=0; t<maxRetry; ++t )
		{
			Vector out;

			if (fire->m_parent == NULL)
			{
				// initial fire spreads outward in a circle
				float angle = random->RandomFloat( -3.14159f, 3.14159f );
				out = Vector( cos(angle), sin(angle), 0.0f );				
			}
			else
			{
				// child flames tend to spread away from their parent
				Vector to = fire->m_pos - fire->m_parent->m_pos;
				to.NormalizeInPlace();

				QAngle angles;
				VectorAngles( to, angles );

				if ( GetInfernoType() == INFERNO_TYPE_ACID )
				{
					angles.y += random->RandomFloat( -InfernoAcidSpawnAngle.GetFloat(), InfernoAcidSpawnAngle.GetFloat() );
				}
				else
				{
					angles.y += random->RandomFloat( -InfernoSpawnAngle.GetFloat(), InfernoSpawnAngle.GetFloat() );
				}
				AngleVectors( angles, &out );
			}

			// If we're going into a wall, don't keep trying to spread into a wall the entire lifetime - back off to
			// a circular spread at the end.
			float velocityDecay = pow( InfernoVelocityDecayFactor.GetFloat(), float(fire->m_treeDepth) );
			Vector timeAdjustedSpreadVelocity = spreadVelocity * fire->m_lifetime.GetRemainingRatio() * velocityDecay;
			out += InfernoVelocityFactor.GetFloat() * timeAdjustedSpreadVelocity;

			// put fire on plane of ground
			Vector side = CrossProduct( fire->m_normal, out );
			out = CrossProduct( side, fire->m_normal );

			float range = random->RandomFloat( 50.0f, 75.0f );

			Vector pos = fire->m_pos + range * out;

			// limit maximum range of spread
			Vector fireDir = pos - m_startPos;
			if ( fireDir.IsLengthGreaterThan( InfernoMaxRange.GetFloat() ) )
			{
				VectorNormalize(fireDir);
				fireDir *= InfernoMaxRange.GetFloat();
				pos = m_startPos + fireDir;
			}

			// dont let flames fall too far
			const float maxDrop = 200.0f;
			Vector endPos = pos;
			endPos.z = fire->m_pos.z - maxDrop;

			// put fire on the ground
			const int spreadMask = INFERNO_MASK | CONTENTS_MONSTER | CONTENTS_WATER | CONTENTS_SLIME;
			UTIL_TraceLine( pos + Vector( 0, 0, 50.0f ), endPos, g_Zone.GroundSpitMask ? spreadMask : INFERNO_MASK,
							g_Zone.GroundPassSelf ? this : NULL, COLLISION_GROUP_NONE, &tr );
			traceCount--;
			if (!tr.DidHit())
			{
				if ( InfernoDebug.GetBool() )
				{
					NDebugOverlay::Line( fire->m_pos, pos, 255, 255, 0, true, 1.0f );
					NDebugOverlay::Cross3D( pos, 5, 255, 0, 0, true, 1.0f );
				}
				m_splashVelocity *= inferno_forward_reduction_factor.GetFloat();
				continue;
			}
			pos.z = tr.endpos.z;
			Vector normal = tr.plane.normal;

			// make sure we dont go through walls
			const Vector fireHeight( 0, 0, 30.0f );
			UTIL_TraceLine( fire->m_pos + fireHeight, pos + fireHeight, g_Zone.PathSpitMask ? spreadMask : INFERNO_MASK,
							g_Zone.PathPassSelf ? this : NULL, COLLISION_GROUP_NONE, &tr );
			traceCount--;
			if (tr.fraction < 1.0f)
			{
				if ( InfernoDebug.GetBool() )
				{
					NDebugOverlay::Line( fire->m_pos + fireHeight, pos + fireHeight, 255, 0, 0, true, 1.0f );
				}
				m_splashVelocity *= inferno_forward_reduction_factor.GetFloat();
				continue;
			}

			if ( CreateFire( pos, normal, fire, depth ) )
				break;
		}
	}
	m_fireSpawnOffset = nextFireOffset + 1;
	};
	if ( Named::CInferno_Spread.m_Listener )
	{
		Vector spreadVelocity = input_spreadVelocity;
		return Named::CInferno_Spread.Invoke( [&]() { return runOriginal( spreadVelocity ); },
			this, spreadVelocity );
	}
	return runOriginal( input_spreadVelocity );
}


//------------------------------------------------------------------------------------------
/**
 * Create an actual fire entity at the given position
 */
bool CInferno::CreateFire( const Vector &pos, const Vector &normal, FireInfo *parent, int depth )
{
	if (m_fireCount >= MIN( ( int ) MAX_INFERNO_FIRES, m_nMaxFlames ))
	{
		return false;
	}

	if (IsTouching( pos, pos, NULL ))
	{
		// we already created a fire here
		return false;
	}

	if (InfernoDebug.GetBool())
	{
		if (parent)
		{
			NDebugOverlay::Line( parent->m_pos, pos, 0, 255, 255, true, 10.0f );
		}
	}


	Vector firePos( pos );
	bool overWater = false;

	trace_t tr;
	int contents = enginetrace->GetPointContents( pos, MASK_WATER );
	if ( contents & ( CONTENTS_WATER | CONTENTS_SLIME ) )
	{
		Vector fireHeight( 0, 0, 30.0f );

		if( ClassMatches("insect_swarm") )
		{
			fireHeight *= 2.0f;
		}

		int mask = MASK_SOLID_BRUSHONLY | CONTENTS_SLIME | CONTENTS_WATER;
		UTIL_TraceLine( pos + fireHeight, pos, mask, NULL, COLLISION_GROUP_NONE, &tr );
		if ( tr.allsolid )
		{
			return false;
		}
		else
		{
			firePos = tr.endpos;
			overWater = true;
		}
	}

	FireInfo *fire = new FireInfo;

	fire->m_pos = firePos;
	fire->m_center = firePos + Vector( 0, 0, 0.5f * m_maxFireHeight );
	fire->m_normal = normal;
	fire->m_parent = parent;
	fire->m_treeDepth = depth;
	fire->m_spawnCount = 0;
	fire->m_flWaterHeight = firePos.z - pos.z;

	// stop spit from growing if it's in a safe room
	if ( depth > 0 && GetInfernoType() == INFERNO_TYPE_ACID && !CTerrorGameRules::IsSurvivalMode() && !CTerrorGameRules::IsScavengeMode() )
	{
		TerrorNavArea *pArea = static_cast<TerrorNavArea *>( TheNavMesh->GetNearestNavArea( firePos ) );
		if ( pArea && pArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
		{
			fire->m_treeDepth = InfernoChildSpawnMaxDepth.GetInt();
		}
	}

	// all control points on the client die down at the same time, so the server needs to match this
	if ( m_activeTimer.HasStarted() )
	{
		fire->m_lifetime.Start( GetFlameLifetime() - m_activeTimer.GetElapsedTime() );
	}
	else
	{
		fire->m_lifetime.Start( GetFlameLifetime() );
	}

	if (parent)
	{
		fire->m_spawnLifetime.Start( parent->m_spawnLifetime.GetCountdownDuration() );

		float duration = InfernoChildSpawnIntervalMultiplier.GetFloat() * parent->m_spawnTimer.GetCountdownDuration();
		if (duration > InfernoMaxChildSpawnInterval.GetFloat())
			duration = InfernoMaxChildSpawnInterval.GetFloat();

		fire->m_spawnTimer.Start( duration );
	}
	else
	{
		fire->m_spawnLifetime.Start( InfernoPerFlameSpawnDuration.GetFloat() );
		fire->m_spawnTimer.Start( InfernoInitialSpawnInterval.GetFloat() );
	}

	// keep a simple array of all active fires
	m_fire[ m_fireCount ] = fire;

	// propogate across the network

	// Compute this fire's position relative to the Inferno entity.
	Vector vecDelta = fire->m_pos - GetAbsOrigin(); 

	m_fireXDelta.Set( m_fireCount, (int)vecDelta.x );
	m_fireYDelta.Set( m_fireCount, (int)vecDelta.y );
	m_fireZDelta.Set( m_fireCount, (int)vecDelta.z );
	m_BurnNormal.Set( m_fireCount, normal );

	++m_fireCount;

	RecomputeExtent();
	
	// emit a small flame burst sound
	if( GetInfernoType() == INFERNO_TYPE_FIRE )
	{
		CSoundParameters params;
		if ( GetParametersForSound( "Inferno.Fire.Ignite", params, NULL ) )
		{
			EmitSound_t ep( params );
			ep.m_pOrigin = &fire->m_pos;

			CPASAttenuationFilter filter( fire->m_pos );
			EmitSound( filter, SOUND_FROM_WORLD, ep );
		}

		if ( inferno_scorch_decals.GetBool() && !overWater )
		{
			trace_t trace;
			const float dist = 100.0f;
			Vector dir( 0, 0, -1 );
			UTIL_TraceLine( fire->m_pos, fire->m_pos + dir * dist, MASK_OPAQUE, NULL, COLLISION_GROUP_NONE, &trace );
			UTIL_DecalTrace( &trace, "MolotovScorch" );
		}
	}

	return true;
}

//------------------------------------------------------------------------------------------
bool CInferno::CanHarm( CBaseEntity *pEnt ) const 
{ 
	// Special case for the tank in L4D2
	return !pEnt->IsInStasis();
}

//------------------------------------------------------------------------------------------
/**
 * Spread the flames
 */
void CInferno::InfernoThink( void )
{
	VPROF_BUDGET( "CInferno::InfernoThink", "Fire" );

	Vector vecInfernoOrigin = GetAbsOrigin();

	bool bIsAttachedToMovingObject = GetParent() != NULL;

	{	VPROF_BUDGET( "CInferno::InfernoThink (check lifetimes)", "Fire" );

		// check lifetime of flames
		bool isDone = true;
		for( int i=0; i<m_fireCount; ++i )
		{
			if (m_fire[i]->m_lifetime.IsElapsed())
			{
				// if this fire just died, propagate over the network
				if (m_fire[i]->m_pos != Vector( 0, 0, 0 ))
				{
					m_fire[i]->m_pos = Vector( 0, 0, 0 );
					m_fireXDelta.Set( i, 0 );
					m_fireYDelta.Set( i, 0 );
					m_fireZDelta.Set( i, 0 );
				}
			}
			else
			{
				// still at least one fire alive
				isDone = false;

				m_fire[ i ]->m_pos = vecInfernoOrigin;
				m_fire[ i ]->m_pos.x += m_fireXDelta[ i ];
				m_fire[ i ]->m_pos.y += m_fireYDelta[ i ];
				m_fire[ i ]->m_pos.z += m_fireZDelta[ i ];

				if( bIsAttachedToMovingObject )
				{
					RecomputeExtent();
				}

				if( InfernoDebug.GetBool() )
				{
					NDebugOverlay::Sphere( m_fire[i]->m_pos, 2.0f * m_maxFireHalfWidth, 255, 100, 0, true, 0.1f);
				}
			}
		}

		if (isDone)
		{
			// if all fires have burned out, we're done
			UTIL_Remove( this );
			return;
		}
	}

	// the fire grows...
	if (m_fireCount < MIN( m_nMaxFlames, ( int ) MAX_INFERNO_FIRES ))
	{
		VPROF_BUDGET( "CInferno::InfernoThink (spread)", "Fire" );
		if ( m_fireCount > 0 )
		{
			Spread( m_splashVelocity );
		}
	}

	const float flameRadius = 2.0f * m_maxFireHalfWidth;

	//NDebugOverlay::Box( vec3_origin, m_extent.lo, m_extent.hi, 255, 255, 255, 10, 0.1f );

	// deal damage
	if ( m_damageTimer.IsElapsed() )
	{
		VPROF_BUDGET( "CInferno::InfernoThink (damage)", "Fire" );

		m_damageTimer.Start( 0.2f );

		const int maxVictims = 256;
		CBaseEntity *damageList[ maxVictims ];
		CBaseEntity *owner = GetOwnerEntity();
		int damageCount = 0;

		CBaseEntity *list[ maxVictims ];
		int count = UTIL_EntitiesInBox( list, maxVictims, m_extent.lo, m_extent.hi, 0 );

		for( int i=0; i<count; ++i )
		{
			if (list[i] == NULL || !list[i]->IsAlive() || list[i] == this)
				continue;

			if (IsTouching( list[i], flameRadius, list[i]->IsPlayer() ))
			{
				damageList[damageCount] = list[i];
				damageCount++;
			}
		}
		// After the first few seconds of burning, the thrower isn't responsible for teammates who run into the fire.
		int damageType = GetDamageType();
		if ( m_activeTimer.GetElapsedTime() > InfernoFriendlyFireDuration.GetFloat() || owner == NULL )
		{
			damageType |= DMG_BLAMELESS_FRIENDLY_FIRE; // Add in a flag to prevent FF demerits
		}

		float baseDamage = GetDamagePerSecond() * m_damageTimer.GetCountdownDuration();

		if ( !m_damageRampTimer.IsElapsed() )
		{
			baseDamage *= m_damageRampTimer.GetElapsedTime()/m_damageRampTimer.GetCountdownDuration();
		}

		for ( int i = 0; i < damageCount; i++ )
		{
			// damage the victim
			CBaseEntity *pEnt = damageList[i];
			
			float damage = baseDamage;

			if( CanHarm( pEnt ) )
			{
				CTakeDamageInfo info( this, owner, damage, damageType, GetCustomDamageType() );

				// Acid is never considered for friendly-fire
				if ( GetInfernoType() != INFERNO_TYPE_ACID )
				{
					CTerrorPlayer *victim = ToTerrorPlayer( pEnt );

					if ( victim && victim->IsOnASurvivorTeam() )
					{
						info.SetDamage( damage * victim->GetFriendlyFireScale( info ) );
					}
					else
					{
						// let common infected burn for awhile
						Infected *infected = pEnt->MyInfectedPointer();
						if ( infected )
						{
							info.SetDamage( damage * 0.2f );
						}
					}
				}

				pEnt->TakeDamage( info );

				if( GetInfernoType() == INFERNO_TYPE_ACID )
				{
					if ( pEnt->IsPlayer() && IsASurvivorTeam( pEnt->GetTeamNumber() ) )
					{
						CBaseEntity *pGround = pEnt->GetGroundEntity();
						if ( pGround && pGround->IsElevator() )
						{
							CFuncElevator *pElevator = assert_cast< CFuncElevator * >( pGround );
							if ( pElevator && pElevator->IsMoving() )
							{
								UTIL_Remove( this );
							}
						}						
					}					
				}
			}
		}
	}

	// mark overlapping nav areas as "damaging"
	NavAreaCollector overlap;

	// bloat extents enough to ensure any non-damaging area is actually safe
	// bloat in Z as well to catch nav areas that may be slightly above/below ground
	Extent extent = m_extent;
	float DangerBloat = 32.0f;

	if( GetInfernoType() == INFERNO_TYPE_ACID )
	{
		// More bloating for acid. Get the survivors far
		// away from here!
		DangerBloat *= 2.0f;
	}

	Vector dangerBloat( DangerBloat, DangerBloat, DangerBloat );
	extent.lo -= dangerBloat;
	extent.hi += dangerBloat;

	//NDebugOverlay::Box( vec3_origin, extent.lo, extent.hi, 0, 255, 0, 10, 0.1f );

	TheNavMesh->ForAllAreasOverlappingExtent( overlap, extent );

	FOR_EACH_VEC( overlap.m_area, it )
	{
		CNavArea *area = overlap.m_area[ it ];

		if ( IsTouching( area ) )
		{
			area->MarkAsDamaging( 1.0f );
		}
	}

	const float deltaT = 0.1f;
	SetNextThink( gpGlobals->curtime + deltaT );
}


//-----------------------------------------------------------------------------------------------
void CInferno::RecomputeExtent( void )
{
	m_extent.lo = Vector( 999999.9f, 999999.9f, 999999.9f );
	m_extent.hi = Vector( -999999.9f, -999999.9f, -999999.9f );

	for( int i=0; i<m_fireCount; ++i )
	{
		FireInfo *fire = m_fire[i];

		if ( fire->m_pos.x - m_maxFireHalfWidth < m_extent.lo.x )
			m_extent.lo.x = fire->m_pos.x - m_maxFireHalfWidth;

		if ( fire->m_pos.x + m_maxFireHalfWidth > m_extent.hi.x )
			m_extent.hi.x = fire->m_pos.x + m_maxFireHalfWidth;

		if ( fire->m_pos.y - m_maxFireHalfWidth < m_extent.lo.y )
			m_extent.lo.y = fire->m_pos.y - m_maxFireHalfWidth;

		if ( fire->m_pos.y + m_maxFireHalfWidth > m_extent.hi.y )
			m_extent.hi.y = fire->m_pos.y + m_maxFireHalfWidth;

		if ( fire->m_pos.z < m_extent.lo.z )
			m_extent.lo.z = fire->m_pos.z;

		if ( fire->m_pos.z + m_maxFireHeight > m_extent.hi.z )
			m_extent.hi.z = fire->m_pos.z + m_maxFireHeight;
	}
}


//-----------------------------------------------------------------------------------------------
/**
 * Return true if position is in contact with a fire within the Inferno
 */
bool CInferno::IsTouching( CBaseEntity *entity, float radius, bool checkLOS ) const
{
	if ( entity != NULL )
	{
		for ( int i = 0; i < m_fireCount; i++ )
		{
			FireInfo *fire = m_fire[i];

			// Acid is more of a "ground effect" than fire (which is tall) so we do a little extra work
			// to shrink the cylinder of influence down (as long as the victim isn't jumping)
			if ( GetInfernoType() == INFERNO_TYPE_ACID && entity->GetGroundEntity() != NULL )
			{
				// Find the nearest point to our base on the floor
				Vector vTestPos;
				entity->CollisionProp()->CalcNearestPoint( fire->m_pos, &vTestPos );

				// Now, cull by the height difference
				float flZDiff = (vTestPos.z - fire->m_pos.z);
				if ( flZDiff > (radius/3.0f) )
					continue;
			}
			
			// Calculate the nearest point to our potential victim, from our center point
			Vector pos;
			entity->CollisionProp()->CalcNearestPoint( fire->m_center, &pos );

			if ( ( pos - fire->m_center ).IsLengthLessThan( radius ) )
			{
				// touching at least one flame
				if( checkLOS )
				{
					// doublecheck los if required
					trace_t tr;
					UTIL_TraceLine(fire->m_center, pos, INFERNO_MASK, NULL, COLLISION_GROUP_NONE, &tr);
					if( tr.fraction == 1.0f )
					{
						if( InfernoDebug.GetBool() )
						{
							NDebugOverlay::Line( fire->m_center, pos, 255, 0, 255, true, 50.2f );
						}

						return true;
					}
					else
					{
						if( InfernoDebug.GetBool() )
						{
							NDebugOverlay::Line( fire->m_center, pos, 255, 0, 0, true, 50.2f );
						}
					}
				}
				else
				{
					// los not needed, it's touching
					if( InfernoDebug.GetBool() )
					{
						NDebugOverlay::Line( fire->m_center, pos, 255, 0, 255, true, 0.2f );
					}

					return true;
				}
			}
		}
	}

	return false;
}


//-----------------------------------------------------------------------------------------------
/**
 * Return true if given ray intersects any fires
 * TODO: Check LOS if needed.
 */
bool CInferno::IsTouching( const Vector &from, const Vector &to, Vector *where ) const
{
	for ( int i = 0; i < m_fireCount; i++ )
	{
		Vector pointOnRay;
		ClosestPointOnRay( m_fire[i]->m_center, from, to, &pointOnRay );

		const float radius = 2.0f * m_maxFireHalfWidth;
		if ( ( pointOnRay - m_fire[i]->m_center ).IsLengthLessThan( radius ) )
		{
			if ( where )
			{
				*where = pointOnRay;
			}
			return true;
		}
	}

	return false;
}


//-----------------------------------------------------------------------------------------------
/**
 * Return true if given area overlaps any fires
 */
bool CInferno::IsTouching( const CNavArea *area ) const	
{
	if ( area != NULL )
	{
		float radius = 2.0f * m_maxFireHalfWidth;

		if( GetInfernoType() == INFERNO_TYPE_ACID )
		{
			// Make a larger buffer near acid to keep survivorbots farther away (sjb)
			radius *= 2.0f;
		}

		for ( int i = 0; i < m_fireCount; i++ )
		{
			Vector close;
			area->GetClosestPointOnArea( m_fire[i]->m_center, &close );

			close.z += m_fire[i]->m_flWaterHeight;	// If the inferno was raised above the water, check the nav as if it was in the original pos

			if ( ( close - m_fire[i]->m_center ).IsLengthLessThan( radius ) )
			{
				return true;
			}
		}
	}
	return false;
}


//-----------------------------------------------------------------------------------------------
// Brock H. - TRS - 07/21/2010
// Added function to test if individual files inside this Inferno are 
// touching the trigger. 
bool CInferno::IsTouchingTrigger( CBaseEntity *trigger )
{
	if ( trigger == NULL )
		return false;

	// first, check the trigger extents against ours
	ICollideable *pTriggerCollideable = trigger->GetCollideable();
	Vector vecTriggerMins, vecTriggerMaxs;
	pTriggerCollideable->WorldSpaceTriggerBounds( &vecTriggerMins, &vecTriggerMaxs ); 	
	if ( !IsBoxIntersectingBox( vecTriggerMins, vecTriggerMaxs, m_extent.lo, m_extent.hi ) )
	{
		return false;
	}

	for ( int i = 0; i < m_fireCount; i++ )
	{
		const FireInfo *info = m_fire[ i ];

		if ( !info->m_lifetime.HasStarted() )
			continue;

		if ( info->m_lifetime.IsElapsed() )
			continue;

		const Vector vecStart = info->m_pos;
		const Vector vecEnd = info->m_pos;
		const Vector vecMins(-m_maxFireHalfWidth, -m_maxFireHalfWidth, -m_maxFireHalfWidth);
		const Vector vecMaxs( m_maxFireHalfWidth,  m_maxFireHalfWidth,  m_maxFireHalfWidth);

		Ray_t Ray;
		Ray.Init( vecStart, vecEnd, vecMins, vecMaxs );	

		trace_t trace;
		enginetrace->ClipRayToCollideable( Ray, MASK_SOLID, pTriggerCollideable, &trace );
		if ( trace.contents & MASK_SOLID )
		{
		}

	}
	return false;
}


//------------------------------------------------------------------------------------------
// A little graph that determines how much DPS to do at various times in the spit's life
// cycle
//------------------------------------------------------------------------------------------
float s_flSpitDamageCurve[ SPITTER_ACID_LIFETIME + 1 ] =
{
	0, 
	5,
	10,
	20,
	30,
	30,
	20,
	7,
};

//------------------------------------------------------------------------------------------
void CInsectSwarm::Spawn( void )
{
	BaseClass::Spawn();
	SetMaxFlames( 10 );
	m_flDamageStartTime = gpGlobals->curtime;

	SetInfernoType( INFERNO_TYPE_ACID );
}

//------------------------------------------------------------------------------------------
float CInsectSwarm::GetDamagePerSecond()
{
	// Figure out how long we've been alive.
	float flDuration = gpGlobals->curtime - m_flDamageStartTime;

	// Get the integer value in seconds
	int seconds = ((int)flDuration);

	// Get the fractional value
	float fraction = flDuration - seconds;

	// We're going to compute damage per second
	float flDPS = 0.0f;

	// Get the whole damage amount
	flDPS = s_flSpitDamageCurve[ seconds ];

	// Now interpolate
	float flDelta = s_flSpitDamageCurve[ seconds + 1 ] - s_flSpitDamageCurve[ seconds ];

	// Adjust for skill level.
	if( !CTerrorGameRules::HasPlayerControlledZombies() )
	{
		switch( GetDifficulty() )
		{
		case DIFFICULTY_EASY:
			flDPS *= 0.5;
			break;
		}
	}

	flDPS += flDelta * fraction;

	//Msg("Alive for %d seconds and %f fractions. Doing %f DMG/sec\n", seconds, fraction, flDPS );

	return flDPS;
}

//------------------------------------------------------------------------------------------
float CInsectSwarm::GetFlameLifetime() const
{
	return SPITTER_ACID_LIFETIME;
}

//------------------------------------------------------------------------------------------
bool CInsectSwarm::CanHarm( CBaseEntity *pEnt ) const
{
	return Named::CInsectSwarm_CanHarm.Invoke( [&]() -> bool
	{
	if( pEnt->IsPlayer() )
	{
		return IsASurvivorTeam( pEnt->GetTeamNumber() );
	}

	CGasCan *pCan = dynamic_cast< CGasCan * >( pEnt );
	if ( pCan && pCan->IsVulnerableToSpit() )
		return true;

	return false;
	}, this, pEnt );
}

//------------------------------------------------------------------------------------------
float CInsectSwarm::GetFlameSpreadDelay()
{
	return z_spit_spread_delay.GetFloat();
}


//------------------------------------------------------------------------------------------
void CFireCrackerBlast::Spawn( void )
{
	BaseClass::Spawn();
	SetInfernoType( INFERNO_TYPE_FIREWORKS );
}