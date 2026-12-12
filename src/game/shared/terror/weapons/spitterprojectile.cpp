//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Projectile for the spitter special infected
//
// $NoKeywords: $
//=====================================================================================//
#include "cbase.h"
#ifdef GAME_DLL
#include "serverhooks.h"
static ServerHooks::CNamedPoint s_CSpitterProjectile_Detonate( "CSpitterProjectile::Detonate",
	ServerHooks::Type::Entity, ServerHooks::Type::Void );
static ServerHooks::CNamedPoint s_SpitSolidMask( "CSpitterProjectile::PhysicsSolidMaskForEntity",
	ServerHooks::Type::Entity, ServerHooks::Type::Int );
#endif
#ifdef GAME_DLL
#include "zoneswitches.h"
#endif

#include "weapons/spitterprojectile.h"

#ifdef CLIENT_DLL
#include "particle_parse.h"
#include "c_cs_player.h"
#else
#include "cs_player.h"
#include "smoke_trail.h"
#include "effects/inferno.h"
#include "terrorplayer.h"
#include "terrorgamerules.h"
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

#if defined( GAME_DLL )
ConVar z_spit_detonate_delay( "z_spit_detonate_delay", "0.1", FCVAR_CHEAT );
#endif

#ifdef CLIENT_DLL


IMPLEMENT_CLIENTCLASS_DT( C_SpitterProjectile, DT_SpitterProjectile, CSpitterProjectile )
END_RECV_TABLE()


//--------------------------------------------------------------------------------------------------------
void C_SpitterProjectile::OnNewParticleEffect( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect )
{
	if ( FStrEq( pszParticleName, "spitter_projectile" ) )
	{
		m_trailParticleEffect = pNewParticleEffect;
	}
}


//--------------------------------------------------------------------------------------------------------
void C_SpitterProjectile::OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect )
{
	if ( m_trailParticleEffect == pParticleEffect )
	{
		m_trailParticleEffect = NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
bool C_SpitterProjectile::Simulate( void )
{
	if ( !m_trailParticleEffect.IsValid() )
	{
		DispatchParticleEffect( "spitter_projectile", PATTACH_ABSORIGIN_FOLLOW, this );
	}
	else
	{
		m_trailParticleEffect->SetSortOrigin( GetAbsOrigin() );
		m_trailParticleEffect->SetNeedsBBoxUpdate( true );
	}

	BaseClass::Simulate();
	return true;
}


#else // GAME_DLL


//--------------------------------------------------------------------------------------------------------
#define SPIT_MODEL "models/infected/limbs/exploded_boomer_steak1.mdl"


LINK_ENTITY_TO_CLASS( spitter_projectile, CSpitterProjectile );
PRECACHE_WEAPON_REGISTER( spitter_projectile );

IMPLEMENT_SERVERCLASS_ST( CSpitterProjectile, DT_SpitterProjectile )
END_SEND_TABLE()

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void CSpitterProjectile::Spawn( void )
{
	m_stillTimer.Invalidate();
	SetModel( SPIT_MODEL );
	BaseClass::Spawn();
}


//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void CSpitterProjectile::Precache( void )
{
	PrecacheModel( SPIT_MODEL );

	PrecacheScriptSound( "Flies.Swarm" );
	PrecacheScriptSound( "SpitProjectile.Bounce" );
	PrecacheParticleSystem( "spitter_projectile" );

	BaseClass::Precache();
}


//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void CSpitterProjectile::BounceTouch( CBaseEntity *other )
{
	if ( other->IsSolidFlagSet( FSOLID_TRIGGER | FSOLID_VOLUME_CONTENTS ) )
	{
		// Don't hit weapons lying around on the floor (which have a trigger volume but are physical)
		if ( other->GetCollisionGroup() != COLLISION_GROUP_WEAPON )
			return;
	}

	// don't hit the guy that launched this grenade
	if ( other == GetThrower() )
		return;

	if ( IsASurvivorTeam( other->GetTeamNumber() ) )
	{
		// Drop to the ground here and burst.
		AddEffects( EF_NODRAW );
		SetAbsOrigin( other->GetAbsOrigin() );
		Detonate();
		return;
	}

	if ( other->GetTeamNumber() == TEAM_ZOMBIE )
	{
		// Don't hit other specials
		if ( IsA( ZOMBIE_NORMAL ) == false )
			return;
	}

	// Let gravity affect us now.
	SetMoveType( MOVETYPE_FLYGRAVITY, MOVECOLLIDE_FLY_BOUNCE );

	if( FClassnameIs( other, "func_breakable" ) )
	{
		return;
	}

	if( FClassnameIs( other, "func_breakable_surf" ) )
	{
		return;
	}

	const trace_t &hitTrace = GetTouchTrace();

	if ( !(GetFlags() & FL_ONGROUND) )
	{
		// play bounce sound
		BounceSound();
	}

	if ( hitTrace.plane.normal.z < 0.0f )
	{
		// we hit the bottom of something.  Drop down?
		Vector vel( GetAbsVelocity() );
		vel *= 0.5f;
		vel.z = -10.0f;
		SetAbsVelocity( vel );
	}
	else if( hitTrace.plane.normal.z > 0.5f )
	{
		// This surface is flat enough to burst on.
		Detonate();
	}
}


//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void CSpitterProjectile::BounceSound( void )
{
	EmitSound( "SpitProjectile.Bounce" );
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void CSpitterProjectile::DetonateThink( void )
{
	if ( gpGlobals->curtime - m_flTimeFired >= 1.0f && m_flTimeFired != -1.0f )
	{
		// Enforce maximum range by making the projectile fall.
		// Let gravity affect us now.
		SetMoveType( MOVETYPE_FLYGRAVITY, MOVECOLLIDE_FLY_BOUNCE );

		// Slow down, there
		Vector vecVelocity = GetAbsVelocity();
		vecVelocity.x *= 0.3f;
		vecVelocity.y *= 0.3f;
		// Don't fiddle with z.
		SetAbsVelocity( vecVelocity );

		// Don't repeat this.
		m_flTimeFired = -1.0f;
	}

	if ( GetAbsVelocity().IsLengthGreaterThan( 5.0f ) )
	{
		m_stillTimer.Invalidate();
	}
	else if ( !m_stillTimer.HasStarted() )
	{
		m_stillTimer.Start();
	}

	const float StillDetonateTime = z_spit_detonate_delay.GetFloat();
	if ( m_stillTimer.HasStarted() && m_stillTimer.GetElapsedTime() > StillDetonateTime )
	{
		Detonate();
	}
	else
	{
		SetNextThink( gpGlobals->curtime + 0.1f );
	}
}

class SpitImpactMusic
{
public:
	SpitImpactMusic( int entindex )
	{
		m_entindex = entindex;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( player->IsAlive() && player->IsOnASurvivorTeam() )
		{
			player->GetMusic()->OnSpitterSpit( m_entindex );
		}
		return true;
	}

	int m_entindex;
};

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
unsigned int CSpitterProjectile::PhysicsSolidMaskForEntity( void ) const
{
	return s_SpitSolidMask.Invoke( [&]() { return BaseClass::PhysicsSolidMaskForEntity() & ~CONTENTS_GRATE; }, this );
}

void CSpitterProjectile::Detonate( void )
{
#ifdef GAME_DLL
	return s_CSpitterProjectile_Detonate.Invoke( [&]() -> void
	{
#endif
	//BaseClass::Detonate();

	const trace_t &hitTrace = GetTouchTrace();
	if ( hitTrace.surface.flags & SURF_SKY )
		return;

	Vector burnPos, splashNormal;

	CBaseEntity *pPlatform = NULL;
	TerrorNavArea *pArea = static_cast<TerrorNavArea *>( TheNavMesh->GetNearestNavArea( GetAbsOrigin() ) );
	bool bInSafeRoom = ( pArea && pArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) );

	// if survivors haven't left the safe room yet, then don't allow spitting in there
	if ( bInSafeRoom && !CTerrorGameRules::IsSurvivalMode() && !CTerrorGameRules::IsScavengeMode() && !TheDirector->HasAnySurvivorLeftSafeArea() )
	{
		UTIL_Remove( this );
		return;
	}

	if ( !hitTrace.DidHitWorld() )
	{
		// hit an object or player - find the world normal they are standing on and use it
		// find the ground and surface normal
		trace_t tr;
		const int mask = MASK_SOLID_BRUSHONLY | ( g_Zone.DetonationMask ? CONTENTS_MONSTER : 0 );
		UTIL_TraceLine( GetAbsOrigin() + Vector( 0, 0, 10 ), GetAbsOrigin() + Vector( 0, 0, -999999.9f ),
						mask, this, COLLISION_GROUP_NONE, &tr );

		if ( tr.surface.flags & SURF_SKY )
		{
			return;
		}

		// Stick to anything inanimate.
		if( tr.m_pEnt != NULL && !tr.m_pEnt->IsWorld() )
		{
			pPlatform = tr.m_pEnt;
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

	CInsectSwarm *inferno = (CInsectSwarm *)CBaseEntity::Create( "insect_swarm", burnPos, QAngle( 0, 0, 0 ), GetThrower() );
	if( pPlatform != NULL )
	{
		inferno->SetParent( pPlatform );
	}

	inferno->StartBurning( burnPos, splashNormal, vec3_origin );

	// make spit smaller in the safe rooms
	if ( bInSafeRoom && !CTerrorGameRules::IsSurvivalMode() && !CTerrorGameRules::IsScavengeMode() )
	{
		inferno->SetMaxFlames( 2 );
	}

	SpitImpactMusic spitMusic( inferno->entindex() );
	ForEachSurvivor( spitMusic );

	// Broadcast the event
	CCSPlayer *pPlayer = ToCSPlayer(GetThrower());
	if ( pPlayer )
	{
		IGameEvent * event = gameeventmanager->CreateEvent( "spit_burst" );
		if ( event )
		{
			event->SetInt( "userid", pPlayer->GetUserID() );
			event->SetInt( "subject", inferno->entindex() );
			gameeventmanager->FireEvent( event );
		}
	}

	UTIL_Remove( this );
#ifdef GAME_DLL
	}, this );
#endif
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
CSpitterProjectile *CSpitterProjectile::Create( const Vector &position, const QAngle &angles, 
											   const Vector &velocity, const AngularImpulse &angVelocity, 
											   CBaseCombatCharacter *owner )
{
	CSpitterProjectile *pSpitBall = (CSpitterProjectile *)CBaseEntity::Create( "spitter_projectile", position, angles, owner );
	UTIL_LogPrintf( "Spitter projectile spawned at %f %f %f, velocity %f %f %f\n", position.x, position.y, position.z, velocity.x, velocity.y, velocity.z );

	pSpitBall->SetDetonateTimerLength( 1.5 );
	pSpitBall->SetAbsVelocity( velocity );
	pSpitBall->SetupInitialTransmittedGrenadeVelocity( velocity );
	pSpitBall->SetThrower( owner ); 

	pSpitBall->SetMoveType( MOVETYPE_FLY, MOVECOLLIDE_FLY_BOUNCE );
	pSpitBall->SetFriction( BaseClass::GetGrenadeFriction() );
	pSpitBall->SetElasticity( 0.75f );

	pSpitBall->SetTouch( &CSpitterProjectile::BounceTouch );
	pSpitBall->SetThink( &CSpitterProjectile::DetonateThink );
	pSpitBall->SetNextThink( gpGlobals->curtime + 0.1f );

	pSpitBall->m_flDamage = 200;
	pSpitBall->m_DmgRadius = 300.0f;
	pSpitBall->ChangeTeam( owner ? owner->GetTeamNumber() : TEAM_ZOMBIE );
	pSpitBall->ApplyLocalAngularVelocityImpulse( angVelocity );	

	pSpitBall->m_flTimeFired = gpGlobals->curtime;

	return pSpitBall;
}

#endif // GAME_DLL
