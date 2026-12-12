// TankFist.cpp
// Implementation of the Tank's fist weapon
// Author: Michael Booth, October 2005
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#ifdef GAME_DLL
#include "namedpoints.h"
#include "zoneswitches.h"
#endif
#include "weapons/tankfist.h"
#include "cs_gamerules.h"
#include "terror/terrorshared.h"
#include "terrorgamerules.h"
#include "effect_dispatch_data.h"
#include "obstacle_pushaway.h"
#include "tier0/vprof.h"
#include "abilities/baseability.h"
#include "particle_parse.h"
#include "debugoverlay_shared.h"
#include "sharedfunctorutils.h"

#if defined( CLIENT_DLL )

	#include "c_cs_player.h"
	#include "c_te_effect_dispatch.h"

#else

	#include "cs_player.h"
	#include "te_effect_dispatch.h"

	#include "terror.h"
	#include "director.h"
	#include "doors.h"
	#include "zombiebot/witch/witch.h"
	#include "team.h"

extern ConVar ZombieAttackMovementPenalty;

#endif // CLIENT_DLL

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


ConVar HulkWindupTime( "tank_windup_time", ".5", FCVAR_CHEAT | FCVAR_REPLICATED, "Time from intent to swing that swing actually happens." );
ConVar HulkAttackRange( "tank_attack_range", "50", FCVAR_CHEAT | FCVAR_REPLICATED, "Distance from Survivor that tank triggers own swing." );
ConVar HulkFistRadius( "tank_fist_radius", "15", FCVAR_CHEAT | FCVAR_REPLICATED );	// Keeping this under 1/2 player bbox width is ideal

ConVar HulkSwingInterval( "tank_swing_interval", "1.5", FCVAR_CHEAT | FCVAR_REPLICATED, "Interval between tank swings" );
ConVar HulkSwingFastInterval( "tank_swing_fast_interval", "0.6", FCVAR_CHEAT | FCVAR_REPLICATED, "Interval between tank swings when he is clearing zombies out of his path" );
ConVar HulkSwingMissInterval( "tank_swing_miss_interval", "1.0", FCVAR_CHEAT | FCVAR_REPLICATED, "Interval between tank swings after a miss" );
ConVar HulkSwingDuration( "tank_swing_duration", "0.2", FCVAR_CHEAT | FCVAR_REPLICATED, "Duration of the actual swing" );
ConVar HulkSwingRange( "tank_swing_range", "56", FCVAR_CHEAT | FCVAR_REPLICATED, "Range of the actual swing" );
ConVar HulkSwingYaw( "tank_swing_yaw", "80", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar HulkSwingArc( "tank_swing_arc", "180", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar HulkSwingPhysicsPropForce( "tank_swing_physics_prop_force", "4.0", FCVAR_CHEAT | FCVAR_REPLICATED, "Multiplier for tank hitting a phys prop." );
ConVar HulkAutoSwing( "tank_auto_swing", "0", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar TankGroundPoundDuration( "tank_ground_pound_duration", "1.5", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar HulkPZForward( "tank_pz_forward", "-0.5", FCVAR_REPLICATED );

#ifdef GAME_DLL
extern ConVar ZombieTankFootstepShakeAmplitude;
extern ConVar ZombieTankFootstepShakeDuration;
extern ConVar ZombieTankFootstepShakeRadius;
extern ConVar ZombieTankFootstepShakeInterval;
ConVar ZombieTankGroundPoundRevealDistance( "tank_ground_pound_reveal_distance", "500", FCVAR_CHEAT );
#endif

extern ConVar ZombieDoorPoundDamage;
extern ConVar ZombieShowSwings;

IMPLEMENT_NETWORKCLASS_ALIASED( TankClaw, DT_WeaponTankClaw )

BEGIN_NETWORK_TABLE( CTankClaw, DT_WeaponTankClaw )
#ifdef CLIENT_DLL
	RecvPropBool( RECVINFO( m_isLowAttack ) ),
	RecvPropDataTable( RECVINFO_DT( m_lowAttackDurationTimer ), 0, &REFERENCE_RECV_TABLE(DT_CountdownTimer) ),
#else
	SendPropBool( SENDINFO( m_isLowAttack ) ),
	SendPropDataTable( SENDINFO_DT( m_lowAttackDurationTimer ), &REFERENCE_SEND_TABLE(DT_CountdownTimer) ),
#endif
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CTankClaw )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_tank_claw, CTankClaw );
PRECACHE_WEAPON_REGISTER( weapon_tank_claw );

#ifndef CLIENT_DLL
	BEGIN_DATADESC( CTankClaw )
	END_DATADESC()
#endif

#ifdef CLIENT_DLL
	// This useful value is declared in nav.h, but we need it on the client, too.
	#define HalfHumanHeight		VEC_HULL_MAX.z * 0.5f
	#define HumanHeight			VEC_HULL_MAX.z
#endif

//--------------------------------------------------------------------------------------------------
CTankClaw::CTankClaw()
{
	m_windupFinishedTimer.Invalidate();
	m_isLowAttack = false;
	m_lowAttackDurationTimer.Invalidate();
}


//--------------------------------------------------------------------------------------------------
void CTankClaw::Precache( void )
{
	BaseClass::Precache();

//	PrecacheScriptSound( "Claw.Swing" );
}


//--------------------------------------------------------------------------------------------------------
bool CTankClaw::CanPlayerMove( void ) const
{
	return !m_lowAttackDurationTimer.HasStarted() || m_lowAttackDurationTimer.IsElapsed();
}


//--------------------------------------------------------------------------------------------------
void CTankClaw::PrimaryAttack( void )
{
	if ( HulkAutoSwing.GetBool() )
	{
		return;
	}

	CTerrorPlayer *owner = GetPlayerOwner();
	if ( !owner )
		return;

	CBaseAbility *ability = owner->GetCustomAbility();
	if ( ability && ability->IsActive() )
		return; // can't swing while throwing

	if ( !owner->CanAttack() )
		return;

	IGameEvent * event = gameeventmanager->CreateEvent( "weapon_fire" );
	if( event )
	{
		event->SetInt( "userid", owner->GetUserID() );

		const char *weaponName = STRING( m_iClassname );
		if ( weaponName )
		{
			if ( strncmp( weaponName, "weapon_", 7 ) == 0 )
			{
				weaponName += 7;
			}
			event->SetString( "weapon", weaponName );
		}

		event->SetInt( "weaponid", GetWeaponID() );

#ifndef CLIENT_DLL
		gameeventmanager->FireEvent( event );
#else
		gameeventmanager->FireEventClientSide( event );
#endif
	}

	if ( GetAttackTimer().IsElapsed() )
	{
		TrySwing( HulkSwingInterval.GetFloat(), HulkSwingDuration.GetFloat(), HulkSwingRange.GetFloat(), NULL );
		if ( ability )
		{
			ability->SetSupressionTimer( HulkSwingInterval.GetFloat() );
		}
	}
}


//--------------------------------------------------------------------------------------------------
void CTankClaw::SecondaryAttack( void )
{
}


//--------------------------------------------------------------------------------------------------
float CTankClaw::SwingYawStart( void ) const
{
	return -HulkSwingArc.GetFloat() * 0.5f;
}


//--------------------------------------------------------------------------------------------------
float CTankClaw::SwingYawEnd( void ) const
{
	return HulkSwingArc.GetFloat() * 0.5f;
}


//--------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
float CTankClaw::GetPlayerDamage( CTerrorPlayer *struck ) const
{
	switch ( GetDifficulty() )
	{
	case DIFFICULTY_EASY:
		// 5 hits from max health
		return 24.0f;

	case DIFFICULTY_NORMAL:
		// 5 hits from max health
		return 24.0f;

	case DIFFICULTY_HARD:
		// 4 hits from max health
		return 33.0f;

	case DIFFICULTY_IMPOSSIBLE:
		// 1 hit == dead
		return 100.0f;
	}

	return 100.0f;
}


//--------------------------------------------------------------------------------------------------
void CTankClaw::OnPlayerHit( CTerrorPlayer *struck, bool didHitIncapacitate )
{
#ifdef GAME_DLL
	return Named::CTankClaw_OnPlayerHit.Invoke( [&]() -> void
	{
#endif
	CTerrorPlayer *attacker = GetPlayerOwner();

	if ( struck->IsOnASurvivorTeam() )
	{
		bool bForceRageDisplay = false;

		if ( CTerrorGameRules::IsSurvivalMode() )
		{
			// If we ever hit more than one survivor in a swing, we should rage display then

			int iStruckCount = GetStruckCount();

			if ( !HasBeenPreviouslyHit( struck ) )
			{
				iStruckCount++;
			}

			if ( iStruckCount >= 2 )
			{
				bForceRageDisplay = true;
			}
		}

		// let Tank know he successfully hit
		// only do this if our victim is low on health so the Tank stays dangerous
		if ( bForceRageDisplay || ( attacker->IsBot() && !struck->IsIncapacitated() && struck->GetHealth() < 33 ) || ( !attacker->IsBot() && didHitIncapacitate ) )
		{
			attacker->OnAttackSuccess( struck, didHitIncapacitate || bForceRageDisplay );
		}

		// this needs renaming
		attacker->OnHitSurvivorWithClaw( struck->GetCharacter() );
	}

	// emit sounds and effects of hit
	if ( struck->IsOnASurvivorTeam() && struck->IsIncapacitated() )
	{
		DispatchParticleEffect( "tank_survivor_pound", struck->GetAbsOrigin(), struck->GetAbsAngles() );
		attacker->EmitSound( "HulkZombie.PunchIncap" );
		struck->SpeakIfAllowed( "PlayerGroundPoundedByTank", SPEECH_PRIORITY_NORMAL );
	}
	else
	{
		attacker->EmitSound( "HulkZombie.Punch" );
	}

	// NOTE: Do not toss other zombies

	if ( struck->IsOnASurvivorTeam() && !struck->IsIncapacitated() )
	{
		Vector to = struck->GetAbsOrigin() - attacker->GetAbsOrigin();
		to.z = 0;
		to.NormalizeInPlace();

		to.z = 0.2f;
		to.NormalizeInPlace();

		if ( struck->GetMoveType() == MOVETYPE_LADDER )
		{
			struck->SetMoveType( MOVETYPE_WALK );
		}

		struck->SetGroundEntity( NULL );

		trace_t trace;
		Vector start = struck->GetAbsOrigin();
		Vector end = start + Vector( 0, 0, 18 );
		UTIL_TraceEntity( struck, start, end, struck->PlayerSolidMask(), struck, COLLISION_GROUP_PLAYER_MOVEMENT, &trace );
		if ( trace.fraction == 1.0f && !trace.startsolid && !trace.allsolid )
		{
			struck->SetAbsOrigin( trace.endpos );
		}

		struck->ApplyAbsVelocityImpulse( ZombieTankThrowForce.GetFloat() * to );
		struck->SetResponsibleForAirMovement( attacker );

		struck->DoAnimationEvent( PLAYERANIMEVENT_TANKPUNCHED );

		struck->ClearUseEntity();
	}

	StartAttackTimer( ZombieTankAttackInterval.GetFloat() );
#ifdef GAME_DLL
	}, this, struck, didHitIncapacitate );
#endif
}
#endif


//--------------------------------------------------------------------------------------------------
class HulkSmashableEnumerator : public IPartitionEnumerator
{
public:
	HulkSmashableEnumerator( CBaseCombatCharacter *owner, const QAngle eyeAngles )
	{
		m_owner = owner;
		m_bestHit = NULL;
		m_bestDot = -1.0f;
		m_eyeAngles = eyeAngles;
	}

	virtual IterationRetval_t EnumElement( IHandleEntity *pHandleEntity )
	{
#ifdef CLIENT_DLL
		CBaseEntity *entity = ClientEntityList().GetBaseEntityFromHandle( pHandleEntity->GetRefEHandle() );
#else
		CBaseEntity *entity = gEntList.GetBaseEntity( pHandleEntity->GetRefEHandle() );
#endif // CLIENT_DLL

		if ( !entity || entity == m_owner )
		{
			return ITERATION_CONTINUE;
		}

		// We need to do an explicit LOS check because the partition code can't rotate the box that
		// is sweeping along the ray so there is no way to prevent it from reaching behind us
		// when facing a world 45 angle without it also leaving a gap when facing 0.
		Vector eyePosition = m_owner->EyePosition();
		Vector eyeForward;
		QAngle eyeAngles = m_eyeAngles;
		AngleVectors( eyeAngles, &eyeForward );
		Vector meToEntity;
		meToEntity = entity->WorldSpaceCenter() - m_owner->EyePosition();
		meToEntity.NormalizeInPlace();
		if ( DotProduct( meToEntity, eyeForward ) < 0.0f )
			return ITERATION_CONTINUE;	// It's behind me.  Try to find something else.

		trace_t tr;
		UTIL_TraceLine( eyePosition, entity->WorldSpaceCenter(), MASK_SOLID, m_owner, COLLISION_GROUP_NONE, &tr );
		if ( tr.fraction != 1.0f  &&  tr.m_pEnt != entity  && tr.m_pEnt && tr.m_pEnt->GetMoveParent() != entity )
		{
			if ( !entity->IsPlayer() )
			{
				return ITERATION_CONTINUE;	// There is something between us and them.
			}
			UTIL_TraceLine( eyePosition, entity->GetAbsOrigin(), MASK_SOLID, m_owner, COLLISION_GROUP_NONE, &tr );
			if ( tr.fraction != 1.0f  &&  tr.m_pEnt != entity  && tr.m_pEnt && tr.m_pEnt->GetMoveParent() != entity )
			{
				UTIL_TraceLine( eyePosition, entity->EyePosition(), MASK_SOLID, m_owner, COLLISION_GROUP_NONE, &tr );
				if ( tr.fraction != 1.0f  &&  tr.m_pEnt != entity  && tr.m_pEnt && tr.m_pEnt->GetMoveParent() != entity )
				{
					return ITERATION_CONTINUE;	// There is something between us and them.
				}
			}
		}

		if ( ToTerrorPlayer(entity) && ToTerrorPlayer(entity)->IsA(ZOMBIE_WITCH) )
			return ITERATION_CONTINUE;	// Don't swing at witches, you can't push them anyway.

		// Separating out all the things we can hit to make breakpoints more explicit...
		if ( IsPushableEntity( entity ) )
		{
			TrackHit( entity );
			return ITERATION_CONTINUE;
		}

		if ( IsPushAwayEntity( entity ) )
		{
			TrackHit( entity );
			return ITERATION_CONTINUE;
		}

		// no breakable checking on the client :(
#ifndef CLIENT_DLL
		if ( IsBreakableEntity( entity, true ) )
		{
			TrackHit( entity );
			return ITERATION_CONTINUE;
		}
#endif

		if ( entity->IsPlayer() )
		{
			TrackHit( entity );
			return ITERATION_CONTINUE;
		}

		// Hit infected
		if ( entity->MyCombatCharacterPointer() != NULL )
		{
			TrackHit( entity );
			return ITERATION_CONTINUE;
		}

		if ( FClassnameIs( entity, "func_door*" ) || FClassnameIs( entity, "prop_door*" ) )
		{
			TrackHit( entity );
			return ITERATION_CONTINUE;
		}

		if ( FClassnameIs( entity, "finale_trigger" ) || FClassnameIs( entity, "trigger_finale" ) )
		{
			TrackHit( entity );
			return ITERATION_CONTINUE;
		}

		return ITERATION_CONTINUE;
	}

	CBaseEntity *GetBestTarget( void )
	{
		return m_bestHit;
	}

	const CUtlVector< CBaseEntity * > &GetTargets( void )
	{
		return m_targets;
	}

private:

	void TrackHit( CBaseEntity *entity )
	{
		Vector eyePosition = m_owner->EyePosition();
		Vector eyeForward;
		AngleVectors(m_eyeAngles, &eyeForward);
		Vector meToEntity;
		meToEntity = entity->WorldSpaceCenter() - m_owner->EyePosition();
		meToEntity.NormalizeInPlace();
		if ( DotProduct( meToEntity, eyeForward ) > m_bestDot )
		{
			m_bestDot = DotProduct( meToEntity, eyeForward );
			m_bestHit = entity;
		}

		if ( m_targets.Find( entity ) == m_targets.InvalidIndex() )
		{
			m_targets.AddToTail( entity );
		}
	}

	CBaseCombatCharacter *m_owner;
	CBaseEntity *m_bestHit;
	float m_bestDot;
	QAngle m_eyeAngles;
	CUtlVector< CBaseEntity * > m_targets;
};


//--------------------------------------------------------------------------------------------------
void CTankClaw::ItemPostFrame( void )
{
	VPROF( "CTankClaw::ItemPostFrame" );
	CTerrorPlayer *me = GetPlayerOwner();
	if ( me == NULL)
	{
		return;
	}

	if ( me->IsIncapacitated() )
	{
		return;
	}

	if ( m_windupFinishedTimer.HasStarted() && m_windupFinishedTimer.IsElapsed() )
	{
		m_windupFinishedTimer.Invalidate();
		OnWindupFinished();
	}

	BaseClass::ItemPostFrame();
}


//--------------------------------------------------------------------------------------------------------
void CTankClaw::ItemBusyFrame( void )
{
	VPROF( "CTankClaw::ItemBusyFrame" );
	BaseClass::ItemBusyFrame();
}


//--------------------------------------------------------------------------------------------------
void CTankClaw::TrySwing( float attackInterval, float swingDuration, float range, CBaseEntity *target )
{
	CCSPlayer *player = GetPlayerOwner();
	if ( player == NULL )
		return;

	if ( IsAttacking() )
		return;

	if ( target )
	{
		QAngle angles;
		Vector dir = target->WorldSpaceCenter() - ShootPosition();
		dir.NormalizeInPlace();
		VectorAngles( dir, angles );
		m_swingPitch = angles[PITCH];
	}
	else
	{
		m_swingPitch = EyeAngles()[PITCH];
	}

	float windupTime = HulkWindupTime.GetFloat();

	m_swingDuration = swingDuration;
	StartAttackTimer( attackInterval + windupTime );
	m_flNextPrimaryAttack = m_flNextSecondaryAttack = gpGlobals->curtime + attackInterval + windupTime ;
	SetSwingRange(range);

	m_windupFinishedTimer.Start(windupTime);

#ifndef CLIENT_DLL
	// Windup sound is part of this.  It's a uuhhhhOOH!
	player->EmitSound( "HulkZombie.Attack" );
#endif

	OnSwingStart();
}


//--------------------------------------------------------------------------------------------------
void CTankClaw::SweepFist( const Vector &start, const Vector &end )
{
	CTerrorPlayer *me = GetPlayerOwner();
	if ( me == NULL)
	{
		return;
	}

#ifndef CLIENT_DLL
	// Move other players back to history positions based on local player's lag
	lagcompensation->StartLagCompensation( me, LAG_COMPENSATE_BOUNDS );
#endif // CLIENT_DLL

	int mask = MASK_SOLID|CONTENTS_DEBRIS;

	float size = HulkFistRadius.GetFloat();
	Vector mins( -size, -size, -size );
	Vector maxs( size, size, size );

	CTraceFilterSimpleListNoGhosts traceFilter( COLLISION_GROUP_NONE );
#ifdef GAME_DLL
	if ( g_Zone.FistPassOwner )
		traceFilter.SetPassEntity( me );
	else
#endif
		traceFilter.AddEntityToIgnore( me );

	trace_t result;
	CBaseEntity *struck = NULL;

	UTIL_TraceHull( start, end, mins, maxs, mask, &traceFilter, &result );

	if ( ZombieShowSwings.GetBool() )
	{
		NDebugOverlay::SweptBox( start, end, mins, maxs, vec3_angle, 255, 255, 255, 50, 10.1f );
	}


	struck = result.DidHitNonWorldEntity() ? result.m_pEnt : NULL;

	if ( struck == NULL )
	{
		// trace from Tank center to fist to catch very close up targets
		// hull cannot exceed size of Tank itself

		const float bodySize = VEC_HULL_MAX.x - 1.0f;
		Vector bodyMins( -bodySize, -bodySize, -bodySize );
		Vector bodyMaxs( bodySize, bodySize, bodySize );
		UTIL_TraceHull( me->WorldSpaceCenter(), end, bodyMins, bodyMaxs, mask, &traceFilter, &result );

		if ( ZombieShowSwings.GetBool() )
		{
			NDebugOverlay::SweptBox( me->WorldSpaceCenter(), end, bodyMins, bodyMaxs, vec3_angle, 255, 255, 255, 50, 10.1f );
		}


		struck = ( !result.allsolid && !result.startsolid && result.DidHitNonWorldEntity() ) ? result.m_pEnt : NULL;
	}

	// fix tank being able to claw people through walls and doors
	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		if ( struck )
		{
			trace_t visibilityTrace;
			UTIL_TraceLine( me->EyePosition(), result.endpos, mask, &traceFilter, &visibilityTrace );

			if ( ZombieShowSwings.GetBool() )
			{
				NDebugOverlay::Line( me->EyePosition(), result.endpos, 255, 0, 0, true, 10.1f );
			}

			// We hit the world, ignore this hit
			if ( visibilityTrace.DidHitWorld() )
			{
				struck = NULL;
			}
		}
	}

	bool bHitSurvivor = struck && struck->IsPlayer() && IsASurvivorTeam( struck->GetTeamNumber() );

	if ( struck )
	{
		// can only hit one Survivor per swing
		bool bHitMultipleSurvivors = ( CTerrorGameRules::HasPlayerControlledZombies() || CTerrorGameRules::IsSurvivalMode() );

		if ( !bHitSurvivor || !m_didHitSurvivor || bHitMultipleSurvivors )
		{
			Vector toVictim = struck->GetAbsOrigin() - me->GetAbsOrigin();
			toVictim.NormalizeInPlace();

			OnHit( result, toVictim, !HasBeenPreviouslyHit( struck ) );

			MarkAsHit( struck );

			if ( bHitSurvivor )
			{
				m_didHitSurvivor = true;
			}
		}
	}
	else if ( result.DidHitWorld() )
	{
		Vector toFist = end - me->WorldSpaceCenter();
		toFist.NormalizeInPlace();

		OnHit( result, toFist, !m_didHitWorld );
		m_didHitWorld = true;
	}

#ifndef CLIENT_DLL

	// Tank fist should hit all the survivors with the same swing.
	// the above trace would only hit the first one that the box sweep touched. Here we explicitly test
	// each survivor against the current sweep. Good thing there's only 4 of them!

	if ( bHitSurvivor && ( CTerrorGameRules::HasPlayerControlledZombies() || CTerrorGameRules::IsSurvivalMode() ) )
	{
		// Trace against each survivor with each sweep so we can hit multiple with one sweep iteration
		CTeam *pTeam = GetGlobalTeam( TEAM_SURVIVOR );

		if ( pTeam )
		{
			for ( int i=0; i<pTeam->GetNumPlayers(); i++ )
			{
				CBasePlayer *pPlayer = pTeam->GetPlayer( i );

				if ( !pPlayer )
					continue;

				if ( HasBeenPreviouslyHit( pPlayer ) )
					continue;

				if ( !pPlayer->IsAlive() )
					continue;

				trace_t trace;
				UTIL_TraceModel( start, end, mins, maxs, pPlayer, COLLISION_GROUP_PLAYER_MOVEMENT, &trace );

				if ( trace.m_pEnt != pPlayer )
					continue;

				// make sure they're not behind a wall
				trace_t visibilityTrace;
				UTIL_TraceLine( me->EyePosition(), trace.endpos, mask, &traceFilter, &visibilityTrace );

				if ( ZombieShowSwings.GetBool() )
				{
					NDebugOverlay::Line( me->EyePosition(), trace.endpos, 255, 0, 0, true, 10.1f );
				}

				// We hit the world, ignore this hit
				if ( visibilityTrace.DidHitWorld() )
				{
					continue;
				}

				// damage this player
				Vector toVictim = pPlayer->GetAbsOrigin() - me->GetAbsOrigin();
				toVictim.NormalizeInPlace();

				OnHit( trace, toVictim, !HasBeenPreviouslyHit( pPlayer ) );

				MarkAsHit( pPlayer );
			}			
		}
	}	

#endif

#ifndef CLIENT_DLL
	lagcompensation->FinishLagCompensation( me );
#endif // CLIENT_DLL
}


//--------------------------------------------------------------------------------------------------
void CTankClaw::DoSwing( void )
{
#ifdef GAME_DLL
	return Named::CTankClaw_DoSwing.Invoke( [&]() -> void
	{
#endif
	CTerrorPlayer *me = GetPlayerOwner();
	if ( me == NULL)
	{
		return;
	}

	// actually trace the Tank's fist as the animation swings it through space
	Vector fistPos;
	QAngle fistAngles;

	const char *pAttachmentName = "rhand";
	const char *pBoneName = "ValveBiped.Bip01_R_Hand";

	// HACK: Choose the correct hand based on the sequence.
	// Have to use known sequence numbers to avoid re-shipping the tank model
	CTerrorPlayerAnimState *pAnimState = me->GetPlayerAnimState();
	if ( pAnimState )
	{
		CAnimationLayer *pAnimLayer = pAnimState->GetGestureAnimLayer( GESTURE_SLOT_ATTACK_AND_RELOAD );
		if ( pAnimLayer )
		{
			int iSequence = pAnimLayer->GetSequence();
			if ( iSequence == 44 || iSequence == 45 )
			{
				pAttachmentName = "lhand";
				pBoneName = "ValveBiped.Bip01_L_Hand";
			}
		}
	}

	bool foundPos = me->GetAttachment( pAttachmentName, fistPos, fistAngles );
	if ( !foundPos )
	{
		int bone = me->LookupBone( pBoneName );
		if ( bone >= 0 )
		{
			foundPos = true;
			me->GetBonePosition( bone, fistPos, fistAngles );
		}
	}

	if ( foundPos )
	{
		SweepFist( m_lastFistPos, fistPos );
		m_lastFistPos = fistPos;
	}

#ifdef GAME_DLL
	}, this );
#endif
}


//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
class GroundPoundReveal
{
	Vector m_origin;
public:
	GroundPoundReveal( const Vector &origin )
	{
		m_origin = origin;
	}

	bool operator()( CTerrorPlayer *survivor )
	{
		float distance = survivor->WorldSpaceCenter().DistTo( m_origin );
		const float MaxDistance = ZombieTankGroundPoundRevealDistance.GetFloat();
		if ( distance < MaxDistance )
		{
			survivor->CreateNoise( 255 );
		}

		return true;
	}
};
#endif

//--------------------------------------------------------------------------------------------------
__declspec( noinline )
void CTankClaw::GroundPound( void )
{
#ifdef GAME_DLL
	return Named::CTankClaw_GroundPound.Invoke( [&]() -> void
	{
#endif
	CCSPlayer *owner = GetPlayerOwner();
	if (owner == NULL)
		return;

#ifdef GAME_DLL
	// Shake screen of everyone nearby
	UTIL_ScreenShake( owner->GetAbsOrigin(), ZombieTankFootstepShakeAmplitude.GetFloat(), 150.0, ZombieTankFootstepShakeDuration.GetFloat(), ZombieTankFootstepShakeRadius.GetFloat(), SHAKE_START );

	// Make nearby survivors visible
	GroundPoundReveal reveal( owner->GetAbsOrigin() );
	ForEachSurvivor( reveal );
#endif

	// Deal ground pound damage all at once
	Vector eyeForward;
	AngleVectors(owner->EyeAngles(), &eyeForward);
	eyeForward.z = 0;
	const Vector start = owner->EyePosition() + eyeForward * HalfHumanHeight * 0.75f;

	QAngle eyeAngles;
	eyeAngles[PITCH] = 90.0f;
	eyeAngles[YAW] = 0.0f;
	eyeAngles[ROLL] = 0.0f;
	AngleVectors(eyeAngles, &eyeForward);

	const Vector end = start + eyeForward * HumanHeight;
	const Vector mins( -HalfHumanHeight, -HalfHumanHeight, 0 );
	const Vector maxs(  HalfHumanHeight,  HalfHumanHeight, 0 );

	Ray_t ray;
	ray.Init( start, end, mins, maxs );

	HulkSmashableEnumerator enumerator( owner, eyeAngles );
	partition->EnumerateElementsAlongRay( PARTITION_ENGINE_SOLID_EDICTS, ray, false, &enumerator );

	const CUtlVector< CBaseEntity * > &targets = enumerator.GetTargets();

	bool bHumanZombies = CTerrorGameRules::HasPlayerControlledZombies();
	bool hitAnything = false;
#ifndef CLIENT_DLL
	for ( int i=0; i<m_lowAttackTargets.Count(); ++i )
	{
		CBaseEntity *entity = m_lowAttackTargets[i];
		if ( !entity )
			continue;

		int entityTeamNumber = entity->GetTeamNumber();

		//  Versus mode only hits a max of 1 survivor per swing
		if ( m_didHitSurvivor && bHumanZombies && IsASurvivorTeam( entityTeamNumber ) )
			continue;

		if ( entity->IsAlive() )
		{
			CTerrorPlayer *targetPlayer = ToTerrorPlayer( entity );
			if ( targetPlayer && IsASurvivorTeam( entityTeamNumber ) && !targetPlayer->IsIncapacitated() )
				continue;

			trace_t trace;
			CTraceFilterNoNPCsOrPlayer traceFilter( NULL, COLLISION_GROUP_NONE );

			const Vector start = owner->Weapon_ShootPosition();
			const Vector end = entity->WorldSpaceCenter();
			int mask = MASK_SOLID|CONTENTS_DEBRIS;
			UTIL_TraceLine( start, end, mask, &traceFilter, &trace );
			trace.m_pEnt = entity;
			OnHit( trace, end - start, true );
			MarkAsHit( entity );
			hitAnything = true;

			if ( targetPlayer && IsASurvivorTeam( entityTeamNumber ) )
			{
				m_didHitSurvivor = true;
			}
		}
	}
#endif

	for ( int i=0; i<targets.Count(); ++i )
	{
		CBaseEntity *entity = targets[i];
		int entityTeamNumber = entity->GetTeamNumber();

		//  Versus mode only hits a max of 1 survivor per swing
		if ( m_didHitSurvivor && bHumanZombies && IsASurvivorTeam( entityTeamNumber ) )
			continue;

		trace_t trace;
		CTraceFilterNoNPCsOrPlayer traceFilter( NULL, COLLISION_GROUP_NONE );

		CTerrorPlayer *targetPlayer = ToTerrorPlayer( entity );
		if ( targetPlayer && IsASurvivorTeam( entityTeamNumber ) && !targetPlayer->IsIncapacitated() )
			continue;

#ifndef CLIENT_DLL
		// Skip ents that were in m_lowAttackTargets and were enumerated above
		if ( entity->IsAlive() && m_lowAttackTargets.HasElement( entity ) )
			continue;
#endif

		const Vector start = owner->Weapon_ShootPosition();
		const Vector end = entity->WorldSpaceCenter();
		int mask = MASK_SOLID|CONTENTS_DEBRIS;
		UTIL_TraceLine( start, end, mask, &traceFilter, &trace );
		if ( trace.fraction == 1.0f )
		{
			trace.m_pEnt = entity;
			OnHit( trace, end - start, true );
			MarkAsHit( entity );
			hitAnything = true;

			if ( targetPlayer && IsASurvivorTeam( entityTeamNumber ) )
			{
				m_didHitSurvivor = true;
			}
		}
	}

	SetInSwing( false );
	OnSwingEnd( hitAnything );
#ifdef GAME_DLL
	}, this );
#endif
}

//--------------------------------------------------------------------------------------------------
void CTankClaw::OnWindupFinished( void )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if ( player == NULL )
	{
		return;
	}

	StartSwingTimer( m_swingDuration );
	SetLastSwingVector( vec3_origin );
	SetInSwing( true );
	SetSwingTries( 0 );
	SetStruckCount( 0 );

	// If we're looking toward a survivor, try hitting them first
	const float aimTolerance = 0.2f;
	TargetScan< CTerrorPlayer > targetScan( player, TEAM_SURVIVOR, aimTolerance, HulkSwingRange.GetFloat() );
#ifdef GAME_DLL
	if ( !g_Zone.ManualClawAim )
#endif
		ForEachTerrorPlayer( targetScan );
	CTerrorPlayer *pointedAt = targetScan.GetTarget();
	if ( pointedAt )
	{
		m_lastFistPos = pointedAt->WorldSpaceCenter();
	}
	else
	{
		// Otherwise, start the fist out in front
		Vector forward;
		player->EyeVectors( &forward );
		m_lastFistPos = player->EyePosition() + forward * HulkSwingRange.GetFloat();
	}

	m_didHitWorld = false;
	m_didHitSurvivor = false;

	if ( m_isLowAttack )
	{
		GroundPound();
	}
	else
	{
		DoSwing();
	}
}


//--------------------------------------------------------------------------------------------------
Vector CTankClaw::GetSwingForward( void )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if (player == NULL)
		return Vector( 0, 0, 0 );

	Vector forward;
	QAngle swingAngles = EyeAngles();

	// The hulk's claw always wants to swing straight out, otherwise he won't be able to swing outside his own collision.
	swingAngles[PITCH] = m_swingPitch;

	AngleVectors( swingAngles, &forward );

	return forward;
}

//--------------------------------------------------------------------------------------------------
void CTankClaw::OnSwingStart( void )
{
	CCSPlayer *owner = GetPlayerOwner();
	if ( owner == NULL )
		return;

	// player "shoot" animation
	owner->SetAnimation( PLAYER_ATTACK1 );

	Vector forward;
	owner->EyeVectors( &forward );
	m_lastFistPos = owner->EyePosition() + forward * HulkSwingRange.GetFloat();

	m_didHitWorld = false;
	m_didHitSurvivor = false;

#ifdef GAME_DLL
	m_lowAttackTargets.RemoveAll();
#endif

	float flRequiredForward = 0.0f;

	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		flRequiredForward = HulkPZForward.GetFloat();
	}

	if ( forward.z <= flRequiredForward )
	{
		/* No need to force a ground pound - no invisible survivors to reveal
		if ( forward.z < -0.7f )
		{
			m_isLowAttack = true;
			m_lowAttackDurationTimer.Start( TankGroundPoundDuration.GetFloat() );
		}
		*/

		// Check for low attack targets
		Vector eyeForward;
		AngleVectors(owner->EyeAngles(), &eyeForward);
		eyeForward.z = 0;
		const Vector start = owner->EyePosition() + eyeForward * HalfHumanHeight * 0.75f;

		QAngle eyeAngles;
		eyeAngles[PITCH] = 90.0f;
		eyeAngles[YAW] = 0.0f;
		eyeAngles[ROLL] = 0.0f;
		AngleVectors(eyeAngles, &eyeForward);

		const Vector end = start + eyeForward * HumanHeight * 2;
		const Vector mins( -HumanHeight, -HumanHeight, -HumanHeight );
		const Vector maxs(  HumanHeight,  HumanHeight, HumanHeight );

		Ray_t ray;
		ray.Init( start, end, mins, maxs );

		HulkSmashableEnumerator enumerator( owner, eyeAngles );
		partition->EnumerateElementsAlongRay( PARTITION_ENGINE_SOLID_EDICTS, ray, false, &enumerator );

#ifdef GAME_DLL
		if ( ZombieShowSwings.GetBool() )
		{
			NDebugOverlay::SweptBox( start, end, mins, maxs, vec3_angle, 255, 255, 255, 50, 10.1f );
		}
#endif

		const CUtlVector< CBaseEntity * > &targets = enumerator.GetTargets();
		for ( int i=0; i<targets.Count(); ++i )
		{
			CTerrorPlayer *player = ToTerrorPlayer( targets[i] );
			if ( !player )
				continue;

			if ( !player->IsOnASurvivorTeam() )
				continue;

			if ( player->IsAlive() && player->IsIncapacitated() )
			{
				// Check if we can see EyePosition, or the "rfoot", or "eyes" attachments, since he can extend
				// way beyond his bounding box.
				trace_t trace;
				CTraceFilterNoNPCsOrPlayer filter( NULL, COLLISION_GROUP_NONE );
				Vector end = player->EyePosition();
				QAngle angles;
				UTIL_TraceLine( owner->EyePosition(), end, owner->PlayerSolidMask(), &filter, &trace );
				if ( trace.fraction < 1.0f )
				{
					player->GetAttachment( "rfoot", end, angles );
					UTIL_TraceLine( owner->EyePosition(), end, owner->PlayerSolidMask(), &filter, &trace );
				}
				if ( trace.fraction < 1.0f )
				{
					player->GetAttachment( "eyes", end, angles );
					UTIL_TraceLine( owner->EyePosition(), end, owner->PlayerSolidMask(), &filter, &trace );
				}

				if ( trace.fraction == 1.0f )
				{
#ifdef GAME_DLL
					m_lowAttackTargets.AddToTail( player );
#else
					m_isLowAttack = true;
					m_lowAttackDurationTimer.Start( TankGroundPoundDuration.GetFloat() );
#endif
					continue;
				}
			}
		}

#ifdef GAME_DLL
		if ( m_lowAttackTargets.Count() )
		{
			m_isLowAttack = true;
			m_lowAttackDurationTimer.Start( TankGroundPoundDuration.GetFloat() );
		}
#endif
	}
	else
	{
		m_isLowAttack = false;
		m_lowAttackDurationTimer.Invalidate();
	}

	SendWeaponAnim( ACT_VM_PRIMARYATTACK );
	if ( m_isLowAttack )
	{
		owner->DoAnimationEvent( PLAYERANIMEVENT_MELEE_SWEEP );
	}
	else
	{
		owner->DoAnimationEvent( PLAYERANIMEVENT_MELEE );
	}
}


//--------------------------------------------------------------------------------------------------
class HitTest
{
public:
	HitTest( void )
	{
		m_hitZombie = false;
		m_onlyZombies = true;
	}

	bool operator()( CBaseEntity *struck )
	{
		if ( struck->IsPlayer() )
		{
			if ( struck->GetTeamNumber() == TEAM_ZOMBIE )
			{
				m_hitZombie = true;
			}
			else
			{
				m_onlyZombies = false;
				return false;
			}
		}

		return true;
	}

	bool m_hitZombie, m_onlyZombies;
};


//--------------------------------------------------------------------------------------------------
void CTankClaw::OnSwingEnd( bool hitAnything )
{
	m_isLowAttack = false;

	if ( !hitAnything )
	{
		// let us swing again faster if we missed
		float missSpeedup = HulkSwingInterval.GetFloat() - HulkSwingMissInterval.GetFloat();
		StartAttackTimer( GetAttackTimer().GetRemainingTime() - missSpeedup );
	}
	else
	{
		// if we only hit zombies, let us swing again
		HitTest hit;
		ForEachStruck( hit );
		if ( hit.m_hitZombie && hit.m_onlyZombies )
		{
			float speedup = HulkSwingInterval.GetFloat() - HulkSwingFastInterval.GetFloat();
			StartAttackTimer( GetAttackTimer().GetRemainingTime() - speedup );
		}
	}
}


//--------------------------------------------------------------------------------------------------
/**
 * Deals damage and plays hit effects
 */
bool CTankClaw::OnHit( trace_t &trace, const Vector &swingVector, bool firstTime )
{
	CTerrorPlayer *attacker = GetPlayerOwner();
	if (attacker == NULL)
		return false;

#ifdef GAME_DLL
	CBaseEntity *struck = trace.m_pEnt;
	if ( !struck )
		return false;

	CTerrorPlayer *struckPlayer = ToTerrorPlayer(struck);

	if ( firstTime )
	{
		bool didHitPlayer = false;
		float damage = TheDirector->GetTankDamage( struck );
		
		// TODO: revisit this for VS mode.  It's a cheese prevention - looking up, attacking, and looking down to hit the incap lets
		// you swing faster than looking at the incap and doing low attacks.  This check isn't exact however, and breaks bot tanks
		// swinging at incaps that are slightly above the tank's origin.
		if ( !m_isLowAttack && !attacker->IsBot() && struckPlayer && struckPlayer->IsIncapacitated() && struckPlayer->GetAbsOrigin().z < attacker->WorldSpaceCenter().z )
		{
			damage = 0.0f;  // gotta do a low attack to damage incaps if they're on our level or below
		}

		// pound on doors
		if ( FClassnameIs( struck, "prop_door*" ) )
		{
			// pound on the door
			CBasePropDoor *propDoor = dynamic_cast< CBasePropDoor * >(struck);
			if ( propDoor )
			{
				if ( propDoor->IsCheckpointDoor() )
				{
					bool isInCheckpoint = ( attacker->GetLastKnownArea() && attacker->GetLastKnownArea()->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) );
					if ( !isInCheckpoint && (propDoor->IsDoorLocked() || !propDoor->IsUsableByTeam( TEAM_ZOMBIE )) )
					{
						// zombies can't open checkpoint doors before survivors use the checkpoint
						IGameEvent * event = gameeventmanager->CreateEvent( "hit_safe_room" );
						if( event )
						{
							event->SetInt( "userid", attacker->GetUserID() );
							gameeventmanager->FireEvent( event );
						}
						propDoor->OnInfectedAttack();
						return false;
					}
					else if ( !propDoor->IsDoorLocked() && propDoor->m_takedamage != DAMAGE_YES )
					{
						// +use unlocked doors instead
						variant_t emptyVariant;
						if ( propDoor->IsDoorClosed() )
						{
							propDoor->AcceptInput( "PlayerOpen", attacker, attacker, emptyVariant, USE_TOGGLE );
						}
						else
						{
							propDoor->AcceptInput( "PlayerClose", attacker, attacker, emptyVariant, USE_TOGGLE );
						}
						return false;
					}
				}

				propDoor->OnInfectedAttack();

				// pound on the door
				// specials do alot more damage to doors than the common horde
				damage = 20.0f * ZombieDoorPoundDamage.GetFloat();
			}
		}
		else if ( FClassnameIs( struck, "func_door*" ) )
		{
			// pound on the door
			CBaseDoor *door = dynamic_cast< CBaseDoor * >(struck);
			if ( door )
			{
				door->Use( attacker, attacker, USE_TOGGLE, 0.0f );
			}
		}
		else if ( struckPlayer )
		{
			// Hulks can't damage everyone
			if ( damage == 0.0f )
			{
				return false;
			}

			if ( struckPlayer->IsOnASurvivorTeam() )
			{
				TerrorNavArea *survivorArea = (TerrorNavArea *)struckPlayer->GetLastKnownArea();
				TerrorNavArea *tankArea = (TerrorNavArea *)attacker->GetLastKnownArea();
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
								return false;
							}
						}
					}
				}

				// tank always hits hunter when hitting the pounce victim
				CTerrorPlayer *hunter = struckPlayer->GetPounceAttacker();
				if ( hunter )
				{
					// Kill the hunter if we hit a survivor who's being pounced
					ClearMultiDamage();
					Vector forward;
					AngleVectors( GetLocalAngles(), &forward, NULL, NULL );
					CTakeDamageInfo info( this, attacker, 250.0f, DMG_CLUB );
					Vector pushVector = GetPushDirection( struck, swingVector );
					CalculateMeleeDamageForce( &info, pushVector, attacker->Weapon_ShootPosition(), 1.0f );
					hunter->DispatchTraceAttack( info, forward, &trace ); 
					ApplyMultiDamage();
				}

				// tank hit breaks tongues
				if ( struckPlayer->GetTongueOwner() )
				{
					struckPlayer->GetTongueOwner()->ReleaseTongueVictim();
				}
			}

			// attacking slows PC zombies
			attacker->m_flVelocityModifier = ZombieAttackMovementPenalty.GetFloat();

			// note that we did, in fact, hit a player
			didHitPlayer = true;

			// Tell the attacker about this hit so he can splash blood on himself
			CRecipientFilter filter;
			filter.MakeReliable();
			filter.AddRecipient( attacker );
			UserMessageBegin( filter, "Splatter" );
				WRITE_BYTE( 1 );
			MessageEnd();
		}
		else
		{
			// when hitting breakables, etc
			if ( attacker->MyCombatCharacterPointer() )
			{
				struck->EmitSound( "Claw.HitFlesh" );
				attacker->EmitSound( "HulkZombie.Punch" );
			}
			else
			{
				attacker->EmitSound( "Claw.Hit" );
			}
		}

		// inflict the damage
		bool didHitIncapacitate = false;
		if ( damage >= 1 )
		{
			Vector pushVector = GetPushDirection( struck, swingVector );
			float pushMultiplier = 1.0f;
			bool bIsPhysicsTarget = IsPhysicsTarget( struck );
			if ( bIsPhysicsTarget )
			{
				DispatchParticleEffect( "tank_object_throw", struck->GetAbsOrigin(), struck->GetAbsAngles() );

				pushMultiplier = GetPushForce( struck, swingVector );
				CPhysicsProp *struckPhysProp = dynamic_cast<CPhysicsProp *>(struck);
				if ( struckPhysProp )
				{
					// This lets the hulk get credited with the hit from this flying mass
					struckPhysProp->SetPhysicsAttacker( attacker, gpGlobals->curtime + 5.0f );
					//Msg( "Prop(%x) phys attacker set to %s.\n", struckPhysProp, attacker ? attacker->GetPlayerName() : "attacker" );
				}
			}

			bool wasIncapacitated = ( struckPlayer && struckPlayer->IsIncapacitated() );

			CTakeDamageInfo damageInfo( this, attacker, damage, DMG_CLUB );
			CalculateMeleeDamageForce( &damageInfo, pushVector, attacker->Weapon_ShootPosition(), pushMultiplier );
			ClearMultiDamage();
			struck->DispatchTraceAttack( damageInfo, swingVector, &trace ); 
			ApplyMultiDamage();

			// This hacky code is a last-minute solution to bugbait bug 26473. Tanks
			// could swat cars and other large physics objects to block exit doorways.
			// The goal of this code is to fade out all large physics objects moved
			// by the tank after all living tanks die.
			if ( bIsPhysicsTarget )
			{
				CPhysicsProp *pPhysProp = dynamic_cast< CPhysicsProp* >( struck );
				if ( pPhysProp )
				{
					pPhysProp->OnHitByTank();

					bool bShouldFade = ( pPhysProp->m_takedamage != DAMAGE_YES ) || 
						!pPhysProp->IsBreakableByPlayer() ||
						pPhysProp->IsPotentiallyAbleToObstructNavAreas();
					if ( bShouldFade )
					{
						if ( CTerrorGameRules::HasPlayerControlledZombies() )
						{
							TheDirector->FadeOutAfterDelay( pPhysProp, 40.0f, 60.0f );
						}
						else
						{
							TheDirector->FadeOutOnAllTanksDead( pPhysProp );
						}
					}
				}
			}

			if ( !wasIncapacitated && struckPlayer && struckPlayer->IsIncapacitated() )
			{
				didHitIncapacitate = true;
			}
		}

		if ( didHitPlayer )
		{
			OnPlayerHit( struckPlayer, didHitIncapacitate );
		}
	}
#endif

	CEffectData data;
	data.m_vOrigin = trace.endpos;
	data.m_vStart = trace.startpos;
	data.m_nSurfaceProp = trace.surface.surfaceProps;
	data.m_nDamageType = DMG_SLASH;
	data.m_nHitBox = trace.hitbox;
#ifdef GAME_DLL
	data.m_nEntIndex = trace.m_pEnt->entindex();
#else
	data.m_hEntity = trace.m_pEnt;
#endif

	CPASFilter filter( data.m_vOrigin );

	data.m_vAngles = attacker->GetAbsAngles();
	data.m_fFlags = 0x1;	//IMPACT_NODECAL;
	DispatchEffect( filter, 0.0, "KnifeSlash", data );

#ifdef GAME_DLL
	if ( struckPlayer && struckPlayer->IsOnASurvivorTeam() )
	{
		// Hitting a player with a tank fist resets our frustration meter.  Very cathartic.
		attacker->ResetFrustrationLevel();
	}
#endif

	return false;
}


//--------------------------------------------------------------------------------------------------
Vector CTankClaw::ShootPosition( void )
{
	// We swing from lower than our eyes
	if ( GetOwner() )
		return GetOwner()->EyePosition() + Vector( 0, 0, -25 );

	return Vector( 0,0,0 );
}


//--------------------------------------------------------------------------------------------------
Vector CTankClaw::GetPushDirection( CBaseEntity *struck, Vector swingVector )
{
	if ( IsPhysicsTarget(struck ) && GetPlayerOwner() )
	{
		// We kick props in our eye direction, not our swing direction.
		float mass = struck->VPhysicsGetObject() ? struck->VPhysicsGetObject()->GetMass() : 500.0f;
		float upward = mass / 15000.0f;	// scale our minimum upwards push so lighter objects don't get tossed too high
		Vector forward;
		GetPlayerOwner()->EyeVectors(&forward);
		forward.z = MAX( forward.z, upward );// At least a little up
		forward.NormalizeInPlace();
		return forward;
	}

	return BaseClass::GetPushDirection( struck, swingVector );
}


//--------------------------------------------------------------------------------------------------------
bool CTankClaw::IsPhysicsTarget( CBaseEntity *entity ) const
{
	return entity && ( FClassnameIs( entity, "prop_physics*" ) || FClassnameIs( entity, "prop_car_alarm" ) );
}


//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
float CTankClaw::GetPushForce( CBaseEntity *struck, Vector swingVector )
{
	if ( IsPhysicsTarget(struck ) && GetPlayerOwner() )
	{
		// Scale our additional force so 1500kg objects (cars) get the full force, but smaller objects get less
		// so they don't fly into space.

		float mass = struck->VPhysicsGetObject() ? struck->VPhysicsGetObject()->GetMass() : 500.0f;
		const float MinMass = 100.0f;
		const float MaxMass = 1500.0f;
		mass = clamp( mass, MinMass, MaxMass );

		const float MinForce = 1.0f;
		const float MaxForce = HulkSwingPhysicsPropForce.GetFloat();
		float force = MinForce + (MaxForce - MinForce) * (mass - MinMass) / (MaxMass - MinMass);
		// DevMsg( "CTankClaw::GetPushForce() is %f for mass %f\n", force, mass );
		return force;
	}

	return 1.0f;
}
#endif


#ifdef CLIENT_DLL
//--------------------------------------------------------------------------------------------------
void CTankClaw::DrawCrosshair()
{
	BaseClass::DrawCrosshair();
}
#endif
