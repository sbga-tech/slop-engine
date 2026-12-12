//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#ifdef GAME_DLL
#include "namedpoints.h"
#endif

#include "weapons/grenadelauncher_projectile.h"
#include "particle_parse.h"
#include "effect_dispatch_data.h"

#ifdef CLIENT_DLL
#include "ragdollexplosionenumerator.h"
#include "c_te_effect_dispatch.h"
#else
#include "cs_player.h"
#include "soundent.h"
#include "gamematerial.h"
#include "te_effect_dispatch.h"
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

LINK_ENTITY_TO_CLASS( grenade_launcher_projectile, CGrenadeLauncher_Projectile );
PRECACHE_WEAPON_REGISTER( grenade_launcher_projectile );

IMPLEMENT_NETWORKCLASS_ALIASED( GrenadeLauncher_Projectile, DT_GrenadeLauncher_Projectile )
BEGIN_NETWORK_TABLE( CGrenadeLauncher_Projectile, DT_GrenadeLauncher_Projectile )
END_NETWORK_TABLE()


#ifdef CLIENT_DLL

#define GRENADELAUNCHER_TRAIL_EFFECT	"weapon_grenadelauncher_trail"

//--------------------------------------------------------------------------------------------------------
void CGrenadeLauncher_Projectile::OnNewParticleEffect( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect )
{
	if ( FStrEq( pszParticleName, GRENADELAUNCHER_TRAIL_EFFECT ) )
	{
		m_TrailEffect = pNewParticleEffect;
	}
}


//--------------------------------------------------------------------------------------------------------
void CGrenadeLauncher_Projectile::OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect )
{
	if ( m_TrailEffect == pParticleEffect )
	{
		m_TrailEffect = NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
bool CGrenadeLauncher_Projectile::Simulate( void )
{
	if ( !m_TrailEffect.IsValid() )
	{
		DispatchParticleEffect( GRENADELAUNCHER_TRAIL_EFFECT, PATTACH_ABSORIGIN_FOLLOW, this );
	}
	else
	{
		m_TrailEffect->SetSortOrigin( GetAbsOrigin() );
		m_TrailEffect->SetNeedsBBoxUpdate( true );
	}

	QAngle angles;
	VectorAngles( GetAbsVelocity(), angles );
	SetAbsAngles( angles );

	BaseClass::Simulate();
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: become visible
//-----------------------------------------------------------------------------
void CGrenadeLauncher_Projectile::ClientThink( void )
{
	g_pClientLeafSystem->EnableRendering( RenderHandle(), true );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : updateType - 
//-----------------------------------------------------------------------------
void CGrenadeLauncher_Projectile::OnDataChanged( DataUpdateType_t updateType )
{
	BaseClass::OnDataChanged( updateType );

	if ( updateType == DATA_UPDATE_CREATED )
	{
		SetNextClientThink( gpGlobals->curtime + 0.15 );
		g_pClientLeafSystem->EnableRendering( RenderHandle(), false );
	}
}

void ExplosionForceCallback( const CEffectData &data )
{
	ExplodeRagdollsInSphere( data.m_vOrigin, data.m_flRadius, data.m_flMagnitude );
}

DECLARE_CLIENT_EFFECT_BEGIN( ExplosionForce, ExplosionForceCallback )
DECLARE_CLIENT_EFFECT_END()

#else // GAME_DLL

ConVar grenadelauncher_damage( "grenadelauncher_damage", "400", FCVAR_CHEAT );
//ConVar grenadelauncher_force_gib( "grenadelauncher_force_gib", "1.0", FCVAR_CHEAT );
ConVar grenadelauncher_force_kill( "grenadelauncher_force_kill", "2000.0", FCVAR_CHEAT );
//ConVar grenadelauncher_radius_gib( "grenadelauncher_radius_gib", "0", FCVAR_CHEAT );
ConVar grenadelauncher_radius_kill( "grenadelauncher_radius_kill", "180", FCVAR_CHEAT );
ConVar grenadelauncher_radius_stumble( "grenadelauncher_radius_stumble", "250", FCVAR_CHEAT );
ConVar grenadelauncher_show_radius( "grenadelauncher_show_radius", "0", FCVAR_CHEAT );

//-------------------------------------------------------------------------------------------------------------
/**
* Create a projectile
*/
CGrenadeLauncher_Projectile *CGrenadeLauncher_Projectile::Create( const Vector &input_position,
	const QAngle &input_angles,
											   const Vector &input_velocity, const AngularImpulse &input_angVelocity,
											   CBaseCombatCharacter *owner, int iAdditionalDamageType /* = 0 */ )
{
	auto runOriginal = [&]( const Vector &position, const QAngle &angles, const Vector &velocity,
		const AngularImpulse &angVelocity ) -> CGrenadeLauncher_Projectile *
	{
	CGrenadeLauncher_Projectile *pProjectile = (CGrenadeLauncher_Projectile *)CBaseEntity::Create( "grenade_launcher_projectile", position, angles, owner );
	UTIL_LogPrintf( "CGrenadeLauncher_Projectile spawned at %f %f %f, velocity %f %f %f\n", position.x, position.y, position.z, velocity.x, velocity.y, velocity.z );

	pProjectile->SetDetonateTimerLength( 1.5 );
	pProjectile->SetAbsVelocity( velocity );
	pProjectile->SetupInitialTransmittedGrenadeVelocity( velocity );
	pProjectile->SetThrower( owner ); 

	pProjectile->SetGravity( BaseClass::GetGrenadeGravity() );
	pProjectile->SetFriction( BaseClass::GetGrenadeFriction() );
	pProjectile->SetElasticity( BaseClass::GetGrenadeElasticity() );

	pProjectile->SetTouch( &CGrenadeLauncher_Projectile::ExplodeTouch );

	pProjectile->m_flDamage = grenadelauncher_damage.GetFloat();
	pProjectile->m_DmgRadius = 0.0f;
	pProjectile->ChangeTeam( owner->GetTeamNumber() );
	pProjectile->ApplyLocalAngularVelocityImpulse( angVelocity );	

	//pProjectile->EmitSound( "Molotov.Throw" );
	//pProjectile->EmitSound( "Molotov.Loop" );

	pProjectile->m_iAdditionalDamageType = iAdditionalDamageType;

	return pProjectile;
	};
#ifdef GAME_DLL
	if ( Named::CGrenadeLauncher_Projectile_Create.m_Listener )
	{
		Vector position = input_position;
		QAngle angles = input_angles;
		Vector velocity = input_velocity;
		AngularImpulse angVelocity = input_angVelocity;
		return Named::CGrenadeLauncher_Projectile_Create.Invoke( [&]() { return runOriginal( position, angles,
			velocity, angVelocity ); },
			nullptr, position, angles, velocity, angVelocity, owner, iAdditionalDamageType );
	}
#endif
	return runOriginal( input_position, input_angles, input_velocity, input_angVelocity );
}

#define GRENADELAUNCHER_PROJECTILE_MODEL	"models/w_models/weapons/w_HE_grenade.mdl"

//-------------------------------------------------------------------------------------------------------------
void CGrenadeLauncher_Projectile::Spawn( void )
{
	m_stillTimer.Invalidate();
	SetModel( GRENADELAUNCHER_PROJECTILE_MODEL );
	BaseClass::Spawn();

	// Don't collide with survivors for the first bit of our life
	m_bCollideWithTeammates = false;

	SetThink( &CGrenadeLauncher_Projectile::CollideWithTeammatesThink );
	SetNextThink( gpGlobals->curtime + 0.15 );
}

//-------------------------------------------------------------------------------------------------------------
void CGrenadeLauncher_Projectile::CollideWithTeammatesThink( void )
{
	m_bCollideWithTeammates = true;
}

//-------------------------------------------------------------------------------------------------------------
void CGrenadeLauncher_Projectile::Precache( void )
{
	PrecacheModel( GRENADELAUNCHER_PROJECTILE_MODEL );

	BaseClass::Precache();
}

//-------------------------------------------------------------------------------------------------------------
void CGrenadeLauncher_Projectile::ExplodeTouch( CBaseEntity *pOther )
{
	if ( pOther->IsSolidFlagSet( FSOLID_TRIGGER | FSOLID_VOLUME_CONTENTS ) )
	{
		// Don't hit weapons lying around on the floor (which have a trigger volume but are physical)
		if ( pOther->GetCollisionGroup() != COLLISION_GROUP_WEAPON )
			return;
	}

	const trace_t &hitTrace = GetTouchTrace();
	if ( hitTrace.surface.flags & SURF_SKY )
	{
		UTIL_Remove( this );
		return;
	}

	BaseClass::ExplodeTouch( pOther );	
}

//-------------------------------------------------------------------------------------------------------------
void CGrenadeLauncher_Projectile::Explode( trace_t *pTrace, int bitsDamageType )
{	
#ifdef GAME_DLL
	return Named::CGrenadeLauncher_Projectile_Explode.Invoke( [&]() -> void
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
				DispatchParticleEffect( "weapon_grenadelauncher_water", waterTrace.startpos, vec3_angle );
				DispatchParticleEffect( "weapon_grenadelauncher_water_splash", waterTrace.startpos, vec3_angle );
			}
			else
			{
				DispatchParticleEffect( "weapon_grenadelauncher_water", waterTrace.endpos, vec3_angle );
				DispatchParticleEffect( "weapon_grenadelauncher_water_splash", waterTrace.endpos, vec3_angle );
			}
		}
		else
		{
			DispatchParticleEffect( "weapon_grenadelauncher_water", trace.endpos, vec3_angle );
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
				DispatchParticleEffect( "weapon_grenadelauncher_dirt", trace.endpos, vec3_angle );
				break;
			default:
				DispatchParticleEffect( "weapon_grenadelauncher", trace.endpos, vec3_angle );
			}
		}
		else
		{
			DispatchParticleEffect( "weapon_grenadelauncher", start, vec3_angle );
		}
	}
	else
	{
		DispatchParticleEffect( "weapon_grenadelauncher", start, vec3_angle );
	}

	SetModelName( NULL_STRING );//invisible
	AddSolidFlags( FSOLID_NOT_SOLID );

	m_takedamage = DAMAGE_NO;

	// Pull out of the wall a bit
	if ( pTrace->fraction != 1.0 )
	{
		SetAbsOrigin( pTrace->endpos + (pTrace->plane.normal * 0.6) );
	}

	CSoundEnt::InsertSound ( SOUND_COMBAT, GetAbsOrigin(), BASEGRENADE_EXPLOSION_VOLUME, 3.0 );

	EmitSound( "GrenadeLauncher.Explode" );

	Vector vecOrigin = GetAbsOrigin();
	CBaseCombatCharacter *pThrower = GetThrower();

	// Use the thrower's position as the reported position
	Vector vecReported = pThrower ? pThrower->GetAbsOrigin() : vec3_origin;

	/*
	//-----------------------------
	// Gib damage in a small radius - currently 0 radius
	CTakeDamageInfo gibDamage( this, pThrower, vec3_origin, vecOrigin, m_flDamage, bitsDamageType | DMG_FULLGIB, 0, &vecReported );

	// Direction will be fixed up by RadiusDamage
	gibDamage.SetDamagePosition( vecOrigin );
	gibDamage.SetDamageForce( Vector( grenadelauncher_force_gib.GetFloat(), 0, 0 ) );
	gibDamage.SetDamageCustom( TERROR_DMG_CUSTOM_GRENADELAUNCHER );

	RadiusDamage( gibDamage, vecOrigin, grenadelauncher_radius_gib.GetFloat(), CLASS_NONE, NULL );
	*/


	//-----------------------------
	// kill, force ragdolls in the middle radius
	CTakeDamageInfo killDamage( this, pThrower, vec3_origin, vecOrigin, m_flDamage, bitsDamageType | DMG_FULLGIB, 0, &vecReported );

	// Direction will be fixed up by RadiusDamage
	killDamage.SetDamagePosition( vecOrigin );
	killDamage.SetDamageForce( Vector( grenadelauncher_force_kill.GetFloat(), 0, 0 ) );
	killDamage.SetDamageCustom( TERROR_DMG_CUSTOM_GRENADELAUNCHER );

	RadiusDamage( killDamage, vecOrigin, grenadelauncher_radius_kill.GetFloat(), CLASS_NONE, NULL );

	CEffectData data;
	data.m_vOrigin = vecOrigin;
	data.m_flRadius = grenadelauncher_radius_kill.GetFloat();

	// unfortunately the client scales all of the forces with some separate tuning.  So we need to scale the inputs here.
	data.m_flMagnitude = grenadelauncher_force_kill.GetFloat() * 0.1;
	DispatchEffect( "ExplosionForce", data );

	//-----------------------------
	// 'stun' zombies in the outer radius

	float flDamage = 1.0f;
	int iDamageType = DMG_STUMBLE;

	if ( m_iAdditionalDamageType & DMG_BURN )
	{
		iDamageType |= DMG_BURN;
	}

	if ( m_iAdditionalDamageType & DMG_BLAST )
	{
		// nothing for now. Could make a mega-explosion
	}

	CTakeDamageInfo stunDamage( this, pThrower, vec3_origin, vecOrigin, flDamage, iDamageType, 0, &vecReported );
	stunDamage.SetDamageCustom( TERROR_DMG_CUSTOM_GRENADELAUNCHER );
	RadiusDamage( stunDamage, vecOrigin, grenadelauncher_radius_stumble.GetFloat(), CLASS_NONE, NULL );

	//-----------------------------	
	if ( grenadelauncher_show_radius.GetBool() )
	{
		//NDebugOverlay::Sphere( vecOrigin, vec3_angle, grenadelauncher_radius_gib.GetFloat(), 255, 0, 0, 100, false, 3.0f );
		NDebugOverlay::Sphere( vecOrigin, vec3_angle, grenadelauncher_radius_kill.GetFloat(), 0, 0, 255, 100, false, 3.0f );
		NDebugOverlay::Sphere( vecOrigin, vec3_angle, grenadelauncher_radius_stumble.GetFloat(), 0, 255, 0, 100, false, 3.0f );	
	}

	UTIL_DecalTrace( pTrace, "Scorch" );

	SetThink( &CBaseGrenade::SUB_Remove );
	SetNextThink( gpGlobals->curtime );

	SetTouch( NULL );
	SetSolid( SOLID_NONE );
	
	AddEffects( EF_NODRAW );
	SetAbsVelocity( vec3_origin );
#ifdef GAME_DLL
	}, this, pTrace, bitsDamageType );
#endif
}

#endif // GAME_DLL
