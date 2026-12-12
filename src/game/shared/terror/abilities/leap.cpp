
// cbase must be the first include in a .cpp file!!!
#include "cbase.h"
#ifdef GAME_DLL
#include "namedpoints.h"
#endif

#include "leap.h"
#include "in_buttons.h"
#include "terroractivities.h"
#include "igamemovement.h"
#include "terrorgamerules.h"

#ifdef GAME_DLL
#include "functorutils.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_NETWORKCLASS_ALIASED( Leap, DT_Leap )

BEGIN_NETWORK_TABLE( CLeap, DT_Leap )
#ifdef CLIENT_DLL
	RecvPropDataTable( RECVINFO_DT( m_leapAgainTimer ), 0, &REFERENCE_RECV_TABLE(DT_CountdownTimer) ),
	RecvPropBool( RECVINFO( m_isLeaping ) ),
	RecvPropFloat( RECVINFO( m_leapStartTime ) ),
	RecvPropVector( RECVINFO( m_queuedLeap )),
#else
	SendPropDataTable( SENDINFO_DT( m_leapAgainTimer ), &REFERENCE_SEND_TABLE(DT_CountdownTimer) ),
	SendPropBool( SENDINFO( m_isLeaping ) ), 
	SendPropFloat( SENDINFO( m_leapStartTime ) ), 
	SendPropVector( SENDINFO( m_queuedLeap ), 0, SPROP_NOSCALE ), 
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CLeap )
	DEFINE_PRED_FIELD( m_isLeaping, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_leapStartTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_TYPEDESCRIPTION( m_leapAgainTimer, CountdownTimer ),
	DEFINE_PRED_FIELD( m_queuedLeap, FIELD_VECTOR, FTYPEDESC_INSENDTABLE  ),

	DEFINE_FIELD( m_interrupted, FIELD_BOOLEAN ),
END_PREDICTION_DATA()
#endif

LINK_ENTITY_TO_CLASS( ability_leap, CLeap );

#ifndef CLIENT_DLL
BEGIN_DATADESC( CLeap )
END_DATADESC()
#endif

ConVar ZombieLeapInterval( "z_leap_interval", "0.5", FCVAR_CHEAT | FCVAR_REPLICATED );	// set this to 1 for PvP mode
ConVar ZombieLeapIntervalPostRide( "z_leap_interval_post_ride", "6.0", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar ZombieLeapIntervalPostIncap( "z_leap_interval_post_incap", "30.0", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar ZombieLeapPower( "z_leap_power", "400", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar ZombieLeapCooldown( "z_leap_cooldown", "0.0", FCVAR_REPLICATED, "Cooldown after leap where zombies can't attack" );
ConVar ZombieLeapMaxDistance( "z_leap_max_distance", "200.0", FCVAR_CHEAT | FCVAR_REPLICATED );
#ifdef GAME_DLL
ConVar ZombieLeapAttachDistance( "z_leap_attach_distance", "60.0", FCVAR_CHEAT );
ConVar ZombieLeapForceAttachDistance( "z_leap_force_attach_distance", "40.0", FCVAR_CHEAT );
ConVar ZombieLeapAttachDelay( "z_leap_far_attach_delay", "0.4", FCVAR_CHEAT );
#endif

//--------------------------------------------------------------------------------------------------------
CLeap::CLeap()
{
}


//--------------------------------------------------------------------------------------------------------
CLeap::~CLeap()
{
}


//--------------------------------------------------------------------------------------------------------
void CLeap::BeginLeap( void )
{
	m_isLeaping = true;
}


//--------------------------------------------------------------------------------------------------------
void CLeap::EndLeap( void )
{
	m_isLeaping = false;
}


//--------------------------------------------------------------------------------------------------------
void CLeap::OnCreate( CTerrorPlayer *owner )
{
	StartActivationTimer( 0.0f );

	// reset leap state
	EndLeap();

	m_leapAgainTimer.Invalidate();
	m_didLeapIntoPlayer = false;
	m_didLeapIntoDoor = false;
	m_interrupted = false;
	m_leapStartTime = 0.0f;

	BaseClass::OnCreate( owner );
}


//--------------------------------------------------------------------------------------------------------
int CLeap::GetButton( void ) const
{
	return IN_ATTACK;
}


//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
void CLeap::OnOwnerTakeDamage( const CTakeDamageInfo &info )
{
	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
		return;

	if ( m_isLeaping )
	{
		m_interrupted = true;
	}
}
#endif


//--------------------------------------------------------------------------------------------------------
/**
 * Return true if are in the "re-leap" window of opportunity
 */
bool CLeap::CanLeapAgain( void ) const
{
	return !m_interrupted && !m_leapAgainTimer.IsElapsed();
}


//--------------------------------------------------------------------------------------------------------
bool CLeap::IsAbilityReadyToFire( void ) const
{
	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
		return false;

	if ( owner->IsGhost() )
		return false;

	if ( owner->GetJockeyVictim() )
		return false;

	// @TODO: (cac) make this IsLeaping, I think
 	if ( owner->IsPouncing() )
 		return false;

	if( owner->m_nButtons & IN_ATTACK2 )
		return false;// Can't leap with attack held.

	if( IsBeingSuppressed() )
		return false;// Something is keeping this ability from running

	return CanLeapAgain() || (!m_isLeaping && BaseClass::IsAbilityReadyToFire());
}

//--------------------------------------------------------------------------------------------------------
Vector *CLeap::GetJumpVector( bool bForModify )
{
	if ( bForModify )
		return &m_queuedLeap.GetForModify();
	return &m_queuedLeap.m_Value;
}


//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
void CLeap::OnStunned( float duration )
{
	if ( m_isLeaping )
	{
		EndLeap();
		m_leapStartTime = 0.0f;
	}

	SetSupressionTimer( duration );
}
#endif

#ifdef GAME_DLL
CON_COMMAND_F( dismount, "Dismounts a survivor as a jockey", FCVAR_CHEAT )
{
	CBasePlayer *pPlayer = UTIL_GetCommandClient();
	CTerrorPlayer *pTerrorPlayer = ToTerrorPlayer( pPlayer );

	if ( pTerrorPlayer->IsJockeyAttacker() )
	{
		pTerrorPlayer->OnRideEnded();
	}
}
#endif

//--------------------------------------------------------------------------------------------------------
void CLeap::ActivateAbility( void )
{
#ifdef GAME_DLL
	return Named::CLeap_ActivateAbility.Invoke( [&]() -> void
	{
#endif
	if( !CanLeapAgain() && !IsAbilityReadyToFire() )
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

	if ( !CanLeapAgain() && !owner->GetGroundEntity() && owner->GetMoveType() != MOVETYPE_LADDER )
		return;

	Vector unitForward;	// save the normalized value for later
	Vector forward;
	if ( m_vJumpDirOverride != vec3_origin )
	{
		unitForward = m_vJumpDirOverride.Normalized();
		forward = unitForward;
	}
	else
	{
		owner->EyeVectors( &unitForward );
		forward = unitForward;
	}

	if ( CanLeapAgain() )
	{
		const Vector &normal = owner->GetMovementCollisionNormal();
		float dot = DotProduct( normal, forward );

		// can only re-leap away from the surface we are touching
		const float leapNormalTolerance = 0.2f;
		if ( dot < leapNormalTolerance )
				return;
	}

	forward *= ZombieLeapPower.GetFloat();

	BeginLeap();
	m_leapStartTime = gpGlobals->curtime;

	// invalidate the leap again timer to prevent immediate re-re-lunging
	m_leapAgainTimer.Invalidate();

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
	}

#ifdef GAME_DLL
	CBaseCombatWeapon *weapon = owner->GetActiveWeapon();
	if ( weapon )
	{
		weapon->SendWeaponAnim( ACT_VM_LUNGE );
	}
#endif

	m_queuedLeap = forward;
	m_didLeapIntoPlayer = false;
	m_didLeapIntoDoor = false;
	m_interrupted = false;

	BaseClass::ActivateAbility();
#ifdef GAME_DLL
	}, this );
#endif
}

//--------------------------------------------------------------------------------------------------------
bool CLeap::IsActive( void ) const
{
#ifdef CLIENT_DLL
	return m_isLeaping;
#else
	return m_isLeaping || (m_cooldownTimer.HasStarted() && !m_cooldownTimer.IsElapsed());
#endif
}


class FindBestLeapSurvivor
{
	CTerrorPlayer *m_pAttacker;

	CTerrorPlayer *m_pClosestSurvivor;
	CTerrorPlayer *m_pMostFacingSurvivor;

	float m_fClosestDist;
	float m_fMostFacingDot;

public:
	FindBestLeapSurvivor( CTerrorPlayer *pAttacker )
		: m_pAttacker( pAttacker ), m_pClosestSurvivor( NULL ), m_pMostFacingSurvivor( NULL), m_fClosestDist( 0.0f ), m_fMostFacingDot( 0.0f )
	{
	}

	CTerrorPlayer *GetClosestPotentialVictim()		{ return m_pClosestSurvivor; }
	CTerrorPlayer *GetMostFacingPotentialVictim()	{ return m_pMostFacingSurvivor; }

	float GetClosestPotentialVictimDist()			{ return m_fClosestDist; }

	bool operator()( CTerrorPlayer *pSurvivor )
	{
		// Ignore survivors that are dead, incapped, ledge-hanging
		if ( !pSurvivor->IsAlive() || pSurvivor->IsIncapacitatedOnGround() || pSurvivor->IsHangingFromLedge() )
			return true;

		// Check if the survivor is in front of us
		Vector vToSurvivor = pSurvivor->GetAbsOrigin() - m_pAttacker->GetAbsOrigin();
		Vector vToSurvivor2D( vToSurvivor.x, vToSurvivor.y, 0.0f );
		Vector vToSurvivor2DUnit = vToSurvivor2D.Normalized();

		Vector vFacing;
		m_pAttacker->EyeVectors( &vFacing );

		float fDotProd = vFacing.Dot( vToSurvivor );
		float fDist = vToSurvivor.Length();

		// If we're not facing the survivor at all, skip
		if ( fDotProd < 0.0f )
		{
			//Msg( " fail not facing\n" );
			return true;
		}

		// If we're just way too far from the survivor, skip
		if ( fDist > ZombieLeapMaxDistance.GetFloat() )
		{
			//Msg( " fail too far\n" );
			return true;
		}

		// Make sure we can actually see them
		trace_t trace;
		Vector vecMins(-20,-20,-20);
		Vector vecMaxs(20,20,20);
		UTIL_TraceHull( m_pAttacker->WorldSpaceCenter(), pSurvivor->WorldSpaceCenter(), vecMins, vecMaxs, MASK_SHOT, m_pAttacker, COLLISION_GROUP_NONE, &trace );

		if( trace.fraction != 1.0f && trace.m_pEnt != pSurvivor )
		{
			//Msg( " fail can't see\n" );
			return true;
		}

		if ( fDotProd > m_fMostFacingDot )
		{
			m_pMostFacingSurvivor = pSurvivor;
			m_fMostFacingDot = fDotProd;
		}

		if ( ( fDist < m_fClosestDist ) || ( m_pClosestSurvivor == NULL ) )
		{
			m_pClosestSurvivor = pSurvivor;
			m_fClosestDist = fDist;
		}

		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
void CLeap::UpdateAbility( void )
{
	CTerrorPlayer *pOwner = GetOwner();
	if ( !pOwner )
		return;

	AssertMsg( pOwner->IsA( ZOMBIE_JOCKEY ), "CLeap ability on non-jockey!" );

	if ( !m_queuedLeap.Get().IsZero() )
		return;

	// If we were leaping and hit the ground or a ladder, end the leap
	if ( m_isLeaping )
	{
		const float MinimumLeapDuration = 0.3f;
		if ( pOwner->GetMoveType() == MOVETYPE_LADDER || (pOwner->GetGroundEntity() != NULL && m_leapStartTime + MinimumLeapDuration < gpGlobals->curtime) )
		{
			EndLeap();
			m_leapStartTime = 0.0f;
			StartActivationTimer( ZombieLeapInterval.GetFloat() );
			m_cooldownTimer.Start( ZombieLeapCooldown.GetFloat() );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
bool CLeap::HasAbilityTarget( void ) const
{
	return true;
}

//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
void CLeap::OnTouch( CBaseEntity *pOther )
{
#ifdef GAME_DLL
	return Named::CBaseAbility_OnTouch.Invoke( [&]() -> void
	{
#endif
	CTerrorPlayer *pOwner = GetOwner();
	if ( !pOwner )
		return;

	if ( pOwner->IsJockeyAttacker() )
		return;

	CBaseEntity *pGroundEntity = pOwner->GetGroundEntity();
	bool bOnGround = ( pGroundEntity != NULL ) && !pGroundEntity->IsPlayer();

	if ( pOther && pOther->IsPlayer() && !bOnGround && !pOwner->IsJockeyAttacker() && BaseClass::IsAbilityReadyToFire() )
	{
		CTerrorPlayer *pOtherPlayer = ToTerrorPlayer( pOther );
		if ( pOtherPlayer )
		{
			pOwner->OnLeptOnSurvivor( pOtherPlayer );
		}
	}
#ifdef GAME_DLL
	}, this, pOther );
#endif
}
#endif

//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL 
float CLeap::GetTimerPercent( void ) const
{
	CTerrorPlayer *owner = GetOwner();
	if( !owner )
		return 0.0f;

	if ( m_isLeaping )
	{
		if ( CanLeapAgain() )
		{
			return 1.0f;
		}

		return 0.0f;
	}

	return BaseClass::GetTimerPercent();
}
#endif


#ifdef CLIENT_DLL 
//--------------------------------------------------------------------------------------------------------
const char *CLeap::GetTimerBaseTexture( void ) const
{
	return "HUD/PZ_charge_bg";
}


//--------------------------------------------------------------------------------------------------------
const char *CLeap::GetTimerProgressTexture( void ) const
{
	return "HUD/PZ_charge_jockey";
}
#endif


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL 
bool CLeap::WantsCrosshairsNow( CUtlVector< C_BaseCombatCharacter * > *viableTarget ) const
{
	if( viableTarget )
		viableTarget->RemoveAll();

	CTerrorPlayer *owner = GetOwner();

	return ( owner && !owner->IsGhost() && IsAbilityReadyToFire() && !owner->IsJockeyAttacker()  );
}
#endif


//--------------------------------------------------------------------------------------------------------
