// Lunge.cpp
// The Hunter ability to jump really far and push survivors around
// Author: Graham Smallwood, April 2006
// Copyright 2006 Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"
#ifdef GAME_DLL
#include "namedpoints.h"
#endif

#include "lunge.h"
#include "in_buttons.h"
#include "terroractivities.h"
#include "igamemovement.h"
#include "terrorgamerules.h"

#ifdef GAME_DLL
#include "functorutils.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_NETWORKCLASS_ALIASED( Lunge, DT_Lunge )

BEGIN_NETWORK_TABLE( CLunge, DT_Lunge )
#ifdef CLIENT_DLL
	RecvPropDataTable( RECVINFO_DT( m_lungeAgainTimer ), 0, &REFERENCE_RECV_TABLE(DT_CountdownTimer) ),
	RecvPropBool( RECVINFO( m_isLunging ) ),
	RecvPropFloat( RECVINFO( m_lungeStartTime ) ),
	RecvPropVector( RECVINFO( m_queuedLunge )),
#else
	SendPropDataTable( SENDINFO_DT( m_lungeAgainTimer ), &REFERENCE_SEND_TABLE(DT_CountdownTimer) ),
	SendPropBool( SENDINFO( m_isLunging ) ), 
	SendPropFloat( SENDINFO( m_lungeStartTime ) ), 
	SendPropVector( SENDINFO( m_queuedLunge ), 0, SPROP_NOSCALE ), 
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CLunge )
	DEFINE_PRED_FIELD( m_isLunging, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_lungeStartTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_TYPEDESCRIPTION( m_lungeAgainTimer, CountdownTimer ),
	DEFINE_PRED_FIELD( m_queuedLunge, FIELD_VECTOR, FTYPEDESC_INSENDTABLE  ),

	DEFINE_FIELD( m_interrupted, FIELD_BOOLEAN ),
END_PREDICTION_DATA()
#endif

LINK_ENTITY_TO_CLASS( ability_lunge, CLunge );

#ifndef CLIENT_DLL
BEGIN_DATADESC( CLunge )
END_DATADESC()
#endif

ConVar ZombieLungeInterval( "z_lunge_interval", "0.1", FCVAR_CHEAT | FCVAR_REPLICATED );	// set this to 1 for PvP mode
ConVar ZombiePounceCrouchDelay( "z_pounce_crouch_delay", "1", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar ZombieLungePower( "z_lunge_power", "600", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar ZombieLungeReflect( "z_lunge_reflect", "0", FCVAR_REPLICATED, "Reflects wall-kick lunges" );
ConVar ZombieLungeCooldown( "z_lunge_cooldown", "0.1", FCVAR_REPLICATED, "Cooldown after lunge where zombies can't attack" );
#ifdef GAME_DLL
ConVar ZombiePounceDoorDamage( "z_pounce_door_damage", "500", FCVAR_CHEAT );
#endif

//--------------------------------------------------------------------------------------------------------
CLunge::CLunge()
{
}


//--------------------------------------------------------------------------------------------------------
CLunge::~CLunge()
{
}


//--------------------------------------------------------------------------------------------------------
void CLunge::BeginLunge( void )
{
	m_isLunging = true;

/*
#ifdef GAME_DLL
	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
		return;

	owner->SetMoveType( MOVETYPE_NOCLIP );
#endif
*/
}


//--------------------------------------------------------------------------------------------------------
void CLunge::EndLunge( void )
{
	m_isLunging = false;

/*
#ifdef GAME_DLL
	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
		return;

	owner->SetMoveType( MOVETYPE_WALK );
#endif
*/
}


//--------------------------------------------------------------------------------------------------------
void CLunge::OnCreate( CTerrorPlayer *owner )
{
	StartActivationTimer( 0.0f );

	// reset lunge state
	EndLunge();

	m_lungeAgainTimer.Invalidate();
	m_didLungeIntoPlayer = false;
	m_didLungeIntoDoor = false;
	m_interrupted = false;
	m_lungeStartTime = 0.0f;

	BaseClass::OnCreate( owner );
}


//--------------------------------------------------------------------------------------------------------
int CLunge::GetButton( void ) const
{
	return IN_ATTACK;
}


//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
void CLunge::OnOwnerTakeDamage( const CTakeDamageInfo &info )
{
	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
		return;

	if ( m_isLunging )
	{
		m_interrupted = true;
	}
}
#endif


//--------------------------------------------------------------------------------------------------------
/**
 * Return true if are in the "re-lunge" window of opportunity
 */
bool CLunge::CanLungeAgain( void ) const
{
	return !m_interrupted && !m_lungeAgainTimer.IsElapsed();
}


//--------------------------------------------------------------------------------------------------------
bool CLunge::IsAbilityReadyToFire( void ) const
{
	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
		return false;

	if ( owner->IsGhost() )
		return false;

 	if ( owner->IsPouncing() )
 		return false;

	if( owner->m_nButtons & IN_ATTACK2 )
		return false;// Can't lunge with attack held.

	if( IsBeingSuppressed() )
		return false;// Something is keeping this ability from running

	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		if ( owner->IsDucked() == false )
		{
			IGameEvent * event = gameeventmanager->CreateEvent( "pounce_fail" );

			if( event )
			{
				event->SetInt( "userid", owner->GetUserID() );
				gameeventmanager->FireEvent( event );
			}

			return false;
		}
	}

	return CanLungeAgain() || (!m_isLunging && BaseClass::IsAbilityReadyToFire());
}


//--------------------------------------------------------------------------------------------------------
void CLunge::OnTouch( CBaseEntity *other )
{
#ifdef GAME_DLL
	return Named::CBaseAbility_OnTouch.Invoke( [&]() -> void
	{
#endif
	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
		return;

	// if touching non-ground world (ie: a wall) we can lunge again within a short window of time	
	// provided we did not lunge into a player along the way
	if ( other->entindex() == 0 && owner->GetGroundEntity() == NULL )
	{
		if ( !m_didLungeIntoPlayer )
		{
			const float lungeAgainInterval = 0.5f;
			m_lungeAgainTimer.Start( lungeAgainInterval );
		}
	}
	else if ( other->IsPlayer() )
	{
		// prevent re-lunging
		m_didLungeIntoPlayer = true;
	}
#ifdef GAME_DLL
	}, this, other );
#endif
}


//--------------------------------------------------------------------------------------------------------
Vector *CLunge::GetJumpVector( bool bForModify )
{
	if ( bForModify )
		return &m_queuedLunge.GetForModify();
	return &m_queuedLunge.m_Value;
}


//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
void CLunge::OnStunned( float duration )
{
	if ( m_isLunging )
	{
		EndLunge();
		m_lungeStartTime = 0.0f;
	}

	SetSupressionTimer( duration );
}
#endif


//--------------------------------------------------------------------------------------------------------
void CLunge::OnCrouched( void )
{
}


//--------------------------------------------------------------------------------------------------------
void CLunge::OnCrouchStart( void )
{
	const float pounceDelay = ZombiePounceCrouchDelay.GetFloat();
	if ( pounceDelay > 0.0f && GetActivationTimeRemaining() < pounceDelay )
	{
		StartActivationTimer( pounceDelay );
	}
}


//--------------------------------------------------------------------------------------------------------
void CLunge::ActivateAbility( void )
{
#ifdef GAME_DLL
	return Named::CLunge_ActivateAbility.Invoke( [&]() -> void
	{
#endif
	if( !CanLungeAgain() && !IsAbilityReadyToFire() )
		return;

	CTerrorPlayer *owner = GetOwner();

#ifdef GAME_DLL
	if ( owner->IsHoldingEntity( NULL ) )
		return;
#else
	if ( owner->IsHoldingObject() )
		return;
#endif

	if ( owner->IsStunned() )
		return;

	if ( !CanLungeAgain() && !owner->GetGroundEntity() && owner->GetMoveType() != MOVETYPE_LADDER )
		return;

	Vector unitForward;	// save the normalized value for later
	Vector forward;
	owner->EyeVectors( &unitForward );
	forward = unitForward;

	if ( CanLungeAgain() )
	{
		const Vector &normal = owner->GetMovementCollisionNormal();
		float dot = DotProduct( normal, forward );

		if ( ZombieLungeReflect.GetBool() )
		{
			// If we try to re-lunge into a wall, reflect our lunge vector
			if ( dot < 0.0f )
			{
				// NOTE: A backoff of 2.0f is a reflection
				Vector reflection;
				PhysicsClipVelocity( forward, normal, reflection, 2.0f );
				forward = reflection;
			}
		}
		else
		{
			// can only re-lunge away from the surface we are touching
			const float lungeNormalTolerance = 0.2f;
			if ( dot < lungeNormalTolerance )
				return;
		}
	}

	forward *= ZombieLungePower.GetFloat();

	// do the lunge
#ifndef CLIENT_DLL
	owner->OnLungeStart();
#endif

	BeginLunge();
	m_lungeStartTime = gpGlobals->curtime;

	// invalidate the lunge again timer to prevent immediate re-re-lunging
	m_lungeAgainTimer.Invalidate();

	if ( owner->GetGroundEntity() != NULL )
	{
		// Test if we are lunging down from a rooftop etc

		float forwardLen = forward.NormalizeInPlace();
		if ( forward.z < 0.0f && forward.z > -0.7 )
		{
			trace_t trace;
			UTIL_TraceLine( owner->EyePosition(), owner->EyePosition() + forward * 5000,
				MASK_ZOMBIESOLID, owner, COLLISION_GROUP_NONE, &trace );
			if ( trace.fraction > 0.0f && trace.fraction < 1.0f && trace.endpos.z >= owner->GetAbsOrigin().z - 20.0f )
			{
				forward.z = 0.0f;
			}
		}
		forward *= forwardLen;

#ifdef GAME_DLL
		if ( owner->IsAttemptingToPounce() )
		{
			CBaseCombatWeapon *weapon = owner->GetActiveWeapon();
			if ( weapon )
			{
				weapon->SendWeaponAnim( ACT_VM_LUNGE );
			}
		}
#endif
	}

	StartActivationTimer( ZombieLungeInterval.GetFloat() );
	m_queuedLunge = forward;
	m_didLungeIntoPlayer = false;
	m_didLungeIntoDoor = false;
	m_interrupted = false;

#ifndef CLIENT_DLL
	IGameEvent * event = gameeventmanager->CreateEvent( "ability_use" );
	if( event )
	{
		event->SetInt( "userid", owner->GetUserID() );
		event->SetString( "ability", GetClassname() );
		event->SetInt( "context", ( owner->IsAttemptingToPounce() ) ? ( 1 ) : ( 0 ) );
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
bool CLunge::HandleCustomCollision( CBaseEntity *other, const Vector &impactPos, const Vector &impactDir, trace_t *trace, CMoveData *mv )
{
	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
	{
		return false;
	}

	if ( !owner->IsAttemptingToPounce() )
	{
		return false;
	}

	CTerrorPlayer *otherPlayer = ToTerrorPlayer( other );
	if ( otherPlayer && otherPlayer->IsOnASurvivorTeam() )
	{
		if ( otherPlayer->IsHangingFromLedge() )
		{
			// TODO: What should happen here?
		}
		else
		{
			owner->OnLungedInto( otherPlayer );
			mv->SetAbsOrigin( otherPlayer->GetAbsOrigin() );
			mv->m_vecVelocity = otherPlayer->GetAbsVelocity();
		}

		return false;
	}

	if ( !m_didLungeIntoDoor && (other->ObjectCaps() & FCAP_IMPULSE_USE) && other->ClassMatches( "prop_door*" ) )
	{
		m_didLungeIntoDoor = true;
		CTakeDamageInfo damageInfo( owner, owner, ZombiePounceDoorDamage.GetFloat(), DMG_CRUSH );
		CalculateExplosiveDamageForce( &damageInfo, impactDir, trace->endpos );
		CDisablePredictionFiltering sendToMovePlayer;
		other->TakeDamage( damageInfo );
		return true;
	}

	return false;
}
#endif


//--------------------------------------------------------------------------------------------------------
bool CLunge::IsActive( void ) const
{
#ifdef CLIENT_DLL
	return m_isLunging;
#else
	return m_isLunging || (m_cooldownTimer.HasStarted() && !m_cooldownTimer.IsElapsed());
#endif
}


//--------------------------------------------------------------------------------------------------------
void CLunge::UpdateAbility( void )
{
	if ( !m_isLunging )
		return;

	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
		return;

	if ( !m_queuedLunge.Get().IsZero() )
		return;

	const float MinimumLungeDuration = 0.5f;
	if ( owner->GetMoveType() == MOVETYPE_LADDER || (owner->GetGroundEntity() != NULL && m_lungeStartTime + MinimumLungeDuration < gpGlobals->curtime) )
	{
		EndLunge();
		m_lungeStartTime = 0.0f;
		StartActivationTimer( ZombieLungeInterval.GetFloat() );
		m_cooldownTimer.Start( ZombieLungeCooldown.GetFloat() );
		
#ifdef GAME_DLL
		owner->OnLungeEnd();
#endif
	}
}


//--------------------------------------------------------------------------------------------------------
bool CLunge::HasAbilityTarget( void ) const
{
	return true;
}


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL 
float CLunge::GetTimerPercent( void ) const
{
	CTerrorPlayer *owner = GetOwner();
	if( !owner )
		return 0.0f;

	if ( owner->IsPouncing() )
	{
		return 0.0f;
	}

	if ( owner->IsStaggering() )
	{
		return 0.0f;
	}

	if ( m_isLunging )
	{
		if ( CanLungeAgain() )
		{
			return 1.0f;
		}

		return 0.0f;
	}

	if ( (owner->IsDucked() || owner->IsDucking()) && !owner->m_duckUntilOnGround && !m_isLunging && (owner->m_nButtons & IN_DUCK) != 0 )
		return BaseClass::GetTimerPercent();

	return 0.0f;
}
#endif


#ifdef CLIENT_DLL 
//--------------------------------------------------------------------------------------------------------
const char *CLunge::GetTimerBaseTexture( void ) const
{
	return "HUD/PZ_charge_bg";
}


//--------------------------------------------------------------------------------------------------------
const char *CLunge::GetTimerProgressTexture( void ) const
{
	return "HUD/PZ_charge_lunge";
}
#endif


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL 
bool CLunge::WantsCrosshairsNow( CUtlVector< C_BaseCombatCharacter * > *viableTarget ) const
{
	if( viableTarget )
		viableTarget->RemoveAll();

	CTerrorPlayer *owner = GetOwner();
	if ( owner && IsAbilityReadyToFire() )
	{
		if ( owner->IsGhost() )
			return false;

		return true;
	}

	return false;
}
#endif


//--------------------------------------------------------------------------------------------------------
