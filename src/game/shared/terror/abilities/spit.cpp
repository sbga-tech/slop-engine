//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#ifdef GAME_DLL
#include "namedpoints.h"
#endif

#include "spit.h"
#include "in_buttons.h"
#include "terroractivities.h"
#include "igamemovement.h"
#include "terrorgamerules.h"
#include "takedamageinfo.h"
#include "weapons/spitterprojectile.h"
#include "rumble_shared.h"

#if defined( GAME_DLL )
#include "../../../server/terror/zombieplayerbot/spitter/spitter.h"
#endif//GAME_DLL

LINK_ENTITY_TO_CLASS( ability_spit, CSpitAbility );

#ifndef CLIENT_DLL
BEGIN_DATADESC( CSpitAbility )
END_DATADESC()
#endif

IMPLEMENT_NETWORKCLASS_ALIASED( SpitAbility, DT_SpitAbility )

BEGIN_NETWORK_TABLE( CSpitAbility, DT_SpitAbility )
#ifdef CLIENT_DLL
RecvPropBool( RECVINFO( m_bHasBeenActivated ) ),
#else
SendPropBool( SENDINFO( m_bHasBeenActivated ) ), 
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CSpitAbility )
DEFINE_PRED_FIELD( m_bHasBeenActivated, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
END_PREDICTION_DATA()
#endif

ConVar z_spit_interval( "z_spit_interval", "20", FCVAR_CHEAT|FCVAR_REPLICATED );
ConVar z_spit_range("z_spit_range", "900", FCVAR_CHEAT|FCVAR_REPLICATED );
ConVar z_spit_latency("z_spit_latency", "0.3", FCVAR_CHEAT|FCVAR_REPLICATED );
#ifdef GAME_DLL
ConVar z_spit_velocity( "z_spit_velocity", "900", FCVAR_CHEAT );
#endif

extern Vector VecCheckThrow ( CBaseEntity *pEdict, const Vector &vecSpot1, Vector vecSpot2, float flSpeed, float flGravityAdj, Vector *vecMins, Vector *vecMaxs );


//--------------------------------------------------------------------------------------------------------
CSpitAbility::CSpitAbility()
{
	m_bHasBeenActivated = false;
}


//--------------------------------------------------------------------------------------------------------
CSpitAbility::~CSpitAbility()
{
}

//-----------------------------------------------------------------------------------------------------------
void CSpitAbility::OnCreate( CTerrorPlayer *owner )
{	
	BaseClass::OnCreate( owner );
	StartActivationTimer( 0.5f );
}


//--------------------------------------------------------------------------------------------------------
int CSpitAbility::GetButton( void ) const
{
	return IN_ATTACK;
}


//--------------------------------------------------------------------------------------------------------
bool CSpitAbility::IsAbilityReadyToFire( void ) const
{
	if( m_bHasBeenActivated )
		return false;

	if( GetOwner() && GetOwner()->IsGhost() )
		return false;

	return BaseClass::IsAbilityReadyToFire();
}


//--------------------------------------------------------------------------------------------------------
void CSpitAbility::ActivateAbility( void )
{
#ifdef GAME_DLL
	return Named::CSpitAbility_ActivateAbility.Invoke( [&]() -> void
	{
#endif
	CTerrorPlayer *pPlayer = ToTerrorPlayer( GetOwner() );
	if ( !pPlayer )
		return;

	Vector vecForward;
	AngleVectors( pPlayer->EyeAngles(), &vecForward, NULL, NULL );

#if 0
	trace_t trace;
	UTIL_TraceLine( pPlayer->EyePosition(), pPlayer->EyePosition() + vecForward * z_spit_range.GetFloat(), MASK_SHOT, pPlayer, COLLISION_GROUP_NONE, &trace );

	// Too far away to spit?
	if( trace.fraction == 1.0f )
	{
		IGameEvent * event = gameeventmanager->CreateEvent( "ability_out_of_range" );
		if( event )
		{
			event->SetInt( "userid", GetOwner()->GetUserID() );
			event->SetString( "ability", GetClassname() );
			gameeventmanager->FireEvent( event );
		}

		// Recharge quickly.
		StartActivationTimer( 0.2f );
		return;
	}
#endif
	m_bHasBeenActivated = true;

#ifndef CLIENT_DLL
	IGameEvent * event = gameeventmanager->CreateEvent( "ability_use" );
	if( event )
	{
		event->SetInt( "userid", pPlayer->GetUserID() );
		event->SetString( "ability", GetClassname() );
		event->SetInt( "context", 0 );
		gameeventmanager->FireEvent( event );
	}
#endif

	CBaseCombatWeapon *weapon = pPlayer->GetActiveWeapon();
	if ( weapon )
	{
		weapon->SendWeaponAnim( ACT_VM_VOMIT );
	}

	StartActivationTimer( 3600.0f );
	m_spitTimer.Start( z_spit_latency.GetFloat() );
	BaseClass::ActivateAbility();
	pPlayer->DoAnimationEvent( PLAYERANIMEVENT_SPIT );

#ifndef CLIENT_DLL
	pPlayer->Vocalize( "SpitterZombie.Spit" );
#endif
#ifdef GAME_DLL
	}, this );
#endif
}


//--------------------------------------------------------------------------------------------------------
bool CSpitAbility::IsActive( void ) const
{
	return m_bHasBeenActivated;
}

//--------------------------------------------------------------------------------------------------------
// Try to make spit come from the spitter's mouth. Because the spitter's head leaves her bounding box
// when she spits, we need to make sure the mouth is not in a solid or passing through a solid. If 
// it IS, use the eyeposition, which we know is inside the bounding box.
//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
Vector CSpitAbility::GetSpitSourcePosition( void )
{
	Vector vecMouth;
	Vector vecEyes;
	CTerrorPlayer *pSpitter = GetOwner();

#if 0
	GetOwner()->GetAttachment( "mouth", vecMouth );
	vecEyes = GetOwner()->EyePosition();

	trace_t trace;
	CTraceFilterSimpleNoInfectedTeamOrGhosts filterNoInfected( COLLISION_GROUP_NONE );
	filterNoInfected.AddEntityToIgnore( GetOwner() );
	UTIL_TraceLine( vecMouth, vecEyes, MASK_SHOT, &filterNoInfected, &trace );

	if( trace.startsolid || trace.fraction < 1.0f )
	{
		// Trace failed, just use the eyeposition.
		return GetOwner()->EyePosition();
	}
#else
	Vector vecSrc = pSpitter->EyePosition();
	Vector vecDir;
	AngleVectors( pSpitter->EyeAngles(), &vecDir, NULL, NULL );
	trace_t trace;
	UTIL_TraceLine( vecSrc, vecSrc + vecDir * 24.0f, MASK_SHOT, pSpitter, COLLISION_GROUP_NONE, &trace );
	if( trace.fraction == 1.0f )
	{
		vecSrc = trace.endpos;
	}

	return vecSrc;
#endif

	return vecMouth;
}
#endif//GAME_DLL

//--------------------------------------------------------------------------------------------------------
void CSpitAbility::UpdateAbility( void )
{
	if( !m_bHasBeenActivated )
		return;

	CTerrorPlayer *pOwner = GetOwner();
	assert( pOwner != NULL );
	if ( !pOwner )
		return;

	// Freeze in place
	if( m_spitTimer.HasStarted() )
	{
		// Stamina pins us in place while we spit, and then recovers slowly after the shot.
		pOwner->m_flStamina = 3000;
	}

#if defined( GAME_DLL )
	if( m_spitTimer.HasStarted() && m_spitTimer.IsElapsed() )
	{
#ifdef GAME_DLL
		// Have the closest visible survivor call it out.
		//WarnSpitterIncoming
		ClosestVisibleSurvivorScan speakerScan( pOwner->GetAbsOrigin() );
		ForEachSurvivor( speakerScan );

		if( speakerScan.m_close && pOwner->IsLineOfSightClear( speakerScan.m_close->EyePosition() ) )
		{
			speakerScan.m_close->SpeakIfAllowed( "WarnSpitterIncoming", SPEECH_PRIORITY_NORMAL );
		}

		m_spitTimer.Invalidate();

		Vector vecSpitVelocity = vec3_origin;
		Vector vecMinMax( 0,0,0 );

		float flSpeed = z_spit_velocity.GetFloat();

		Vector vecSource = GetSpitSourcePosition();

		if( pOwner->IsBot() )
		{
			// Bot aiming.
			Spitter *pSpitter = dynamic_cast<Spitter *>(pOwner);

			if( pSpitter != NULL && pSpitter->GetSpitTarget() != NULL )
			{
				// Spit at the spit target
				Vector vecTarget = pSpitter->GetSpitTarget()->GetAbsOrigin(); // Try to shoot at the feet.

				trace_t trace;

				UTIL_TraceLine( vecSource, pSpitter->GetSpitTarget()->GetAbsOrigin(), MASK_SHOT, pOwner, COLLISION_GROUP_NONE, &trace );

				if( trace.fraction < 1.0f && trace.m_pEnt != pSpitter->GetSpitTarget() )
				{
					// Can't shoot the feet. Hail mary at the chest blindly.
					vecTarget.z += 50.0f;
				}

				Vector vecVelocity = vecTarget - vecSource;
				VectorNormalize( vecVelocity );
				CSpitterProjectile::Create( vecSource, pOwner->GetAbsAngles(), vecVelocity * flSpeed, AngularImpulse( RandomFloat( -10, 10 ), RandomFloat( -10, 10 ), 0.0f ), pOwner );
			}
		}
		else
		{
			// Human player aiming. Spit precisely where aiming. To make this work when the spit comes out of the spitter's mouth, we have to trace out and find the point the
			// player is looking at, and adjust the velocity of the spit to hit that spot.
			trace_t trace;

			Vector vecForward;
			AngleVectors( pOwner->EyeAngles(), &vecForward, NULL, NULL );

			UTIL_TraceLine( pOwner->EyePosition(), pOwner->EyePosition() + vecForward * MAX_COORD_FLOAT, MASK_SHOT, pOwner, COLLISION_GROUP_NONE, &trace );

			Vector vecDir = trace.endpos - vecSource;
			VectorNormalize( vecDir );

			CSpitterProjectile::Create( vecSource, pOwner->GetAbsAngles(), vecDir * flSpeed, AngularImpulse( RandomFloat( -10, 10 ), RandomFloat( -10, 10 ), 0.0f ), pOwner );
			
			// Rumble the owner
			pOwner->RumbleEffect( RUMBLE_L4D_SPITTER_SPIT, 0, RUMBLE_FLAG_RESTART );
		}
#endif

	}
	else if( !m_spitTimer.HasStarted() )
	{
		if( pOwner->IsSequenceFinished() )
		{
			StartActivationTimer( z_spit_interval.GetFloat() );
			m_bHasBeenActivated = false;
		}
	}
#endif
}


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL 
float CSpitAbility::GetTimerPercent( void ) const
{
	return BaseClass::GetTimerPercent();
}
#endif


#ifdef CLIENT_DLL 
//--------------------------------------------------------------------------------------------------------
const char *CSpitAbility::GetTimerBaseTexture( void ) const
{
	return "HUD/PZ_charge_bg";
}


//--------------------------------------------------------------------------------------------------------
const char *CSpitAbility::GetTimerProgressTexture( void ) const
{
	return "HUD/PZ_charge_spitter";
}
#endif


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL 
bool CSpitAbility::WantsCrosshairsNow( CUtlVector< C_BaseCombatCharacter * > *viableTarget ) const
{
	return true;
}
#endif

#ifdef CLIENT_DLL
bool CSpitAbility::HasAbilityTarget( void ) const
{
	C_TerrorPlayer *pOwner = GetOwner();
	trace_t trace;

	Vector vecForward;
	AngleVectors( pOwner->EyeAngles(), &vecForward, NULL, NULL );

	Vector vecSrc = pOwner->EyePosition();
	Vector vecEnd = pOwner->EyePosition() + vecForward * z_spit_range.GetFloat();

	UTIL_TraceLine( vecSrc, vecEnd, MASK_SHOT, pOwner, COLLISION_GROUP_NONE, &trace );

	return (trace.fraction < 1.0f);
}
#endif

//--------------------------------------------------------------------------------------------------------
void CSpitAbility::OnStunned( float duration )
{
	m_bHasBeenActivated = false;
	m_spitTimer.Invalidate();
	SetSupressionTimer( duration );
	StartActivationTimer( z_spit_interval.GetFloat() );
}