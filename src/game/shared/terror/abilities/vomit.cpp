// Vomit.cpp
// The Boomer ability to vomit out a stream that blinds and attracts enemies
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"
#ifdef GAME_DLL
#include "namedpoints.h"
#endif

#include "vomit.h"
#include "datacache/imdlcache.h"
#include "in_buttons.h"

#ifdef CLIENT_DLL 
	#include "clientterrorplayer.h"
	#include "input.h"
	#include "effect_dispatch_data.h"
	#include "c_te_effect_dispatch.h"
	#include "sharedfunctorutils.h"
	#include "debugoverlay_shared.h"
	#include "rumble_shared.h"
	#include "c_rumble.h"
#else
	#include "terrorplayer.h"
	#include "weapons/terrorweapon.h"
	#include "te_effect_dispatch.h"
	#include "particle_system.h"
	#include "player_lagcompensation.h"
	#include "functorutils.h"
#endif

#include "particle_parse.h"
#include "terrorgamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar ZombieVomitInterval( "z_vomit_interval", "30", FCVAR_CHEAT | FCVAR_REPLICATED, "How often a puker can puke." );	
ConVar ZombieVomitDuration( "z_vomit_duration", "1.5", FCVAR_CHEAT | FCVAR_REPLICATED, "How long a puker continuously pukes for." );	
ConVar ZombieVomitFatigue( "z_vomit_fatigue", "3000", FCVAR_CHEAT | FCVAR_REPLICATED, "Stamina impact of puking. High number will pin in place for a long time, lower will just slow." );	
ConVar ZombieVomitRange( "z_vomit_range", "300", FCVAR_CHEAT | FCVAR_REPLICATED );
#ifdef CLIENT_DLL
ConVar ZombieVomitTargetRange( "z_vomit_target_range", "280", FCVAR_CHEAT );
ConVar ZombieVomitTargetDot( "z_vomit_target_dot", "0.6", FCVAR_CHEAT );
#endif

ConVar ZombieVomitSlideRate( "z_vomit_slide_rate", "0.1", FCVAR_CHEAT | FCVAR_REPLICATED, "Percentage of screen height per second" );
ConVar ZombieVomitSlideMult( "z_vomit_slide_mult", "0.5", FCVAR_CHEAT | FCVAR_REPLICATED, "Multiplier for second texture slide rate" );
ConVar ZombieVomitFadeStart( "z_vomit_fade_start", "5", FCVAR_CHEAT | FCVAR_REPLICATED, "When the vomit starts to fade away" );
ConVar ZombieVomitFadeDuration( "z_vomit_fade_duration", "5", FCVAR_CHEAT | FCVAR_REPLICATED, "How long the fade takes" );

ConVar	z_vomit_debug("z_vomit_debug", "0", FCVAR_CHEAT | FCVAR_REPLICATED, "Visualize the vomit damage." );

#ifdef GAME_DLL
ConVar  z_vomit_velocity( "z_vomit_velocity", "1700.0", FCVAR_CHEAT, "Initial velocity of vomit damage entities." );
ConVar	z_vomit_drag("z_vomit_drag", "0.89", FCVAR_CHEAT, "Air drag of vomit damage entities." );
ConVar	z_vomit_float("z_vomit_float", "-130.0", FCVAR_CHEAT, "Upward float velocity of vomit damage entities." );
ConVar  z_vomit_lifetime("z_vomit_lifetime", "0.5", FCVAR_CHEAT, "Time to live of vomit damage entities." );
ConVar  z_vomit_vecrand("z_vomit_vecrand", "0.05", FCVAR_CHEAT, "Random vector added to initial velocity of vomit damage entities." );
ConVar  z_vomit_boxsize("z_vomit_boxsize", "1.0", FCVAR_CHEAT, "Size of vomit damage entities." );
ConVar  z_vomit_maxdamagedist("z_vomit_maxdamagedist", "350.0", FCVAR_CHEAT, "Maximum damage distance for vomit." );
ConVar  z_vomit_velocityfadestart("z_vomit_velocityfadestart", ".3", FCVAR_CHEAT, "Time at which attacker's velocity contribution starts to fade." );
ConVar  z_vomit_velocityfadeend("z_vomit_velocityfadeend", ".5", FCVAR_CHEAT, "Time at which attacker's velocity contribution finishes fading." );

#define VERSUS_VOMIT_VELOCITY 2100
#define VERSUS_VOMIT_FLOAT	-110
#define VERSUS_VOMIT_LIFETIME 0.5
#define VERSUS_VOMIT_DRAG 0.86

class CVomitParticle : public CBaseEntity
{
	DECLARE_CLASS( CVomitParticle, CBaseEntity );
public:

	virtual void Spawn( void );

public:
	static CVomitParticle *Create( const Vector &vecOrigin, const QAngle &vecAngles, CBaseEntity *ability, CTerrorPlayer *boomer );

	void FlyThink( void );
	void OnCollide( CBaseEntity *pOther );
	virtual unsigned int PhysicsSolidMaskForEntity( void ) const;
	virtual void ResolveFlyCollisionCustom( trace_t &trace, Vector &vecVelocity );

protected:
	Vector					m_vecBaseVelocity;		// base velocity vector of the vomit (ignoring rise effect)
	Vector					m_vecAttackerVelocity;	// velocity of attacking player at time vomit was fired
	float					m_flTimeRemove;			// time at which the vomit should be removed
	CUtlVector<EHANDLE>		m_hITPlayers;			// list of entities this vomit has burnt
	EHANDLE					m_hAttacker;			// attacking player
	Vector					m_previousPosition;
private:
};

void OnVomitCollide( CTerrorPlayer *pAttacker, CBaseEntity *pOther, CBaseEntity *pVomit, int iTeamNumber, Vector vVelocity, Vector vOrigin );

#endif

#define MASK_VOMIT (MASK_SOLID & ~CONTENTS_GRATE)

IMPLEMENT_NETWORKCLASS_ALIASED( Vomit, DT_AbilityVomit )

BEGIN_NETWORK_TABLE( CVomit, DT_AbilityVomit )
#if !defined( CLIENT_DLL )
	SendPropBool( SENDINFO( m_isSpraying ) ),
	SendPropDataTable( SENDINFO_DT( m_attackDuration ), &REFERENCE_SEND_TABLE(DT_CountdownTimer) ),
	SendPropDataTable( SENDINFO_DT( m_nextSpray ), &REFERENCE_SEND_TABLE(DT_CountdownTimer) ),
#else
	RecvPropBool( RECVINFO( m_isSpraying ) ),
	RecvPropDataTable( RECVINFO_DT( m_attackDuration ), 0, &REFERENCE_RECV_TABLE(DT_CountdownTimer) ),
	RecvPropDataTable( RECVINFO_DT( m_nextSpray ), 0, &REFERENCE_RECV_TABLE(DT_CountdownTimer) ),
#endif
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CVomit )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( ability_vomit, CVomit );

#ifndef CLIENT_DLL
PRECACHE_REGISTER( ability_vomit );
BEGIN_DATADESC( CVomit )
END_DATADESC()
#endif

//-----------------------------------------------------------------------------------------------------------
CVomit::CVomit()
{
	m_isSpraying = false;

#ifdef GAME_DLL
	ChangeTeam( TEAM_ZOMBIE );
#endif
}

//-----------------------------------------------------------------------------------------------------------
CVomit::~CVomit()
{
#ifdef GAME_DLL
	MDLCACHE_CRITICAL_SECTION();
#endif
}

//-----------------------------------------------------------------------------------------------------------
void CVomit::OnCreate( CTerrorPlayer *owner )
{	
	// This ability starts fully-charged
	StartActivationTimer( 0.0f );

	BaseClass::OnCreate( owner );
}


//--------------------------------------------------------------------------------------------------------
int CVomit::GetButton( void ) const
{
	return IN_ATTACK;
}


//--------------------------------------------------------------------------------------------------------
void CVomit::Precache( void )
{
	BaseClass::Precache();

#ifdef GAME_DLL
	PrecacheScriptSound( "Vomit.Use" );
	PrecacheScriptSound( "Vomit.Cancel" );
	PrecacheEffect( "startvomit" );
	PrecacheEffect( "stopvomit" );
#endif
}


//--------------------------------------------------------------------------------------------------------
bool CVomit::IsAbilityReadyToFire( void ) const
{
	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
		return false;

	if ( owner->IsGhost() )
		return false;

	if( owner->m_nButtons & IN_ATTACK2 )
		return false;// Can't barf with attack held.

	if ( owner->GetStaggerDir() )
		return false;

	if ( owner->GetGroundEntity() == NULL )
		return false;	// must be on ground

	return BaseClass::IsAbilityReadyToFire();
}


//-----------------------------------------------------------------------------------------------------------
void CVomit::ActivateAbility()
{
#ifdef GAME_DLL
	return Named::CVomit_ActivateAbility.Invoke( [&]() -> void
	{
#endif
	if( !IsAbilityReadyToFire() )
		return;

	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
		return;

	m_isSpraying = true;
	StartVomitEffect();
	m_attackDuration.Start( ZombieVomitDuration.GetFloat() );
	m_nextSpray.Start( 0.25f );

	StartActivationTimer( ZombieVomitInterval.GetFloat() );


	owner->EmitSound( "Vomit.Use" );
#ifdef CLIENT_DLL
	RumbleEffect( XBX_GetActiveUserId(), RUMBLE_L4D_BOOMER_VOMIT, 0, RUMBLE_FLAG_RESTART );
#endif

	owner->DoAnimationEvent( PLAYERANIMEVENT_FIRE_GUN_SECONDARY );
	CWeaponCSBase *weapon = owner->GetActiveCSWeapon();
	if ( weapon )
	{
		weapon->SendWeaponAnim( ACT_VM_VOMIT );
	}

#ifndef CLIENT_DLL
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

	UpdateAbility();
#ifdef GAME_DLL
	}, this );
#endif
}

//-----------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
void CVomit::Operator_HandleAnimEvent( animevent_t *pEvent, CBaseCombatCharacter *pOperator )
{
	if ( (pEvent->type & AE_TYPE_NEWEVENTSYSTEM) && (pEvent->type & AE_TYPE_SERVER) )
	{
		if ( pEvent->event == AE_ATTACK_HIT )
		{
		//	m_nextSpray.Start( 0.0f );
			return;
		}
		else if ( pEvent->event == AE_ATTACK_END )
		{
			//m_attackDuration.Invalidate(); // this will cause the vomit to stop next UpdateAbility
			return;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CVomit::OnStunned( float duration )
{
	CTerrorPlayer *owner = GetOwner();
	if (!owner)
	{
		return;
	}

	if ( m_isSpraying )
	{
		owner->m_flStamina = 0.0f;
		m_isSpraying = false;
		StopVomitEffect();
		m_nextSpray.Invalidate();
		m_attackDuration.Invalidate();
		StartActivationTimer( ZombieVomitInterval.GetFloat() );// Client needs to know readiness too.
		owner->EmitSound( "Vomit.Cancel" );

		// We need to remove in-flight particles to prevent a Vomit Stop award and an IT seconds later.
		// Just cleaning up all vomit particles on the assumption that we only have one boomer active.
		CBaseEntity *vomitParticle = NULL;
		while ( (vomitParticle = gEntList.FindEntityByClassname( vomitParticle, "vomit_particle" )) != NULL )
		{
			UTIL_Remove( vomitParticle );
		}

		return;
	}

	SetSupressionTimer( duration );
}

//--------------------------------------------------------------------------------------------------------
unsigned int CVomit::PhysicsSolidMaskForEntity( void ) const
{
#ifdef GAME_DLL
	return Named::CBaseEntity_PhysicsSolidMaskForEntity.Invoke( [&]() -> unsigned
	{
#endif
	return MASK_VOMIT;
#ifdef GAME_DLL
	}, this );
#endif
}

#endif

//-----------------------------------------------------------------------------------------------------------
bool CVomit::IsActive( void ) const
{
	return m_isSpraying;
}

//-----------------------------------------------------------------------------------------------------------
void CVomit::UpdateAbility()
{
	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
	{
		return;
	}

	if ( !m_isSpraying )
	{
		return;
	}

	if ( m_attackDuration.IsElapsed() )
	{
#ifdef GAME_DLL
		owner->m_flStamina = 0.0f;
#endif
		m_isSpraying = false;
		StopVomitEffect();
		m_nextSpray.Invalidate();
		m_attackDuration.Invalidate();
		StartActivationTimer( ZombieVomitInterval.GetFloat() );// Client needs to know readiness too.
		return;
	}

#ifdef GAME_DLL
	// freeze the player in place while spraying
	owner->m_flStamina = ZombieVomitFatigue.GetFloat();

	if ( gpGlobals->frametime == 0.0f )
		return;

	if ( !owner->IsBot() )
	{
		lagcompensation->StartLagCompensation( owner, LAG_COMPENSATE_BOUNDS );

		if ( m_nextSpray.IsElapsed() )
		{
			Vector vecForward, vecRight, vecUp;
			AngleVectors( owner->EyeAngles(), &vecForward, &vecRight, &vecUp );

			Vector vOrigin = owner->EyePosition();
			Vector vVelocity = vec3_origin;

			float velocity = VERSUS_VOMIT_VELOCITY;
			vVelocity = vecForward * velocity;
			vVelocity += RandomVector( -velocity * z_vomit_vecrand.GetFloat(), velocity * z_vomit_vecrand.GetFloat() );
			
			float flTimeRemove = VERSUS_VOMIT_LIFETIME * random->RandomFloat( 0.9, 1.1 );
			float flTime = 0.0f;

			while ( true )
			{
				Vector vOldOrigin = vOrigin;
				vOrigin = vOrigin + vVelocity * gpGlobals->frametime;

				flTime += gpGlobals->frametime;

				if ( flTime > flTimeRemove )
					break;

				// Reduce our base velocity by the air drag constant
				vVelocity *= VERSUS_VOMIT_DRAG;

				// Add our float upward velocity
				vVelocity = vVelocity + Vector( 0, 0, VERSUS_VOMIT_FLOAT );

				if ( z_vomit_debug.GetBool() )
				{
					NDebugOverlay::Line( vOldOrigin, vOrigin, 0, 255, 0, true, 5 );
				}

				trace_t trace;
				int mask = PhysicsSolidMaskForEntity();

				// Pretty sure this code is pz boomer only, masking it with versus check to be safe.
				// This tracefilter ignores collision with common infected.
				ITraceFilter *pFilter;
				CTraceFilterSimpleList filterSimple( COLLISION_GROUP_NONE );
				CTraceFilterSimpleNoInfectedTeamOrGhosts filterNoInfected( COLLISION_GROUP_NONE );
				if ( CTerrorGameRules::HasPlayerControlledZombies() )
				{
					filterNoInfected.AddEntityToIgnore( this );
					filterNoInfected.AddEntityToIgnore( owner );
					pFilter = &filterNoInfected;
				}
				else
				{
					filterSimple.AddEntityToIgnore( this );
					filterSimple.AddEntityToIgnore( owner );
					pFilter = &filterSimple;
				}

				UTIL_TraceLine( vOldOrigin, vOrigin, mask, pFilter, &trace );

				if ( trace.fraction < 1.0f && trace.m_pEnt != NULL )
				{
					if ( z_vomit_debug.GetBool() )
					{
						NDebugOverlay::Line( vOldOrigin, vOrigin, 255, 100, 0, true, 10 );
					}

					OnVomitCollide( owner, trace.m_pEnt, NULL, owner->GetTeamNumber(), vVelocity, vOrigin );
					break;
				}
			}
		}

		lagcompensation->FinishLagCompensation( owner );

	}
	else
	{
		if ( m_nextSpray.IsElapsed() )
		{
			// create the vomit entity
			CVomitParticle::Create( owner->EyePosition(), owner->EyeAngles(), this, owner );
		}
	}

#endif
}

CTerrorPlayer *CVomit::FindVomitTarget( void ) const
{
	CTerrorPlayer *owner = GetOwner();
	if (!owner)
	{
		return NULL;
	}

	const float range = ZombieVomitRange.GetFloat();

	Vector eyes = owner->EyePosition();
	Vector forward;
	owner->EyeVectors( &forward );

	trace_t tr;
	int mask = MASK_VOMIT|CONTENTS_DEBRIS|CONTENTS_HITBOX;
	MDLCACHE_CRITICAL_SECTION();
	UTIL_TraceLine( eyes, eyes + forward * range, mask, owner, COLLISION_GROUP_NONE, &tr );

	const float rayExtension = 40.0f;
	CTraceFilterSimple filter( owner, COLLISION_GROUP_NONE );
	UTIL_ClipTraceToPlayers( eyes, eyes + forward * range + forward * rayExtension, mask, &filter, &tr );

	if ( tr.m_pEnt && tr.m_pEnt->IsPlayer() )
	{
		CTerrorPlayer *target = ToTerrorPlayer( tr.m_pEnt );
		if ( target && target->IsOnASurvivorTeam() )
		{
			// must have clear line of sight
			trace_t losTrace;
			Vector targetEyePos = target->EyePosition();
			UTIL_TraceLine( eyes, targetEyePos, MASK_VOMIT, owner, COLLISION_GROUP_NONE, &losTrace );

			if ( losTrace.fraction == 1.0f  ||  losTrace.m_pEnt == target)
			{
				return target;
			}
		}
	}

	return NULL;
}

//-----------------------------------------------------------------------------------------------------------
bool CVomit::HasAbilityTarget() const
{
	return NULL;
}

//--------------------------------------------------------------------------------------------------
void CVomit::StartVomitEffect( void )
{
#ifdef GAME_DLL
	if( GetOwner() == NULL )
		return;

	CDisablePredictionFiltering sendToVomitingPlayer;

	CEffectData data;
	data.m_nEntIndex = GetOwner()->entindex();
	data.m_vOrigin = GetOwner()->EyePosition();
	DispatchEffect( "startvomit", data );
#endif
}

//--------------------------------------------------------------------------------------------------
void CVomit::StopVomitEffect( void )
{
#ifdef GAME_DLL
	if( GetOwner() == NULL )
		return;

	CDisablePredictionFiltering sendToVomitingPlayer;

	CEffectData data;
	data.m_nEntIndex = GetOwner()->entindex();
	data.m_vOrigin = GetOwner()->GetAbsOrigin();
	DispatchEffect( "stopvomit", data );
#elif defined( CLIENT_DLL )
	RumbleEffect( XBX_GetActiveUserId(), RUMBLE_L4D_BOOMER_VOMIT, 0, RUMBLE_FLAG_STOP );
#endif
}


#ifdef CLIENT_DLL
//--------------------------------------------------------------------------------------------------------
float CVomit::GetTimerPercent( void ) const
{
	if ( m_isSpraying )
		return 0.0f;

	return BaseClass::GetTimerPercent();
}


//--------------------------------------------------------------------------------------------------------
const char *CVomit::GetTimerBaseTexture( void ) const
{
	return "HUD/PZ_charge_bg";
}


//--------------------------------------------------------------------------------------------------------
const char *CVomit::GetTimerProgressTexture( void ) const
{
	return "HUD/PZ_charge_boomer";
}


#endif


//--------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL
bool CVomit::WantsCrosshairsNow( CUtlVector< C_BaseCombatCharacter * > *viableTargets ) const
{
	if ( viableTargets )
		viableTargets->RemoveAll();

	CTerrorPlayer *owner = GetOwner();
	if ( owner && IsAbilityReadyToFire() && viableTargets )
	{
		const float MaxRange = ZombieVomitTargetRange.GetFloat();
		const float MaxDot = ZombieVomitTargetDot.GetFloat();
		TargetScan< C_TerrorPlayer > targets( owner, TEAM_SURVIVOR, 1.0f - MaxDot, MaxRange, MaxRange, z_vomit_debug.GetBool() );
		ForEachTerrorPlayer( targets );

		for ( int i=0; i<targets.GetAllTargets().Count(); ++i )
		{
			if ( !targets.GetAllTargets()[i]->IsDormant() )
			{
				viableTargets->AddToTail( targets.GetAllTargets()[i] );
			}
		}

		return true;
	}

	return false;
}
#endif


//--------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL 
void StartVomitCallback( const CEffectData &data )
{
	// Created on client since attaches differently based on first-third nature of person watching
	CTerrorPlayer *vomitingPlayer = ToTerrorPlayer( data.GetEntity() );
	if( vomitingPlayer == NULL )
		return;
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
	{
		CBasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer(hh);
		bool isLocal = false;
		if( vomitingPlayer == pLocalPlayer )
		{
			isLocal = true; 
			if ( input->CAM_IsThirdPerson( hh ) )
			{
				isLocal = false;
			}
		}
		if ( pLocalPlayer && pLocalPlayer->GetObserverMode() == OBS_MODE_IN_EYE )
		{
			if ( pLocalPlayer->GetObserverTarget() == vomitingPlayer )
				isLocal = true;
		}

		if( isLocal )
		{
			C_BaseAnimating *vm = vomitingPlayer->GetViewModel();

			if( vm )
			{
				DispatchParticleEffect( "boomer_vomit", PATTACH_POINT_FOLLOW, vm, vm->LookupAttachment( "mouth" ), false, hh );
			}
			else
			{
				// Should never get here, but if we do then do the ugly version of sticking the effect to the wildly waving anim in first.
				DispatchParticleEffect( "boomer_vomit", PATTACH_POINT_FOLLOW, vomitingPlayer, vomitingPlayer->LookupAttachment( "mouth" ), false, hh );
			}
		}
		else
		{
			DispatchParticleEffect( "boomer_vomit", PATTACH_POINT_FOLLOW, vomitingPlayer, vomitingPlayer->LookupAttachment( "mouth" ), false, hh );
		}
	}
}

DECLARE_CLIENT_EFFECT_BEGIN( startvomit, StartVomitCallback )
DECLARE_CLIENT_EFFECT_END()

#endif

//--------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL 
void StopVomitCallback( const CEffectData &data )
{
	CTerrorPlayer *vomitingPlayer = ToTerrorPlayer( data.GetEntity() );
	if( vomitingPlayer == NULL )
		return;

	FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
	{
		CBasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer(hh);
		bool isLocal = false;
		if( vomitingPlayer == pLocalPlayer )
		{
			isLocal = true; 
			if ( input->CAM_IsThirdPerson( hh ) )
			{
				isLocal = false;
			}
		}
		if ( pLocalPlayer && pLocalPlayer->GetObserverMode() == OBS_MODE_IN_EYE )
		{
			if ( pLocalPlayer->GetObserverTarget() == vomitingPlayer )
				isLocal = true;
		}

		C_BaseAnimating *particleOwner = vomitingPlayer;
		if( isLocal )
		{
			particleOwner = vomitingPlayer->GetViewModel();
		}

		CParticleProperty *pPProp = particleOwner->ParticleProp();
		if ( pPProp )
		{
			pPProp->StopParticlesNamed( "boomer_vomit", false, hh );
		}
	}
}

DECLARE_CLIENT_EFFECT_BEGIN( stopvomit, StopVomitCallback )
DECLARE_CLIENT_EFFECT_END()

#endif

#ifdef GAME_DLL

LINK_ENTITY_TO_CLASS( vomit_particle, CVomitParticle );

//--------------------------------------------------------------------------------------------------------
void CVomitParticle::Spawn( void )
{
	BaseClass::Spawn();

	SetSolid( SOLID_BBOX );
	SetSolidFlags( FSOLID_NOT_SOLID | FSOLID_TRIGGER );
	SetMoveType( MOVETYPE_FLY, MOVECOLLIDE_FLY_CUSTOM );
	AddEFlags( EFL_NO_WATER_VELOCITY_CHANGE );

	SetCollisionGroup( COLLISION_GROUP_NONE );

	float iBoxSize = z_vomit_boxsize.GetFloat();
	UTIL_SetSize( this, -Vector( iBoxSize, iBoxSize, iBoxSize ), Vector( iBoxSize, iBoxSize, iBoxSize ) );

	// Setup attributes.
	m_takedamage = DAMAGE_NO;
	m_previousPosition = GetAbsOrigin();
	m_flTimeRemove = gpGlobals->curtime + ( z_vomit_lifetime.GetFloat() * random->RandomFloat( 0.9, 1.1 ) );
	
	// Setup the think function.
	SetThink( &CVomitParticle::FlyThink );
	SetNextThink( gpGlobals->curtime );
}


//--------------------------------------------------------------------------------------------------------
CVomitParticle *CVomitParticle::Create( const Vector &vecOrigin, const QAngle &vecAngles, CBaseEntity *ability, CTerrorPlayer *boomer )
{
	if ( !ability || !boomer )
		return NULL;

	CVomitParticle *vomitParticle = static_cast<CVomitParticle*>( CBaseEntity::Create( "vomit_particle", vecOrigin, vecAngles, ability ) );
	if ( !vomitParticle )
		return NULL;

	// Initialize the owner.
	vomitParticle->SetOwnerEntity( ability );
	vomitParticle->m_hAttacker = boomer;

	// Set team.
	vomitParticle->ChangeTeam( ability->GetTeamNumber() );

	// Setup the initial velocity.
	Vector vecForward, vecRight, vecUp;
	AngleVectors( vecAngles, &vecForward, &vecRight, &vecUp );

	float velocity = z_vomit_velocity.GetFloat();
	vomitParticle->m_vecBaseVelocity = vecForward * velocity;
	vomitParticle->m_vecBaseVelocity += RandomVector( -velocity * z_vomit_vecrand.GetFloat(), velocity * z_vomit_vecrand.GetFloat() );
	vomitParticle->m_vecAttackerVelocity = boomer->GetAbsVelocity();
	vomitParticle->SetAbsVelocity( vomitParticle->m_vecBaseVelocity );	
	// Setup the initial angles.
	vomitParticle->SetAbsAngles( vecAngles );

	return vomitParticle;
}


//--------------------------------------------------------------------------------------------------------
unsigned int CVomitParticle::PhysicsSolidMaskForEntity( void ) const
{
#ifdef GAME_DLL
	return Named::CBaseEntity_PhysicsSolidMaskForEntity.Invoke( [&]() -> unsigned
	{
#endif
	return MASK_VOMIT;
#ifdef GAME_DLL
	}, this );
#endif
}

//--------------------------------------------------------------------------------------------------------
void CVomitParticle::ResolveFlyCollisionCustom( trace_t &trace, Vector &vecVelocity )
{
	BaseClass::ResolveFlyCollisionCustom( trace, vecVelocity );

	if ( trace.m_pEnt && trace.m_pEnt != this && trace.m_pEnt != m_hAttacker.Get() )
	{
		if ( z_vomit_debug.GetBool() )
		{
			NDebugOverlay::Line( trace.startpos, trace.endpos, 255, 100, 0, true, 10 );
			NDebugOverlay::EntityBounds( this, 255, 100, 0, 0, 10 );
		}
		OnCollide( trace.m_pEnt );
	}
}


//--------------------------------------------------------------------------------------------------------
void CVomitParticle::FlyThink( void )
{
	// if we've expired, remove ourselves
	if ( gpGlobals->curtime >= m_flTimeRemove )
	{
		UTIL_Remove( this );
		return;
	}

	trace_t trace;
	Vector position = GetAbsOrigin();
	Vector oldPosition = m_previousPosition;
	int mask = PhysicsSolidMaskForEntity();
	CTraceFilterSkipTwoEntities filter( this, m_hAttacker.Get(), COLLISION_GROUP_NONE );
	UTIL_TraceLine( m_previousPosition, position, mask, &filter, &trace );
	if ( trace.fraction < 1.0f && trace.m_pEnt != NULL )
	{
		if ( z_vomit_debug.GetBool() )
		{
			NDebugOverlay::Line( oldPosition, position, 255, 100, 0, true, 10 );
			NDebugOverlay::EntityBounds( this, 255, 100, 0, 0, 10 );
		}

		OnCollide( trace.m_pEnt );
		return;
	}
	m_previousPosition = position;

	// Calculate how long the vomit has been alive for
	float flFlameElapsedTime = z_vomit_lifetime.GetFloat() - ( m_flTimeRemove - gpGlobals->curtime );
	// Calculate how much of the attacker's velocity to blend in to the vomit's velocity.  The vomit gets the attacker's velocity
	// added right when the vomit is fired, but that velocity addition fades quickly to zero.
	float flAttackerVelocityBlend = RemapValClamped( flFlameElapsedTime, z_vomit_velocityfadestart.GetFloat(), 
		z_vomit_velocityfadeend.GetFloat(), 1.0, 0 );

	// Reduce our base velocity by the air drag constant
	m_vecBaseVelocity *= z_vomit_drag.GetFloat();

	// Add our float upward velocity
	Vector vecVelocity = m_vecBaseVelocity + Vector( 0, 0, z_vomit_float.GetFloat() ) + ( flAttackerVelocityBlend * m_vecAttackerVelocity );

	// Update our velocity
	SetAbsVelocity( vecVelocity );

	// Render debug visualization if convar on
	if ( z_vomit_debug.GetBool() )
	{
		if ( m_hITPlayers.Count() > 0 )
		{
			int val = ( (int) ( gpGlobals->curtime * 10 ) ) % 255;
			NDebugOverlay::EntityBounds(this, val, 255, val, 0, 10 );
		} 
		else 
		{
			NDebugOverlay::EntityBounds(this, 0, 100, 255, 0, 10) ;
		}
		NDebugOverlay::Line( oldPosition, position, 0, 100, 255, true, 10 );
	}

	SetNextThink( gpGlobals->curtime );
}
void OnVomitCollide( CTerrorPlayer *pAttacker, CBaseEntity *pOther, CBaseEntity *pVomit, int iTeamNumber, Vector vVelocity, Vector vOrigin )
{
	// We collided with pOther, so try to find a place on their surface to show blood
	trace_t tr;
	int mask = MASK_VOMIT|CONTENTS_DEBRIS|CONTENTS_HITBOX;
	const float rayLength = 80.0f;
	Vector forward = vVelocity;
	forward.NormalizeInPlace();
	forward.z -= 0.2f;
	UTIL_TraceLine( vOrigin, vOrigin + forward * rayLength, mask, pVomit, COLLISION_GROUP_NONE, &tr );

	const float rayExtension = 40.0f;
	forward.NormalizeInPlace();
	CTraceFilterSimple filter( pAttacker, COLLISION_GROUP_NONE );
	UTIL_ClipTraceToPlayers( vOrigin, vOrigin + forward * (rayLength + rayExtension), mask, &filter, &tr );

	if ( tr.m_pEnt && tr.m_pEnt == pOther && (!tr.m_pEnt->IsPlayer() || tr.m_pEnt->GetTeamNumber() == iTeamNumber ) )
	{
		CDisablePredictionFiltering sendToVomitingPlayer;

		// This puts a blood decal at the end of the trace
		UTIL_BloodDecalTrace( &tr, BLOOD_COLOR_RED );

		// This puts some spray coming off of where the trace hit
		CEffectData	data;
		data.m_vOrigin = tr.endpos;
		data.m_vNormal = forward * -1;
		data.m_nEntIndex = tr.m_pEnt ?  tr.m_pEnt->entindex() : 0;
		data.m_flMagnitude = 20.0f;
		DispatchEffect( "csblood", data );
	}


	if ( pOther->GetTeamNumber() == iTeamNumber || !pOther->IsPlayer() )
	{
		if ( pVomit )
		{
			UTIL_Remove( pVomit );
		}
		return;
	}

	CTerrorPlayer *target = ToTerrorPlayer( pOther );
	if ( target )
	{
		// inform the target they were hit
		if ( target->IsOnASurvivorTeam() && !target->IsIT() )
		{
			pAttacker->OnHitSurvivorWithVomit( target->GetCharacter() );
		}
		target->OnVomitedUpon( ToTerrorPlayer( pAttacker ), false );
	}
}

//--------------------------------------------------------------------------------------------------------
void CVomitParticle::OnCollide( CBaseEntity *pOther )
{
	CTerrorPlayer *pAttacker = ToTerrorPlayer( m_hAttacker.Get() );
	if ( !pAttacker )
		return;

	OnVomitCollide( pAttacker, pOther, this, GetTeamNumber(), GetAbsVelocity(), WorldSpaceCenter() );

	UTIL_Remove( this );
}

#endif // GAME_DLL
