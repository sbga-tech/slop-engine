//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#ifdef GAME_DLL
#include "namedpoints.h"
#endif
#include "weapons/vomitjarprojectile.h"

#ifdef CLIENT_DLL
#include "particle_parse.h"
#include "c_cs_player.h"
#else
#include "cs_player.h"
#include "smoke_trail.h"
#include "te_effect_dispatch.h"
#include "effect_dispatch_data.h"
#include "particle_parse.h"
#include "cs_gamerules.h"
#include "eventqueue.h"
#include "nextbot/nextbotmanager.h"
#include "terrorplayer.h"
#include "terrorgamerules.h"
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

#define VOMITJAR_EXPLOSION	"vomit_jar"

#ifdef CLIENT_DLL

IMPLEMENT_CLIENTCLASS_DT( C_VomitJarProjectile, DT_VomitJarProjectile, CVomitJarProjectile )
END_RECV_TABLE()

//-----------------------------------------------------------------------------
// Purpose: become visible
//-----------------------------------------------------------------------------
void C_VomitJarProjectile::ClientThink( void )
{
	g_pClientLeafSystem->EnableRendering( RenderHandle(), true );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : updateType - 
//-----------------------------------------------------------------------------
void C_VomitJarProjectile::OnDataChanged( DataUpdateType_t updateType )
{
	BaseClass::OnDataChanged( updateType );

	if ( updateType == DATA_UPDATE_CREATED )
	{
		SetNextClientThink( gpGlobals->curtime + 0.15 );
		g_pClientLeafSystem->EnableRendering( RenderHandle(), false );
	}
}

#else // GAME_DLL


//--------------------------------------------------------------------------------------------------------
#define VOMITJAR_MODEL "models/w_models/weapons/w_eq_bile_flask.mdl"

LINK_ENTITY_TO_CLASS( vomitjar_projectile, CVomitJarProjectile );
PRECACHE_WEAPON_REGISTER( vomitjar_projectile );

IMPLEMENT_SERVERCLASS_ST( CVomitJarProjectile, DT_VomitJarProjectile )
END_SEND_TABLE()

//-------------------------------------------------------------------------------------------------------------
/**
* Create a vomit jar projectile
*/
CVomitJarProjectile *CVomitJarProjectile::Create( const Vector &input_position, const QAngle &input_angles,
											   const Vector &input_velocity, const AngularImpulse &input_angVelocity,
											   CBaseCombatCharacter *owner )
{
	auto runOriginal = [&]( const Vector &position, const QAngle &angles, const Vector &velocity,
		const AngularImpulse &angVelocity ) -> CVomitJarProjectile *
	{
	CVomitJarProjectile *pJar = (CVomitJarProjectile *)CBaseEntity::Create( "vomitjar_projectile", position, angles, owner );
	UTIL_LogPrintf( "VomitJar projectile spawned at %f %f %f, velocity %f %f %f\n", position.x, position.y, position.z, velocity.x, velocity.y, velocity.z );

	pJar->SetDetonateTimerLength( 1.5 );
	pJar->SetAbsVelocity( velocity );
	pJar->SetupInitialTransmittedGrenadeVelocity( velocity );
	pJar->SetThrower( owner ); 

	pJar->SetGravity( BaseClass::GetGrenadeGravity() );
	pJar->SetFriction( BaseClass::GetGrenadeFriction() );
	pJar->SetElasticity( BaseClass::GetGrenadeElasticity() );

	pJar->SetTouch( &CVomitJarProjectile::BounceTouch );
	pJar->SetThink( &CVomitJarProjectile::DetonateThink );
	pJar->SetNextThink( gpGlobals->curtime + 2.0f );

	pJar->m_flDamage = 200;
	pJar->m_DmgRadius = 300.0f;
	pJar->ChangeTeam( owner->GetTeamNumber() );
	pJar->ApplyLocalAngularVelocityImpulse( angVelocity );	

	return pJar;
	};
#ifdef GAME_DLL
	if ( Named::CVomitJarProjectile_Create.m_Listener )
	{
		Vector position = input_position;
		QAngle angles = input_angles;
		Vector velocity = input_velocity;
		AngularImpulse angVelocity = input_angVelocity;
		return Named::CVomitJarProjectile_Create.Invoke( [&]() { return runOriginal( position, angles, velocity,
			angVelocity ); },
			nullptr, position, angles, velocity, angVelocity, owner );
	}
#endif
	return runOriginal( input_position, input_angles, input_velocity, input_angVelocity );
}


//-------------------------------------------------------------------------------------------------------------
void CVomitJarProjectile::Spawn( void )
{
	m_stillTimer.Invalidate();
	SetModel( VOMITJAR_MODEL );
	BaseClass::Spawn();
}


//-------------------------------------------------------------------------------------------------------------
void CVomitJarProjectile::Precache( void )
{
	PrecacheModel( VOMITJAR_MODEL );

	PrecacheScriptSound( "CedaJar.Explode" );

	PrecacheParticleSystem( VOMITJAR_EXPLOSION );

	BaseClass::Precache();
}


//-------------------------------------------------------------------------------------------------------------
void CVomitJarProjectile::BounceTouch( CBaseEntity *other )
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
		Detonate();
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
void CVomitJarProjectile::BounceSound( void )
{
	EmitSound( "GlassBottle.ImpactHard" );
}


//-------------------------------------------------------------------------------------------------------------
void CVomitJarProjectile::DetonateThink( void )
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
void CVomitJarProjectile::Detonate( void )
{
#ifdef GAME_DLL
	return Named::CVomitJarProjectile_Detonate.Invoke( [&]() -> void
	{
#endif
	const trace_t &hitTrace = GetTouchTrace();
	if ( hitTrace.surface.flags & SURF_SKY )
		return;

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

		//burnPos = tr.endpos;
		burnPos = hitTrace.endpos;
		splashNormal = tr.plane.normal;
	}
	else
	{
		// hit the world
		burnPos = hitTrace.endpos;
		splashNormal = hitTrace.plane.normal;
	}

	EmitSound( "CedaJar.Explode" );

	// Cover everything in vomit
	ExplodeVomit( burnPos, splashNormal );

	UTIL_Remove( this );
#ifdef GAME_DLL
	}, this );
#endif
}

ConVar vomitjar_radius( "vomitjar_radius", "110", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar vomitjar_radius_survivors( "vomitjar_radius_survivors", "0", FCVAR_CHEAT | FCVAR_REPLICATED );	// was 70

void CVomitJarProjectile::ExplodeVomit( Vector vecSrcIn, Vector vecNormal )
{
	// Like RadiusDamage but with vomit

	Vector vecSrc = vecSrcIn;
	vecSrc.z += 1;// in case grenade is lying on the ground

	CDisablePredictionFiltering sendToVomitingPlayer;

	trace_t tr;
	UTIL_TraceLine( vecSrcIn + vecNormal * 2, vecSrcIn, MASK_SOLID, NULL, COLLISION_GROUP_NONE, &tr );

	// This puts a blood decal at the end of the trace
	UTIL_BloodDecalTrace( &tr, BLOOD_COLOR_RED );

	// This puts some spray coming off of where the trace hit
	CEffectData	data;
	data.m_vOrigin = tr.endpos;
	data.m_vNormal = Vector(0,0,1);
	data.m_nEntIndex = tr.m_pEnt ? tr.m_pEnt->entindex() : 0;
	data.m_flMagnitude = 20.0f;
	DispatchEffect( "csblood", data );

	DispatchParticleEffect( VOMITJAR_EXPLOSION, tr.endpos, tr.endpos, vec3_angle );

	if ( !TerrorGameRules()->IsCurrentRoundActive() && TerrorGameRules()->IsSurvivalMode() )
	{
		// Don't spawn hordes before survival mode has started
		return;
	}

	//NDebugOverlay::Sphere( tr.endpos, vomitjar_radius.GetFloat(), 255, 0, 0, false, 2.0 );

	//NDebugOverlay::Sphere( tr.endpos, vomitjar_radius_survivors.GetFloat(), 255, 0, 0, false, 2.0 );

	const float flRadius = vomitjar_radius.GetFloat();
	const float flSurvivorRadius = vomitjar_radius_survivors.GetFloat();
	const float flSurvivorRadiusSq = flSurvivorRadius * flSurvivorRadius;

	int iEntsHit = 0;

	CBaseEntity *pEntity = NULL;

	// iterate on all entities in the vicinity.
	for ( CEntitySphereQuery sphere( vecSrc, flRadius ); ( pEntity = sphere.GetCurrentEntity() ) != NULL; sphere.NextEntity() )
	{
		CBaseCombatCharacter *pCombatCharacter = pEntity->MyCombatCharacterPointer();
		if ( !pCombatCharacter )
			continue;

		if ( IsASurvivorTeam( pCombatCharacter->GetTeamNumber() ) )
		{
			// must be inside vomitjar_radius_survivors
			if ( vecSrc.DistToSqr( pCombatCharacter->WorldSpaceCenter() ) > flSurvivorRadiusSq )
			{
				continue;
			}
		}

		if ( pCombatCharacter->m_takedamage != DAMAGE_NO )
		{
			// get the percentage of the target entity that is visible from the
			// explosion position.
			float visiblePercentage = CSGameRules()->GetAmountOfEntityVisible( vecSrc, pEntity );
			if ( visiblePercentage > 0.0 )
			{
				iEntsHit++;
				pCombatCharacter->OnHitByVomitJar( GetThrower() );
			}
		}

		if ( pCombatCharacter->IsA( ZOMBIE_TANK ) )
		{
			CTerrorPlayer *pTank = ToTerrorPlayer( pCombatCharacter );
			if ( pTank && !pTank->IsIncapacitated() )
			{
				IGameEvent * event = gameeventmanager->CreateEvent( "vomit_bomb_tank" );
				CBasePlayer *pPlayerThrower = ToBasePlayer( GetThrower() );
				if ( event && pPlayerThrower )
				{
					event->SetInt( "userid", pPlayerThrower->GetUserID() );
					gameeventmanager->FireEvent( event );
				}
			}
		}
	}

	if ( iEntsHit == 0 )
	{
		// wake up the horde if we didn't hit anyone
		TheNextBots().OnCharacterVomitedUpon( NULL );
	}

	// Create an entity that the commons will try to attack for the duration of the vomit at the endpos, once they run out of IT victims
	CBaseEntity *pTarget = CreateEntityByName( "info_goal_infected_chase" );
	if ( pTarget )
	{
		DispatchSpawn( pTarget );
		pTarget->Teleport( &vecSrc, &vec3_angle, &vec3_origin );

		variant_t emptyVariant;
		pTarget->AcceptInput( "Enable", this, this, emptyVariant, 0 );

		g_EventQueue.AddEvent( pTarget, "kill", 20, NULL, NULL );	
	}
}

#endif // GAME_DLL
