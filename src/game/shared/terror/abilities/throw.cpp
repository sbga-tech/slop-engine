// Throw.cpp
// The Hulk ability to spawn a physics object and throw it
// Copyright 2006 Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"
#ifdef GAME_DLL
#include "namedpoints.h"
#include "zoneswitches.h"
#endif

#include "throw.h"
#include "datacache/imdlcache.h"
#include "terroractivities.h"
#include "eventlist.h"
#include "bone_setup.h"
#include "entityutil.h"
#include "particle_parse.h"
#include "gamematerial.h"


#ifdef CLIENT_DLL 
	#include "clientterrorplayer.h"
#else
	#include "terrorplayer.h"
	#include "te_effect_dispatch.h"
	#include "props.h"
	#include "basecsgrenade_projectile.h"
	#include "nextbotinterface.h"
	#include "basepropdoor.h"
	#include "particle_system.h"
	#include "vprof.h"
	#include "functorutils.h"
	#include "terror.h"
#endif
#include "playercollector.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
ConVar ZombieHulkThrowInterval( "z_tank_throw_interval", "5", FCVAR_CHEAT | FCVAR_REPLICATED, "How often a tank can throw." );
ConVar ZombieHulkThrowFailInterval( "z_tank_throw_fail_interval", "0", FCVAR_CHEAT | FCVAR_REPLICATED, "How soon a tank can try again after failing to throw." );
#ifdef GAME_DLL
ConVar ZombieTankThrowHealth( "z_tank_throw_health", "50", FCVAR_CHEAT, "Health of the tank projectile (0 disables)" );
ConVar ZombieTankRockRadius( "z_tank_rock_radius", "100", FCVAR_CHEAT );
ConVar ZombieTankRockDebug( "z_tank_rock_debug", "0", FCVAR_CHEAT, "Show debug for the rock thinking about detonating on people." );
ConVar TankRockOverHeadPercent( "tank_rock_overhead_percent", "100", FCVAR_NONE, "Percent of time the tank throws overhand (0-100)" );
#endif

struct ProjectileInfo
{
	int material;
	const char *modelName;
};
static const int NumTankProjectiles = 2;
static ProjectileInfo TankProjectile[NumTankProjectiles] =
{
	{ CHAR_TEX_CONCRETE, "models/props_debris/concrete_chunk01a.mdl" },
	{ CHAR_TEX_LEAVES, "models/props_foliage/tree_trunk.mdl" },
};

//--------------------------------------------------------------------------------------------------------
const char *PickTankProjectileForGround( int groundMaterial )
{
	CUtlVector< const char * > modelNames;

	for ( int i=0; i<NumTankProjectiles; ++i )
	{
		if ( TankProjectile[i].material != groundMaterial )
			continue;

		modelNames.AddToTail( TankProjectile[i].modelName );
	}

	if ( !modelNames.Count() )
	{
		return PickTankProjectileForGround( CHAR_TEX_CONCRETE );
	}

	return modelNames[ RandomInt( 0, modelNames.Count()-1 ) ];
}



//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
class CTankRock : public CBaseCSGrenadeProjectile
{
public:
	DECLARE_CLASS( CTankRock, CBaseCSGrenadeProjectile );
	DECLARE_DATADESC();

	// Overrides.
public:
	CTankRock( void );
	virtual void Spawn( void );
	virtual void Precache( void );
	virtual void Detonate( void );
	virtual void BounceTouch( CBaseEntity *other );
	virtual void ResolveFlyCollisionCustom( trace_t &trace, Vector &vecVelocity );

	// Grenade stuff.
public:

	static CTankRock* Create( 
		const Vector &position, 
		const QAngle &angles, 
		const Vector &velocity, 
		CBaseCombatCharacter *pOwner );

	void OnRelease( const Vector &position,
		const QAngle &angles, 
		const Vector &velocity,
		const AngularImpulse &angVelocity );

	int m_nTankProjectile;

	void ProximityThink( void );
	const Vector &GetPriorPos( void ) const		{ return m_priorPos; }

	void SetDamageOverride( const int damage ) { m_damageOverride = damage; }
private:
	bool m_released;
	Vector m_priorPos;
	IntervalTimer m_growLifetime;
	int m_damageOverride;
};


LINK_ENTITY_TO_CLASS( tank_rock, CTankRock );
PRECACHE_REGISTER( tank_rock );

BEGIN_DATADESC( CTankRock )
	// Function Pointers
	DEFINE_THINKFUNC( ProximityThink ),
	DEFINE_ENTITYFUNC( BounceTouch ),
END_DATADESC()


CTankRock::CTankRock(): m_damageOverride(0)
{

}

//--------------------------------------------------------------------------------------------------------
CTankRock* CTankRock::Create( 
	const Vector &position, 
	const QAngle &angles, 
	const Vector &velocity,
	CBaseCombatCharacter *pOwner )
{
	CTankRock *rock = (CTankRock*)CBaseEntity::Create( "tank_rock", position, angles, pOwner );
	
	// Set the timer for 1 second less than requested. We're going to issue a SOUND_DANGER
	// one second before detonation.
	rock->SetAbsVelocity( velocity );
	rock->SetupInitialTransmittedGrenadeVelocity( velocity );
	rock->SetThrower( pOwner );
	rock->SetGravity( 0.55 );
	rock->SetFriction( 0.7 );
	rock->m_flDamage = 100;
	rock->ChangeTeam( pOwner ? pOwner->GetTeamNumber() : TEAM_UNASSIGNED );
	rock->SetTouch( &CBaseGrenade::BounceTouch );

	rock->SetGravity( BaseClass::GetGrenadeGravity() );
	rock->SetFriction( BaseClass::GetGrenadeFriction() );
	rock->SetElasticity( BaseClass::GetGrenadeElasticity() );
	rock->FollowEntity( pOwner );
	rock->m_released = false;
	rock->SetSolid( SOLID_NONE );
	rock->SetTouch( NULL );
	rock->SetMoveType( MOVETYPE_NONE );


	// Set our prior position to our current position so the ProximityCheck code can work right.
	rock->m_priorPos = position;

	return rock;
}


//--------------------------------------------------------------------------------------------------------
__declspec( noinline )
void CTankRock::OnRelease( const Vector &input_position,
						  const QAngle &input_angles,
						  const Vector &input_velocity,
						  const AngularImpulse &input_angVelocity )
{
	auto runOriginal = [&]( const Vector &position, const QAngle &angles, const Vector &velocity,
		const AngularImpulse &angVelocity ) -> void
	{
	m_released = true;
	SetTouch( &CBaseGrenade::BounceTouch );

	StopFollowingEntity();
	SetAbsVelocity( velocity );
	SetAbsOrigin( position );
	SetupInitialTransmittedGrenadeVelocity( velocity );
	ApplyLocalAngularVelocityImpulse( angVelocity );
	m_growLifetime.Start();

	EmitSound( "HulkZombie.Throw.FlyLoop" );

	// must think often for prox check
	SetThink( &CTankRock::ProximityThink );
	SetNextThink( gpGlobals->curtime );

	SetSolid( SOLID_BBOX );
	SetMoveType( MOVETYPE_FLYGRAVITY, MOVECOLLIDE_FLY_CUSTOM );
	};
#ifdef GAME_DLL
	if ( Named::CTankRock_OnRelease.m_Listener )
	{
		Vector position = input_position;
		QAngle angles = input_angles;
		Vector velocity = input_velocity;
		AngularImpulse angVelocity = input_angVelocity;
		return Named::CTankRock_OnRelease.Invoke( [&]() { return runOriginal( position, angles, velocity,
			angVelocity ); },
			this, position, angles, velocity, angVelocity );
	}
#endif
	return runOriginal( input_position, input_angles, input_velocity, input_angVelocity );
}


//--------------------------------------------------------------------------------------------------------
//Implement this so we never call the base class,
//but this should never be called either.
void CTankRock::Detonate( void )
{
#ifdef GAME_DLL
	return Named::CTankRock_Detonate.Invoke( [&]() -> void
	{
#endif
	if ( !m_released )
		return;

	// Don't spam us with broken bits if we're rapid-fire testing
	if ( ZombieHulkThrowInterval.GetFloat() > 1.0f )
	{
		if ( m_nTankProjectile != CHAR_TEX_LEAVES )
		{
			DispatchParticleEffect( "tank_rock_throw_impact", GetAbsOrigin(), GetAbsAngles() );
		}
		else
		{
			DispatchParticleEffect( "tank_rock_throw_impact_stump", GetAbsOrigin(), GetAbsAngles() );
		}


		Vector velocity = GetAbsVelocity();
		AngularImpulse angVelocity;
		QAngleToAngularImpulse( GetLocalAngularVelocity(), angVelocity );

		Vector origin = GetAbsOrigin();
		QAngle angles = GetAbsAngles();

		breakablepropparams_t params( origin, angles, velocity, angVelocity );
		params.impactEnergyScale = m_impactEnergyScale;
		params.defCollisionGroup = GetCollisionGroup();
		if ( params.defCollisionGroup == COLLISION_GROUP_NONE )
		{
			// don't automatically make anything COLLISION_GROUP_NONE or it will
			// collide with debris being ejected by breaking
			params.defCollisionGroup = COLLISION_GROUP_INTERACTIVE;
		}

		params.defBurstScale = 100;

		CPASFilter filter( WorldSpaceCenter() );
		te->PhysicsProp( filter, -1, GetModelIndex(), m_nSkin, GetAbsOrigin(), GetAbsAngles(), velocity, true, GetEffects() );
	}

	StopSound( "HulkZombie.Throw.FlyLoop" );
	UTIL_Remove( this );
#ifdef GAME_DLL
	}, this );
#endif
}


//--------------------------------------------------------------------------------------------------------
void CTankRock::Spawn( void )
{
	CTerrorPlayer *owner = ToTerrorPlayer( GetThrower() );
	int gameMaterial = CHAR_TEX_CONCRETE;

	if ( owner && owner->GetGroundSurface() )
	{
		surfacedata_t *surfaceData = owner->GetGroundSurface();
		if ( surfaceData )
		{
			gameMaterial = surfaceData->game.material;
		}
	}

	const char *modelName = PickTankProjectileForGround( gameMaterial );
	SetModel( modelName );
	UTIL_LogPrintf( "Tank rock %s\n", modelName );
	m_nTankProjectile = gameMaterial;

	BaseClass::Spawn();

	SetModel( modelName );

	if ( gameMaterial != CHAR_TEX_LEAVES )
	{
		CParticleSystem * trail = (CParticleSystem *)CreateEntityByName("info_particle_system");
		if( trail )
		{
			trail->KeyValue( "start_active", "1" );
			trail->KeyValue( "effect_name", "tank_rock_throw_rock" );
			trail->SetParent( this ); // Will go away when parent goes away
			trail->SetLocalOrigin( vec3_origin );
			trail->SetLocalAngles( vec3_angle );
			DispatchSpawn( trail );
			trail->Activate();
		}
	}
	else
	{
		CParticleSystem * trail = (CParticleSystem *)CreateEntityByName("info_particle_system");
		if( trail )
		{
			trail->KeyValue( "start_active", "1" );
			trail->KeyValue( "effect_name", "tank_rock_throw_stump" );
			trail->SetParent( this ); // Will go away when parent goes away
			trail->SetLocalOrigin( vec3_origin );
			trail->SetLocalAngles( vec3_angle );
			DispatchSpawn( trail );
			trail->Activate();
		}
	}
		


	// Small size for collisions with the world - we'll have a proximity check to deal damage to players.
	const float MinSize = 4.0f;
	SetSize( Vector( -MinSize, -MinSize, -MinSize ), Vector( MinSize, MinSize, MinSize ) );
	m_growLifetime.Invalidate();
}


//--------------------------------------------------------------------------------------------------------
void CTankRock::Precache( void )
{
	for ( int i=0; i<NumTankProjectiles; ++i )
	{
		PrecacheModel( TankProjectile[i].modelName );
		SetModel( TankProjectile[i].modelName );
		PropBreakablePrecacheAll( GetModelName() );
	}
	
	PrecacheScriptSound( "HulkZombie.ThrownProjectileHit" );
	PrecacheScriptSound( "HulkZombie.Throw.FlyLoop" );
	
	BaseClass::Precache();
}


//--------------------------------------------------------------------------------------------------------
void CTankRock::ResolveFlyCollisionCustom( trace_t &trace, Vector &vecVelocity )
{
	if( trace.m_pEnt->m_iHealth <= 0 || ( trace.m_pEnt->MyCombatCharacterPointer() && !trace.m_pEnt->IsAlive() ) )
	{
		Vector vel = GetAbsVelocity();
		SetAbsVelocity( vel );
		return;
	}

	BaseClass::ResolveFlyCollisionBounce( trace, vecVelocity );
}


//--------------------------------------------------------------------------------------------------------
void CTankRock::BounceTouch( CBaseEntity *other )
{
#ifdef GAME_DLL
	return Named::CTankRock_BounceTouch.Invoke( [&]() -> void
	{
#endif
	if ( other->IsSolidFlagSet(FSOLID_TRIGGER | FSOLID_VOLUME_CONTENTS) && other->IsSolidFlagSet( FSOLID_NOT_SOLID ) )
		return;

	CTerrorPlayer *thrower = ToTerrorPlayer( GetThrower() );

	// don't hit the guy that launched this grenade
	if ( other == GetThrower() )
		return;

	if ( ZombieTankRockDebug.GetBool() )
	{
		NDebugOverlay::Box( GetAbsOrigin(), WorldAlignMins(), WorldAlignMaxs(), 255, 0, 0, 0, 10.0f );
	}

	// Hitting a survivor's minigun is the same as hitting him
	if ( other->ClassMatches( "prop_minigun*" ) )
	{
		PlayerCollector survivors( TEAM_SURVIVOR );
		ForEachTerrorPlayer( survivors );

		for ( int i=0; i<survivors.m_playerVector.Count(); ++i )
		{
			if ( survivors.m_playerVector[i]->GetUseEntity() == other )
			{
				other = survivors.m_playerVector[i];
				break;
			}
		}
	}

	// only do damage if we're moving fairly fast
	if ( other->m_takedamage != DAMAGE_NO )
	{
		if ( thrower )
		{
			float damage = TheDirector->GetTankDamage( other );
			CTerrorPlayer *player = ToTerrorPlayer( other );
			if ( player && player->IsOnASurvivorTeam() )
			{
				TerrorNavArea *survivorArea = (TerrorNavArea *)player->GetLastKnownArea();
				TerrorNavArea *tankArea = (TerrorNavArea *)GetThrower()->GetLastKnownArea();
				if ( survivorArea && tankArea &&
					survivorArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) != tankArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
				{
					// We're throwing into / out of a checkpoint.  Don't deal damage if there's a closed door in between us.
					const float tolerance = 40.0f;
					CBaseEntity *door = gEntList.FindEntityByClassnameWithin( NULL, "prop_door*", WorldSpaceCenter(), tolerance );
					if ( door )
					{
						CBasePropDoor *propDoor = dynamic_cast< CBasePropDoor * >(door);
						if ( propDoor )
						{
							if ( propDoor->IsCheckpointDoor() && propDoor->IsDoorClosed() )
							{
								return;
							}
						}
					}
				}

				thrower->OnHitSurvivorWithTankRock( player->GetCharacter() );
			}

			if ( !player || !player->IsIncapacitated() )
			{
				bool knockdown = false;
				if ( player && player->GetTeamNumber() == TEAM_ZOMBIE )
				{
					damage = 250.0f; // always kill PZs outright.
				}
				else if ( player && player->IsOnASurvivorTeam() )
				{
					knockdown = true;
				}

				bool wasIncapacitated = false;

				if ( player && player->IsOnASurvivorTeam() )
				{
					CTerrorPlayer *hunter = player->GetPounceAttacker();
					if ( hunter )
					{
						// Kill the hunter if we hit a survivor who's being pounced
						trace_t tr;
						tr = CBaseEntity::GetTouchTrace();
						ClearMultiDamage();
						Vector forward;
						AngleVectors( GetLocalAngles(), &forward, NULL, NULL );
						CTakeDamageInfo info( this, GetThrower(), 250.0f, DMG_CLUB );
						CalculateMeleeDamageForce( &info, GetAbsVelocity(), GetAbsOrigin() );
						hunter->DispatchTraceAttack( info, forward, &tr ); 
						ApplyMultiDamage();
					}

					// tank hit breaks tongues
					if ( player->GetTongueOwner() )
					{
						player->GetTongueOwner()->ReleaseTongueVictim();
					}

					wasIncapacitated = player->IsIncapacitated();
				}

				trace_t tr;
				tr = CBaseEntity::GetTouchTrace( );
				ClearMultiDamage();
				Vector forward;
				AngleVectors( GetLocalAngles(), &forward, NULL, NULL );
				CTakeDamageInfo info( this, GetThrower(), damage, DMG_CLUB );
				CalculateMeleeDamageForce( &info, GetAbsVelocity(), GetAbsOrigin() );
				other->DispatchTraceAttack( info, forward, &tr ); 
				ApplyMultiDamage();

				if ( knockdown && !player->IsIncapacitated() )
				{
					player->OnKnockedDown( CTerrorPlayer::KNOCKDOWN_TANK_ROCK );
				}

				CTerrorPlayer *thrower = ToTerrorPlayer( GetThrower() );
				if ( thrower && player )
				{
					// let Tank know he hit so he can do a rage display
					// This doesn't happen for player zombies.
					if ( thrower->IsBot() )
					{
						thrower->OnAttackSuccess( player, !wasIncapacitated && player->IsIncapacitated() );
					}

					if ( player->IsOnASurvivorTeam() )
					{
						// Hitting a player with a hulk rock resets our frustration meter.  Very cathartic.
						thrower->ResetFrustrationLevel();
					}
				}
			}
		}
		else if ( GetTeamNumber() == TEAM_UNASSIGNED )	// rock launched anonymously, by env_rock_launcher
		{
			// Just do damage / knockdowns
			float damage = m_damageOverride > 0 ? m_damageOverride : TheDirector->GetTankDamage( other );
			CTerrorPlayer *player = ToTerrorPlayer( other );

			if ( !player || !player->IsIncapacitated() )
			{
				bool knockdown = false;
				if ( player && player->GetTeamNumber() == TEAM_ZOMBIE )
				{
					damage = 250.0f; // always kill PZs outright.
				}
				else if ( player && player->GetTeamNumber() == TEAM_SURVIVOR )
				{
					knockdown = true;
				}

				trace_t tr;
				tr = CBaseEntity::GetTouchTrace( );
				ClearMultiDamage();
				Vector forward;
				AngleVectors( GetLocalAngles(), &forward, NULL, NULL );
				CTakeDamageInfo info( this, GetThrower(), damage, DMG_BLAST );			// << Note we're using DMG_BLAST here, to clear out common infected faster
				CalculateMeleeDamageForce( &info, GetAbsVelocity(), GetAbsOrigin() );
				other->DispatchTraceAttack( info, forward, &tr ); 
				ApplyMultiDamage();
				//Msg( "Rock applying %f damage to %s\n", damage, other->GetDebugName() );

				if ( knockdown && !player->IsIncapacitated() )
				{
					player->OnKnockedDown( CTerrorPlayer::KNOCKDOWN_TANK_ROCK );
				}
			}
		}
	}

	bool shouldBreak = other->IsAlive();
	if ( other->GetTeamNumber() == TEAM_ZOMBIE )
	{
		if ( dynamic_cast< INextBot * >(other) != NULL )
		{
			shouldBreak = false;
		}
	}
	if ( shouldBreak )
	{
		Detonate();
	}

	// kaboom
	EmitSound( "HulkZombie.ThrownProjectileHit" );

	// screen shake
	const float amplitude = 50.0f;
	const float radius = 750.0f;
	UTIL_ScreenShake( GetAbsOrigin(), amplitude, 150.0, 1.0, radius, SHAKE_START );
#ifdef GAME_DLL
	}, this, other );
#endif
}


//--------------------------------------------------------------------------------------------------------
class ProximityCheck
{
public:
	ProximityCheck( CTankRock *projectile )
	{
		m_projectile = projectile;
	}

	bool operator() ( CBasePlayer *basePlayer )
	{
		CTerrorPlayer *player = ToTerrorPlayer( basePlayer );

		if ( !player->IsAlive() || player->IsIncapacitated() )
			return true;

		if ( player == m_projectile->GetThrower() )
			return true;

		if ( m_projectile->GetThrower() && m_projectile->GetThrower()->GetTeamNumber() == player->GetTeamNumber() )
			return true;

		// Don't proximity explode on survivors in checkpoints - we'll explode on the door before going
		// inside, because they are supposed to be safe, and a proximity check would bypass that.
		// This makes it harder to hit survivors inside a checkpoint if they let the hulk in, but that's
		// a small price to pay, and is very infrequent in comparison.
		TerrorNavArea *area = (TerrorNavArea *)player->GetLastKnownArea();
		if ( area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
			return true;

		float tolerance = ZombieTankRockRadius.GetFloat();
		if ( GetDifficulty() == DIFFICULTY_EASY )
		{
			tolerance *= 0.75f;
		}

		Vector close;
		ClosestPointOnRay( player->WorldSpaceCenter(), m_projectile->GetPriorPos(), m_projectile->GetAbsOrigin(), &close );

		if( ZombieTankRockDebug.GetBool() )
		{
			NDebugOverlay::Line( m_projectile->GetPriorPos(), m_projectile->GetAbsOrigin(), 255, 0, 0, true, 10.0f );
		}

		if ( (player->WorldSpaceCenter() - close).IsLengthLessThan( tolerance ) )
		{
			// Now make sure it can actually reach the player
			trace_t trace;
			CTraceFilterSimpleList filter( COLLISION_GROUP_NONE );
			filter.AddEntityToIgnore( m_projectile );
			filter.AddEntityToIgnore( player );
			UTIL_TraceLine( close, player->WorldSpaceCenter(), MASK_SOLID, &filter, &trace );
			if ( trace.startsolid || trace.fraction < 1.0f )
			{
				return false;
			}

			// put projectile at point of impact
			m_projectile->SetAbsOrigin( close );

			// explode
			m_projectile->BounceTouch( player );

			return false;
		}

		return true;
	}

private:
	CTankRock *m_projectile;
};


//--------------------------------------------------------------------------------------------------------
void CTankRock::ProximityThink( void )
{
	VPROF_BUDGET( "CTankRock::ProximityThink", "Terror" );

	const float MinSize = 4.0f;
	const float FullSize = 16.0f;
	const float GrowInterval = 0.5f;
	if ( m_growLifetime.HasStarted() )
	{
		float elapsed = m_growLifetime.GetElapsedTime();
		if ( elapsed < GrowInterval )
		{
			float percent = 1 - (GrowInterval - elapsed) / GrowInterval;
			float size = MinSize + (FullSize - MinSize) * percent;
			SetSize( Vector( -size, -size, -size ), Vector( size, size, size ) );
		}
		else
		{
			m_growLifetime.Invalidate();
			SetSize( Vector( -FullSize, -FullSize, -FullSize ), Vector( FullSize, FullSize, FullSize ) );

			if ( ZombieTankThrowHealth.GetInt() > 0 )
			{
				SetHealth( ZombieTankThrowHealth.GetInt() );
				m_takedamage = DAMAGE_YES;
			}
		}
	}

	// execute often since hulk projectiles move fast
	SetNextThink( gpGlobals->curtime );

	// detonate if close to victim
	ProximityCheck tmpCheck( this );
	if ( !g_Zone.SkipRockProximity && !ForEachPlayer( tmpCheck ) )
		return;

	// Break near checkpoint doors
	const float tolerance = 40.0f;
	CBaseEntity *door = gEntList.FindEntityByClassnameWithin( NULL, "prop_door*", WorldSpaceCenter(), tolerance );
	if ( door )
	{
		CBasePropDoor *propDoor = dynamic_cast< CBasePropDoor * >(door);
		if ( propDoor )
		{
			if ( propDoor->IsCheckpointDoor() && propDoor->IsDoorClosed() )
			{
				BounceTouch( propDoor );
				return;
			}
		}
	}

	m_priorPos = GetAbsOrigin();
}
#endif


//--------------------------------------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_ALIASED( Throw, DT_AbilityThrow )

BEGIN_NETWORK_TABLE( CThrow, DT_AbilityThrow )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CThrow )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( ability_throw, CThrow );

#ifndef CLIENT_DLL
PRECACHE_REGISTER( ability_throw );

BEGIN_DATADESC( CThrow )
END_DATADESC()
#endif


//--------------------------------------------------------------------------------------------------------
CThrow::CThrow()
{
}


//--------------------------------------------------------------------------------------------------------
CThrow::~CThrow()
{
}


//--------------------------------------------------------------------------------------------------------
void CThrow::Precache( void )
{
	BaseClass::Precache();
	PrecacheScriptSound( "HulkZombie.Throw.Fail" );
	PrecacheScriptSound( "HulkZombie.Throw.Pickup" );
	PrecacheScriptSound( "HulkZombie.Throw" );
}


//--------------------------------------------------------------------------------------------------------
void CThrow::OnCreate( CTerrorPlayer *owner )
{	
	// This ability starts fully-charged
	StartActivationTimer( 0.0f );

#ifdef GAME_DLL
	m_bNeedToInitializeTimers = false;
#endif

	BaseClass::OnCreate( owner );
}

//--------------------------------------------------------------------------------------------------------
bool CThrow::IsAbilityReadyToFire( void ) const
{
	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
		return false;

	if ( owner->IsGhost() )
		return false;

	return BaseClass::IsAbilityReadyToFire();
}

//--------------------------------------------------------------------------------------------------------
void CThrow::ActivateAbility( void )
{
#ifdef GAME_DLL
	return Named::CThrow_ActivateAbililty.Invoke( [&]() -> void
	{
#endif
	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
	{
		return;
	}

	if( !IsAbilityReadyToFire() )
	{
		owner->EmitSound( "HulkZombie.Throw.Fail" );
		return;
	}

	// Must be on the ground to throw
	if ( !owner->GetGroundEntity() )
	{
		owner->EmitSound( "HulkZombie.Throw.Fail" );
		return;
	}

	if ( !owner->CanAttack() )
	{
		owner->EmitSound( "HulkZombie.Throw.Fail" );
		if ( ZombieHulkThrowFailInterval.GetFloat() > 0.0f )
		{
			StartActivationTimer( ZombieHulkThrowFailInterval.GetFloat() );
		}
		return;
	}

	m_viewmodelAnimTimer.Start( 0.7f );

#ifdef GAME_DLL
	m_projectileCreateTimer.Start( 1.0f );	// default in case an anim event is not found
	m_projectileReleaseTimer.Start( 1.0f );	// default in case an anim event is not found
	CTankRock *rock = m_tankRock.Get();
	if ( rock )
	{
		UTIL_Remove( rock );
		m_tankRock = NULL;
	}

	owner->DoAnimationEvent( PLAYERANIMEVENT_TANK_THROW, RandomInt( 1, 100 ) <= TankRockOverHeadPercent.GetInt() ? 1 : 0 );

	m_bNeedToInitializeTimers = true;

	StartActivationTimer( ZombieHulkThrowInterval.GetFloat() + 1.0f );

	// yell of exertion while ripping up ground
	owner->EmitSound( "HulkZombie.Throw.Pickup" );

	IGameEvent * event = gameeventmanager->CreateEvent( "ability_use" );
	if( event )
	{
		event->SetInt( "userid", owner->GetUserID() );
		event->SetString( "ability", GetClassname() );
		event->SetInt( "context", 0 );
		gameeventmanager->FireEvent( event );
	}
#endif

	BaseClass::ActivateAbility();
#ifdef GAME_DLL
	}, this );
#endif
}


//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
void CThrow::OnStunned( float duration )
{
	m_viewmodelAnimTimer.Invalidate();
	m_projectileCreateTimer.Invalidate();
	m_projectileReleaseTimer.Invalidate();
	CTankRock *rock = m_tankRock.Get();
	if ( rock )
	{
		UTIL_Remove( rock );
		m_tankRock = NULL;
	}
	m_bNeedToInitializeTimers = false;
	m_activeTimer.Invalidate();
	StartActivationTimer( MAX( duration, ZombieHulkThrowInterval.GetFloat() ) );
}
#endif


//--------------------------------------------------------------------------------------------------------
void CThrow::UpdateAbility( void )
{
	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
	{
		return;
	}

#if GAME_DLL
	if ( m_bNeedToInitializeTimers )
	{
		if ( ( owner->GetPlayerAnimState()->GetMainActivity() == ACT_TANK_OVERHEAD_THROW ) || 
			 ( owner->GetPlayerAnimState()->GetMainActivity() == ACT_HULK_THROW ) )
		{
			MDLCACHE_CRITICAL_SECTION();

			float throwDuration = 2.0f;
			CStudioHdr *hdr = owner->GetModelPtr();
			if ( hdr )
			{
				int throwSequence = owner->GetSequence();

				if ( throwSequence >= 0 )
				{
					mstudioseqdesc_t *pSeq = &hdr->pSeqdesc( throwSequence );

					float poseParameters[MAXSTUDIOPOSEPARAM];
					memset( poseParameters, 0, sizeof( poseParameters ) );
					float cyclesPerSecond = Studio_CPS( hdr, *pSeq, throwSequence, poseParameters );
					throwDuration = Studio_Duration( hdr, throwSequence, poseParameters );

					for ( int iEvent=0; iEvent < pSeq->numevents; iEvent++ )
					{
						mstudioevent_t *pEvent = pSeq->pEvent( iEvent );

						if ( pEvent->event == AE_ATTACK_HIT )
						{
							m_projectileCreateTimer.Start( pEvent->cycle / cyclesPerSecond );
						}
						else if ( pEvent->event == AE_ATTACK_END )
						{
							m_projectileReleaseTimer.Start( pEvent->cycle / cyclesPerSecond );
						}
					}
				}
			}

			// give the Hulk a moment to yell
			m_activeTimer.Start( throwDuration );

			m_bNeedToInitializeTimers = false;
		}
	}
#endif

	if ( !m_activeTimer.HasStarted() )
	{
		return;
	}

if ( owner->IsIncapacitated() )
	{
		m_viewmodelAnimTimer.Invalidate();
#ifdef GAME_DLL
		m_projectileCreateTimer.Invalidate();
		m_projectileReleaseTimer.Invalidate();
		CTankRock *rock = m_tankRock.Get();
		if ( rock )
		{
			UTIL_Remove( rock );
			m_tankRock = NULL;
		}
		m_bNeedToInitializeTimers = false;
#endif
		m_activeTimer.Invalidate();
		return;
	}

	if ( owner->GetStaggerDir() != NULL )
	{
		m_viewmodelAnimTimer.Invalidate();
#ifdef GAME_DLL
		m_projectileCreateTimer.Invalidate();
		m_projectileReleaseTimer.Invalidate();
		CTankRock *rock = m_tankRock.Get();
		if ( rock )
		{
			UTIL_Remove( rock );
			m_tankRock = NULL;
		}
		m_bNeedToInitializeTimers = false;
#endif
		m_activeTimer.Invalidate();
		StartActivationTimer( ZombieHulkThrowInterval.GetFloat() );
		return;
	}

	if ( m_viewmodelAnimTimer.HasStarted() && m_viewmodelAnimTimer.IsElapsed() )
	{
		m_viewmodelAnimTimer.Invalidate();

		CBaseCombatWeapon *weapon = owner->GetActiveWeapon();
		if ( weapon )
		{
			weapon->SendWeaponAnim( ACT_VM_PRIMARYATTACK );
		}
	}

#ifndef CLIENT_DLL
	if ( m_projectileCreateTimer.HasStarted() && m_projectileCreateTimer.IsElapsed() )
	{
		m_projectileCreateTimer.Invalidate();

		Vector spawnPosition( owner->EyePosition() );
		QAngle angles = owner->EyeAngles();

		m_tankRock = CTankRock::Create( spawnPosition, angles, vec3_origin, owner );
	}

	if ( m_projectileReleaseTimer.HasStarted() && m_projectileReleaseTimer.IsElapsed() )
	{
		m_projectileReleaseTimer.Invalidate();

		CTankRock *rock = m_tankRock.Get();
		m_tankRock = NULL;
		if ( rock )
		{
			Vector forward;
			owner->EyeVectors( &forward );

			Vector spawnPosition;
			QAngle angles;
			owner->GetAttachment( "debris", spawnPosition, angles );

			// Prevent throwing through objects caused by animation translation
			class CThrowTraceFilter : public CTraceFilterSimple
			{
			public:
				CThrowTraceFilter( const IHandleEntity *passentity ) : CTraceFilterSimple( passentity, COLLISION_GROUP_NONE ) {}

				bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
				{
					CBaseEntity *pCollide = EntityFromEntityHandle( pHandleEntity );
					if ( pCollide->MyNextBotPointer() )
					{
						return false;
					}
					return CTraceFilterSimple::ShouldHitEntity( pHandleEntity, contentsMask );
				}
			} throwTraceFilter( owner );

			trace_t tr;
			UTIL_TraceHull( owner->WorldSpaceCenter(), spawnPosition, rock->WorldAlignMins(), rock->WorldAlignMaxs(), MASK_SOLID, &throwTraceFilter, &tr );
			if ( tr.fraction != 1.0 && tr.m_pEnt != rock )
			{
				spawnPosition = tr.endpos;
			}

			AngularImpulse angularImpulse(60,random->RandomInt(-120,120),0);
			rock->OnRelease( spawnPosition,
				angles,
				forward * ZombieTankThrowForce.GetFloat() + owner->GetAbsVelocity(),
				angularImpulse );
		}

		// yell of actual throw
		owner->EmitSound( "HulkZombie.Throw" );
	}
#endif

	// freeze the player in place while throwing
	owner->m_flStamina = 3000.0f;

	if ( m_activeTimer.IsElapsed() )
	{
		owner->m_flStamina = 0.0f;	// let him move again

		m_viewmodelAnimTimer.Invalidate();
#ifdef GAME_DLL
		m_projectileCreateTimer.Invalidate();
		m_projectileReleaseTimer.Invalidate();
		CTankRock *rock = m_tankRock.Get();
		if ( rock )
		{
			UTIL_Remove( rock );
			m_tankRock = NULL;
		}
		m_bNeedToInitializeTimers = false;
#endif
		m_activeTimer.Invalidate();
	}
}


//--------------------------------------------------------------------------------------------------------
bool CThrow::HasAbilityTarget( void ) const
{
	return true;
}


#ifdef CLIENT_DLL 
//--------------------------------------------------------------------------------------------------------
const char *CThrow::GetTimerBaseTexture( void ) const
{
	return "HUD/PZ_charge_bg";
}


//--------------------------------------------------------------------------------------------------------
const char *CThrow::GetTimerProgressTexture( void ) const
{
	return "HUD/PZ_charge_tank";
}
#endif


//--------------------------------------------------------------------------------------------------------



//--------------------------------------------------------------------------------------------------------

#ifdef GAME_DLL 


//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
//
//	CEnvRockLauncher env_rock_launcher
//
//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
class CEnvRockLauncher : public CPointEntity
{
public:
	DECLARE_CLASS( CEnvRockLauncher, CPointEntity );
	DECLARE_DATADESC();

	CEnvRockLauncher( void );

	virtual void Spawn( void );

	void InputLaunchRock( inputdata_t &inputdata );
	void InputSetTarget( inputdata_t &inputdata );


private:

	void LaunchAtTarget( CBaseEntity *target );
	void LaunchCurrentDir( void );

	string_t m_targetName;
	int m_rockDamageOverride;
};


BEGIN_DATADESC( CEnvRockLauncher )

DEFINE_KEYFIELD( m_targetName, FIELD_STRING, "RockTargetName" ),
DEFINE_KEYFIELD( m_rockDamageOverride, FIELD_INTEGER, "RockDamageOverride" ),

// Inputs
DEFINE_INPUTFUNC(FIELD_VOID, "LaunchRock", InputLaunchRock ),
DEFINE_INPUTFUNC(FIELD_STRING, "SetTarget", InputSetTarget ),

END_DATADESC()

LINK_ENTITY_TO_CLASS( env_rock_launcher, CEnvRockLauncher );


extern ConVar sv_gravity;

//--------------------------------------------------------------------------------------------------------
CEnvRockLauncher::CEnvRockLauncher( void ):m_targetName(NULL_STRING), m_rockDamageOverride(0)
{

}


//--------------------------------------------------------------------------------------------------------
void CEnvRockLauncher::Spawn( void )
{ 
	BaseClass::Spawn();

	SetSolid( SOLID_NONE );
	AddEffects( EF_NODRAW );
}


//--------------------------------------------------------------------------------------------------------
void CEnvRockLauncher::InputLaunchRock( inputdata_t &inputdata )
{
	CBaseEntity *target = gEntList.FindEntityByNameFast( NULL, m_targetName );
	if ( target )
	{
		LaunchAtTarget( target );
	}
	else
	{
		LaunchCurrentDir();
	}

}

//--------------------------------------------------------------------------------------------------------
void CEnvRockLauncher::InputSetTarget( inputdata_t &inputdata )
{
	m_targetName = inputdata.value.StringID();
}

//--------------------------------------------------------------------------------------------------------
void CEnvRockLauncher::LaunchAtTarget( CBaseEntity *target )
{
	const Vector vecSpawnPos = GetAbsOrigin();
	const QAngle angSpawnDir = GetAbsAngles();

	CTankRock *rock = CTankRock::Create( vecSpawnPos, angSpawnDir, vec3_origin, NULL );
	rock->SetDamageOverride(m_rockDamageOverride);

	// Solve for the required trajectory
	// This could be much more compact, but I'm going to leave it
	// here in mini-steps to it's easier to fix bugs later. 
	// It's not 100% perfect, but should work for the cases we need it to. 

	const Vector vecTargetPos	= target->GetAbsOrigin();				// 3D	// note that we could get the target's velocity and solve for its projected position here
	const Vector vecTargetDiff	= vecTargetPos - vecSpawnPos;			// 3D 
	const float flTargetDist	= VectorLength( vecTargetDiff );		// 3D 
	const Vector vecTargetDiff2d(vecTargetDiff.x,vecTargetDiff.y, 0);	// 2D
	const float flTargetDist2d	= VectorLength( vecTargetDiff2d );		// 2D
	const Vector vecTargetDir2d	= vecTargetDiff2d / flTargetDist2d;		// 2D
	const float flTargetZDist	= vecTargetPos.z - vecSpawnPos.z;		// 2D


	const float flRockSpeed		= ZombieTankThrowForce.GetFloat();
	const float flRockGravity	= rock->GetGravity() * sv_gravity.GetFloat();


	const float flTravelTime = flTargetDist / flRockSpeed;								// how long it will take the rock to reach the target
	const float flAppliedGravity = 0.5f * flRockGravity * (flTravelTime*flTravelTime);	// distance that the rock will fall in the time it takes to hit its target. 
	const float flHeightDiff = flAppliedGravity + flTargetZDist;						// How far (up or down) the rock will travel 
	const float flUpSpeed = flHeightDiff / flTravelTime;								// how fast the rock needs to be thrown

	const Vector vecUp			= Vector(0,0,1) * flUpSpeed;				// vertical velocity
	const Vector vecForward		= vecTargetDir2d * (flRockSpeed-flUpSpeed);	// horizontal velocity
	const Vector vecVelocity	= vecForward + vecUp;

	const AngularImpulse angularImpulse(60,random->RandomInt(-120,120),0);	// give the rock some spin

	rock->OnRelease( 
		vecSpawnPos,
		angSpawnDir,
		vecVelocity,
		angularImpulse );
}

//--------------------------------------------------------------------------------------------------------
void CEnvRockLauncher::LaunchCurrentDir( void )
{
	const Vector vecSpawnPos = GetAbsOrigin();
	const QAngle angSpawnDir = GetAbsAngles();

	CTankRock *rock = CTankRock::Create( vecSpawnPos, angSpawnDir, vec3_origin, NULL );
	rock->SetDamageOverride(m_rockDamageOverride);

	Vector vecDirection;
	AngleVectors( angSpawnDir, &vecDirection );

	const Vector vecVelocity = vecDirection * ZombieTankThrowForce.GetFloat();

	const AngularImpulse angularImpulse(60,random->RandomInt(-120,120),0);	// give the rock some spin

	rock->OnRelease( 
		vecSpawnPos,
		angSpawnDir,
		vecVelocity,
		angularImpulse );
}

#endif // #ifdef GAME_DLL 