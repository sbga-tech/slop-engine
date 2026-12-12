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

#include "charge.h"
#include "in_buttons.h"
#include "terroractivities.h"
#include "igamemovement.h"
#include "terrorgamerules.h"
#include "particle_parse.h"
#include "sharedfunctorutils.h"

#include "querycache.h"

#ifdef GAME_DLL
#include "functorutils.h"
#include "igameevents.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_NETWORKCLASS_ALIASED( Charge, DT_Charge )

BEGIN_NETWORK_TABLE( CCharge, DT_Charge )
#ifdef CLIENT_DLL
RecvPropBool( RECVINFO( m_isCharging ) ),
RecvPropFloat( RECVINFO( m_chargeStartTime ) ),
RecvPropEHandle( RECVINFO( m_hPotentialTarget )),
#else
SendPropBool( SENDINFO( m_isCharging ) ), 
SendPropFloat( SENDINFO( m_chargeStartTime ) ), 
SendPropEHandle( SENDINFO( m_hPotentialTarget )),
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CCharge )
DEFINE_PRED_FIELD( m_isCharging, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
DEFINE_PRED_FIELD( m_chargeStartTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE ),
END_PREDICTION_DATA()
#endif


ConVar z_charge_start_speed("z_charge_start_speed", "250", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar z_charge_max_speed("z_charge_max_speed", "500", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar z_charge_force("z_charge_max_force", "800", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar z_charge_min_force("z_charge_min_force", "550", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar z_charge_duration("z_charge_duration", "2.5", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar z_charge_warmup("z_charge_warmup", "0.5", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar z_charge_damage("z_charge_max_damage", "10", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar z_charge_interval("z_charge_interval", "12", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar z_charge_tooshort("z_charge_tooshort", "0", FCVAR_REPLICATED | FCVAR_CHEAT );// 10 feet
#ifdef GAME_DLL
ConVar z_charge_prop_damage("z_charge_prop_damage", "20", FCVAR_CHEAT );
ConVar z_charger_max_prop_force("z_charger_max_prop_force", "3000", FCVAR_CHEAT );
ConVar z_charge_impact_radius("z_charge_impact_radius", "120", FCVAR_CHEAT );
ConVar z_charger_impact_epsilon("z_charger_impact_epsilon", "8", FCVAR_CHEAT );
#endif

LINK_ENTITY_TO_CLASS( ability_charge, CCharge );

#ifndef CLIENT_DLL
BEGIN_DATADESC( CCharge )
END_DATADESC()
#endif

//--------------------------------------------------------------------------------------------------------
CCharge::CCharge()
{
	m_hPotentialTarget.Set( NULL );
}


//--------------------------------------------------------------------------------------------------------
CCharge::~CCharge()
{
}


#if defined( GAME_DLL )
//--------------------------------------------------------------------------------------------------------
// This is a simple scan. If any survivor is in range, in my view cone, and visible, they're a potential
// target so long as I'd hit them if I traveled in a straight line towards them.
//--------------------------------------------------------------------------------------------------------
template< class PlayerType >
class ChargeTargetScan : public TargetScan< PlayerType >
{
public:
	ChargeTargetScan( PlayerType *me, int team, float maxRange ) : TargetScan< PlayerType >( me, team, 0.0f, maxRange )
	{
		m_maxRange = maxRange;
		m_vecMyPosition = me->WorldSpaceCenter();
		m_vecMyForward;
		me->GetVectors( &m_vecMyForward, NULL, NULL );
	}

	virtual bool operator() ( PlayerType *them )
	{
		VPROF( "TargetScan()" );
		if ( them != TargetScan<PlayerType>::m_me && 
			them->IsAlive() && 
			IsASurvivorTeam( them->GetTeamNumber() ) &&
			IsPotentialTarget( them ) )
		{
			// simplified range check
			Vector vecDist = m_vecMyPosition - them->WorldSpaceCenter();

			if ( vecDist.LengthSqr() > Square( m_maxRange ) )
			{
				// too far away
				return true;
			}

			if ( !TargetScan<PlayerType>::m_me->FInViewCone( them->WorldSpaceCenter() ) )
			{
				// Not in view cone
				return true;
			}

			if ( !IsTargetVisible( them ) )
			{
				// Not visible
				return true;
			}

			float flDistToLine = CalcDistanceToLineSegment( them->WorldSpaceCenter(), m_vecMyPosition, m_vecMyPosition + m_vecMyForward * m_maxRange );

			// This magic number is a guess. It should be the sum of the diameter of my bounding
			// box and the target's bounding box.
			if( flDistToLine <= 32.0f )
			{
				// Set this person as the target.
				TargetScan<PlayerType>::m_target = them;
			}
			else
			{
				return true;
			}

			TargetScan<PlayerType>::m_allTargets.AddToTail( them );
		}

		return true;
	}

protected:
	/**
	* Is the given actor a visible target?
	*/
	virtual bool IsTargetVisible( PlayerType *them ) const
	{
		// Instead of checking IsAbleToSee, we are going to just check LOS, 
		// and only to the neck so we don't target the feet and then get 
		// a blocked shot to the neck.  And furthermore, we are going to add Grates
		// to catch things you can see through but not really get a tongue through.

		MDLCACHE_CRITICAL_SECTION();
		
#ifdef GAME_DLL
		extern ConVar target_scan_use_query_cache;
		extern bool CTraceFilterSimpleListNoGhosts_ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask );
		if ( target_scan_use_query_cache.GetBool() )
		{
			return IsLineOfSightBetweenTwoEntitiesClear( TargetScan<PlayerType>::m_me, EOFFSET_MODE_EYEPOSITION, them, EOFFSET_MODE_EYEPOSITION, TargetScan<PlayerType>::m_me, 
				COLLISION_GROUP_NONE, (MASK_OPAQUE | CONTENTS_MONSTER | CONTENTS_HITBOX | CONTENTS_IGNORE_NODRAW_OPAQUE), CTraceFilterSimpleListNoGhosts_ShouldHitEntity, 1.0f, true );
		}
#endif
		
		trace_t trace;
		CTraceFilterSimpleListNoGhosts traceFilter( COLLISION_GROUP_NONE );
		traceFilter.AddEntityToIgnore( TargetScan<PlayerType>::m_me );		

		UTIL_TraceLine( TargetScan<PlayerType>::m_me->EyePosition(), them->EyePosition(), (MASK_OPAQUE | CONTENTS_MONSTER | CONTENTS_HITBOX | CONTENTS_IGNORE_NODRAW_OPAQUE), &traceFilter, &trace );
		if ( trace.fraction < 1.0f  &&  trace.m_pEnt != them )
			return false;

		return true;
	}

	/**
	* Is the given player a possible target at all?
	*/
	virtual bool IsPotentialTarget( PlayerType *them ) const
	{
		if ( them->IsGhost() )
			return false;

		if ( them->IsIncapacitated() )
			return false; // No incaps

		if ( them->IsPounceVictim() )
			return false; // No people wrestling with hunters

		if ( them->IsTongueVictim() )
			return false; // No people already constricted by a smoker.

		if ( them->IsFallingFromLedge() )
			return false; // No catching them as they plummet

		if ( them->GetFlags() & (FL_ONTRAIN|FL_FROZEN) )
			return false; // No people who aren't allowed to move

		return true;
	}

	float m_maxRange;
	Vector m_vecMyPosition;
	Vector m_vecMyForward;
};
#endif//CLIENT_DLL


//--------------------------------------------------------------------------------------------------------
// Handle propelling the survivor that this charger has struck
//--------------------------------------------------------------------------------------------------------
__declspec( noinline )
void ThrowImpactedSurvivor( CTerrorPlayer *pCharger, CTerrorPlayer *pSurvivor, float flChargeProgress, bool bDoDamage )
{
#ifdef GAME_DLL
	return Named::ThrowImpactedSurvivor.Invoke( [&]() -> void
	{
#endif
#if defined( GAME_DLL )
	// Compute the vector upon which to throw the victim (needs work - copied from tank right now)
	Vector to = pCharger->GetAbsVelocity();
	to.z = 0;
	to.NormalizeInPlace();

	to.z = 0.9f;
	to.NormalizeInPlace();

	if ( pSurvivor->GetMoveType() == MOVETYPE_LADDER )
	{
		pSurvivor->SetMoveType( MOVETYPE_WALK );
	}

	float flDamageToInflict = z_charge_damage.GetFloat();

	switch( GetDifficulty() )
	{
	case DIFFICULTY_EASY:
		flDamageToInflict *= 0.5f;
		break;
	case DIFFICULTY_HARD:
		flDamageToInflict *= 1.5f;
		break;
	case DIFFICULTY_IMPOSSIBLE:
		flDamageToInflict *= 2.0f;
		break;
	}

	float flForceToExert = MAX( z_charge_min_force.GetFloat() , z_charge_force.GetFloat() * flChargeProgress );

	// DO damage
	if( bDoDamage )
	{
		CTakeDamageInfo damageInfo( pCharger, pCharger, flDamageToInflict, DMG_CLUB );
		CalculateMeleeDamageForce( &damageInfo, to, pCharger->GetAbsOrigin(), 0.01f );
		pSurvivor->TakeDamage( damageInfo );
	}

	// Hurl the victim
	pSurvivor->Fling( flForceToExert * to, PLAYERANIMEVENT_CHARGERHIT, pCharger, 3.0f );

	IGameEvent* event = gameeventmanager->CreateEvent( "charger_impact" );
	if ( event )
	{
		event->SetInt( "userid", pCharger->GetUserID() );
		event->SetInt( "victim", pSurvivor->GetUserID() );
		gameeventmanager->FireEvent( event );
	}			

#endif//GAME_DLL
#ifdef GAME_DLL
	}, nullptr, pCharger, pSurvivor, flChargeProgress, bDoDamage );
#endif
}


//--------------------------------------------------------------------------------------------------------
#define CHARGE_POSITION_SAMPLE_PERIOD	0.1f
void CCharge::BeginCharge( void )
{
	m_isCharging = true;
	ClearAllSurvivorHits();
	m_vecChargeStartPosition = GetOwner()->GetAbsOrigin();
	GetOwner()->AddFlag( FL_FROZEN );

	GetOwner()->DoAnimationEvent( PLAYERANIMEVENT_CHARGESTART );

	m_TimerNextPositionSample.Start( CHARGE_POSITION_SAMPLE_PERIOD );
	m_vecLastSampledPosition = vec3_origin;

	m_bWasCarryingSurvivor = false;

	IGameEvent* event = gameeventmanager->CreateEvent( "charger_charge_start" );
	if ( event )
	{
		event->SetInt( "userid", GetOwner()->GetUserID() );
		gameeventmanager->FireEvent( event );
	}			

#if defined( GAME_DLL )
	GetOwner()->Vocalize( "ChargerZombie.Charge" );
#endif
}


//--------------------------------------------------------------------------------------------------------
void CCharge::EndCharge( void )
{
	// Default, ~12 second recharge after a charge that doesn't hit a survivor
	float flTimer = z_charge_interval.GetFloat();

	if( GetOwner() )
	{
		if( !m_isCharging )
		{
			return;
		}

		// The first time EndCharge is called, we have just been
		// constructed but not yet associated with an owner.
		GetOwner()->RemoveFlag( FL_FROZEN );
		GetOwner()->DoAnimationEvent( PLAYERANIMEVENT_CHARGESTOP );

#if defined( GAME_DLL )
		GetOwner()->OnCarryEnded();
#endif//GAME_DLL

		IGameEvent* event = gameeventmanager->CreateEvent( "charger_charge_end" );
		if ( event )
		{
			event->SetInt( "userid", GetOwner()->GetUserID() );
			gameeventmanager->FireEvent( event );
		}			

		CTerrorPlayer *pVictim = GetOwner()->GetPummelVictim() ? GetOwner()->GetPummelVictim() : GetOwner()->GetQueuedPummelVictim();
		if ( pVictim )
		{
			if ( pVictim->IsAlive() )
			{
				// we will pummel them. Long timer so we dont recharge while pummeling. 
				flTimer = 3600;
			}
			else
			{
				// Quick recharge after a successful charge that kills the victim
				flTimer = 0.2;
			}
		}
	}

	StartActivationTimer( flTimer );

	m_isCharging = false;
}

//--------------------------------------------------------------------------------------------------------
void CCharge::ResetChargeTimer()
{
	StartActivationTimer( 0.2f );
}

//--------------------------------------------------------------------------------------------------------
void CCharge::OnCreate( CTerrorPlayer *owner )
{
	EndCharge();

	BaseClass::OnCreate( owner );

	StartActivationTimer( 0.2f );

	m_TimerNextImpactSound.Start( 0.0 );

	m_chargeStartTime = gpGlobals->curtime;
}


//--------------------------------------------------------------------------------------------------------
int CCharge::GetButton( void ) const
{
	return IN_ATTACK;
}


//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
void CCharge::OnOwnerTakeDamage( const CTakeDamageInfo &info )
{
	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
		return;
}
#endif


//--------------------------------------------------------------------------------------------------------
bool CCharge::IsAbilityReadyToFire( void ) const
{
	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
		return false;

	if ( owner->IsGhost() )
		return false;

	if ( owner->GetPummelVictim() || owner->GetQueuedPummelVictim() )
		return false;

#ifdef GAME_DLL 
	if( owner->IsOnLadder() )
		return false;
#endif//GAME_DLL

	return (!m_isCharging && BaseClass::IsAbilityReadyToFire());
}


//--------------------------------------------------------------------------------------------------------
void CCharge::OnTouch( CBaseEntity *other )
{
	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
		return;
}


//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
void CCharge::OnStunned( float duration )
{
	if ( m_isCharging )
	{
		EndCharge();
		m_chargeStartTime = 0.0f;
	}

	SetSupressionTimer( duration );
}
#endif


//--------------------------------------------------------------------------------------------------------
void CCharge::ActivateAbility( void )
{
#ifdef GAME_DLL
	return Named::CCharge_ActivateAbility.Invoke( [&]() -> void
	{
#endif
	if( !IsAbilityReadyToFire() )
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

	if ( !owner->GetGroundEntity() && owner->GetMoveType() != MOVETYPE_LADDER )
		return;

	// do the charge
#ifndef CLIENT_DLL
	owner->OnChargeStart();
#endif

	BeginCharge();
	m_chargeStartTime = gpGlobals->curtime;
	
	// Set this timer really high so that the UI element doesn't start
	// updating while the charge is still underway.
	StartActivationTimer( 3600.0f );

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
#ifdef GAME_DLL
	}, this );
#endif
}


//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
bool CCharge::HandleCustomCollision( CBaseEntity *other, const Vector &impactPos, const Vector &impactDir, trace_t *trace, CMoveData *mv )
{
	return Named::CCharge_HandleCustomCollision.Invoke( [&]() -> bool
	{
	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
	{
		return false;
	}

	if( m_isCharging )
	{
		// Compute how far the charger has charged thus far. If it is a very short distance, the
		// charge impact is not as powerful.
		float flChargeDist = m_vecChargeStartPosition.DistToSqr( owner->GetAbsOrigin() );

		if( IsASurvivorTeam( other->GetTeamNumber() ) )
		{
			CTerrorPlayer *pSurvivor = ToTerrorPlayer( other );

			if( pSurvivor != NULL && !pSurvivor->IsIncapacitated() && !HasAlreadyHitSurvivor( pSurvivor->GetCharacter() ) )
			{
				CTerrorPlayer *struck = pSurvivor;

				// Remember that we bonked this survivor. Don't hit them again during this charge.
				MarkSurvivorAsHit( pSurvivor->GetCharacter() );

#if defined( GAME_DLL )
				if( flChargeDist < Square( z_charge_tooshort.GetFloat() ) )
				{
					// This charge was too short. Stagger both characters and end the charge.
					EndCharge();
					owner->OnStaggered( other );
					ToTerrorPlayer( other )->OnStaggered( owner );

					owner->EmitSound( "Zombie.Punch" );

					// Recover a little more quickly than a 'successful' charge.
					StartActivationTimer( z_charge_interval.GetFloat() / 2.0f );
					return true;
				}

				// play appropriate "struck" music
				pSurvivor->GetMusic()->OnStruck();
#endif//GAME_DLL

				// This value expresses how long/far we have been charging thus far.
				// A value of .1 means we are one-tenth of the way through a charge (fairly early)
				// A value of .9 means we are ninety percent through the charge, and have a lot of inertia.
				// We use this value to compute damage and force
				float flChargeProgress = CalculateChargeProgress();

				// Effects
				owner->EmitSound( "ChargerZombie.HitPerson" );

				// Count people we chuck around as well as a carried guy
				owner->IncrementPZCharges();

				if( owner->IsCarryAttacker() )
				{
					ThrowImpactedSurvivor( owner, struck, flChargeProgress, true );
				}
				else
				{
					// We're not carrying anyone yet so we should pick this survivor up and carry them.
					// First, we should do a trace and make sure picking up this survivor wouldn't embed them
					// into a wall. |
					trace_t trace;
					Vector vecMins( -13, -13, -24);
					Vector vecMaxs( 13, 13, 24 );

					UTIL_TraceHull( pSurvivor->WorldSpaceCenter(), pSurvivor->WorldSpaceCenter() + impactDir * 34.0f, vecMins, vecMaxs, owner->PlayerSolidMask(), pSurvivor, COLLISION_GROUP_PLAYER_MOVEMENT, &trace );

					if( trace.fraction < 1.0f )
					{
						// Tell our victim they've been mooshed into something.
						owner->OnSlammedSurvivor( pSurvivor, true );
						return true;
					}
					
					owner->OnStartCarryingVictim( pSurvivor );
					m_vecPositionWhereVictimWasGrabbed = owner->GetAbsOrigin();
				}

				return true;
			}
			return false;// Couldn't harm this survivor.
		}
		else
		{
			if( other->GetTeamNumber() != TEAM_ZOMBIE )
			{
				DoImpactProbe();

				// Didn't hit a survivor, so do the indirect check
				if( m_TimerNextImpactSound.IsElapsed() )
				{
					// Make a crunch sound, but don't spam if we hit multiple things rapidly.
					// owner->EmitSound( "ChargerZombie.ImpactHard" );
					m_TimerNextImpactSound.Start( 0.25f );
				}

#if defined( GAME_DLL )
				if( !other->IsWorld() )
				{
					if( other->ClassMatches( "prop_door_rotating") )
					{
						CDisablePredictionFiltering sendToAll;

						// Deliver a heinous dose of damage to destroy the door.
						CTakeDamageInfo damageInfo( owner, owner, 1000.0f, DMG_CLUB );
						CalculateMeleeDamageForce( &damageInfo, owner->EyeDirection3D(), owner->GetAbsOrigin(), 0.01f );
						other->TakeDamage( damageInfo );
					}
#if 1//Knock props around.
					else if( other->ClassMatches("prop_physics" ) )
					{
						IPhysicsObject *pPhysObj = other->VPhysicsGetObject();
						if( pPhysObj != NULL )
						{
							Vector vecForce = other->WorldSpaceCenter() - owner->GetAbsOrigin();
							VectorNormalize( vecForce );
							vecForce *= z_charger_max_prop_force.GetFloat();

							CDisablePredictionFiltering networkGibs;
							CTakeDamageInfo damageInfo( owner, owner, vecForce, owner->GetAbsOrigin(), z_charge_prop_damage.GetFloat(), DMG_CLUB );
							other->TakeDamage( damageInfo );

							if ( owner->IsCarryAttacker() )
							{
								if ( !Q_strcmp( STRING( gpGlobals->mapname ), "c6m1_riverbank" ) )
								{
									if ( !Q_strcmp( STRING( other->GetModelName() ), "models/props_urban/plastic_chair001_debris.mdl" ) )
									{
										IGameEvent *event = gameeventmanager->CreateEvent( "chair_charged" );
										if ( event )
										{
											event->SetInt( "userid", owner->GetUserID() );
											gameeventmanager->FireEvent( event );
										}
									}
								}
							}
						}
					}
#endif//Knock props around.
				}
#endif//GAME_DLL
			}

			return true;
		}
#if defined( GAME_DLL )
		owner->OnChargeEnd();
#endif
		return false;
	}

	return false;
	}, this, other, impactPos, impactDir, trace, mv );
}
#endif

#if defined( GAME_DLL )
class ChargeImpactDistributor
{
public:
	ChargeImpactDistributor( CCharge *pChargeAbility, float flRadius )
	{
		m_pChargeAbility = pChargeAbility;
		m_flRadius = flRadius;
	}

	bool operator() ( CBasePlayer *pPlayer )
	{
		CTerrorPlayer *pTerrorPlayer = ToTerrorPlayer( pPlayer );
		if ( pTerrorPlayer && pTerrorPlayer->IsAlive() && !pTerrorPlayer->IsIncapacitated() && 
		    !( pTerrorPlayer->IsOnASurvivorTeam() && m_pChargeAbility->HasAlreadyHitSurvivor( pTerrorPlayer->GetCharacter() ) ) )
		{
			CTerrorPlayer *pCharger = m_pChargeAbility->GetOwner();

			float flDist = pTerrorPlayer->WorldSpaceCenter().DistTo( pCharger->WorldSpaceCenter() );

			if( flDist <= m_flRadius )
			{
				// Stagger
				Vector vecStaggerFrom = pCharger->GetAbsOrigin();
				pTerrorPlayer->OnStaggered( NULL, &vecStaggerFrom );

				// Token damage
				CTakeDamageInfo damageInfo( pCharger, pCharger, 2.0f, DMG_CLUB );
				CalculateMeleeDamageForce( &damageInfo, -vecStaggerFrom, pCharger->GetAbsOrigin(), 0.01f );
				pTerrorPlayer->TakeDamage( damageInfo );
			}
		}
		return true;
	}

private:
	float	m_flRadius;
	CCharge	*m_pChargeAbility;
};
#endif//GAME_DLL


#if defined( GAME_DLL )
ConVar z_charger_probe_alone("z_charger_probe_alone", "6", FCVAR_CHEAT );
ConVar z_charger_probe_attack("z_charger_probe_attack", "24", FCVAR_CHEAT );
//--------------------------------------------------------------------------------------------------------
// Charger has hit something. Do the probing work to determine if it is a collision that should stop us.
//--------------------------------------------------------------------------------------------------------
ConVar z_charge_impact_angle("z_charge_impact_angle", ".7", FCVAR_CHEAT );
void CCharge::DoImpactProbe()
{
	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
		return;

	if( !(owner->GetFlags() & FL_ONGROUND) )
	{
		// Even if we have hit a wall, don't handle any collisions unless we're on the ground
		// or the charger and victim will stop in mid-air. (sjb)
		return;
	}

#if 1	// The new way
	trace_t trace;
	trace_t *pTheTrace = &trace;

	Vector vecTraceOrigin = owner->WorldSpaceCenter();
	Vector forward;
	owner->GetVectors( &forward, NULL, NULL );

	// Swell this a bit.
	Vector vecMins( -15, -15, -12);
	Vector vecMaxs( 15, 15, 24 );

	float flProbeDist = z_charger_probe_alone.GetFloat();
	int traceMask = owner->PlayerSolidMask();
	if( owner->IsCarryAttacker() )
	{
		// We have to honor the clip brushes that Survivors cannot pass through.
		traceMask |= owner->GetCarryVictim()->PlayerSolidMask();
		flProbeDist = z_charger_probe_attack.GetFloat();
	}

	UTIL_TraceHull( vecTraceOrigin, vecTraceOrigin + forward * flProbeDist, vecMins, vecMaxs, traceMask, NULL, COLLISION_GROUP_PLAYER_MOVEMENT, &trace );

#else  // The old way
	float flProbeDist = 32.0f;

	int traceMask = owner->PlayerSolidMask();

	if( owner->IsCarryAttacker() )
	{
		// We have to honor the clip brushes that Survivors cannot pass through.
		traceMask |= CONTENTS_PLAYERCLIP;
		flProbeDist += 20.0f;
	}

	// Examine the space in front of us and see why we may have stopped. If 
	// We find that it's due to hitting the world, we should stop the charge.
	// This is our opporunity to decide NOT to stop the charger in certain 
	// edge conditions.
	trace_t traceCenter;
	trace_t traceKnees;
	trace_t *pTheTrace = &traceCenter;
	Vector vecMins(-12,-12,-12);
	Vector vecMaxs(12,12,12);
	Vector forward;
	owner->GetVectors( &forward, NULL, NULL );
	Vector vecCenter = owner->WorldSpaceCenter();
	Vector vecKnees = (vecCenter + owner->GetAbsOrigin() ) * 0.5f;

	UTIL_TraceLine( vecCenter, vecCenter + forward * flProbeDist, traceMask, owner, COLLISION_GROUP_PLAYER_MOVEMENT, &traceCenter );
	UTIL_TraceLine( vecKnees, vecKnees + forward * flProbeDist, traceMask, owner, COLLISION_GROUP_PLAYER_MOVEMENT, &traceKnees );

	if( traceKnees.fraction < traceCenter.fraction )
	{
		pTheTrace = &traceKnees;
	}
#endif
	if( pTheTrace->m_pEnt != NULL )
	{
		IPhysicsObject *pPhys = pTheTrace->m_pEnt->VPhysicsGetObject();
		if( owner->IsCarryAttacker() && pPhys != NULL && FClassnameIs(pTheTrace->m_pEnt, "prop_car_alarm") )
		{
			//If this object happens to be a car alarm, do some damage on behalf of the 
			// survivor I am carrying so that they may set off the alarm. We have to do
			// this because the Charger doesn't actually let their survivor officially
			// collide with the car
			CTakeDamageInfo info;
			info.SetDamage( 1 );
			info.SetDamageType( DMG_CLUB );
			info.SetDamageForce( owner->GetAbsVelocity() );
			info.SetDamagePosition( pTheTrace->m_pEnt->WorldSpaceCenter() );
			info.SetAttacker( owner->GetCarryVictim() );
			info.SetInflictor( owner->GetCarryVictim() );
			pTheTrace->m_pEnt->TakeDamage( info );
			return;
		}
		else if( pPhys != NULL && pPhys->GetMass() < 250.0f  )
		{
			// Break small stuff.
			CTakeDamageInfo info;
			info.SetDamage( pTheTrace->m_pEnt->GetHealth() + 1 );
			info.SetDamageType( DMG_CLUB );
			info.SetDamageForce( owner->GetAbsVelocity() );
			info.SetDamagePosition( pTheTrace->m_pEnt->WorldSpaceCenter() );
			info.SetAttacker( owner );
			info.SetInflictor( owner );
			EHANDLE prop = pTheTrace->m_pEnt;
			pTheTrace->m_pEnt->TakeDamage( info );
			// A light prop which neither broke nor moved is still an obstacle (shqke/impactfix).
			if ( !prop || !prop->IsAlive() || prop->IsMarkedForDeletion() )
				return;
			pPhys = prop->VPhysicsGetObject();
			if ( !pPhys || !pPhys->IsAsleep() )
				return;
		}
	}

	if( pTheTrace->fraction < 1.0f && !ToTerrorPlayer( pTheTrace->m_pEnt ) )
	{
		// This probe hit something. Collect the dot product.
		float flDot = fabs( DotProduct( forward, pTheTrace->plane.normal ) );
		//Msg("SINGLE RAY DOT: %f\n", flDot );

		if( !owner->IsCarryAttacker() && flDot <= z_charge_impact_angle.GetFloat() )
		{
			// Just glance off
			return;
		}

		if( owner->IsCarryAttacker() )
		{
			// Tell our victim they've been mooshed into something.
			float flFallDist = m_vecPositionWhereVictimWasGrabbed.z - owner->GetAbsOrigin().z;
			bool bShouldIncap = flFallDist > 360.0f;
			owner->OnSlammedSurvivor( owner->GetCarryVictim(), true, bShouldIncap );
			return;
		}

		bool bShouldStumble = false;
		bool bShouldStop = true;
		bool bShouldImpact = false;

		if( DidLastChargeHitAnySurvivors() )
		{
			bShouldStop = true;
			bShouldImpact = true;
		}
		else
		{
			bShouldStumble = true;
			bShouldStop = true;
			bShouldImpact = true;
		}

		if( bShouldStumble )
		{
			// The charger stumbles
			ImpactStagger();
		}
		if( bShouldStop )
		{
			owner->EmitSound( "ChargerZombie.ImpactHard" );

			DispatchParticleEffect( "charger_wall_impact", owner->WorldSpaceCenter(), vec3_angle );

			// Stop charging
			EndCharge();
		}
		if( bShouldImpact )
		{
			ImpactRumble();
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CCharge::ImpactStagger()
{
#ifdef GAME_DLL
	return Named::CCharge_ImpactStagger.Invoke( [&]() -> void
	{
#endif
	// The charger staggers after this impact
	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
		return;

	Vector vecForward;
	owner->GetVectors( &vecForward, NULL, NULL );
	Vector vecStaggerFrom = owner->GetAbsOrigin() + vecForward * 12.0f;
	owner->OnStaggered( NULL, &vecStaggerFrom );
	owner->Vocalize( "ChargerZombie.Stagger" );
#ifdef GAME_DLL
	}, this );
#endif
}

//--------------------------------------------------------------------------------------------------------
void CCharge::ImpactRumble()
{
	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
		return;

	// Shake the screen and stumble nearby survivors.
	// Screenshake
	UTIL_ScreenShake( owner->GetAbsOrigin(), 5, 150, 1.5, z_charge_impact_radius.GetFloat(), SHAKE_START );

	// Create an impact zone that staggers survivors.
	ChargeImpactDistributor chargeImpact( this, z_charge_impact_radius.GetFloat() );
	ForEachPlayer( chargeImpact );
}

#endif//GAME_DLL

//--------------------------------------------------------------------------------------------------------
bool CCharge::IsActive( void ) const
{
#ifdef CLIENT_DLL
	return m_isCharging;
#else
	return m_isCharging;
#endif
}

//--------------------------------------------------------------------------------------------------------
void CCharge::UpdateAbility( void )
{
	if ( !m_isCharging )
	{
		UpdateChargeTarget();
		return;
	}

	CTerrorPlayer *pOwner = GetOwner();

	if( !pOwner )
		return;

#ifdef GAME_DLL
	if( m_bWasCarryingSurvivor && pOwner->GetCarryVictim() == NULL )
	{
		EndCharge();
		return;
	}
	else if( gpGlobals->curtime - m_chargeStartTime >= z_charge_duration.GetFloat() )
	{
		// Time's up. End the charge.
		if( pOwner->GetFlags() & FL_ONGROUND )
		{
			if( pOwner->IsCarryAttacker() )
			{
				float flFallDist = m_vecPositionWhereVictimWasGrabbed.z - pOwner->GetAbsOrigin().z;
				bool bShouldIncap = ( flFallDist > 360.0f );
				pOwner->OnSlammedSurvivor( pOwner->GetCarryVictim(), false, bShouldIncap );
				return;
			}

			EndCharge();
			return;
		}
	}

	if( m_TimerNextPositionSample.IsElapsed() && !pOwner->IsCarryAttacker() )
	{
		// This is our last hope should the collision heuristics fail to end a charge when
		// the charger hits something. If our position doesn't change over the sample period,
		// then assume we've hit something and end the charge.
		//float flDist = ( m_vecLastSampledPosition - GetOwner()->GetAbsOrigin() ).Length();
		//Msg("THE DIST IS: %f\n", flDist );

		if( (m_vecLastSampledPosition - pOwner->GetAbsOrigin()).Length() <= z_charger_impact_epsilon.GetFloat() )
		{
			ImpactRumble();
			EndCharge();

			if( !DidLastChargeHitAnySurvivors() )
			{
				ImpactStagger();
			}

			return;
		}

		m_vecLastSampledPosition = pOwner->GetAbsOrigin();
		m_TimerNextPositionSample.Start( CHARGE_POSITION_SAMPLE_PERIOD );
	}
	else
	{
		if( pOwner->IsCarryAttacker() && CalculateChargeProgress() >= 1.0f && pOwner->GetAbsVelocity() == vec3_origin && !(GetFlags() & FL_ONGROUND) )
		{
			// We're carrying someone, overdue to stop the charge, and not moving. Just give up and start pummeling.
			pOwner->OnSlammedSurvivor( pOwner->GetCarryVictim(), false );
			return;
		}
	}

	m_bWasCarryingSurvivor = ( pOwner->GetCarryVictim() != NULL );

	if( pOwner->IsCarryAttacker() )
	{
		DoImpactProbe();
	}
#endif//GAME_DLL
}


//--------------------------------------------------------------------------------------------------------
// Return true if we're pointed at a survivor that we could reach if we started charging right now
// CAVEAT: If that survivor is moving directly away from us, this could fail!
//--------------------------------------------------------------------------------------------------------
bool CCharge::HasAbilityTarget( void ) const
{
	return m_hPotentialTarget.Get() != NULL;
}


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL 
float CCharge::GetTimerPercent( void ) const
{
	CTerrorPlayer *owner = GetOwner();
	if( !owner )
		return 0.0f;

	if ( m_isCharging || owner->IsPummeling() || owner->GetQueuedPummelVictim() )
	{
		return 0.0f;
	}

	return BaseClass::GetTimerPercent();
}
#endif


#ifdef CLIENT_DLL 
//--------------------------------------------------------------------------------------------------------
const char *CCharge::GetTimerBaseTexture( void ) const
{
	return "HUD/PZ_charge_bg";
}


//--------------------------------------------------------------------------------------------------------
const char *CCharge::GetTimerProgressTexture( void ) const
{
	return "HUD/pz_charge_charger_charge";
}
#endif


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL 
bool CCharge::WantsCrosshairsNow( CUtlVector< C_BaseCombatCharacter * > *viableTarget ) const
{
	CTerrorPlayer *owner = GetOwner();

	if( !owner )
		return false;

	if ( owner->IsGhost() )
		return false;

	if( !IsAbilityReadyToFire() )
		return false;

	return true;
}
#endif

//--------------------------------------------------------------------------------------------------------
float CCharge::GetSpeedOverride( void ) const
{
#if 1
	if( m_isCharging )
	{
		float flWarmup = z_charge_warmup.GetFloat();
		float flProgress = CalculateChargeProgress();
		float flSpeed = z_charge_max_speed.GetFloat();

		if( flProgress <= flWarmup )
		{
			flSpeed = RemapVal( flProgress, 0.0f, flWarmup, z_charge_start_speed.GetFloat(), z_charge_max_speed.GetFloat() );
		}

		return flSpeed;
	}
#endif
	return BaseClass::GetSpeedOverride();
}


//--------------------------------------------------------------------------------------------------------
float CCharge::GetMaxSpeedOverride( void ) const
{
#if 1
	if( m_isCharging )
	{
		return z_charge_max_speed.GetFloat();
	}
#endif

	return BaseClass::GetMaxSpeedOverride();
}


//--------------------------------------------------------------------------------------------------------
// If we're charging and hit a survivor, we remember who we have hit so that we don't knock them twice.
//--------------------------------------------------------------------------------------------------------
void CCharge::MarkSurvivorAsHit( int nSurvivorCharacter )
{
	assert( nSurvivorCharacter >= 0 && nSurvivorCharacter < NUM_SURVIVOR_CHARACTERS_INCL_L4D1 );
	m_bHasHitSurvivor[ nSurvivorCharacter ] = true;
}


//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
bool CCharge::HasAlreadyHitSurvivor( int nSurvivorCharacter )
{
	assert( nSurvivorCharacter >= 0 && nSurvivorCharacter < NUM_SURVIVOR_CHARACTERS_INCL_L4D1 );
	return m_bHasHitSurvivor[ nSurvivorCharacter ];
}


//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
bool CCharge::DidLastChargeHitAnySurvivors()
{
	for( int i = 0 ; i < NUM_SURVIVOR_CHARACTERS_INCL_L4D1 ; i++ )
	{
		if( m_bHasHitSurvivor[ i ] == true )
			return true;
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
// Clear this only when STARTING A NEW CHARGE, because we want to keep this data around at the end
// of a charge so we can determine which survivors were hit during that charge.
//--------------------------------------------------------------------------------------------------------
void CCharge::ClearAllSurvivorHits()
{
	int i;
	for( i = 0 ; i < NUM_SURVIVOR_CHARACTERS_INCL_L4D1 ; i++ )
	{
		m_bHasHitSurvivor[ i ] = false;
	}
}


//--------------------------------------------------------------------------------------------------------
// If you pass false as bCompensate, you'll get the true charge progress value. Otherwise, you get 
// a compensated value that makes the charger impacts more interesting.
//--------------------------------------------------------------------------------------------------------
float CCharge::CalculateChargeProgress( bool bCompensate ) const
{
	float flTimeSpentCharging = gpGlobals->curtime - m_chargeStartTime;
	float flProgress = MIN( 1.0f, ( flTimeSpentCharging / z_charge_duration.GetFloat() ) );
	if( flProgress < 0.5f && bCompensate )
		flProgress = 0.5f;

	return flProgress;
}


//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
void CCharge::UpdateChargeTarget()
{
#if defined (GAME_DLL)

	CTerrorPlayer *owner = GetOwner();
	if ( owner == NULL )
		return;

	if( owner->IsGhost() )
		return;

	if( m_isCharging )
	{
		return;
	}

	MDLCACHE_CRITICAL_SECTION();

	// Trace out to a distance that's the speed multiplied by the time.
	float flChargeCheckDist = z_charge_max_speed.GetFloat() * z_charge_duration.GetFloat();
	flChargeCheckDist *= 0.9f; // Knock off 10 percent in case the target is moving (or does move) away from us.

	ChargeTargetScan<CTerrorPlayer> targetFinder( owner, TEAM_SURVIVOR, flChargeCheckDist );
	ForEachSurvivor( targetFinder );

	CBaseEntity *pOldTarget = m_hPotentialTarget.Get();
	m_hPotentialTarget = targetFinder.GetTarget();

	if ( pOldTarget != m_hPotentialTarget.Get() )
	{
		if ( m_hPotentialTarget.Get() )
		{		
			AbilityDebug( targetFinder.GetTarget(), "Charge targeting new victim." );
		}
		else
			AbilityDebug( "Charge not targeting anyone." );
	}
#endif
}
