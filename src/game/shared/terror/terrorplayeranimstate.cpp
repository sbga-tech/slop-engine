//====== Copyright © 1996-2003, Valve Corporation, All rights reserved. =======

#include "cbase.h"
#ifdef GAME_DLL
#include "zoneswitches.h"
#endif
#include "tier0/vprof.h"
#include "animation.h"
#include "studio.h"
#include "apparent_velocity_helper.h"
#include "utldict.h"
#include "eventlist.h"
#include "terrorplayeranimstate.h"
#include "base_playeranimstate.h"
#include "datacache/imdlcache.h"
#include "weapons/firstaidkit.h"
#include "weapons/terrorgun.h"
#include "weapon_basecsgrenade.h"
#include "engine/ivdebugoverlay.h"
#include "abilities/baseability.h"
#include "filesystem.h"
#include "weapons/chainsaw.h"
#include "terrorgamerules.h"

#include "activitylist.h" // for gesture debugging only

#ifdef CLIENT_DLL

#include "clientterrorplayer.h"
#include "weapons/mountedgunclient.h"
#include "c_func_elevator.h"

#else

#include "util.h"	// for util_anglemod (sjb)
#include "terrorplayer.h"
#include "weapons/mountedgunserver.h"

#endif

#include "tier0/memdbgon.h"

///////////////////////////////////////////////////////////////////////////////

// Below this many degrees, slow down turning rate linearly
#define FADE_TURN_DEGREES	45.0f

ConVar SurvivorLean( "survivor_lean", "0", FCVAR_REPLICATED );
ConVar SurvivorLedgeGrabHealth( "survivor_ledge_grab_health", "300", FCVAR_REPLICATED );

ConVar MinigunFireAnimSpeed( "z_minigun_fire_anim_speed", "1", FCVAR_REPLICATED, "cycle rate for main sequence when firing miniguns" );

ConVar ZombieAnimIdleSpeedMin( "z_anim_idle_speed_min", "20", FCVAR_REPLICATED, "Players moving slower than this use an ACT_IDLE variant" );
ConVar ZombieAnimIdleSpeedMax( "z_anim_idle_speed_max", "85", FCVAR_REPLICATED, "Players moving slower than this and not pressing any movement buttons use an ACT_IDLE variant" );

#ifdef GAME_DLL
static ConVar fidget_min_interval( "fidget_min_interval", "10", 0 );
static ConVar fidget_max_interval( "fidget_max_interval", "20", 0 );
static const int FIDGET_POST_COMBAT_DELAY = 4; 
#endif

ConVar mp_feetmaxyawrate( "mp_feetmaxyawrate", "100.0", FCVAR_CHEAT | FCVAR_REPLICATED );

extern ConVar SurvivorLimpHealth;
extern ConVar mp_feetyawrate;
extern ConVar mp_facefronttime;
extern ConVar mp_showgestureslots;
extern ConVar anim_showstate;

///////////////////////////////////////////////////////////////////////////////

CTerrorPlayerAnimState* CreateTerrorPlayerAnimState( CTerrorPlayer *pPlayer )
{
	MDLCACHE_CRITICAL_SECTION();

	CTerrorPlayerAnimState *pRet = new CTerrorPlayerAnimState( pPlayer );
	return pRet;
}

///////////////////////////////////////////////////////////////////////////////

CTerrorPlayerAnimState::CTerrorPlayerAnimState( CTerrorPlayer *pPlayer )
: CMultiPlayerAnimState( pPlayer )
{
	m_pPlayer = pPlayer;
	ClearAnimationState();
}

///////////////////////////////////////////////////////////////////////////////

CTerrorPlayerAnimState::~CTerrorPlayerAnimState()
{
}

///////////////////////////////////////////////////////////////////////////////

void CTerrorPlayerAnimState::ClearAnimationState( void )
{
	m_lastMotionAccumulationCycle = 0.0f;
	m_accumulatedMotion.Init();

	m_flCurrentFeetYaw = 0.0f;
	m_flGoalFeetYaw = 0.0f;

	m_flLastTurnTime = 0.0f;

	m_flHeadYawSpeed = 20.0f;
	m_flBodyYawSpeed = 2.0f;
	m_flHeadPitchSpeed = 12.0f;
	m_flBodyPitchSpeed = 12.0f;
	m_flAimSpeedMultiplier = 1.0f;

	m_bInAir = false;
	m_flAirStartTime = 0.0f;

	m_vJockeyCurrentPoseParams = Vector2D( 0.0f, 0.0f );

	m_bCustomSequence = false;

#if GAME_DLL
	m_bDead = false;
	m_bHealing = false;
	m_bIsResurrecting = false;
	m_bSpitting = false;
	m_bHitByCharger = false;
	m_bPummeledByCharger = false;
	m_bPummelLanded = false;
	m_bPoundedByCharger = false;
	m_bSlammedIntoWall = false;
	m_bSlammedIntoGround = false;
	m_bPunchedByTank = false;
	m_bPouncedOn = false;
	m_bTongueAttacked = false;
	m_bChainsawStart = false;

	m_bPouncing = false;
	m_bRiding = false;
	m_bRidden = false;
	m_bTonguing = false;
	m_bCharging = false;
	m_bPummeling = false;
	m_bPounding = false;
	m_bTongueReelingIn = false;
	m_bTongueAttacking = false;
	m_iRockThrowType = -1;
	m_iClimbType = -1;
	m_iRageType = -1;
	m_iStaggerType = -1;

	m_bFidgeting = false;
	m_fidgetTimer.Start( RandomInt( fidget_min_interval.GetInt(), fidget_max_interval.GetInt() ) );
#endif

	m_hideWeaponTimer.Invalidate();

	StopAllGestures();
}

///////////////////////////////////////////////////////////////////////////////

void CTerrorPlayerAnimState::Update( float fEyeYaw, float fEyePitch )
{
	// Profile the animation update.
	VPROF( "CMultiPlayerAnimState::Update" );

	CStudioHdr *pStudioHdr = m_pPlayer->GetModelPtr();
	if ( pStudioHdr == NULL) return;

	int entindex = m_pPlayer->entindex();
	if ( anim_showstate.GetInt() == entindex )
	{
		DebugShowAnimState(entindex, pStudioHdr, m_pPlayer->IsServer() );
	}

	// Check to see if we should be updating the animation state - dead, ragdolled?
	if ( !ShouldUpdateAnimState() )
	{
		ClearAnimationState();
		return;
	}

	if ( !ShouldLockEyeYaw() )
	{
		float fNewEyeYaw = AngleNormalize( fEyeYaw );
		if ( m_flEyeYaw != fNewEyeYaw )
		{
			m_flLastTurnTime = gpGlobals->curtime;
		}

		m_flEyeYaw = fNewEyeYaw;
		m_flEyePitch = AngleNormalize( fEyePitch );
	}

	// Compute the player sequences.
	ComputeSequences( pStudioHdr );

	// Handle any fidgeting we might be doing
	UpdateFidgeting();

	if ( SetupPoseParameters( pStudioHdr ) )
	{
		// Pose parameter - Torso aiming (up/down).
		ComputePoseParam_AimPitch( pStudioHdr );

		// Pose parameter - Torso aiming (rotation).
		ComputePoseParam_AimYaw( pStudioHdr );

		// Pose parameter - what direction are the player's legs running in.
		ComputePoseParam_MoveYaw( pStudioHdr );
	}

	if ( m_pPlayer->IsMotionControlledXY( GetMainActivity() ) )
	{
		// all motion-controlled animations are MOVETYPE_CUSTOM, so just set it here
		m_pPlayer->SetMoveType( MOVETYPE_CUSTOM );
	}

	// Update accumulated animation motion
	bool bIsClimbing = m_pPlayer->IsMotionControlledZ( GetMainActivity() );
	bool bAccumulate = m_pPlayer->IsMotionControlledXY( GetMainActivity() ) || bIsClimbing;
	int mainSequence = m_pPlayer->GetSequence();
	float currentCycle = m_pPlayer->GetCycle();

	if ( bAccumulate && m_lastMotionAccumulationCycle <= currentCycle && mainSequence >= 0 && mainSequence < pStudioHdr->GetNumSeq() )
	{
		Vector deltaPosition( vec3_origin );
		QAngle deltaAngles( vec3_angle );
		m_pPlayer->GetSequenceMovement( mainSequence, m_lastMotionAccumulationCycle, currentCycle, deltaPosition, deltaAngles );

		// For some reason, the animations for hanging/climbing ledges don't want the accumulated motion rotated.
		if ( !IsHangingFromLedge() )
			VectorYawRotate( deltaPosition, m_flEyeYaw, deltaPosition );
		m_accumulatedMotion += deltaPosition;
		m_lastMotionAccumulationCycle = currentCycle;
	}
	else
	{
		ClearAccumulatedMotion();
		m_lastMotionAccumulationCycle = 0.0f;
	}

	// Update playback rates
	float playbackRate = 1.0f;

	if ( m_pPlayer && m_pPlayer->GetMoveType() == MOVETYPE_LADDER )
	{
		Vector vel;
		GetOuterAbsVelocity( vel );

#ifdef CLIENT_DLL
		CFuncElevator *elevator = m_pPlayer->GetElevator();
		if ( elevator && !C_BasePlayer::IsLocalPlayer( m_pPlayer ) )
		{
			vel.z -= elevator->GetCurrentSpeed();
		}
#endif

		float dismountAmount = CalculateLadderDismount();
		if ( m_PoseParameterData.m_iDismount >= 0 )
		{
			m_pPlayer->SetPoseParameter( m_PoseParameterData.m_iDismount, dismountAmount );
		}

		float speed = fabs( vel.z );
		const float ClimbSpeed = 100.0f;
		playbackRate = speed / ClimbSpeed;

		// Make sure we're playing the ladder idle if we're a survivor
		if ( m_pPlayer->IsOnASurvivorTeam() && !IsGestureSlotPlaying( GESTURE_SLOT_FIDGET, ACT_TERROR_IDLE_LADDER ) )
		{
			StartGesture( GESTURE_SLOT_FIDGET, ACT_TERROR_IDLE_LADDER, true );
		}
	}
	else
	{
		if ( IsGestureSlotPlaying( GESTURE_SLOT_FIDGET, ACT_TERROR_IDLE_LADDER ) )
		{
			StopGesture( GESTURE_SLOT_FIDGET );
		}
	}

	if ( m_pPlayer->IsUsingMountedGun() )
	{
		if ( m_pPlayer->GetTimeSinceLastFiredWeapon() < 0.3f )
		{
			playbackRate = MinigunFireAnimSpeed.GetFloat();
		}
	}


	m_pPlayer->SetPlaybackRate( playbackRate );

	// Update pouncing poseparams
	if ( ( GetMainActivity() == ACT_TERROR_HUNTER_POUNCE ) || ( GetMainActivity() == ACT_TERROR_HUNTER_POUNCE_IDLE ) || GetMainActivity() == ACT_TERROR_IDLE_FALL_FROM_CHARGERHIT )
	{
		Vector vel;
		GetOuterAbsVelocity( vel );

		// gross attempt to get the min/max z vel for this jump, based on fwd vel...
		// the intention is to have the "vert_vel" poseparam move thru it's entire
		// local range (0-1) throughout each jump -- start near 0, cross 0.5 around apex, and 1 near landing.
		float fVelFwd = clamp( vel.Length2D(), 10.0f, 600.0f );
		float fVelZ = vel.z;
		float fZ_range = RemapVal( fVelFwd, 10.0f, 600.0f, 750.0f, 350.0f );

		fVelZ = RemapVal( fVelZ, fZ_range*-1, fZ_range, 0.0f, 1.0f );

		fVelFwd = clamp( fVelFwd, 0.0f, 600.0f );
		fVelFwd = RemapVal( fVelFwd, 0.0f, 500.0f, 0.0f, 1.0f );

		m_pPlayer->SetPoseParameter( m_PoseParameterData.m_iVertVel , 1.0f - fVelZ );
		m_pPlayer->SetPoseParameter( m_PoseParameterData.m_iHorizVel, fVelFwd );

	}

	// Update tongue-pulled poseparams
	if ( ( GetMainActivity() == ACT_TERROR_DRAGGING_FROM_TONGUE ) || ( GetMainActivity() == ACT_TERROR_HANGING_FROM_TONGUE ) )
	{
		// Set the victim's tongue angle
		CTerrorPlayer *pPuller = m_pPlayer->GetTongueOwner();
		if ( pPuller && m_PoseParameterData.m_iTongueAngle >= 0 )
		{
			Vector usToThem = m_pPlayer->GetTongueDestination( false ) - m_pPlayer->GetAbsOrigin();
			usToThem.z += VEC_VIEW.z * 0.5f; // the above line is feet to feet, and we want eyes to chest.
			usToThem.NormalizeInPlace();
			float clampMin = ( GetMainActivity() == ACT_TERROR_DRAGGING_FROM_TONGUE ? 0.f : -0.5f );
			clamp( usToThem.z, clampMin, 1.f );
			m_pPlayer->SetPoseParameter( m_PoseParameterData.m_iTongueAngle, usToThem.z );
		}
	}

	// If we're actively firing or reloading, aim towards target much faster
	m_flAimSpeedMultiplier = ShouldAimQuickly() ? 5.0f : 1.0f;

#ifdef CLIENT_DLL
	if ( GetBasePlayer()->ShouldDrawLocalPlayer() )
	{
		GetBasePlayer()->SetPlaybackRate( 1.0f );
	}
#endif

	CheckDumpInternalState();

	if( mp_showgestureslots.GetInt() == entindex )
	{
		// @TODO: clean this up and/or integrate with anim_showstate
		DebugGestureInfo();

		int iLine = 20 + (GESTURE_SLOT_COUNT * ( m_pPlayer->IsServer() ? 2 : 3 ) );
		engine->Con_NPrintf( iLine++, "%s", m_pPlayer->IsServer() ? "SERVER" : "CLIENT" );
		for (int i = 0; i < GESTURE_SLOT_COUNT; i++)
		{
			engine->Con_NPrintf( iLine++, "NetGesture %d : (%1.3f) %s", i, m_pPlayer->m_NetGestureStartTime[i], m_pPlayer->m_NetGestureActivity[i] == ACT_INVALID ? "INVALID" : ActivityList_NameForIndex( m_pPlayer->m_NetGestureActivity[i] ) );
		}
	}
}

///////////////////////////////////////////////////////////////////////////////

void CTerrorPlayerAnimState::DoAnimationEvent( PlayerAnimEvent_t event, int nData )
{
	Activity iGestureActivity = ACT_INVALID;

	if ( TerrorGameRules()->IsInIntro() )
		return;

	// Most of the work happens on the server
#ifdef GAME_DLL

	Activity mainActivity = UnTranslateActivity( GetMainActivity() );
	bool bIsCrouching = ( ( mainActivity == ACT_CROUCHIDLE ) || ( mainActivity == ACT_RUN_CROUCH ) );

	switch( event )
	{
		case PLAYERANIMEVENT_FIRE_GUN_PRIMARY:
		case PLAYERANIMEVENT_FIRE_GUN_SECONDARY:
		case PLAYERANIMEVENT_MELEE:
		case PLAYERANIMEVENT_MELEE_SWEEP:
		case PLAYERANIMEVENT_MELEE_SHOVE:
		case PLAYERANIMEVENT_MELEE_STRAIGHT:
		case PLAYERANIMEVENT_MELEE_STOMP:
		{
			if ( m_pPlayer->GetTeamNumber() == TEAM_ZOMBIE )
			{
				if ( ( event == PLAYERANIMEVENT_MELEE_SWEEP ) && m_pPlayer->IsA( ZOMBIE_TANK ) )
				{
					iGestureActivity = ACT_HULK_ATTACK_LOW;
				}
				else if ( event == PLAYERANIMEVENT_FIRE_GUN_SECONDARY )
				{
					if ( m_pPlayer->IsA( ZOMBIE_SMOKER ) || m_pPlayer->IsA( ZOMBIE_BOOMER ) )
					{
						iGestureActivity = ACT_SECONDARYATTACK;
					}
				}
				else if ( m_pPlayer->IsA( ZOMBIE_TANK ) )
				{
					iGestureActivity = ACT_TERROR_ATTACK_MOVING;
				}
				else
				{
					iGestureActivity = ACT_TERROR_ATTACK;
				}
			}
			else
			{
				if ( m_pPlayer->IsUsingMountedWeapon() )
					return; // don't play these when we're using a mounted gun...

				CWeaponCSBase *pWeapon = m_pPlayer->GetActiveCSWeapon();
				iGestureActivity = pWeapon->GetWeaponFireActivity( event, mainActivity );
			}

			if ( iGestureActivity != ACT_INVALID )
				StartGesture( GESTURE_SLOT_ATTACK_AND_RELOAD, iGestureActivity );

			break;
		}

		case PLAYERANIMEVENT_ATTACK_CANCEL:
		{
			StopGesture( GESTURE_SLOT_ATTACK_AND_RELOAD );
			break;
		}

		case PLAYERANIMEVENT_PICKUP_ITEM:
		{
			StartGesture( GESTURE_SLOT_ATTACK_AND_RELOAD, ACT_TERROR_ITEM_PICKUP );
			break;
		}

		case PLAYERANIMEVENT_RELOAD:
		{
			// Ignore reload events while healing or being pounded
			if ( !m_bHealing )
			{
				CWeaponCSBase *pWeapon = m_pPlayer->GetActiveCSWeapon();
				iGestureActivity = pWeapon->GetWeaponReloadActivity( event, mainActivity );

				StartGesture( GESTURE_SLOT_ATTACK_AND_RELOAD, iGestureActivity );
			}
			break;
		}

		case PLAYERANIMEVENT_RELOAD_START:
		case PLAYERANIMEVENT_RELOAD_LOOP:
		case PLAYERANIMEVENT_RELOAD_END:
		{
			// Ignore reload events while healing
			if ( !m_bHealing )
			{
				CWeaponCSBase *pWeapon = m_pPlayer->GetActiveCSWeapon();
				iGestureActivity = pWeapon->GetWeaponReloadActivity( event, mainActivity );

				StartGesture( GESTURE_SLOT_ATTACK_AND_RELOAD, iGestureActivity );
			}
			break;
		}

		case PLAYERANIMEVENT_HEAL_SELF_START:
		case PLAYERANIMEVENT_HEAL_FRIEND_START:
		case PLAYERANIMEVENT_HEAL_INCAPACITATED_START:
		case PLAYERANIMEVENT_HEAL_INCAPACITATED_ABOVE_START:
		{
			switch ( event )
			{
				case PLAYERANIMEVENT_HEAL_SELF_START:					iGestureActivity = bIsCrouching ? ACT_TERROR_CROUCH_HEAL_SELF : ACT_TERROR_HEAL_SELF; break;
				case PLAYERANIMEVENT_HEAL_FRIEND_START:					iGestureActivity = bIsCrouching ? ACT_TERROR_CROUCH_HEAL_FRIEND : ACT_TERROR_HEAL_FRIEND; break;
				case PLAYERANIMEVENT_HEAL_INCAPACITATED_START:			iGestureActivity = bIsCrouching ? ACT_TERROR_CROUCH_HEAL_INCAPACITATED : ACT_TERROR_HEAL_INCAPACITATED; break;
				case PLAYERANIMEVENT_HEAL_INCAPACITATED_ABOVE_START:	iGestureActivity = bIsCrouching ? ACT_TERROR_CROUCH_HEAL_INCAPACITATED_ABOVE : ACT_TERROR_HEAL_INCAPACITATED_ABOVE; break;
			}

			m_bHealing = true;
			StartGesture( GESTURE_SLOT_ATTACK_AND_RELOAD, iGestureActivity );
			break;
		}

		case PLAYERANIMEVENT_HEAL_END:
		{
			if ( m_bHealing )
			{
				m_bHealing = false;
				StopGesture( GESTURE_SLOT_ATTACK_AND_RELOAD );
			}
			break;
		}

		case PLAYERANIMEVENT_USE_DEFIBRILLATOR:
		{
			iGestureActivity = ( bIsCrouching ) ? ACT_TERROR_CROUCH_USE_DEFIBRILLATOR : ACT_TERROR_USE_DEFIBRILLATOR;
			m_bHealing = true;
			StartGesture( GESTURE_SLOT_ATTACK_AND_RELOAD, iGestureActivity );
			break;
		}
		
		case PLAYERANIMEVENT_USE_UPGRADEPACK:
		{
			iGestureActivity = ( bIsCrouching ) ? ACT_TERROR_CROUCH_USE_UPGRADEPACK : ACT_TERROR_USE_UPGRADEPACK;
			m_bHealing = true;
			StartGesture( GESTURE_SLOT_ATTACK_AND_RELOAD, iGestureActivity );
			break;
		}

		case PLAYERANIMEVENT_REVIVE_FROM_DEATH:
		{
			m_bIsResurrecting = true;
			break;
		}

		case PLAYERANIMEVENT_USE_GAS_CAN_START:
		{
			iGestureActivity = ACT_TERROR_USE_GAS_CAN;
			m_bHealing = true;
			StartGesture( GESTURE_SLOT_ATTACK_AND_RELOAD, iGestureActivity );
			break;
		}

		case PLAYERANIMEVENT_USE_GAS_CAN_END:
		{
			if ( m_bHealing )
			{
				m_bHealing = false;
				StopGesture( GESTURE_SLOT_ATTACK_AND_RELOAD );
			}
			break;
		}


		case PLAYERANIMEVENT_USE_COLA_START:
		{
			iGestureActivity = ACT_TERROR_USE_COLA;
			m_bHealing = true;
			StartGesture( GESTURE_SLOT_ATTACK_AND_RELOAD, iGestureActivity );
			break;
		}

		case PLAYERANIMEVENT_USE_COLA_END:
		{
			if ( m_bHealing )
			{
				m_bHealing = false;
				StopGesture( GESTURE_SLOT_ATTACK_AND_RELOAD );
			}
			break;
		}

		case PLAYERANIMEVENT_FLINCH_FRONT:
		case PLAYERANIMEVENT_FLINCH_BACK:
		{
			if( m_pPlayer && m_pPlayer->IsA( ZOMBIE_TANK ) )
			{
				// Don't flinch as the tank if you're incapacitated, mid-attack, or are shoved
				if ( m_pPlayer->IsIncapacitated() ||
					GetGestureSlotActivity( GESTURE_SLOT_ATTACK_AND_RELOAD) == ACT_HULK_ATTACK_LOW  ||
					GetGestureSlotActivity( GESTURE_SLOT_FLINCH ) == ACT_TERROR_SHOVED_BACKWARD ||
					GetGestureSlotActivity( GESTURE_SLOT_FLINCH ) == ACT_TERROR_SHOVED_FORWARD ||
					GetGestureSlotActivity( GESTURE_SLOT_FLINCH ) == ACT_TERROR_SHOVED_LEFTWARD ||
					GetGestureSlotActivity( GESTURE_SLOT_FLINCH ) == ACT_TERROR_SHOVED_RIGHTWARD )
					break;
			}

			// Don't restart flinches that are less than halfway done
			if ( IsGestureSlotActive( GESTURE_SLOT_FLINCH ) && ( GetGestureAnimLayer( GESTURE_SLOT_FLINCH )->GetCycle() < 0.5f ) )
				break;

			// Don't flinch when being ridden
			if ( IsJockeyRidden() )
				break;

			// Crouched hunters have crouch flinches
			if ( m_pPlayer->IsA( ZOMBIE_HUNTER ) && m_pPlayer->IsDucked() )
			{
				switch ( m_pPlayer->LastHitGroup() )
				{
					case HITGROUP_HEAD:
					case HITGROUP_CHEST:
					case HITGROUP_STOMACH:
						iGestureActivity = ( event == PLAYERANIMEVENT_FLINCH_FRONT ) ? ACT_FLINCH_CROUCH_FRONT : ACT_FLINCH_CROUCH_BACK;
						break;
					case HITGROUP_LEFTARM:
					case HITGROUP_LEFTLEG:
						iGestureActivity = ACT_FLINCH_CROUCH_LEFT;
						break;
					case HITGROUP_RIGHTARM:
					case HITGROUP_RIGHTLEG:
						iGestureActivity = ACT_FLINCH_CROUCH_RIGHT;
						break;
				}
			}
			else if ( m_pPlayer->IsHangingFromLedge() )
			{
				// Custom hanging flinch
				iGestureActivity = ACT_TERROR_FLINCH_LEDGE;
			}
			else if ( m_pPlayer->IsA( ZOMBIE_TANK ) )
			{
				switch ( m_pPlayer->LastHitGroup() )
				{
					case HITGROUP_HEAD:
					case HITGROUP_CHEST:
						iGestureActivity = ACT_FLINCH_CHEST; break;
					case HITGROUP_STOMACH:
					case HITGROUP_LEFTLEG:
					case HITGROUP_RIGHTLEG:
						iGestureActivity = ACT_FLINCH_STOMACH; break;
					case HITGROUP_LEFTARM:
						iGestureActivity = ACT_FLINCH_LEFTARM; break;
					case HITGROUP_RIGHTARM:
						iGestureActivity = ACT_FLINCH_RIGHTARM; break;
				}

			}
			else
			{
				// Generic flinch for everyone else
				iGestureActivity = ACT_TERROR_FLINCH;
			}

			if ( iGestureActivity != ACT_INVALID )
			{
				StartGesture( GESTURE_SLOT_FLINCH, iGestureActivity );
			}
			break;
		}

		case PLAYERANIMEVENT_FIDGET:
		{
			if ( m_pPlayer->IsOnASurvivorTeam() )
			{
				StartGesture( GESTURE_SLOT_FLINCH, ACT_TERROR_FIDGET );
			}
			break;
		}

		case PLAYERANIMEVENT_JUMP:
		{
			// The full-body animation for this happens in UpdateJump(), so we just set the flag here
			m_bJumping = true;
			break;
		}

		case PLAYERANIMEVENT_JUMPLAND:
		{
			if ( m_pPlayer->IsA( ZOMBIE_HUNTER ) && ( nData == 1 ) )
			{
				StartGesture( GESTURE_SLOT_JUMP, ACT_TERROR_HUNTER_LANDING_HARD );
			}
			else if ( m_pPlayer->IsOnASurvivorTeam() )
			{
				StartGesture( GESTURE_SLOT_JUMP, ACT_TERROR_JUMP_LANDING );
			}
			break;
		}

		case PLAYERANIMEVENT_GRENADE_HAULBACK: 
		{
			CWeaponCSBase *pWeapon = m_pPlayer->GetActiveCSWeapon();
			CBaseCSGrenade *pGrenade = dynamic_cast<CBaseCSGrenade *>(pWeapon);
			if( pGrenade )
			{
				iGestureActivity = pGrenade->GetGrenadePrimeActivity( mainActivity );
				StartGesture( GESTURE_SLOT_GRENADE, iGestureActivity );
			}
			break;
		}

		case PLAYERANIMEVENT_GRENADE_TOSS: 
		{
			CWeaponCSBase *pWeapon = m_pPlayer->GetActiveCSWeapon();
			CBaseCSGrenade *pGrenade = dynamic_cast<CBaseCSGrenade *>(pWeapon);
			if ( pGrenade )
			{
				iGestureActivity = pGrenade->GetGrenadeThrowActivity( mainActivity );
				StartGesture( GESTURE_SLOT_ATTACK_AND_RELOAD, iGestureActivity );
			}
			break;
		}

		case PLAYERANIMEVENT_GRENADE_CANCEL: 
		{
			StopGesture( GESTURE_SLOT_GRENADE );
			break;
		}

		case PLAYERANIMEVENT_DEPLOY:
		{
			CWeaponCSBase *pWeapon = m_pPlayer->GetActiveCSWeapon();
			if ( pWeapon )
			{
				Activity mainActivity = UnTranslateActivity( GetMainActivity() );
				Activity deployActivity = pWeapon->GetWeaponDeployActivity( event, mainActivity );

				if ( deployActivity != ACT_INVALID )
				{
					StartGesture( GESTURE_SLOT_ATTACK_AND_RELOAD, deployActivity );
				}
			}
			break;
		}

		case PLAYERANIMEVENT_DIE:
		{
			m_bDead = true;
			break;
		}

		case PLAYERANIMEVENT_CHAINSAW_STARTUP:
		{
			m_bChainsawStart = true;
			break;
		}

		case PLAYERANIMEVENT_HUNTER_POUNCING:
		{
			m_bPouncing = true;
			break;
		}

		case PLAYERANIMEVENT_POUNCEDON:
		{
			m_pPlayer->CancelStagger();
			m_bPouncedOn = true;
			break;
		}

		case PLAYERANIMEVENT_JOCKEY_RIDING:
		{
			m_bRiding = true;
			break;
		}
	
		case PLAYERANIMEVENT_RIDDEN:
		{
			m_pPlayer->CancelStagger();
			m_bRidden = true;
			break;
		}

		case PLAYERANIMEVENT_STAGGER:
		{
			StopAllGestures();
			m_iStaggerType = m_pPlayer->IsPouncing() ? nData + 4 : nData;
			break;
		}

		case PLAYERANIMEVENT_CANCELSTAGGER:
		{
			m_iStaggerType = -1;
			break;
		}

		case PLAYERANIMEVENT_TANKPUNCHED:
		{
			m_bPunchedByTank = true;

			// Being punched by a tank clears a the pounced flag so that we don't try to play the "get up from hunter pounce" anim
			m_bPouncedOn = false;
			break;
		}

		case PLAYERANIMEVENT_SPIT:
		{
			m_bSpitting = true;
			break;
		}

		case PLAYERANIMEVENT_CHARGESTART:
		{
			m_bCharging = true;
			break;
		}

		case PLAYERANIMEVENT_CHARGESTOP:
		{
			m_bCharging = false;
			break;
		}

		case PLAYERANIMEVENT_CHARGERHIT:
		{
			m_pPlayer->CancelStagger();
			m_bCarriedByCharger = false;
			m_bHitByCharger = true;
			break;
		}

		case PLAYERANIMEVENT_CHARGER_PUMMEL:
		{
			m_bPummeling = true;
			break;
		}

		case PLAYERANIMEVENT_CHARGER_POUND:
		{
			m_bPummeling = false;
			m_bPounding = true;
			break;
		}

		case PLAYERANIMEVENT_CHARGER_CARRYING_ME:
		{
			m_pPlayer->CancelStagger();
			m_bCarriedByCharger = true;
			break;
		}

		case PLAYERANIMEVENT_CHARGER_PUMMELED_ME:
		{
			m_pPlayer->CancelStagger();

			StopAllGestures();

			RestartMainSequence();
			m_bPummeledByCharger = true;
			m_bPummelLanded = false;
			m_bHitByCharger = false;
			break;
		}

		case PLAYERANIMEVENT_CHARGER_POUNDED_ME:
		{
			m_pPlayer->CancelStagger();

			StopAllGestures();

			m_bPummeledByCharger = false;
			m_bPummelLanded = false;
			m_bPoundedByCharger = true;
			m_bHitByCharger = false;
			m_bSlammedIntoWall = false;
			m_bSlammedIntoGround = false;
			break;
		}

		case PLAYERANIMEVENT_CHARGER_SLAMMED_ME_INTO_WALL:
		{
			m_iStaggerType = -1;

			m_bSlammedIntoWall = true;
			break;
		}

		case PLAYERANIMEVENT_CHARGER_SLAMMED_ME_INTO_GROUND:
		{
			m_bSlammedIntoGround = true;
			break;
		}

		case PLAYERANIMEVENT_CHARGER_SLAMMING_INTO_GROUND:
		{
			iGestureActivity = ACT_TERROR_SLAM_GROUND;
			StartGesture( GESTURE_SLOT_ATTACK_AND_RELOAD, iGestureActivity );
			break;
		}

		case PLAYERANIMEVENT_SMOKER_TONGUE_PREPARE:
		{
			iGestureActivity = ACT_TERROR_SMOKER_PREPARE_TONGUE_LAUNCH;
			StartGesture( GESTURE_SLOT_ATTACK_AND_RELOAD, iGestureActivity );
			break;

		}

		case PLAYERANIMEVENT_SMOKER_TONGUE_SHOOT:
		{
			m_bTonguing = true;
			m_bTongueReelingIn = false;
			m_bTongueAttacking = false;
			break;
		}

		case PLAYERANIMEVENT_SMOKER_TONGUE_REELIN:
		{
			m_bTonguing = true;
			m_bTongueReelingIn = true;
			m_bTongueAttacking = false;
			break;
		}

		case PLAYERANIMEVENT_SMOKER_TONGUE_MELEE:
		{
			m_bTonguing = true;
			m_bTongueReelingIn = false;
			m_bTongueAttacking = true;
			break;
		}

		case PLAYERANIMEVENT_SMOKER_TONGUE_RELEASE:
		{
			m_bTonguing = false;
			m_bTongueReelingIn = false;
			m_bTongueAttacking = false;
			break;
		}

		case PLAYERANIMEVENT_SMOKER_TONGUE_ATTACKED:
		{
			m_pPlayer->CancelStagger();

			m_bTongueAttacked = true;
			break;
		}

		case PLAYERANIMEVENT_TANK_THROW:
		{
			m_iRockThrowType = nData;
			break;
		}

		case PLAYERANIMEVENT_TANK_CLIMB:
		{
			m_iClimbType = nData;
			break;
		}

		case PLAYERANIMEVENT_TANK_RAGE:
		{
			m_iRageType = nData;
			break;
		}

		case PLAYERANIMEVENT_VOICE_COMMAND_GESTURE:
		case PLAYERANIMEVENT_GESTURE:
		{
			if ( !IsGestureSlotActive( GESTURE_SLOT_ATTACK_AND_RELOAD ) )
			{
				StartGesture( GESTURE_SLOT_ATTACK_AND_RELOAD, (Activity)nData );
			}
			break;
		}

		default:
		{
			BaseClass::DoAnimationEvent( event, nData );
			break;
		}
	}

#else // GAME_DLL

	switch( event )
	{
		case PLAYERANIMEVENT_FIRE_GUN_PRIMARY:
		case PLAYERANIMEVENT_FIRE_GUN_SECONDARY:
		{
			m_pPlayer->ProcessMuzzleFlashEvent();
			break;
		}

		case PLAYERANIMEVENT_RELOAD:
		case PLAYERANIMEVENT_RELOAD_LOOP:
			// eat reload anim events on the client, all those anims are networked
			break;

		default:
		{
			BaseClass::DoAnimationEvent( event, nData );
			break;
		}
	}

	// Make the weapon play the animation as well
	if ( iGestureActivity != ACT_INVALID )
	{
		CBaseCombatWeapon *pWeapon = m_pPlayer->GetActiveWeapon();
		if ( pWeapon )
		{
			pWeapon->SendWeaponAnim( iGestureActivity );
		}
	}
#endif
}

///////////////////////////////////////////////////////////////////////////////

void CTerrorPlayerAnimState::RestartMainSequence()
{
#ifdef GAME_DLL
	// Whenever we restart an animation, store off (and network) the animation start timestamp.
	m_pPlayer->m_fServerAnimStartTime = gpGlobals->curtime;
	m_pPlayer->ResetSequenceInfo();
#endif

	BaseClass::RestartMainSequence();
}

void CTerrorPlayerAnimState::ResetMainActivity()
{
	if ( m_bCustomSequence )
		return;
		
	BaseClass::ResetMainActivity();
}


void CTerrorPlayerAnimState::ComputeMainSequence()
{
#ifdef GAME_DLL
	if ( m_bCustomSequence )
	{
		if ( !m_pPlayer->SequenceLoops() && m_pPlayer->GetCycle() > 0.99f )
		{
			CancelCustomSequence();
		}
		return;
	}

#endif

	BaseClass::ComputeMainSequence();

#ifdef CLIENT_DLL
	// Detect when the server has updated m_fServerAnimStartTime so we know when to restart the animation on the client.
	if ( m_pPlayer->m_fPrevServerAnimStartTime != m_pPlayer->m_fServerAnimStartTime )
	{
		m_pPlayer->m_fPrevServerAnimStartTime = m_pPlayer->m_fServerAnimStartTime;
		RestartMainSequence();
	}
#endif
}


///////////////////////////////////////////////////////////////////////////////

Activity CTerrorPlayerAnimState::CalcMainActivity()
{
#if GAME_DLL
	Activity mainActivity = ACT_INVALID;

	if ( m_pPlayer->IsUsingMountedWeapon() )
	{
		return ACT_PRIMARYATTACK_MINIGUN;
	}

	UpdateChainsaw();

	// Allow handlers, in turn, to decide what our main activity should be
	if ( ( mainActivity = HandleActivity_Death() ) != ACT_INVALID )				return mainActivity;
	if ( ( mainActivity = HandleActivity_Resurrection() ) != ACT_INVALID )		return mainActivity;
	if ( ( mainActivity = HandleActivity_Spit() ) != ACT_INVALID )				return mainActivity;
	if ( ( mainActivity = HandleActivity_Pummeling() ) != ACT_INVALID )			return mainActivity;
	if ( ( mainActivity = HandleActivity_PummeledByCharger() ) != ACT_INVALID )	return mainActivity;
	if ( ( mainActivity = HandleActivity_HitByCharger() ) != ACT_INVALID )		return mainActivity;
	if ( ( mainActivity = HandleActivity_SlammedIntoWall() ) != ACT_INVALID )	return mainActivity;
	if ( ( mainActivity = HandleActivity_SlammedIntoGround() ) != ACT_INVALID )	return mainActivity;
	if ( ( mainActivity = HandleActivity_CarriedByCharger() ) != ACT_INVALID )	return mainActivity;
	if ( ( mainActivity = HandleActivity_PunchedByTank() ) != ACT_INVALID )		return mainActivity;
	if ( ( mainActivity = HandleActivity_TongueAttacked() ) != ACT_INVALID )	return mainActivity;
	if ( ( mainActivity = HandleActivity_PouncedByHunter() ) != ACT_INVALID )	return mainActivity;
	if ( ( mainActivity = HandleActivity_RiddenByJockey() ) != ACT_INVALID )	return mainActivity;
	if ( ( mainActivity = HandleActivity_Tank() ) != ACT_INVALID )				return mainActivity;
	if ( ( mainActivity = HandleActivity_Pouncing() ) != ACT_INVALID )			return mainActivity;
	if ( ( mainActivity = HandleActivity_Riding() ) != ACT_INVALID )			return mainActivity;
	if ( ( mainActivity = HandleActivity_Charging() ) != ACT_INVALID )			return mainActivity;
	if ( ( mainActivity = HandleActivity_TongueAttack() ) != ACT_INVALID )		return mainActivity;
	if ( ( mainActivity = HandleActivity_Incapacitated() ) != ACT_INVALID )		return mainActivity;
	if ( ( mainActivity = HandleActivity_Falling() ) != ACT_INVALID )			return mainActivity;
	if ( ( mainActivity = HandleActivity_Ladders() ) != ACT_INVALID )			return mainActivity;
	if ( ( mainActivity = HandleActivity_Push() ) != ACT_INVALID )				return mainActivity;
	if ( ( mainActivity = HandleActivity_Stagger() ) != ACT_INVALID )			return mainActivity;

#else

	if ( IsMainActivityComplete() && ShouldLoopClientActivity( GetMainActivity() ) )
	{
		RestartMainSequence();
	}

	// Ensure the pounding/pounded cycles are aligned on the client
	if ( IsPounding() && m_pPlayer->GetPummelVictim() && m_pPlayer->GetPummelVictim()->GetPlayerAnimState()->IsPounded() )
	{
		m_pPlayer->GetPummelVictim()->SetCycle( m_pPlayer->GetCycle() );
	}

	// Ensure the carry/carried cycles are aligned on the client
	if ( m_pPlayer->GetCarryVictim() )
	{
		m_pPlayer->GetCarryVictim()->SetCycle( m_pPlayer->GetCycle() );
	}

	// Ensure the riding/ridden cycles are aligned on the client
	if ( IsRiding() && m_pPlayer->GetJockeyVictim() && m_pPlayer->GetJockeyVictim()->GetPlayerAnimState()->IsJockeyRidden() )
	{
		//m_pPlayer->GetJockeyVictim()->SetCycle( m_pPlayer->GetCycle() );
		m_pPlayer->SetCycle( m_pPlayer->GetJockeyVictim()->GetCycle() );
	}

#endif
	return BaseClass::CalcMainActivity();
}

///////////////////////////////////////

#ifdef GAME_DLL

Activity CTerrorPlayerAnimState::HandleActivity_Death()
{
	if ( !m_bDead ) return ACT_INVALID;

	if ( ( GetMainActivity() != ACT_TERROR_DIE_FROM_STAND ) && ( GetMainActivity() != ACT_TERROR_DIE_WHILE_RUNNING ) )
	{
		RestartMainSequence();

		if ( m_pPlayer->IsA( ZOMBIE_TANK ) )
		{
			const float flRunDeathMinSpeed = 50.0f;
			const float flRunDeathMinDot = 0.7f;
			Vector vMoveDir = m_pPlayer->GetAbsVelocity();
			float flMoveSpeed = vMoveDir.Length2D();
			if ( flMoveSpeed > flRunDeathMinSpeed )
			{
				vMoveDir.z = 0.0f;
				vMoveDir.NormalizeInPlace();
				Vector vForward;
				m_pPlayer->EyeVectors( &vForward );
				if ( vForward.Dot( vMoveDir ) > flRunDeathMinDot )
				{
					return ACT_TERROR_DIE_WHILE_RUNNING;
				}
			}
		}

		return ACT_TERROR_DIE_FROM_STAND;
	}

	return GetMainActivity();
}

void CTerrorPlayerAnimState::UpdateChainsaw()
{
	CTerrorWeapon *pTerrorWeapon = m_pPlayer->GetActiveTerrorWeapon();
	if ( !pTerrorWeapon || pTerrorWeapon->GetWeaponID() != WEAPON_CHAINSAW )
	{
		if ( GetGestureSlotActivity( GESTURE_SLOT_ATTACK_AND_RELOAD ) == ACT_SHOOT_CHAINSAW )
		{
			StopGesture( GESTURE_SLOT_ATTACK_AND_RELOAD );
		}

		m_bChainsawStart = false;
		return;
	}

	if ( m_bChainsawStart )
	{
		if ( GetGestureSlotActivity( GESTURE_SLOT_ATTACK_AND_RELOAD ) != ACT_CHAINSAW_STARTUP )
		{
			StartGesture( GESTURE_SLOT_ATTACK_AND_RELOAD, ACT_CHAINSAW_STARTUP );
		}
		else if ( GetGestureAnimLayer( GESTURE_SLOT_ATTACK_AND_RELOAD )->GetCycle() > 0.99f )
		{
			m_bChainsawStart = false;
		}
	}

	CChainsaw *pChainsaw = dynamic_cast<CChainsaw *>( m_pPlayer->GetActiveTerrorWeapon() );
	if ( pChainsaw->IsAttackActive() )
	{
		if ( GetGestureSlotActivity( GESTURE_SLOT_ATTACK_AND_RELOAD ) != ACT_IDLE_ATTACK_CHAINSAW )
			StartGesture( GESTURE_SLOT_ATTACK_AND_RELOAD, ACT_IDLE_ATTACK_CHAINSAW );
	}
	else if ( GetGestureSlotActivity( GESTURE_SLOT_ATTACK_AND_RELOAD ) == ACT_IDLE_ATTACK_CHAINSAW )
	{
		StopGesture( GESTURE_SLOT_ATTACK_AND_RELOAD );
	}
	
	if ( pChainsaw->IsHitting() )
	{
		if ( GetGestureSlotActivity( GESTURE_SLOT_ATTACK_AND_RELOAD ) != ACT_SHOOT_CHAINSAW )
			StartGesture( GESTURE_SLOT_ATTACK_AND_RELOAD, ACT_SHOOT_CHAINSAW );
	}
	else if ( GetGestureSlotActivity( GESTURE_SLOT_ATTACK_AND_RELOAD ) == ACT_SHOOT_CHAINSAW )
	{
		StopGesture( GESTURE_SLOT_ATTACK_AND_RELOAD );
	}
}

#if 0

Activity CTerrorPlayerAnimState::HandleActivity_Chainsawing()
{
	return ACT_INVALID;

	if ( !m_bChainsawOut ) return ACT_INVALID;

	if ( m_pPlayer->GetActiveTerrorWeapon() && m_pPlayer->GetActiveTerrorWeapon()->GetWeaponID() != WEAPON_CHAINSAW )
	{
		m_bChainsawOut = false;
		return ACT_INVALID;
	}

	Activity iChainsawAct = m_bChainsawAttacking ? ACT_IDLE_ATTACK_CHAINSAW : ACT_IDLE_CHAINSAW;

	if ( ( GetMainActivity() != iChainsawAct ) || IsMainActivityComplete() )
	{
		RestartMainSequence();
	}

	return iChainsawAct;
}

#endif

Activity CTerrorPlayerAnimState::HandleActivity_Spit()
{
	if( m_bSpitting )
	{
		if( GetMainActivity() != ACT_TERROR_SPITTER_SPIT )
		{
			RestartMainSequence();
			return ACT_TERROR_SPITTER_SPIT;
		}
		else if( IsMainActivityComplete() )
		{
			m_bSpitting = false;
		}
		else
		{
			return GetMainActivity();
		}
	}

	return ACT_INVALID;
}

///////////////////////////////////////
Activity CTerrorPlayerAnimState::HandleActivity_HitByCharger()
{
	if ( !m_bHitByCharger ) return ACT_INVALID;

	Assert( m_pPlayer->IsOnASurvivorTeam() );

	// In the air due to being hit by a charger
	if ( ( GetMainActivity() == ACT_TERROR_HIT_BY_CHARGER ) || ( GetMainActivity() == ACT_TERROR_IDLE_FALL_FROM_CHARGERHIT ) )
	{
		// If we come to a stop but aren't on the ground (wedged somewhere bad), pretend we're standing
		Vector vecVelocity = m_pPlayer->GetAbsVelocity();

		float speed = vecVelocity.Length();
		float flMinAirSpeed = 5.0f;

		if( vecVelocity.x == 0 && vecVelocity.y == 0 )
		{
			// Bugbait L4D2 #34428
			// If we have no x and y velocity, recover from larger z velocities.
			flMinAirSpeed = 15.0f;
		}

		if ( IsOnGround() || ( ( m_pPlayer->GetCycle() < 0.25f ) && ( speed < flMinAirSpeed ) ) )
		{
			RestartMainSequence();
			m_pPlayer->OnKnockedDown( CTerrorPlayer::KNOCKDOWN_CHARGER_IMPACT );
			return ACT_TERROR_CHARGERHIT_LAND_SLOW;
		}
	}

	// Handle transitions from one animation to the next in the hit->fall->get-up sequence
	if ( IsMainActivityComplete() )
	{
		RestartMainSequence();

		switch ( GetMainActivity() )
		{
			case ACT_TERROR_HIT_BY_CHARGER:				
				return ACT_TERROR_IDLE_FALL_FROM_CHARGERHIT;
			case ACT_TERROR_IDLE_FALL_FROM_CHARGERHIT:
				m_pPlayer->OnKnockedDown( CTerrorPlayer::KNOCKDOWN_CHARGER_IMPACT );
				return ACT_TERROR_CHARGERHIT_LAND_SLOW;
			case ACT_TERROR_CHARGERHIT_LAND_SLOW:		
				m_bHitByCharger = false;
				return ACT_INVALID;
		}
	}

	// Continue with any chargerhit animations if we're playing one of them, otherwise start up the hit animation
	switch ( GetMainActivity() )
	{
		case ACT_TERROR_HIT_BY_CHARGER:
		case ACT_TERROR_IDLE_FALL_FROM_CHARGERHIT:
		case ACT_TERROR_CHARGERHIT_LAND_SLOW:	
			return GetMainActivity();

		default:
			RestartMainSequence();
			return ACT_TERROR_HIT_BY_CHARGER;
	}
}

Activity CTerrorPlayerAnimState::HandleActivity_CarriedByCharger()
{
	if ( m_pPlayer->IsCarryVictim() && !m_pPlayer->IsIncapacitated() )
	{
		if ( ( GetMainActivity() != ACT_TERROR_CARRIED ) || IsMainActivityComplete() )
			RestartMainSequence();

		return ACT_TERROR_CARRIED;
	}

	return ACT_INVALID;
}

//-----------------------------------------------------------------------------
// A charger is punching the blood out of a survivor
//-----------------------------------------------------------------------------
Activity CTerrorPlayerAnimState::HandleActivity_Pummeling()
{
	if ( m_bPummeling )
	{
		if ( ( GetMainActivity() == ACT_TERROR_CHARGER_PUMMEL ) && IsMainActivityComplete() )
		{
			// See if we actually hit someone and should latch on
			if ( m_pPlayer->GetPummelVictim() == NULL)
			{
				m_bPummeling = false;
				return ACT_INVALID;
			}

			DoAnimationEvent( PLAYERANIMEVENT_CHARGER_POUND );
			m_pPlayer->GetPummelVictim()->DoAnimationEvent( PLAYERANIMEVENT_CHARGER_POUNDED_ME );

			RestartMainSequence();

			switch ( m_pPlayer->GetPummelVictim()->GetCharacter() )
			{
				case SURVIVOR_COACH:    return ACT_TERROR_CHARGER_POUND_DOWN_COACH;
				case SURVIVOR_PRODUCER: return ACT_TERROR_CHARGER_POUND_DOWN_PRODUCER;
				default:                return ACT_TERROR_CHARGER_POUND_DOWN;
			}
		}

		if ( GetMainActivity() != ACT_TERROR_CHARGER_PUMMEL )
			RestartMainSequence();

		if ( m_pPlayer->GetCycle() > 0.20f && !m_bPummelLanded && m_pPlayer->GetPummelVictim() )
		{
			m_bPummelLanded = true;
			m_pPlayer->GetPummelVictim()->DoAnimationEvent( PLAYERANIMEVENT_CHARGER_PUMMELED_ME );
		}

		return ACT_TERROR_CHARGER_PUMMEL;
	}

	if ( m_bPounding )
	{
		if ( m_pPlayer->GetPummelVictim() == NULL )
		{
			m_bPounding = false;
			return ACT_INVALID;
		}

		Activity mainActivity = GetMainActivity();

		Activity poundDownActivity = ACT_INVALID;
		switch ( m_pPlayer->GetPummelVictim()->GetCharacter() )
		{
			case SURVIVOR_COACH:    poundDownActivity = ACT_TERROR_CHARGER_POUND_DOWN_COACH; break;
			case SURVIVOR_PRODUCER: poundDownActivity = ACT_TERROR_CHARGER_POUND_DOWN_PRODUCER; break;
			default:                poundDownActivity = ACT_TERROR_CHARGER_POUND_DOWN; break;
		}


		if( mainActivity < ACT_TERROR_CHARGER_POUND_NORTH || mainActivity > ACT_TERROR_CHARGER_POUND_DOWN )
		{
			// First pound is always the down-pound
			RestartMainSequence();
			return poundDownActivity;
		}
		else if ( IsMainActivityComplete() )
		{
			// Time to pick a new pound activity. Figure out what our options are.
			if( m_pPlayer->GetPummelVictim()->IsIncapacitated() )
			{
				RestartMainSequence();
				return poundDownActivity;
			}

			CUtlVector<Activity>possibleActivities;

			// This is always possible.
			possibleActivities.AddToTail( poundDownActivity ); 

			Vector vecHandPosition = m_pPlayer->WorldSpaceCenter();

			trace_t trace;

			// Check the ceiling.
			UTIL_TraceLine( m_pPlayer->GetAbsOrigin(), m_pPlayer->GetAbsOrigin() + Vector( 0, 0, 158.0f ), MASK_SHOT, m_pPlayer, COLLISION_GROUP_NONE, &trace );

			if( trace.fraction < 1.0f )
			{
				float length = 158.0f * trace.fraction;

				if( length >= 148.0f && length <= 158.0f )
				{
					possibleActivities.AddToTail( ACT_TERROR_CHARGER_POUND_UP );
				}
			}

			// Check forward
			Vector vecForward;
			Vector vecLeft;
			m_pPlayer->GetVectors( &vecForward, &vecLeft, NULL );
			vecLeft *= -1.0f;
			UTIL_TraceLine( vecHandPosition, vecHandPosition + vecForward * 62.0f, MASK_SHOT, m_pPlayer, COLLISION_GROUP_NONE, &trace );

			if( trace.fraction < 1.0f )
			{
				float length = 62.0f * trace.fraction;

				if( length >= 50.0f && length <= 62.0f )
				{
					possibleActivities.AddToTail( ACT_TERROR_CHARGER_POUND_NORTH );
				}
			}

			RestartMainSequence();

			if( possibleActivities.Count() > 1 )
			{
				if( RandomInt( 1, 100 ) <= 50 ) 
				{
					// If we have more than one possible animation, there's a chance
					// that we'll insist on a new type of pound animation so that the
					// attacks change frequently and are less streaky. Find and remove
					// Our current activity from the vector.
					for( int i = 0 ; i < possibleActivities.Count() ; i++ )
					{
						if( possibleActivities[ i ] == mainActivity )
						{
							possibleActivities.Remove( i );
							break;
						}
					}
				}
			}

			return possibleActivities[ RandomInt( 0, possibleActivities.Count() - 1 ) ];
		}

		return mainActivity;
	}

	return ACT_INVALID;
}

//-----------------------------------------------------------------------------
// A charger has carried me and slammed me into a wall.
//-----------------------------------------------------------------------------
Activity CTerrorPlayerAnimState::HandleActivity_SlammedIntoWall()
{
	if ( !m_bSlammedIntoWall ) return ACT_INVALID;

	Assert( m_pPlayer->IsOnASurvivorTeam() );

	if ( !m_pPlayer->IsIncapacitated() )
	{
		if ( ( GetMainActivity() != ACT_TERROR_SLAMMED_WALL ) )
		{
			RestartMainSequence();
		}
		else if( IsMainActivityComplete() )
		{
			m_bSlammedIntoWall = false;
			return ACT_INVALID;
		}

		return ACT_TERROR_SLAMMED_WALL;
	}

	return ACT_INVALID;
}

//-----------------------------------------------------------------------------
// A charger has carried me and slammed me into the ground.
//-----------------------------------------------------------------------------
Activity CTerrorPlayerAnimState::HandleActivity_SlammedIntoGround()
{
	if ( !m_bSlammedIntoGround ) return ACT_INVALID;

	Assert( m_pPlayer->IsOnASurvivorTeam() );

	if ( !m_pPlayer->IsIncapacitated() )
	{
		if ( ( GetMainActivity() != ACT_TERROR_SLAMMED_GROUND ) )
		{
			RestartMainSequence();
		}
		else if( IsMainActivityComplete() )
		{
			m_bSlammedIntoGround = false;
			return ACT_INVALID;
		}

		return ACT_TERROR_SLAMMED_GROUND;
	}

	return ACT_INVALID;
}

//-----------------------------------------------------------------------------
// A survivor is having their blood punched out
//-----------------------------------------------------------------------------
Activity CTerrorPlayerAnimState::HandleActivity_PummeledByCharger()
{
	if ( m_bPummeledByCharger )
	{
		if ( m_pPlayer->IsPummelVictim() )
		{
			// Since this always follows (interrupts, actually) a slam, clear that state.
			m_bSlammedIntoWall = false;

			if ( GetMainActivity() != ACT_TERROR_CHARGER_PUMMELED )
				ResetMainActivity();

			return ACT_TERROR_CHARGER_PUMMELED;
		}
		else
		{
			if ( m_pPlayer->IsIncapacitated() )
			{
				m_bPummeledByCharger = false;
				return ACT_INVALID;
			}

			if ( GetMainActivity() != ACT_TERROR_CHARGERHIT_LAND_SLOW )
			{
				ResetMainActivity();
				return ACT_TERROR_CHARGERHIT_LAND_SLOW;
			}
			else if ( IsMainActivityComplete() )
			{
				m_bPummeledByCharger = false;
				return ACT_IDLE;
			}
			else
			{
				return ACT_TERROR_CHARGERHIT_LAND_SLOW;
			}
		}
	}

	if ( m_bPoundedByCharger )
	{
		Activity mainActivity = GetMainActivity();

		if ( m_pPlayer->IsPummelVictim() )
		{
			CTerrorPlayer *pAttacker = m_pPlayer->GetPummelAttacker();
			assert( pAttacker != NULL );

			if( !pAttacker->IsAlive() )
			{
				// Often a charger will be killed while the charger and its victim
				// are entering this state, so abort if that's the case.
				m_bPoundedByCharger = false;
				m_bPummeledByCharger = false;
				m_bCarriedByCharger = false;
				return ACT_INVALID;
			}

			if( m_pPlayer->IsIncapacitated() )
			{
				return ACT_TERROR_CHARGER_POUNDED_INCAP;
			}

			// Transition between not incap/incap only happens at the loop point...
			if ( IsMainActivityComplete() || (mainActivity < ACT_TERROR_CHARGER_POUNDED_NORTH || mainActivity > ACT_TERROR_CHARGER_POUNDED_DOWN) )
			{
				ResetMainActivity();

				switch( pAttacker->GetMainActivity() )
				{
				case ACT_TERROR_CHARGER_POUND_DOWN:
				case ACT_TERROR_CHARGER_POUND_DOWN_PRODUCER:
				case ACT_TERROR_CHARGER_POUND_DOWN_COACH:
					return ACT_TERROR_CHARGER_POUNDED_DOWN;
					break;

				case ACT_TERROR_CHARGER_POUND_NORTH:
					return ACT_TERROR_CHARGER_POUNDED_NORTH;
					break;

				case ACT_TERROR_CHARGER_POUND_UP:
					return ACT_TERROR_CHARGER_POUNDED_UP;
					break;

				default:
					Msg("I don't know how to be a victim\n");
					// Just choose pound_down. This is safe because this only happens on the charger's first
					// attempt to pound someone. We're thinking before the charger has set their pound animation.
					return ACT_TERROR_CHARGER_POUNDED_DOWN;
					break;
				}
			}

			return mainActivity;
		}
		else
		{
			if ( m_pPlayer->IsIncapacitated() )
			{
				m_bPoundedByCharger = false;
				return ACT_INVALID;
			}

			// If we're starting to be ridden while we're getting up, abort the get up
			if ( m_bRidden )
			{
				m_bPoundedByCharger = false;
				return ACT_INVALID;
			}

			if ( GetMainActivity() != ACT_TERROR_CHARGERHIT_LAND_SLOW )
			{
				ResetMainActivity();
				return ACT_TERROR_CHARGERHIT_LAND_SLOW;
			}
			else if ( IsMainActivityComplete() )
			{
				m_bPoundedByCharger = false;
				return ACT_INVALID;
			}
			else
			{
				return ACT_TERROR_CHARGERHIT_LAND_SLOW;
			}
		}
	}

	return ACT_INVALID;
}


///////////////////////////////////////

Activity CTerrorPlayerAnimState::HandleActivity_PunchedByTank()
{
	if ( !m_bPunchedByTank ) return ACT_INVALID;

	if ( !m_pPlayer->IsOnASurvivorTeam() )
	{
		m_bPunchedByTank = false;
		return ACT_INVALID;
	}

	// In the air due to being punched by a tank
	if ( ( GetMainActivity() == ACT_TERROR_HIT_BY_TANKPUNCH ) || ( GetMainActivity() == ACT_TERROR_IDLE_FALL_FROM_TANKPUNCH ) )
	{
		// If we come to a stop but aren't on the ground (wedged somewhere bad), pretend we're standing
		float speed = m_pPlayer->GetAbsVelocity().Length();
		const float kMinAirSpeed = 5.0f;
		if ( IsOnGround() || ( ( m_pPlayer->GetCycle() < 0.25f ) && ( speed < kMinAirSpeed ) ) )
		{
			RestartMainSequence();
			return ACT_TERROR_TANKPUNCH_LAND;
		}
	}

	// Handle transitions from one animation to the next in the hit->fall->get-up sequence
	if ( IsMainActivityComplete() )
	{
		RestartMainSequence();

		switch ( GetMainActivity() )
		{
			case ACT_TERROR_HIT_BY_TANKPUNCH:			return ACT_TERROR_IDLE_FALL_FROM_TANKPUNCH;
			case ACT_TERROR_IDLE_FALL_FROM_TANKPUNCH:	return ACT_TERROR_TANKPUNCH_LAND;
			case ACT_TERROR_TANKPUNCH_LAND:				m_bPunchedByTank = false; return ACT_INVALID;
		}
	}
	else if ( GetMainActivity() == ACT_TERROR_TANKPUNCH_LAND )
	{
		// If a jockey has attached, abort the get up anim
		if ( m_bRidden )
		{
			m_bPunchedByTank = false;
			return ACT_INVALID;
		}

		// If the player is requesting movement, cancel the get-up animation, but only if we've played at least half of it and we're not still getting up
		const int movement = IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT | IN_JUMP;
		bool requested = ( m_pPlayer->m_nButtons & movement ) != 0;
		float fraction = 0.5f;
#ifdef GAME_DLL
		requested = requested || g_Zone.AutomaticGetup;
		if ( g_Zone.GetupFraction )
			fraction = g_Zone.ReadGetupFraction();
#endif
		if ( m_pPlayer->GetCycle() > fraction && !m_pPlayer->IsGettingUp() && requested )
		{
			m_bPunchedByTank = false;
			return ACT_INVALID;
		}
	}


	// Continue with any tankpunched animations if we're playing one of them, otherwise start up the punched animation
	switch ( GetMainActivity() )
	{
		case ACT_TERROR_HIT_BY_TANKPUNCH:
		case ACT_TERROR_IDLE_FALL_FROM_TANKPUNCH:
		case ACT_TERROR_TANKPUNCH_LAND:	
			return GetMainActivity();

		default:
			RestartMainSequence();
			return ACT_TERROR_HIT_BY_TANKPUNCH;
	}
}

///////////////////////////////////////

Activity CTerrorPlayerAnimState::HandleActivity_PouncedByHunter()
{
	if ( !m_bPouncedOn ) return ACT_INVALID;

	Assert( m_pPlayer->IsOnASurvivorTeam() );

	if ( m_pPlayer->IsPounceVictim() )
	{
		if ( ( GetMainActivity() != ACT_IDLE_POUNCED ) || ( IsMainActivityComplete() ) )
			RestartMainSequence();

		return ACT_IDLE_POUNCED;
	}
	else
	{
		// If incapacitated, go straight to the incap idle, don't play falldown anim
		if ( m_pPlayer->IsIncapacitated() )
		{
			m_bPouncedOn = false;
			RestartMainSequence();

			CTerrorWeapon *pCurrentWeapon = m_pPlayer->GetActiveTerrorWeapon();
			return ( pCurrentWeapon && pCurrentWeapon->IsDualWielding() ) ? ACT_IDLE_INCAP_ELITES : ACT_IDLE_INCAP_PISTOL;
		}

		// If we're being ridden, abort the stand up
		if ( m_bRidden )
		{
			m_bPouncedOn = false;
			return ACT_INVALID;
		}

		// Allow abort of stand-up animation if the player's moving fast enough and has played at least 20% of the anim
		if ( GetMainActivity() == ACT_TERROR_POUNCED_TO_STAND )
		{
			float speed2D = m_pPlayer->GetAbsVelocity().AsVector2D().Length();
			if ( IsMainActivityComplete() || ( ( speed2D > 50.0f ) && ( m_pPlayer->GetCycle() > 0.2f ) ) )
			{
				m_bPouncedOn = false;
				return ACT_INVALID;
			}

			return ACT_TERROR_POUNCED_TO_STAND;
		}

		if ( GetMainActivity() != ACT_TERROR_POUNCED_TO_STAND )
			RestartMainSequence();

		return ACT_TERROR_POUNCED_TO_STAND;
	}
}

///////////////////////////////////////

Activity CTerrorPlayerAnimState::HandleActivity_RiddenByJockey()
{
	if ( !m_bRidden ) return ACT_INVALID;

	Assert( m_pPlayer->IsOnASurvivorTeam() );

	if ( m_pPlayer->IsJockeyVictim() && !m_pPlayer->IsIncapacitated() )
	{
		if ( ( GetMainActivity() != ACT_TERROR_JOCKEY_RIDDEN ) || IsMainActivityComplete() )
			RestartMainSequence();

		return ACT_TERROR_JOCKEY_RIDDEN;
	}
	else
	{
		m_bRidden = false;
	}

	return ACT_INVALID;
}

///////////////////////////////////////

Activity CTerrorPlayerAnimState::HandleActivity_TongueAttacked()
{
	if ( !m_bTongueAttacked ) return ACT_INVALID;

	Assert( m_pPlayer->IsOnASurvivorTeam() );

	if ( m_pPlayer->IsTongueVictim() )
	{
		if ( !IsOnGround() )
		{
			if ( ( GetMainActivity() != ACT_TERROR_HANGING_FROM_TONGUE ) || IsMainActivityComplete() )
				RestartMainSequence();

			return ACT_TERROR_HANGING_FROM_TONGUE;
		}

		if ( m_pPlayer->ReachedTongueOwner() )
		{
			if ( ( GetMainActivity() != ACT_TERROR_CHOKING_TONGUE_GROUND ) || IsMainActivityComplete() )
				RestartMainSequence();

			return ACT_TERROR_CHOKING_TONGUE_GROUND;
		}
		else
		{
			if ( m_pPlayer->IsProneTongueDrag() && m_pPlayer->GetTongueTimer().IsGreaterThen( TongueDragParalyzeTime ) )
			{
				if ( ( GetMainActivity() != ACT_TERROR_DRAGGING_FROM_TONGUE) || IsMainActivityComplete() )
					RestartMainSequence();

				return ACT_TERROR_DRAGGING_FROM_TONGUE;
			}
			else
			{
				if ( ( GetMainActivity() != ACT_TERROR_PULLED_RUN_RIFLE) || IsMainActivityComplete() )
					RestartMainSequence();

				return ACT_TERROR_PULLED_RUN_RIFLE;
			}
		}
	}
	else
	{
		m_bTongueAttacked = false;

		if ( m_pPlayer->IsIncapacitated() )
		{
			RestartMainSequence();
			return ACT_TERROR_INCAP_FROM_TONGUE;
		}

		return ACT_INVALID;
	}
}

///////////////////////////////////////

Activity CTerrorPlayerAnimState::HandleActivity_Incapacitated()
{
	if ( !m_pPlayer->IsIncapacitated() ) return ACT_INVALID;

	if ( m_pPlayer->IsHangingFromLedge() )
	{
		// Pick the proper revive anim
		if ( m_pPlayer->IsBeingRevived() )
		{
			if ( ( GetMainActivity() == ACT_TERROR_LEDGE_CLIMB ) || ( GetMainActivity() == ACT_TERROR_LEDGE_CLIMB_TO_CROUCH ) )
			{
				return GetMainActivity();
			}
			else
			{
				RestartMainSequence();
				return ( m_pPlayer->IsDucked() ? ACT_TERROR_LEDGE_CLIMB_TO_CROUCH : ACT_TERROR_LEDGE_CLIMB );
			}
		}

		// Check if we're just starting to fall, and if so, select the fall animation
		switch ( GetMainActivity() )
		{
			case ACT_TERROR_LEDGE_HANG_FIRM:
			case ACT_TERROR_LEDGE_HANG_WEAK:
			case ACT_TERROR_LEDGE_HANG_DANGLE:
			case ACT_TERROR_FALL_GRAB_LEDGE:
				break;

			default:
				RestartMainSequence();
				return ACT_TERROR_FALL_GRAB_LEDGE;
		}

		// Continue falling until complete
		if ( GetMainActivity() == ACT_TERROR_FALL_GRAB_LEDGE && !IsMainActivityComplete() )
		{
			return ACT_TERROR_FALL_GRAB_LEDGE;
		}

		// Select the proper hang based on percentage of health the hanging player has
		float duration = SurvivorLedgeGrabHealth.GetFloat();
		float elapsed = m_pPlayer->GetHealth();
		float hangpercent = ( elapsed / duration ) * 100.0f;

		if ( hangpercent < 33.3f )
		{
			if ( GetMainActivity() != ACT_TERROR_LEDGE_HANG_DANGLE )
			{
				m_pPlayer->GetMusic()->OnLedgeHangFingers();
				m_pPlayer->SpeakIfAllowed( "PlayerLedgeHangEnd", SPEECH_PRIORITY_NORMAL );
			}
			return ACT_TERROR_LEDGE_HANG_DANGLE;
		}
		else if ( hangpercent < 66.6f )
		{
			if ( GetMainActivity() != ACT_TERROR_LEDGE_HANG_WEAK )
			{
				m_pPlayer->GetMusic()->OnLedgeHangOneHand();
				m_pPlayer->SpeakIfAllowed( "PlayerLedgeHangMiddle", SPEECH_PRIORITY_NORMAL );
			}
			return ACT_TERROR_LEDGE_HANG_WEAK;
		}
		else
		{
			return ACT_TERROR_LEDGE_HANG_FIRM;
		}
	}
	else
	{
		// If we're incapping from a tongue hold, play until completion
		if ( GetMainActivity() == ACT_TERROR_INCAP_FROM_TONGUE )
		{
			if ( IsMainActivityComplete() )
			{
				RestartMainSequence();

				CTerrorWeapon *pCurrentWeapon = m_pPlayer->GetActiveTerrorWeapon();
				return ( pCurrentWeapon && pCurrentWeapon->IsDualWielding() ) ? ACT_IDLE_INCAP_ELITES : ACT_IDLE_INCAP_PISTOL;
			}

			return ACT_TERROR_INCAP_FROM_TONGUE;
		}

		if ( ( GetMainActivity() == ACT_TERROR_CHARGER_POUNDED_DOWN ) || ( GetMainActivity() == ACT_TERROR_CHARGER_POUNDED_INCAP ) )
		{
			CTerrorWeapon *pCurrentWeapon = m_pPlayer->GetActiveTerrorWeapon();
			return ( pCurrentWeapon && pCurrentWeapon->IsDualWielding() ) ? ACT_IDLE_INCAP_ELITES : ACT_IDLE_INCAP_PISTOL;
		}

		// Handle being revived, both into a crouch or stand
		if ( m_pPlayer->IsBeingRevived() )
		{
			Activity reviveActivity = m_pPlayer->IsDucked() ? ACT_TERROR_INCAP_TO_CROUCH : ACT_TERROR_INCAP_TO_STAND;

			if ( GetMainActivity() != reviveActivity )
				RestartMainSequence();

			return ( m_pPlayer->IsDucked() ? ACT_TERROR_INCAP_TO_CROUCH : ACT_TERROR_INCAP_TO_STAND );
		}

		// If we're already down, keep looping it
		if ( ( GetMainActivity() == ACT_IDLE_INCAP_PISTOL ) || ( GetMainActivity() == ACT_IDLE_INCAP_ELITES ) )
		{
			if ( IsMainActivityComplete() )
				RestartMainSequence();

			return GetMainActivity();
		}

		// If we're falling down, continue until done, and then go to the proper incap anim
		if ( GetMainActivity() == ACT_DIESIMPLE )
		{
			if ( IsMainActivityComplete() )
			{
				RestartMainSequence();

				CTerrorWeapon *pCurrentWeapon = m_pPlayer->GetActiveTerrorWeapon();
				return ( pCurrentWeapon && pCurrentWeapon->IsDualWielding() ) ? ACT_IDLE_INCAP_ELITES : ACT_IDLE_INCAP_PISTOL;
			}
			else
			{
				return ACT_DIESIMPLE;
			}
		}

		// All that's left is falling down
		if ( GetMainActivity() != ACT_DIESIMPLE )
			RestartMainSequence();

		return ACT_DIESIMPLE;
	}
}

///////////////////////////////////////


Activity CTerrorPlayerAnimState::HandleActivity_Falling()
{
	if ( m_pPlayer->IsFallingFromLedge() )
	{
		return ACT_TERROR_FALL;
	}

	return ACT_INVALID;
}

///////////////////////////////////////

Activity CTerrorPlayerAnimState::HandleActivity_Ladders()
{
	if ( m_pPlayer->GetMoveType() == MOVETYPE_LADDER )
	{
		Vector vel;
		GetOuterAbsVelocity( vel );
		if ( vel.z > 0.0f )
		{
			return ACT_CLIMB_UP;
		}
		else if ( vel.z == 0.0f )
		{
			return (m_pPlayer->GetMainActivity() == ACT_CLIMB_DOWN) ? ACT_CLIMB_DOWN : ACT_CLIMB_UP;
		}

		return ACT_CLIMB_DOWN;
	}

	return ACT_INVALID;
}

///////////////////////////////////////

Activity CTerrorPlayerAnimState::HandleActivity_Push()
{
	if ( m_pPlayer->GetPushEntity() != NULL ) 
	{
		if ( GetMainActivity() != ACT_PUSH )
			return ACT_PUSH;
	}

	return ACT_INVALID;
}

///////////////////////////////////////

Activity CTerrorPlayerAnimState::HandleActivity_Stagger()
{
	if ( m_iStaggerType != -1 )
	{
		// see if the timer has elapsed - sometimes we can start a new playeranimstate and not clear the stagger timers.
		if ( !m_pPlayer->IsStaggerTimerActive() )
		{
			m_iStaggerType = -1;
			m_pPlayer->CancelStagger();
			return ACT_INVALID;
		}

		ZeroLookYawAndPitch();

		Activity baseShoveActivity = ACT_INVALID;
		if ( m_pPlayer->GetActiveTerrorWeapon() )
		{
			switch ( m_pPlayer->GetActiveTerrorWeapon()->GetWeaponID() )
			{
				case WEAPON_CHAINSAW:
				{
					baseShoveActivity = ACT_TERROR_SHOVED_FORWARD_CHAINSAW;
					break;
				}

				case WEAPON_PISTOL:
				case WEAPON_PISTOL_MAGNUM:
				{
					baseShoveActivity = ACT_TERROR_SHOVED_FORWARD_MELEE;
					break;
				}

				case WEAPON_MELEE:
				{
					CTerrorMeleeWeapon *pMeleeWeapon = ToTerrorMeleeWeapon( m_pPlayer->GetActiveTerrorWeapon() );
					baseShoveActivity = pMeleeWeapon->GetWeaponBaseShoveActivity();
					break;
				}

				default:
				{
					baseShoveActivity = ACT_TERROR_SHOVED_FORWARD;
					break;
				}
			}
		}

		Activity staggerActivity = ACT_INVALID;
		switch ( m_iStaggerType )
		{
			case 0:
			case 1:
			case 2:
			case 3: staggerActivity = (Activity)( baseShoveActivity + m_iStaggerType ); break;

			case 4: staggerActivity = ACT_TERROR_HUNTER_POUNCE_KNOCKOFF_FORWARD; break;
			case 5: staggerActivity = ACT_TERROR_HUNTER_POUNCE_KNOCKOFF_BACKWARD; break;
			case 6: staggerActivity = ACT_TERROR_HUNTER_POUNCE_KNOCKOFF_L; break;
			case 7: staggerActivity = ACT_TERROR_HUNTER_POUNCE_KNOCKOFF_R; break;

			default: AssertMsg1( false, "Invalid m_iStaggerType value: %d\n", m_iStaggerType ); return ACT_INVALID;
		}

		if ( GetMainActivity() != staggerActivity )
		{
			RestartMainSequence();
			return staggerActivity;
		}

		if ( IsMainActivityComplete() )
		{
			m_iStaggerType = -1;
			m_pPlayer->CancelStagger();
			return ACT_INVALID;
		}

		return staggerActivity;
	}

	return ACT_INVALID;
}

///////////////////////////////////////

Activity CTerrorPlayerAnimState::HandleActivity_Resurrection()
{
	if ( m_bIsResurrecting )
	{
		if ( m_pPlayer->GetCurrentUseAction() != USE_ACTION_RETURN_TO_LIFE )
		{
			m_bIsResurrecting = false;
			return ACT_INVALID;
		}

		if ( GetMainActivity() != ACT_TERROR_INCAP_TO_STAND )
			RestartMainSequence();

		return ACT_TERROR_INCAP_TO_STAND;
	}

	return ACT_INVALID;
}

///////////////////////////////////////

Activity CTerrorPlayerAnimState::HandleActivity_Tank()
{
	// Throwing a rock
	if ( m_iRockThrowType != -1 )
	{
		Activity throwActivity = ( m_iRockThrowType == 0 ) ? ACT_HULK_THROW : ACT_TANK_OVERHEAD_THROW;

		if ( GetMainActivity() != throwActivity )
		{
			RestartMainSequence();
			return throwActivity;
		}

		if ( IsMainActivityComplete() )
		{
			m_iRockThrowType = -1;
			return ACT_INVALID;
		}

		return throwActivity;
	}

	// Climbing
	if ( m_iClimbType != -1 )
	{
		Activity climbActivity = ACT_INVALID;
		switch ( m_iClimbType )
		{
			case 0: climbActivity = ACT_TERROR_CLIMB_36_FROM_STAND; break;
			case 1: climbActivity = ACT_TERROR_CLIMB_38_FROM_STAND; break;
			case 2: climbActivity = ACT_TERROR_CLIMB_50_FROM_STAND; break;
			case 3: climbActivity = ACT_TERROR_CLIMB_70_FROM_STAND; break;
			case 4: climbActivity = ACT_TERROR_CLIMB_115_FROM_STAND; break;
			case 5: climbActivity = ACT_TERROR_CLIMB_130_FROM_STAND; break;
			case 6: climbActivity = ACT_TERROR_CLIMB_150_FROM_STAND; break;
			case 7: climbActivity = ACT_TERROR_CLIMB_166_FROM_STAND; break;
			default: AssertMsg1( false, "Invalid index for m_iClimbType: %d\n", m_iClimbType ); break;
		}

		if ( GetMainActivity() != climbActivity )
		{
			RestartMainSequence();
			return climbActivity;
		}

		if ( IsMainActivityComplete() )
		{
			m_iClimbType = -1;
			return ACT_INVALID;
		}

		return climbActivity;
	}

	// Raging
	if ( m_iRageType != -1 )
	{
		Activity rageActivity = ACT_INVALID;
		switch ( m_iRageType )
		{
			case 0: rageActivity = ACT_TERROR_RAGE_AT_KNOCKDOWN; break;
			case 1: rageActivity = ACT_TERROR_RAGE_AT_ENEMY; break;
			case 2: rageActivity = ACT_TERROR_HULK_VICTORY; break;
			case 3: rageActivity = ACT_TERROR_HULK_VICTORY_B; break;
			default: AssertMsg1( false, "Invalid index for m_iRageType: %d\n", m_iRageType );
		}

		if ( GetMainActivity() != rageActivity )
		{
			RestartMainSequence();
			return rageActivity;
		}

		if ( IsMainActivityComplete() )
		{
			m_iRageType = -1;
			return ACT_INVALID;
		}

		return rageActivity;
	}

	return ACT_INVALID;
}

///////////////////////////////////////

Activity CTerrorPlayerAnimState::HandleActivity_Charging()
{
	if ( !m_bCharging ) return ACT_INVALID;

	Assert( m_pPlayer->GetTeamNumber() == TEAM_ZOMBIE );

	return ACT_TERROR_CHARGER_CHARGE;
}

///////////////////////////////////////

Activity CTerrorPlayerAnimState::HandleActivity_Pouncing()
{
	// Handle being in the air mid-pounce
	if ( m_pPlayer->IsAttemptingToPounce() )
	{
		if ( GetMainActivity() == ACT_TERROR_HUNTER_POUNCE )
		{
			if ( IsMainActivityComplete() )
			{
				RestartMainSequence();
				return ACT_TERROR_HUNTER_POUNCE_IDLE;
			}

			return ACT_TERROR_HUNTER_POUNCE;
		}

		if ( GetMainActivity() == ACT_TERROR_HUNTER_POUNCE_IDLE )
		{
			if ( m_pPlayer->GetPounceVictim() != NULL )
			{
				m_bPouncing = FALSE;
				return ACT_INVALID;
			}

			if ( IsMainActivityComplete() )
				RestartMainSequence();

			return ACT_TERROR_HUNTER_POUNCE_IDLE;
		}

		RestartMainSequence();
		return ACT_TERROR_HUNTER_POUNCE;
	}

	if ( !m_bPouncing ) return ACT_INVALID;

	Assert( m_pPlayer->GetTeamNumber() == TEAM_ZOMBIE );


	// Handle being on a victim
	if ( m_pPlayer->IsPouncing() )
	{
		if ( IsMainActivityComplete() || ( GetMainActivity() != ACT_TERROR_HUNTER_POUNCE_MELEE ) )
			RestartMainSequence();

		return ACT_TERROR_HUNTER_POUNCE_MELEE;
	}

	m_bPouncing = false;
	return ACT_INVALID;
}

///////////////////////////////////////

Activity CTerrorPlayerAnimState::HandleActivity_Riding()
{
	if ( !m_bRiding ) return ACT_INVALID;

	Assert( m_pPlayer->GetTeamNumber() == TEAM_ZOMBIE );

	if ( m_pPlayer->IsJockeyAttacker() )
	{
		if ( ( GetMainActivity() != ACT_TERROR_JOCKEY_RIDE ) || IsMainActivityComplete() )
			RestartMainSequence();

		return ACT_TERROR_JOCKEY_RIDE;
	}
	else
	{
		m_bRiding = false;
	}

	return ACT_INVALID;
}

///////////////////////////////////////

Activity CTerrorPlayerAnimState::HandleActivity_TongueAttack()
{
	if ( !m_bTonguing ) return ACT_INVALID;

	Assert( m_pPlayer->GetTeamNumber() == TEAM_ZOMBIE );

	// Do the reeling in -> looped reeling in idle transition
	if ( m_bTongueReelingIn )
	{
		if ( GetMainActivity() == ACT_TERROR_SMOKER_REELING_IN_TONGUE )
		{
			if ( IsMainActivityComplete() )
			{
				RestartMainSequence();
				return ACT_TERROR_SMOKER_REELING_IN_TONGUE_IDLE;
			}
			return ACT_TERROR_SMOKER_REELING_IN_TONGUE;
		}
		else if ( GetMainActivity() == ACT_TERROR_SMOKER_REELING_IN_TONGUE_IDLE )
		{
			if ( IsMainActivityComplete() )
				RestartMainSequence();

			return ACT_TERROR_SMOKER_REELING_IN_TONGUE_IDLE;
		}
		else
		{
			RestartMainSequence();
			return ACT_TERROR_SMOKER_REELING_IN_TONGUE;
		}
	}

	// Start or loop the attacking animation
	if ( m_bTongueAttacking )
	{
		if ( IsMainActivityComplete() || ( GetMainActivity() != ACT_TERROR_SMOKER_CRITICAL_ATTACK_IDLE ) )
			RestartMainSequence();

		return ACT_TERROR_SMOKER_CRITICAL_ATTACK_IDLE;
	}

	// If we're not reeling in or attacking, we must be shooting
	if ( GetMainActivity() == ACT_TERROR_SMOKER_SENDING_OUT_TONGUE )
	{
		if ( IsMainActivityComplete() )
		{
			// If we've missed and don't have a victim, bail out here
			if ( !m_pPlayer->HasTongueVictim() )
			{
				DoAnimationEvent( PLAYERANIMEVENT_SMOKER_TONGUE_RELEASE );
				return ACT_INVALID;
			}

			RestartMainSequence();
			return ACT_TERROR_SMOKER_SENDING_OUT_TONGUE_IDLE;
		}
		return ACT_TERROR_SMOKER_SENDING_OUT_TONGUE;
	}
	else if ( GetMainActivity() == ACT_TERROR_SMOKER_SENDING_OUT_TONGUE_IDLE )
	{

		if ( IsMainActivityComplete() )
			RestartMainSequence();

		return ACT_TERROR_SMOKER_SENDING_OUT_TONGUE_IDLE;
	}
	else
	{
		RestartMainSequence();
		return ACT_TERROR_SMOKER_SENDING_OUT_TONGUE;
	}
}

#endif

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::HandleMoving( Activity &idealActivity )
{
#ifdef GAME_DLL

	// Special-case jocky movement since it's not just based on our inputs, it needs to
	// be based on how we're actually moving
	if ( m_pPlayer->IsJockeyVictim() )
	{
		idealActivity = GetOuterXYSpeed() < MOVING_MINIMUM_SPEED  ? ACT_IDLE : ACT_RUN;
		return true;
	}

	// Select our movement type based on our inputs
	if ( GetOuterXYSpeed() < MOVING_MINIMUM_SPEED )
	{
		idealActivity = ACT_IDLE;
	}
	else
	{
		idealActivity = ( m_pPlayer->m_nButtons & IN_SPEED ) ? ACT_WALK : ACT_RUN;
	}

	return true;
#else

	// Check whether we need to modify our attack gestures based on whether we're moving or not
	Activity mainActivity = UnTranslateActivity( GetMainActivity() );

	CWeaponCSBase *pWeapon = m_pPlayer->GetActiveCSWeapon();
	if ( pWeapon )
	{
		PlayerAnimEvent_t eventsToModify[] = { PLAYERANIMEVENT_MELEE_SHOVE, PLAYERANIMEVENT_FIRE_GUN_PRIMARY };

		for ( int i = 0; i < ARRAYSIZE( eventsToModify ); i++ )
		{
			Activity idleActivity = pWeapon->GetWeaponFireActivity( eventsToModify[i], ACT_IDLE );
			Activity runActivity = pWeapon->GetWeaponFireActivity( eventsToModify[i], ACT_RUN );
			Activity desiredActivity = pWeapon->GetWeaponFireActivity( eventsToModify[i], mainActivity );

			CAnimationLayer *pAnimLayer = GetGestureAnimLayer( GESTURE_SLOT_ATTACK_AND_RELOAD );

			if ( ( IsGestureSlotPlaying( GESTURE_SLOT_ATTACK_AND_RELOAD, idleActivity) && ( desiredActivity == runActivity ) ) ||
				 ( IsGestureSlotPlaying( GESTURE_SLOT_ATTACK_AND_RELOAD, runActivity) && ( desiredActivity == idleActivity ) ) )
			{
				float fCycle = pAnimLayer->GetCycle();
				StartGesture( GESTURE_SLOT_ATTACK_AND_RELOAD, desiredActivity );
				pAnimLayer->SetCycle( fCycle );
			}
		}
	}



	// Client relies on server for movement mode
	return false;
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::HandleDucking( Activity &idealActivity )
{
	// If we're in the air don't animate our duck -- the jumping, falling and landing anims don't work well with the duck anim.
	if ( m_bInAir )
	{
		return false;
	}

	if ( m_pPlayer->IsDucked() )
	{
		if ( GetOuterXYSpeed() < MOVING_MINIMUM_SPEED )
		{
			idealActivity = ACT_CROUCHIDLE;		
		}
		else
		{
			idealActivity = ACT_RUN_CROUCH;		
		}

		return true;
	}

	return false;
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::HandleJumping( Activity &idealActivity )
{
	bool bWasInAir = m_bInAir;
	bool bIsInAir = ( m_pPlayer->GetFlags() & FL_ONGROUND ) == 0;

	// If we're flying from a tank punch or a charger bash, don't do any of our normal jumping/falling code
	switch ( m_pPlayer->GetMainActivity() )
	{
		case ACT_TERROR_HIT_BY_TANKPUNCH:
		case ACT_TERROR_HIT_BY_CHARGER:
		case ACT_TERROR_IDLE_FALL_FROM_TANKPUNCH:
		case ACT_TERROR_IDLE_FALL_FROM_CHARGERHIT:
		case ACT_TERROR_TANKPUNCH_LAND:
		case ACT_TERROR_CHARGERHIT_LAND_SLOW:
			return false;
	}

	// Detect takeoff
	if ( bIsInAir && !bWasInAir )
	{
		m_flAirStartTime = gpGlobals->curtime;

		// Handle pounce
		if ( (m_pPlayer->GetTeamNumber() == TEAM_ZOMBIE) && m_pPlayer->IsLunging() )
		{
			StartGesture( GESTURE_SLOT_ATTACK_AND_RELOAD, ACT_TERROR_HUNTER_LUNGE );
		}
	}

	// If the player jumped (as opposed to walked off a ledge)
	if ( bIsInAir )
	{
		if ( m_bJumping )
		{
			// Detect when we switch to falling
			Vector vel;
			GetOuterAbsVelocity( vel );
			if ( vel.z < 0.0f )
			{
				m_bJumping = false;
			}
		}
	}

	// Detect landing (but only if we've been airborne for more than 200ms)
	if ( bWasInAir && !bIsInAir && ( gpGlobals->curtime > m_flAirStartTime + 0.2f ) )
	{
		StartGesture( GESTURE_SLOT_JUMP, ACT_TERROR_JUMP_LANDING );
		m_bJumping = false;
	}

	m_bInAir = bIsInAir;

	// If we've been falling for more than a second and haven't jumped, bail out of the jump state
	if ( gpGlobals->curtime > m_flAirStartTime + 1.0f )
	{
		return false;
	}

	if ( m_bInAir )
	{
		idealActivity = ACT_JUMP;
		return true;
	}

	return false;

}

///////////////////////////////////////////////////////////////////////////////

void CTerrorPlayerAnimState::ZeroLookYawAndPitch()
{
	CStudioHdr *pStudioHdr = m_pPlayer->GetModelPtr();
	if ( pStudioHdr == NULL ) return;

	GetBasePlayer()->SetPoseParameter( pStudioHdr, m_PoseParameterData.m_iHeadAimYaw, 0.0f );
	GetBasePlayer()->SetPoseParameter( pStudioHdr, m_PoseParameterData.m_iBodyAimYaw, 0.0f );

	GetBasePlayer()->SetPoseParameter( pStudioHdr, m_PoseParameterData.m_iHeadAimPitch, 0.0f );
	GetBasePlayer()->SetPoseParameter( pStudioHdr, m_PoseParameterData.m_iBodyAimPitch, 0.0f );
}

///////////////////////////////////////////////////////////////////////////////

void CTerrorPlayerAnimState::UpdateFootYaw()
{
	VPROF( "CTerrorPlayerAnimState::UpdateFootYaw" );

	Vector vel;
	GetOuterAbsVelocity( vel );
	bool bIsMoving = vel.Length2D() > MOVING_MINIMUM_SPEED;

	if ( m_pPlayer->IsIncapacitated() )
	{
		m_flCurrentFeetYaw = m_flGoalFeetYaw;
	}

	// If we just initialized this guy (maybe he just came into the PVS), then immediately
	// set his feet in the right direction, otherwise they'll spin around from 0 to the 
	// right direction every time someone switches spectator targets.
	if ( !m_bCurrentFeetYawInitialized )
	{
		m_bCurrentFeetYawInitialized = true;
		m_flGoalFeetYaw = m_flCurrentFeetYaw = m_flEyeYaw;
		m_flLastTurnTime = 0.0f;
	}

	// Special-case mounted guns
	CBaseMountedWeapon *pMountedWeaponEntity = m_pPlayer->GetMountedWeapon();
	if ( pMountedWeaponEntity )
	{
		m_flGoalFeetYaw = pMountedWeaponEntity->GetAbsAngles()[YAW];
	}
	else
	{
		// When at speed try to move north/south
		if ( bIsMoving )
		{
			if ( vel.Length2D()  > ( GetCurrentMaxGroundSpeed() * 0.9f ) )
			{
				Vector forward = vel;
				forward.z = 0.0f;

				QAngle facing;
				VectorAngles( forward, facing );

				// Allow a little slop in the "backwards" cone (100-260 rather than 90-270) so we don't
				// jitter when strafing exactly sideways, which is pretty common when moving with the keyboard.
				float fHeadMoveDelta = AngleNormalize( facing[YAW] - m_flEyeYaw );
				if ( ( fHeadMoveDelta > 100.0f ) || ( fHeadMoveDelta < -100.0f ) )
				{
					facing[YAW] = facing[YAW] + 180.0f;
					if ( facing[YAW] >= 360.0f )
						facing[YAW] -= 360.0f;
				}

				m_flGoalFeetYaw = facing[YAW];
			}
		}	

		// Our feet and eyes should align if it's been a while, or we're explicitly forcing it
		if ( ShouldForceFeetToEyes() || ( ( gpGlobals->curtime - m_flLastTurnTime) > mp_facefronttime.GetFloat() && !m_pPlayer->IsIncapacitated() ) )
		{
			m_flGoalFeetYaw = m_flEyeYaw;
		}
	}

	// If we want to rotate our view further than our eyes can turn relative to our body, rotate the body some
	float fEyeFootDelta = AngleNormalize( m_flGoalFeetYaw - m_flEyeYaw );
	float fMaxDelta = GetLookRange();
	if ( fabs( fEyeFootDelta ) > fMaxDelta )
	{
		m_flGoalFeetYaw = m_flEyeYaw + ( fEyeFootDelta > 0 ? fMaxDelta : -fMaxDelta );
	}

	if ( m_pPlayer->GetPlayerPositionEntity() )
	{
		m_flCurrentFeetYaw = m_flGoalFeetYaw = m_flEyeYaw;
	}

	// Adjust towards our goal
	if ( m_flCurrentFeetYaw != m_flGoalFeetYaw )
	{
		float fRate = mp_feetyawrate.GetFloat() * GetTurnRate();
		float fMaxRate = mp_feetmaxyawrate.GetFloat() * GetTurnRate();
		ConvergeAngles( m_flGoalFeetYaw, m_flEyeYaw, fRate, fMaxRate, gpGlobals->frametime, m_flCurrentFeetYaw );
	}
}

///////////////////////////////////////////////////////////////////////////////

void CTerrorPlayerAnimState::ConvergeAngles( float fGoal, float fBias, float fRate, float fMaxRate, float dt, float& fCurrent )
{
	float fAngleDiff = AngleNormalize( fGoal - fCurrent );
	float fAngleDiffAbs = fabs( fAngleDiff );

	float fBiasDiff = AngleNormalize( fBias - fCurrent );

	// If we're turning more than 90 degrees, use the bias to determine which way to go
	if ( fAngleDiffAbs > 90.0f )
	{
		fAngleDiff = fBiasDiff;
	}

	float fScale = 1.0f;
	if ( fAngleDiffAbs < FADE_TURN_DEGREES )
	{
		fScale = fAngleDiffAbs / FADE_TURN_DEGREES;
		fScale = clamp( fScale, 0.01f, 1.0f );		// Always do at least a bit of the turn ( 1% )
	}

	float fDesiredMove = MIN( fMaxRate, fRate * fScale );
	fDesiredMove *= dt;

	if ( fAngleDiffAbs < fDesiredMove )  
	{
		// within this frame's move, just set to the goal
		fCurrent = AngleNormalize( fGoal );
		return;
	}

	fCurrent = AngleNormalize( fCurrent + ( fAngleDiff > 0 ? fDesiredMove : -fDesiredMove ) );
}

///////////////////////////////////////////////////////////////////////////////

float CTerrorPlayerAnimState::GetLookRange()
{
	if ( m_pPlayer->IsOnASurvivorTeam() )
	{
		if ( m_pPlayer->IsIncapacitated() )
			return 360.0f;  

		return 90.0f;
	}
	else
	{
		return 45.0f;
	}
}

///////////////////////////////////////////////////////////////////////////////

void CTerrorPlayerAnimState::ComputePoseParam_AimPitch( CStudioHdr *pStudioHdr )
{
	VPROF( "CTerrorPlayerAnimState::ComputePoseParam_AimPitch" );

	// Get our pose param ranges so we know the scale we're working with
	float flCurHeadPitch = GetBasePlayer()->GetPoseParameter( m_PoseParameterData.m_iHeadAimPitch );
	float flCurBodyPitch = GetBasePlayer()->GetPoseParameter( m_PoseParameterData.m_iBodyAimPitch );

#ifdef CLIENT_DLL
	// The client stores the pose parameters as a normalized 0-1, but the server stores them
	// as their full range.  So on the client, get the extents and scale the normalized value
	// back up.

	float minHeadPitch, maxHeadPitch;
	GetBasePlayer()->GetPoseParameterRange( m_PoseParameterData.m_iHeadAimPitch, minHeadPitch, maxHeadPitch	);
	flCurHeadPitch = minHeadPitch + ( ( maxHeadPitch - minHeadPitch ) * flCurHeadPitch );

	float minBodyPitch, maxBodyPitch;
	GetBasePlayer()->GetPoseParameterRange( m_PoseParameterData.m_iBodyAimPitch, minBodyPitch, maxBodyPitch );
	flCurBodyPitch = minBodyPitch + ( ( maxBodyPitch - minBodyPitch ) * flCurBodyPitch );
#endif

	// Targeting to match the eye pitch
	float flTargetPitch = m_flEyePitch;

	// Update the body first
	float flBodyDelta = flTargetPitch - flCurBodyPitch;
	float flBodyAmtToMove = flBodyDelta * m_flBodyPitchSpeed * m_flAimSpeedMultiplier * gpGlobals->frametime;
	if ( fabs( flBodyAmtToMove ) > fabs( flBodyDelta ) ) // don't overshoot
	{
		flBodyAmtToMove = flTargetPitch - flCurBodyPitch;
	}
	flCurBodyPitch += flBodyAmtToMove;

	// Head is relative to body, so subtract out the body's contribution
	flTargetPitch -= flCurBodyPitch;

	// Update the head
	float flHeadDelta = flTargetPitch - flCurHeadPitch;
	float flHeadAmtToMove = flHeadDelta * m_flHeadPitchSpeed * m_flAimSpeedMultiplier * gpGlobals->frametime;
	if ( fabs( flHeadAmtToMove ) > fabs( flHeadDelta ) ) // don't overshoot
	{
		flHeadAmtToMove = flTargetPitch - flCurHeadPitch;
	}
	flCurHeadPitch += flHeadAmtToMove;

	GetBasePlayer()->SetPoseParameter( pStudioHdr, m_PoseParameterData.m_iHeadAimPitch, flCurHeadPitch );
	GetBasePlayer()->SetPoseParameter( pStudioHdr, m_PoseParameterData.m_iBodyAimPitch, flCurBodyPitch );
}

///////////////////////////////////////////////////////////////////////////////

void CTerrorPlayerAnimState::ComputePoseParam_AimYaw( CStudioHdr *pStudioHdr )
{
	VPROF( "CTerrorPlayerAnimState::ComputePoseParam_AimYaw" );

	// Do all the special-cases where we're explicitly setting the eye yaw
	if ( TerrorGameRules()->IsInIntro() )
	{
		m_flEyeYaw = m_pPlayer->GetAbsAngles()[YAW];
	}
	else if ( IsHangingFromLedge() || IsTankClimbing() )
	{
		Vector forward = vec3_origin - m_pPlayer->GetHangNormal();
		QAngle facing;
		VectorAngles( forward, facing );

		m_flEyeYaw = facing[ YAW ];
	}
	else if ( IsOnLadder()  )
	{
		Vector forward = vec3_origin - m_pPlayer->GetLadderNormal();
		QAngle facing;
		VectorAngles( forward, facing );

		m_flEyeYaw = facing[ YAW ];
	}
	else if ( m_pPlayer->HasTongueVictim() )
	{
		Vector forward = m_pPlayer->GetTongueVictim()->GetAbsOrigin() - m_pPlayer->GetAbsOrigin();
		QAngle facing;
		VectorAngles( forward, facing );

		m_flEyeYaw = facing[ YAW ];
	}
	else if ( m_pPlayer->IsTongueVictim() )
	{
		Vector forward = m_pPlayer->GetAbsOrigin() - m_pPlayer->GetTongueOwner()->GetAbsOrigin();
		QAngle facing;
		VectorAngles( forward, facing );

		m_flEyeYaw = facing[ YAW ];
	}
	else if ( IsRiding() && m_pPlayer->GetJockeyVictim() )
	{
		m_flEyeYaw = AngleNormalize( m_pPlayer->GetJockeyVictim()->GetPlayerAnimState()->GetEyeYaw() );
	}
	else if ( IsPouncedOn() && m_pPlayer->GetPounceAttacker() )
	{
		m_flEyeYaw = AngleNormalize( m_pPlayer->GetPounceAttacker()->GetPlayerAnimState()->GetEyeYaw() + 180.0f );
	}
	else if ( ( IsPummeled() || IsPounded() ) && m_pPlayer->GetPummelAttacker() )
	{
		m_flEyeYaw = AngleNormalize( m_pPlayer->GetPummelAttacker()->GetPlayerAnimState()->GetEyeYaw() + 180.0f );
	}
	else if ( m_pPlayer->GetCarryAttacker() )
	{
		m_flEyeYaw = AngleNormalize( m_pPlayer->GetCarryAttacker()->GetPlayerAnimState()->GetEyeYaw() + 180.0f );
	}
	else if ( m_pPlayer->IsPerformingActionOnSomeoneElse() )
	{
		CBaseEntity *pTarget = m_pPlayer->GetEntityIAmPerformingActionOn();
		if ( pTarget )
		{
			Vector forward = pTarget->GetAbsOrigin() - m_pPlayer->GetAbsOrigin();
			QAngle facing;
			VectorAngles( forward, facing );

			m_flEyeYaw = facing[ YAW ];
		}
	}
	else if ( m_pPlayer->IsRevivingSomeone() )
	{
		Vector forward = m_pPlayer->GetReviveTarget()->GetAbsOrigin() - m_pPlayer->GetAbsOrigin();
		QAngle facing;
		VectorAngles( forward, facing );

		m_flEyeYaw = facing[ YAW ];
	}
	else if ( m_pPlayer->IsBeingRevived() )
	{
		Vector forward = m_pPlayer->GetRevivingPlayer()->GetAbsOrigin() - m_pPlayer->GetAbsOrigin();
		QAngle facing;
		VectorAngles( forward, facing );

		m_flEyeYaw = facing[ YAW ];
	}

	float flCurHeadYaw = GetBasePlayer()->GetPoseParameter( m_PoseParameterData.m_iHeadAimYaw );
	float flCurBodyYaw = GetBasePlayer()->GetPoseParameter( m_PoseParameterData.m_iBodyAimYaw );

#ifdef CLIENT_DLL
	// The client stores the pose parameters as a normalized 0-1, but the server stores them
	// as their full range.  So on the client, get the extents and scale the normalized value
	// back up.

	float minHeadYaw, maxHeadYaw;
	GetBasePlayer()->GetPoseParameterRange( m_PoseParameterData.m_iHeadAimYaw, minHeadYaw, maxHeadYaw	);
	flCurHeadYaw = minHeadYaw + ( ( maxHeadYaw - minHeadYaw ) * flCurHeadYaw );

	float minBodyYaw, maxBodyYaw;
	GetBasePlayer()->GetPoseParameterRange( m_PoseParameterData.m_iBodyAimYaw, minBodyYaw, maxBodyYaw );
	flCurBodyYaw = minBodyYaw + ( ( maxBodyYaw - minBodyYaw ) * flCurBodyYaw );
#endif

	// Head/body yaws are relative, so our target is the delta between our current facing
	// and our current eye direction.
	float flTargetYaw = AngleNormalize( m_flEyeYaw - m_flCurrentFeetYaw );

	if ( !m_pPlayer->IsUsingMountedWeapon() )
	{
		if ( flTargetYaw > 90.0f )
		{
			flTargetYaw = 180.0f - flTargetYaw;
		}
		else if ( flTargetYaw < -90.0f )
		{
			flTargetYaw = -180.0f - flTargetYaw; 
		}
	}

	// When moving, the body yaw poseparam updates more quickly
	float fMoveSpeedMultiplier = ( GetOuterXYSpeed() > MOVING_MINIMUM_SPEED ) ? 5.0f : 3.0f;

	// Update the body first
	float flBodyDelta = flTargetYaw - flCurBodyYaw;
	float flBodyAmtToMove = flBodyDelta * m_flBodyYawSpeed * m_flAimSpeedMultiplier * fMoveSpeedMultiplier * gpGlobals->frametime;
	if ( fabs( flBodyAmtToMove ) > fabs( flTargetYaw - flCurBodyYaw ) ) // don't overshoot
	{
		flBodyAmtToMove = flTargetYaw - flCurBodyYaw;
	}
	flCurBodyYaw += flBodyAmtToMove;

	// Head is relative to body, so subtract out the body's contribution
	flTargetYaw -= flCurBodyYaw;

	// Update the head
	float flHeadDelta = flTargetYaw - flCurHeadYaw;
	float flHeadAmtToMove = flHeadDelta * m_flHeadYawSpeed * m_flAimSpeedMultiplier * gpGlobals->frametime;
	if ( fabs( flHeadAmtToMove ) > fabs( flTargetYaw - flCurHeadYaw ) ) // don't overshoot
	{
		flHeadAmtToMove = flTargetYaw - flCurHeadYaw;
	}
	flCurHeadYaw += flHeadAmtToMove;

	GetBasePlayer()->SetPoseParameter( pStudioHdr, m_PoseParameterData.m_iHeadAimYaw, flCurHeadYaw );
	GetBasePlayer()->SetPoseParameter( pStudioHdr, m_PoseParameterData.m_iBodyAimYaw, flCurBodyYaw );
}

///////////////////////////////////////////////////////////////////////////////


//ConVar z_jockey_force_x( "z_jockey_force_x", "-1.0" );
//ConVar z_jockey_force_y( "z_jockey_force_y", "0.0" );

void CTerrorPlayerAnimState::ComputePoseParam_MoveYaw( CStudioHdr *pStudioHdr )
{
	VPROF( "CTerrorPlayerAnimState::ComputePoseParam_MoveYaw" );

	if ( !m_pPlayer )
		return;

	Vector vVelocity;
	GetOuterAbsVelocity( vVelocity );
	vVelocity.z = 0.0f;

	float fSpeed = vVelocity.Length2D();

	// Update our feet before seeing any pose params
	UpdateFootYaw();

	m_angRender[YAW] = m_flCurrentFeetYaw;
	m_angRender[PITCH] = m_angRender[ROLL] = 0.0f;

	// Special-case jockey riding leaning
	if ( IsRiding() )
	{
		Vector desiredMove = m_pPlayer->m_jockeyDesiredMove.Get();
		QAngle angles;
		VectorAngles( desiredMove, angles );

		//Msg(" desiredMove: %2.2f %2.2f %2.2f, feetyaw: %2.2f, desiredmoveyaw: %2.2f\n", desiredMove.x, desiredMove.y, desiredMove.z, m_flCurrentFeetYaw, angles[YAW] );

		float fLeanYaw = AngleNormalize( m_flCurrentFeetYaw - angles[YAW] );
		
		Vector2D desiredMovePose( 0, 0 );
		if ( m_pPlayer->m_jockeyRotatedDesire )
		{
			desiredMovePose.x = cos( DEG2RAD( fLeanYaw ) );
			desiredMovePose.y = sin( DEG2RAD( fLeanYaw ) );
			desiredMovePose *= desiredMove.Length();
		}
		else
		{
			desiredMovePose.x = desiredMove.x;
			desiredMovePose.y = desiredMove.y;
		}

		Vector2D vDelta = desiredMovePose - m_vJockeyCurrentPoseParams;

		float fInterpAmount = MIN( 1.0f, gpGlobals->frametime * 10.0f);

		m_vJockeyCurrentPoseParams += vDelta * fInterpAmount;


		m_pPlayer->SetPoseParameter( pStudioHdr, m_PoseParameterData.m_iMoveX, m_vJockeyCurrentPoseParams.x );
		m_pPlayer->SetPoseParameter( pStudioHdr, m_PoseParameterData.m_iMoveY, m_vJockeyCurrentPoseParams.y );

		CTerrorPlayer *pVictim = m_pPlayer->GetJockeyVictim();
		if ( pVictim )
		{
			CStudioHdr *pVictimHdr = pVictim->GetModelPtr();
			pVictim->SetPoseParameter( pVictimHdr, pVictim->GetPlayerAnimState()->GetPoseParameterData()->m_iJockeyX, m_vJockeyCurrentPoseParams.x );
			pVictim->SetPoseParameter( pVictimHdr, pVictim->GetPlayerAnimState()->GetPoseParameterData()->m_iJockeyY, m_vJockeyCurrentPoseParams.y );
		}

		return;
	}

	QAngle angMovement;
	VectorAngles( vVelocity, angMovement );
	float fMovementYaw = AngleNormalize( m_flCurrentFeetYaw - angMovement[YAW] );

	// Setup the 9-way blend parameters based on our speed and direction.
	Vector2D desiredMovePose( 0, 0 );

	if ( ( fSpeed > MOVING_MINIMUM_SPEED ) && ( GetCurrentMaxGroundSpeed() > 0.0f ) )
	{
		float flPlaybackRate = fSpeed / GetCurrentMaxGroundSpeed();
		flPlaybackRate = clamp( flPlaybackRate, 0.01f, 1.0f );
		desiredMovePose.x = cos( DEG2RAD( fMovementYaw ) ) * flPlaybackRate;
		desiredMovePose.y = sin( DEG2RAD( fMovementYaw ) ) * flPlaybackRate;
	}

	m_pPlayer->SetPoseParameter( pStudioHdr, m_PoseParameterData.m_iMoveX, desiredMovePose.x );
	m_pPlayer->SetPoseParameter( pStudioHdr, m_PoseParameterData.m_iMoveY, desiredMovePose.y );
}

///////////////////////////////////////////////////////////////////////////////

Activity CTerrorPlayerAnimState::TranslateActivity( Activity actDesired )
{
	if( m_pPlayer == NULL )
	{
		return BaseClass::TranslateActivity( actDesired );
	}

	CWeaponCSBase *currentWeapon = m_pPlayer->GetActiveCSWeapon();
	if( currentWeapon == NULL )
	{
		// Players can have no weapon for the first Update after being transitioned.  We need to pick something
		// useful here, because they'll be in that pose for a second or two.
		if ( m_pPlayer->IsOnASurvivorTeam() )
		{
			if ( actDesired == ACT_IDLE )
			{
				return ACT_IDLE_CALM_PISTOL;
			}
		}
		return BaseClass::TranslateActivity( actDesired );
	}

	// First, we translate some activities based on our health state.
	// IsGoingToDie means no red health.
	// IsOnFumes means no red or blue health, and therefore includes IsGoingToDie.
	Activity translatedActivity = actDesired;
	float combinedHealth = m_pPlayer->GetHealth() + m_pPlayer->GetHealthBuffer();
	if ( m_pPlayer->IsOnASurvivorTeam() )
	{
		if( m_pPlayer->IsOnFumes() )
		{
			if( actDesired == ACT_IDLE )
				translatedActivity = ACT_IDLE_INJURED;
			else if( actDesired == ACT_WALK || actDesired == ACT_RUN )
				translatedActivity = ACT_WALK_INJURED;
		}
		else if( combinedHealth < SurvivorLimpHealth.GetFloat() )
		{
			if( actDesired == ACT_IDLE )
				translatedActivity = ACT_IDLE_INJURED;
			else if( actDesired == ACT_WALK )
				translatedActivity = ACT_WALK_INJURED;
			else if( actDesired == ACT_RUN )
				translatedActivity = ACT_RUN_INJURED;
		}
		else if ( m_pPlayer->IsCalm() )
		{
			if( actDesired == ACT_IDLE )
				translatedActivity = ACT_IDLE_CALM;
			else if( actDesired == ACT_WALK )
				translatedActivity = ACT_WALK_CALM;
			else if( actDesired == ACT_RUN )
				translatedActivity = ACT_RUN_CALM;
		}
	}
	

	if( actDesired == ACT_RUN && m_pPlayer->IsA( ZOMBIE_CHARGER ) )
	{
		if( m_pPlayer->GetCustomAbility() && m_pPlayer->GetCustomAbility()->IsActive() )
		{
			return ACT_TERROR_CHARGER_CHARGE;
		}
	}

	// We translate some activities in to weapon-specific activities, so ask the weapon for its version if this is one of those.
	switch( translatedActivity )
	{
		case ACT_IDLE:
		case ACT_CROUCHIDLE:
		case ACT_IDLE_INJURED:
		case ACT_RUN:
		case ACT_WALK:
		case ACT_RUN_CROUCH:
		case ACT_WALK_INJURED:
		case ACT_RUN_INJURED:
		case ACT_IDLE_CALM:
		case ACT_WALK_CALM:
		case ACT_RUN_CALM:
		case ACT_JUMP:
		case ACT_FALL:
			return currentWeapon->WeaponTranslateMainActivity( translatedActivity );
	}

	// Otherwise, just pass the original on (not our half-fiddled one)
	return BaseClass::TranslateActivity( actDesired );
}

///////////////////////////////////////////////////////////////////////////////

Activity CTerrorPlayerAnimState::UnTranslateActivity( Activity actTranslated ) const
{
	switch( actTranslated )
	{
		case ACT_IDLE:
		case ACT_IDLE_CALM_PISTOL:
		case ACT_IDLE_CALM_SMG:
		case ACT_IDLE_CALM_RIFLE:
		case ACT_IDLE_CALM_SHOTGUN:
		case ACT_IDLE_CALM_PUMPSHOTGUN:
		case ACT_IDLE_CALM_SNIPER:

		case ACT_IDLE_PISTOL:
		case ACT_IDLE_SMG:
		case ACT_IDLE_ELITES:
		case ACT_IDLE_RIFLE:
		case ACT_IDLE_PUMPSHOTGUN:
		case ACT_IDLE_SHOTGUN:
		case ACT_IDLE_SNIPER:
		case ACT_IDLE_SNIPER_ZOOMED:
		case ACT_IDLE_GREN:
		case ACT_IDLE_GREN_PULL_BACK:
		case ACT_IDLE_INJURED_GREN_PULL_BACK:
		case ACT_IDLE_FIRSTAIDKIT:
		case ACT_IDLE_MINIGUN:
		case ACT_PRIMARYATTACK_MINIGUN:

		case ACT_IDLE_AXE:
		case ACT_IDLE_GNOME:
		case ACT_IDLE_BAT:
		case ACT_IDLE_FRYINGPAN:
		case ACT_IDLE_GUITAR:
		case ACT_IDLE_CHAINSAW:

		case ACT_TERROR_HANGING_FROM_TONGUE:
		case ACT_TERROR_CHOKING_TONGUE_GROUND:
		case ACT_TERROR_DRAGGING_FROM_TONGUE:

		case ACT_IDLE_INJURED_PISTOL:
		case ACT_IDLE_INJURED_SMG:
		case ACT_IDLE_INJURED_ELITES:
		case ACT_IDLE_INJURED_RIFLE:
		case ACT_IDLE_INJURED_PUMPSHOTGUN:
		case ACT_IDLE_INJURED_SNIPER:
		case ACT_IDLE_INJURED_SNIPER_ZOOMED:
		case ACT_IDLE_INJURED_GREN:
		case ACT_IDLE_INJURED_FIRSTAIDKIT:

		case ACT_TERROR_LEDGE_CLIMB:
		case ACT_TERROR_LEDGE_CLIMB_TO_CROUCH:
		case ACT_TERROR_FALL_GRAB_LEDGE:
		case ACT_TERROR_LEDGE_HANG_FIRM:
		case ACT_TERROR_LEDGE_HANG_WEAK:
		case ACT_TERROR_LEDGE_HANG_DANGLE:
		case ACT_TERROR_FALL:

		case ACT_TERROR_HEAL_SELF:
		case ACT_TERROR_HEAL_FRIEND:
		case ACT_TERROR_HEAL_INCAPACITATED:
		case ACT_TERROR_HEAL_INCAPACITATED_ABOVE:

		case ACT_TERROR_JOCKEY_RIDE:

			return ACT_IDLE;

		case ACT_WALK:
		case ACT_WALK_CALM_PISTOL:
		case ACT_WALK_CALM_SMG:
		case ACT_WALK_CALM_RIFLE:
		case ACT_WALK_CALM_PUMPSHOTGUN:
		case ACT_WALK_CALM_SNIPER:

		case ACT_WALK_PISTOL:
		case ACT_WALK_SMG:
		case ACT_WALK_ELITES:
		case ACT_WALK_RIFLE:
		case ACT_WALK_PUMPSHOTGUN:
		case ACT_WALK_SHOTGUN:
		case ACT_WALK_SNIPER:
		case ACT_WALK_GREN:
		case ACT_WALK_GREN_PULL_BACK:
		case ACT_WALK_INJURED_GREN_PULL_BACK:
		case ACT_WALK_FIRSTAIDKIT:

		case ACT_WALK_AXE:
		case ACT_WALK_GNOME:
		case ACT_WALK_BAT:
		case ACT_WALK_FRYINGPAN:
		case ACT_WALK_GUITAR:
		case ACT_WALK_CHAINSAW:

		case ACT_WALK_INJURED_PISTOL:
		case ACT_WALK_INJURED_SMG:
		case ACT_WALK_INJURED_ELITES:
		case ACT_WALK_INJURED_RIFLE:
		case ACT_WALK_INJURED_PUMPSHOTGUN:
		case ACT_WALK_INJURED_SNIPER:
		case ACT_WALK_INJURED_GREN:
		case ACT_WALK_INJURED_FIRSTAIDKIT:

			return ACT_WALK;

		case ACT_RUN:
		case ACT_RUN_CALM_PISTOL:
		case ACT_RUN_CALM_SMG:
		case ACT_RUN_CALM_RIFLE:
		case ACT_RUN_CALM_PUMPSHOTGUN:
		case ACT_RUN_CALM_SNIPER:

		case ACT_RUN_PISTOL:
		case ACT_RUN_SMG:
		case ACT_RUN_ELITES:
		case ACT_RUN_RIFLE:
		case ACT_RUN_PUMPSHOTGUN:
		case ACT_RUN_SHOTGUN:
		case ACT_RUN_SNIPER:
		case ACT_RUN_GREN:
		case ACT_RUN_GREN_PULL_BACK:
		case ACT_RUN_FIRSTAIDKIT:
		
		case ACT_RUN_AXE:
		case ACT_RUN_GNOME:
		case ACT_RUN_BAT:
		case ACT_RUN_FRYINGPAN:
		case ACT_RUN_GUITAR:
		case ACT_RUN_CHAINSAW:

		case ACT_RUN_INJURED_PISTOL:
		case ACT_RUN_INJURED_SMG:
		case ACT_RUN_INJURED_ELITES:
		case ACT_RUN_INJURED_RIFLE:
		case ACT_RUN_INJURED_PUMPSHOTGUN:
		case ACT_RUN_INJURED_SNIPER:
		case ACT_RUN_INJURED_GREN:
		case ACT_RUN_INJURED_GREN_PULL_BACK:
		case ACT_RUN_INJURED_FIRSTAIDKIT:

		case ACT_TERROR_PULLED_RUN_RIFLE:

		case ACT_TERROR_JOCKEY_RIDDEN:

			return ACT_RUN;

		case ACT_JUMP_SHOTGUN:
		case ACT_JUMP_RIFLE:
		case ACT_JUMP_SMG:
		case ACT_JUMP_PISTOL:
		case ACT_JUMP_DUAL_PISTOL:
		case ACT_JUMP_ITEM:

			return ACT_JUMP;

		case ACT_CROUCHIDLE:
		case ACT_CROUCHIDLE_PISTOL:
		case ACT_CROUCHIDLE_SMG:
		case ACT_CROUCHIDLE_ELITES:
		case ACT_CROUCHIDLE_RIFLE:
		case ACT_CROUCHIDLE_PUMPSHOTGUN:
		case ACT_CROUCHIDLE_SHOTGUN:
		case ACT_CROUCHIDLE_SNIPER:
		case ACT_CROUCHIDLE_SNIPER_ZOOMED:
		case ACT_CROUCHIDLE_GREN:
		case ACT_CROUCHIDLE_GREN_PULL_BACK:
		case ACT_CROUCHIDLE_FIRSTAIDKIT:

		case ACT_TERROR_CROUCH_HEAL_SELF:
		case ACT_TERROR_CROUCH_HEAL_FRIEND:
		case ACT_TERROR_CROUCH_HEAL_INCAPACITATED:
		case ACT_TERROR_CROUCH_HEAL_INCAPACITATED_ABOVE:

			return ACT_CROUCHIDLE;

		case ACT_RUN_CROUCH:
		case ACT_RUN_CROUCH_PISTOL:
		case ACT_RUN_CROUCH_SMG:
		case ACT_RUN_CROUCH_ELITES:
		case ACT_RUN_CROUCH_RIFLE:
		case ACT_RUN_CROUCH_PUMPSHOTGUN:
		case ACT_RUN_CROUCH_SHOTGUN:
		case ACT_RUN_CROUCH_SNIPER:
		case ACT_RUN_CROUCH_GREN:
		case ACT_RUN_CROUCH_GREN_PULL_BACK:
		case ACT_RUN_CROUCH_FIRSTAIDKIT:

			return ACT_RUN_CROUCH;

		case ACT_IDLE_INCAP:
		case ACT_IDLE_INCAP_PISTOL:
		case ACT_IDLE_INCAP_ELITES:
		case ACT_TERROR_INCAP_TO_CROUCH:
		case ACT_TERROR_INCAP_TO_STAND:

			return ACT_IDLE_INCAP;

		case ACT_FALL:
		case ACT_JUMP:
		case ACT_INVALID:
		case ACT_DIESIMPLE:
		case ACT_TERROR_DIE_WHILE_RUNNING:
		case ACT_TERROR_DIE_FROM_STAND:
		case ACT_CLIMB_UP:
		case ACT_CLIMB_DOWN:

		case ACT_TERROR_SMOKER_REELING_IN_TONGUE_IDLE:
		case ACT_TERROR_SMOKER_REELING_IN_TONGUE:
		case ACT_TERROR_SMOKER_CRITICAL_ATTACK_IDLE:
		case ACT_TERROR_SMOKER_CRITICAL_ATTACK:
		case ACT_TERROR_SMOKER_SENDING_OUT_TONGUE_IDLE:
		case ACT_TERROR_SMOKER_SENDING_OUT_TONGUE:
		case ACT_TERROR_SMOKER_PREPARE_TONGUE_LAUNCH:

		case ACT_IDLE_POUNCED:
		case ACT_TERROR_POUNCED_TO_STAND:

		case ACT_TERROR_SHOVED_FORWARD:
		case ACT_TERROR_SHOVED_BACKWARD:
		case ACT_TERROR_SHOVED_LEFTWARD:
		case ACT_TERROR_SHOVED_RIGHTWARD:

		case ACT_TERROR_HIT_BY_TANKPUNCH:
		case ACT_TERROR_IDLE_FALL_FROM_TANKPUNCH:
		case ACT_TERROR_TANKPUNCH_LAND:
		case ACT_TERROR_TANKROCK_TO_STAND:

		case ACT_TERROR_HIT_BY_CHARGER:
		case ACT_TERROR_IDLE_FALL_FROM_CHARGERHIT:
		case ACT_TERROR_CHARGERHIT_LAND_SLOW:

		case ACT_TERROR_HUNTER_LUNGE:
		case ACT_TERROR_HUNTER_POUNCE:
		case ACT_TERROR_HUNTER_POUNCE_MELEE:
		case ACT_TERROR_HUNTER_POUNCE_KNOCKOFF_FORWARD:
		case ACT_TERROR_HUNTER_POUNCE_KNOCKOFF_BACKWARD:
		case ACT_TERROR_HUNTER_POUNCE_KNOCKOFF_L:
		case ACT_TERROR_HUNTER_POUNCE_KNOCKOFF_R:

		case ACT_TERROR_RAGE_AT_ENEMY:
		case ACT_TERROR_RAGE_AT_KNOCKDOWN:

		case ACT_HULK_THROW:
		case ACT_TANK_OVERHEAD_THROW:
		case ACT_TERROR_CLIMB_36_FROM_STAND:
		case ACT_TERROR_CLIMB_38_FROM_STAND:
		case ACT_TERROR_CLIMB_50_FROM_STAND:
		case ACT_TERROR_CLIMB_70_FROM_STAND:
		case ACT_TERROR_CLIMB_115_FROM_STAND:
		case ACT_TERROR_CLIMB_130_FROM_STAND:
		case ACT_TERROR_CLIMB_150_FROM_STAND:
		case ACT_TERROR_CLIMB_166_FROM_STAND:

			return actTranslated;

		default:

			//AssertMsg3(false, "UnTranslateActivity got unknown activity %d! (seq: %s (%d))\n", actTranslated, GetSequenceName( GetBasePlayer()->GetModelPtr(), GetBasePlayer()->GetSequence() ), GetBasePlayer()->GetSequence() );
 			return ACT_IDLE;
	}
}

///////////////////////////////////////////////////////////////////////////////

void CTerrorPlayerAnimState::UpdateFidgeting()
{
#if GAME_DLL
	if ( !m_bFidgeting && m_fidgetTimer.IsElapsed() )
	{
		m_fidgetTimer.Start( RandomInt( fidget_min_interval.GetInt(), fidget_max_interval.GetInt() ) );

		// Don't fidget if the weapon disallows it
		CTerrorWeapon *pCurrentWeapon = m_pPlayer->GetActiveTerrorWeapon();

		if ( pCurrentWeapon && !pCurrentWeapon->CanFidget() )
			return;

		// Don't fidget if we're locked in a survivor position
		if ( m_pPlayer->GetFlags() & FL_FROZEN )
			return;

		// Don't fidget if we've fired our weapon recently
		if ( m_pPlayer->GetTimeSinceLastFiredWeapon() < FIDGET_POST_COMBAT_DELAY )
			return;

		// Don't fidget if we're otherwise engaged
		if ( IsPouncedOn() || IsPummeled() || IsPounded() || IsTongueAttacked() || IsJockeyRidden() )
			return;

		// Only fidget if we're idling or walking
		Activity currentActivity = UnTranslateActivity( GetMainActivity() );
		if ( currentActivity == ACT_IDLE || currentActivity == ACT_WALK )
		{
			m_pPlayer->DoAnimationEvent( PLAYERANIMEVENT_FIDGET, 0 );	
		}
	}
#endif
}

///////////////////////////////////////////////////////////////////////////////

float CTerrorPlayerAnimState::CalculateLadderDismount()
{
	trace_t trace;

	Vector vForward = vec3_origin - m_pPlayer->GetLastLadderNormal();
	Vector vStart = m_pPlayer->GetAbsOrigin();
	Vector vEnd = vStart + vForward * 64.0f;

#ifdef CLIENT_DLL
	// precision issues - trace a subset of the player in case the origin get transmitted enough to nudge him into a wall...
	Vector vInset( 1, 1, 0 );
	Vector vMins = m_pPlayer->GetPlayerMins() + vInset;
	Vector vMaxs = m_pPlayer->GetPlayerMaxs() - vInset;
#else
	Vector vMins = m_pPlayer->GetPlayerMins();
	Vector vMaxs = m_pPlayer->GetPlayerMaxs();
#endif

	float fBottom = vStart.z;
	float fTop = vStart.z + vMaxs.z - 1.0f;

	// Trace in 1 unit increments
	vMaxs.z = 1.0f;

	float fTestZ = fTop;
	bool bOnLadder = false;
	while ( !bOnLadder && ( fTestZ >= fBottom ) )  // iteratively trace from top to bottom
	{
		fTestZ -= 1.0f;

		// Do the trace at the current Z
		vStart.z = vEnd.z = fTestZ;
		CTraceFilterNoNPCsOrPlayer filter( NULL, COLLISION_GROUP_NONE );
		UTIL_TraceHull( vStart, vEnd, vMins, vMaxs, ( m_pPlayer->PlayerSolidMask() & ~( CONTENTS_PLAYERCLIP | CONTENTS_MONSTERCLIP ) ), &filter, &trace );

		// If we've hit something, test both ways something can be a ladder.
		if ( trace.fraction < 1.0f )
		{
			if ( trace.contents & CONTENTS_LADDER )
			{
				bOnLadder = true;
			}
			else
			{
				IPhysicsSurfaceProps *pPhysProps = MoveHelper( )->GetSurfaceProps();
				if ( pPhysProps )
				{
					surfacedata_t *pSurfaceData = pPhysProps->GetSurfaceData( trace.surface.surfaceProps );
					bOnLadder = pSurfaceData && ( pSurfaceData->game.climbable != 0 );
				}
			}
		}
	}

	return bOnLadder ? ( ( fTop - fTestZ ) / ( fTop - fBottom ) ) : 0.0f;
}

///////////////////////////////////////////////////////////////////////////////

float CTerrorPlayerAnimState::GetCurrentMaxGroundSpeed()
{
	if ( GetMainActivity() != ACT_INVALID )
	{
		switch ( UnTranslateActivity( GetMainActivity() ) )
		{
			case ACT_IDLE:
			case ACT_WALK:
				return m_pPlayer->GetWalkTopSpeed();

			case ACT_JUMP:
			case ACT_RUN:
			case ACT_TERROR_PULLED_RUN_RIFLE:
				return m_pPlayer->GetRunTopSpeed();

			case ACT_RUN_CROUCH:
				return m_pPlayer->GetCrouchTopSpeed();
		}
	}

	return 0.0f;
}

///////////////////////////////////////////////////////////////////////////////

float CTerrorPlayerAnimState::GetTurnRate()
{
	if ( IsHangingFromLedge() || 
		IsOnLadder() ||
		IsTonguing() ||
		IsPouncing() ||
		IsPummeled() ||
		IsPounded() ||
		IsChainsawing() ||
		m_pPlayer->IsCarryVictim() ||
		m_pPlayer->IsMotionControlledZ( GetMainActivity() ) )
	{
		return 5.0f;
	}

	if ( m_pPlayer->IsA( ZOMBIE_TANK ) ) // Tanks turn faster because they translate faster.
	{
		return 2.0f;
	}

	if ( GetOuterXYSpeed() > MOVING_MINIMUM_SPEED )  // If you're moving you're allowed to rotate faster
	{
		return 2.0f;
	}

	return 1.0f;
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::ShouldLockEyeYaw() const
{
	return	( IsPouncing() && !m_pPlayer->IsAttemptingToPounce() ) ||
			IsStaggering() || 
			IsPummeling() || 
			IsPummeled() ||
			IsPounding() ||
			m_pPlayer->GetMainActivity() == ACT_TERROR_SLAMMED_WALL ||
			IsPounded() ||
			IsSlammedIntoGround();
}

bool CTerrorPlayerAnimState::ShouldForceFeetToEyes() const
{
	switch ( GetGestureSlotActivity( GESTURE_SLOT_ATTACK_AND_RELOAD ) )
	{
		case ACT_MELEE_SWEEP_RIFLE_IDLE:
		case ACT_MELEE_SWEEP_RIFLE_RUN:
		case ACT_MELEE_SHOVE_RIFLE_IDLE:
		case ACT_MELEE_SHOVE_RIFLE_RUN:
		case ACT_MELEE_STRAIGHT_RIFLE_IDLE:
		case ACT_MELEE_STRAIGHT_RIFLE_RUN:
		case ACT_MELEE_STOMP_RIFLE_IDLE:
		case ACT_MELEE_STOMP_RIFLE_WALK:
		case ACT_TANK_OVERHEAD_THROW:
		case ACT_TERROR_ATTACK:
		case ACT_TERROR_ATTACK_MOVING:
			return true;
	}

	switch ( GetMainActivity() )
	{
		case ACT_TERROR_SMOKER_SENDING_OUT_TONGUE:
		case ACT_TERROR_SMOKER_REELING_IN_TONGUE_IDLE:
		case ACT_TANK_OVERHEAD_THROW:
		case ACT_HULK_THROW:
		case ACT_TERROR_CLIMB_36_FROM_STAND:
		case ACT_TERROR_CLIMB_38_FROM_STAND:
		case ACT_TERROR_CLIMB_50_FROM_STAND:
		case ACT_TERROR_CLIMB_70_FROM_STAND:
		case ACT_TERROR_CLIMB_115_FROM_STAND:
		case ACT_TERROR_CLIMB_130_FROM_STAND:
		case ACT_TERROR_CLIMB_150_FROM_STAND:
		case ACT_TERROR_CLIMB_166_FROM_STAND:
		case ACT_TERROR_HUNTER_POUNCE:
		case ACT_TERROR_HUNTER_POUNCE_IDLE:
		case ACT_TERROR_HUNTER_LUNGE:
		case ACT_TERROR_HUNTER_LUNGE_IDLE:
			return true;
	}

	if ( m_pPlayer->GetPlayerPositionEntity() )
		return true;

	if ( m_pPlayer->IsIncapacitated() && !IsHangingFromLedge() )
		return false;

	bool bMeleeAttacking = IsGestureSlotActive( GESTURE_SLOT_ATTACK_AND_RELOAD ) && m_pPlayer->GetActiveTerrorWeapon() && m_pPlayer->GetActiveTerrorWeapon()->GetWeaponID() == WEAPON_MELEE;

	return	bMeleeAttacking ||
			IsHangingFromLedge() ||
			IsClimbingLedge() ||
			IsOnLadder() ||
			IsTongueAttacked() ||
			IsPouncedOn() ||
			IsPummeling() ||
			IsPummeled() ||
			IsPounding() ||
			IsPounded() ||
			IsStaggering() ||
			IsTonguing() ||
			IsPouncing() ||
			IsTankClimbing() ||
			m_pPlayer->IsCarryVictim()	||
			m_pPlayer->IsJockeyVictim() ||
			m_pPlayer->IsJockeyAttacker() ||
			m_pPlayer->IsPerformingActionOnSomeoneElse() ||
			m_pPlayer->IsActionBeingPerformedOnMe() ||
			m_pPlayer->IsRevivingSomeone() ||
			m_pPlayer->IsBeingRevived() ||
			TerrorGameRules()->IsInIntro();
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::ShouldAimQuickly()
{
	return IsGestureSlotActive( GESTURE_SLOT_ATTACK_AND_RELOAD );
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::ShouldHideWeapon() const
{
	if ( m_pPlayer->IsRevivingSomeone() )
	{
		return true;
	}

	if ( m_pPlayer->IsPounceVictim() || m_pPlayer->IsPummelVictim() || m_pPlayer->IsJockeyVictim() )
	{
		return true;
	}

	CWeaponCSBase *pWeapon = m_pPlayer->GetActiveCSWeapon();
	if ( pWeapon && pWeapon->ShouldHideWeapon() )
	{
		return true;
	}

	return ( m_hideWeaponTimer.HasStarted() && !m_hideWeaponTimer.IsElapsed() );
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::ShouldLoopClientActivity( Activity activity ) const
{
	switch ( activity )
	{
		case ACT_DIESIMPLE:
		case ACT_TERROR_POUNCED_TO_STAND:
		case ACT_TERROR_TANKPUNCH_LAND:
		case ACT_TERROR_CHARGERHIT_LAND_SLOW:
		case ACT_TERROR_CHARGER_PUMMELED:
		case ACT_TERROR_SHOVED_BACKWARD:
		case ACT_TERROR_SHOVED_FORWARD:
		case ACT_TERROR_SHOVED_LEFTWARD:
		case ACT_TERROR_SHOVED_RIGHTWARD:
		case ACT_TERROR_SHOVED_FORWARD_CHAINSAW:
		case ACT_TERROR_SHOVED_BACKWARD_CHAINSAW:
		case ACT_TERROR_SHOVED_LEFTWARD_CHAINSAW:
		case ACT_TERROR_SHOVED_RIGHTWARD_CHAINSAW:
		case ACT_TERROR_SHOVED_FORWARD_BAT:
		case ACT_TERROR_SHOVED_BACKWARD_BAT:
		case ACT_TERROR_SHOVED_LEFTWARD_BAT:
		case ACT_TERROR_SHOVED_RIGHTWARD_BAT:
		case ACT_TERROR_SHOVED_FORWARD_MELEE:
		case ACT_TERROR_SHOVED_BACKWARD_MELEE:
		case ACT_TERROR_SHOVED_LEFTWARD_MELEE:
		case ACT_TERROR_SHOVED_RIGHTWARD_MELEE:
			return false;
		default:
			return true;
	}
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsMainActivityComplete() const
{
	return ( m_pPlayer->GetCycle() > 0.99f );
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsOnGround() const
{
	return ( m_pPlayer->GetGroundEntity() != NULL );
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsOnLadder() const
{
	return ( m_pPlayer->GetMoveType() == MOVETYPE_LADDER );
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsDucking() const
{
#ifdef GAME_DLL
	return m_pPlayer->IsDucked();
#else
	Activity actUntrans = UnTranslateActivity( GetMainActivity() );
	return ( ( actUntrans == ACT_CROUCHIDLE) || ( actUntrans == ACT_RUN_CROUCH ) );
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsDead() const
{
#ifdef GAME_DLL
	return m_bDead;
#else
	return	( GetMainActivity() == ACT_DIESIMPLE ) || 
			( GetMainActivity() == ACT_TERROR_DIE_WHILE_RUNNING ) ||
			( GetMainActivity() == ACT_TERROR_DIE_FROM_STAND );
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsChainsawing() const
{
	switch ( GetGestureSlotActivity( GESTURE_SLOT_ATTACK_AND_RELOAD ) )
	{
		case ACT_IDLE_ATTACK_CHAINSAW:
		case ACT_SHOOT_CHAINSAW:
			return true;
		default:
			return false;
	}
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsHealing( void ) const
{
#ifdef GAME_DLL
	return m_bHealing;
#else
	Activity fireActivity = GetGestureSlotActivity( GESTURE_SLOT_ATTACK_AND_RELOAD );
	switch( fireActivity )
	{
		case ACT_TERROR_CROUCH_HEAL_SELF:
		case ACT_TERROR_HEAL_SELF:
		case ACT_TERROR_CROUCH_HEAL_FRIEND:
		case ACT_TERROR_HEAL_FRIEND:
		case ACT_TERROR_CROUCH_HEAL_INCAPACITATED:
		case ACT_TERROR_HEAL_INCAPACITATED:
		case ACT_TERROR_HEAL_INCAPACITATED_ABOVE:
		case ACT_TERROR_CROUCH_HEAL_INCAPACITATED_ABOVE:
			return true;
		default:
			return false;
	}
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsHitByCharger() const
{
#ifdef GAME_DLL
	return m_bHitByCharger;
#else
	switch ( GetMainActivity() )
	{
		case ACT_TERROR_HIT_BY_CHARGER:
		case ACT_TERROR_IDLE_FALL_FROM_CHARGERHIT:
		case ACT_TERROR_CHARGERHIT_LAND_SLOW:
			return true;
		default:
			return false;
	}
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsPummeled() const
{
#ifdef GAME_DLL
	return m_bPummeledByCharger;
#else
	return ( GetMainActivity() == ACT_TERROR_CHARGER_PUMMELED );
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsPounded() const
{
#ifdef GAME_DLL
	return m_bPoundedByCharger;
#else
	Activity mainActivity = GetMainActivity();
	return ( mainActivity >= ACT_TERROR_CHARGER_POUNDED_NORTH && mainActivity <= ACT_TERROR_CHARGER_POUNDED_DOWN );
#endif
}


///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsPunchedByTank() const
{
#ifdef GAME_DLL
	return m_bPunchedByTank;
#else
	switch ( GetMainActivity() )
	{
		case ACT_TERROR_HIT_BY_TANKPUNCH:
		case ACT_TERROR_IDLE_FALL_FROM_TANKPUNCH:
		case ACT_TERROR_TANKPUNCH_LAND:
			return true;
		default:
			return false;
	}
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsPouncedOn() const
{
#ifdef GAME_DLL
	return m_bPouncedOn;
#else
	switch ( GetMainActivity() )
	{
		case ACT_IDLE_POUNCED:
		case ACT_TERROR_POUNCED_TO_STAND:
			return true;
		default:
			return false;
	}
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsJockeyRidden() const
{
#ifdef GAME_DLL
	return m_bRidden;
#else
	return GetMainActivity() == ACT_TERROR_JOCKEY_RIDDEN;
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsTongueAttacked() const
{
#ifdef GAME_DLL
	return m_bTongueAttacked;
#else
	switch ( GetMainActivity() )
	{
		case ACT_TERROR_HANGING_FROM_TONGUE:
		case ACT_TERROR_CHOKING_TONGUE_GROUND:
		case ACT_TERROR_DRAGGING_FROM_TONGUE:
		case ACT_TERROR_PULLED_RUN_RIFLE:
		case ACT_TERROR_INCAP_FROM_TONGUE:
			return true;
		default:
			return false;
	}
#endif
}

bool CTerrorPlayerAnimState::IsCarriedByCharger() const
{
#ifdef GAME_DLL
	return m_bCarriedByCharger;
#else
	switch ( GetMainActivity() )
	{
	case ACT_TERROR_CARRIED:
		return true;
	default:
		return false;
	}
#endif
}

bool CTerrorPlayerAnimState::IsSlammedIntoGround() const
{
#ifdef GAME_DLL
	return m_bSlammedIntoGround;
#else
	switch ( GetMainActivity() )
	{
		case ACT_TERROR_SLAMMED_GROUND:
			return true;
		default:
			return false;
	}
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsPouncing() const
{
#ifdef GAME_DLL
	return m_bPouncing;
#else
	switch ( GetMainActivity() )
	{
		case ACT_TERROR_HUNTER_POUNCE:
		case ACT_TERROR_HUNTER_POUNCE_IDLE:
		case ACT_TERROR_HUNTER_POUNCE_MELEE:
			return true;
		default:
			return false;
	}
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsRiding() const
{
#ifdef GAME_DLL
	return m_bRiding;
#else
	return GetMainActivity() == ACT_TERROR_JOCKEY_RIDE;
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsCharging() const
{
#ifdef GAME_DLL
	return m_bCharging;
#else
	return ( GetMainActivity() == ACT_RUN );  // @TODO: fix this when we have actual charge animation(s)
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsPummeling() const
{
#ifdef GAME_DLL
	return m_bPummeling;
#else
	return ( GetMainActivity() == ACT_TERROR_CHARGER_PUMMEL );
#endif
}

bool CTerrorPlayerAnimState::IsPounding() const
{
#ifdef GAME_DLL
	return m_bPounding;
#else
	switch ( GetMainActivity() )
	{
		case ACT_TERROR_CHARGER_POUND_DOWN:
		case ACT_TERROR_CHARGER_POUND_DOWN_PRODUCER:
		case ACT_TERROR_CHARGER_POUND_DOWN_COACH:
		case ACT_TERROR_CHARGER_POUND_UP:
		case ACT_TERROR_CHARGER_POUND_NORTH:
			return true;
		default:
			return false;
	}
#endif

}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsTonguing() const
{
#ifdef GAME_DLL
	return m_bTonguing;
#else
	switch ( GetMainActivity() )
	{
		case ACT_TERROR_SMOKER_SENDING_OUT_TONGUE:
		case ACT_TERROR_SMOKER_SENDING_OUT_TONGUE_IDLE:
		case ACT_TERROR_SMOKER_REELING_IN_TONGUE:
		case ACT_TERROR_SMOKER_REELING_IN_TONGUE_IDLE:
		case ACT_TERROR_SMOKER_CRITICAL_ATTACK_IDLE:
			return true;
		default:
			return false;
	}
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsTongueReelingIn() const
{
#ifdef GAME_DLL
	return m_bTongueReelingIn;
#else
	return ( ( GetMainActivity() == ACT_TERROR_SMOKER_REELING_IN_TONGUE ) || ( GetMainActivity() == ACT_TERROR_SMOKER_REELING_IN_TONGUE_IDLE ) );
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsTongueAttacking() const
{
#ifdef GAME_DLL
	return m_bTongueAttacking;
#else
	return ( GetMainActivity() == ACT_TERROR_SMOKER_CRITICAL_ATTACK_IDLE );
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsRockThrowing() const
{
#ifdef GAME_DLL
	return m_iRockThrowType != -1;
#else
	return ( ( GetMainActivity() == ACT_HULK_THROW ) || ( GetMainActivity() == ACT_TANK_OVERHEAD_THROW ) );
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsTankClimbing() const
{
#ifdef GAME_DLL
	return m_iClimbType != -1;
#else
	switch ( GetMainActivity() )
	{
		case ACT_TERROR_CLIMB_36_FROM_STAND:
		case ACT_TERROR_CLIMB_38_FROM_STAND:
		case ACT_TERROR_CLIMB_50_FROM_STAND:
		case ACT_TERROR_CLIMB_70_FROM_STAND:
		case ACT_TERROR_CLIMB_115_FROM_STAND:
		case ACT_TERROR_CLIMB_130_FROM_STAND:
		case ACT_TERROR_CLIMB_150_FROM_STAND:
		case ACT_TERROR_CLIMB_166_FROM_STAND:
			return true;
		default:
			return false;
	}
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsRaging() const
{
#ifdef GAME_DLL
	return m_iRageType != -1;
#else
	switch ( GetMainActivity() )
	{
		case ACT_TERROR_RAGE_AT_KNOCKDOWN:
		case ACT_TERROR_RAGE_AT_ENEMY:
		case ACT_TERROR_HULK_VICTORY:
		case ACT_TERROR_HULK_VICTORY_B:
			return false;
		default:
			return true;
	}
#endif
}
///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsStaggering() const
{
#ifdef GAME_DLL
	return m_iStaggerType != -1;
#else
	switch ( GetMainActivity() )
	{
		case ACT_TERROR_SHOVED_FORWARD:
		case ACT_TERROR_SHOVED_BACKWARD:
		case ACT_TERROR_SHOVED_LEFTWARD:
		case ACT_TERROR_SHOVED_RIGHTWARD:
		case ACT_TERROR_SHOVED_FORWARD_CHAINSAW:
		case ACT_TERROR_SHOVED_BACKWARD_CHAINSAW:
		case ACT_TERROR_SHOVED_LEFTWARD_CHAINSAW:
		case ACT_TERROR_SHOVED_RIGHTWARD_CHAINSAW:
		case ACT_TERROR_SHOVED_FORWARD_BAT:
		case ACT_TERROR_SHOVED_BACKWARD_BAT:
		case ACT_TERROR_SHOVED_LEFTWARD_BAT:
		case ACT_TERROR_SHOVED_RIGHTWARD_BAT:
		case ACT_TERROR_SHOVED_FORWARD_MELEE:
		case ACT_TERROR_SHOVED_BACKWARD_MELEE:
		case ACT_TERROR_SHOVED_LEFTWARD_MELEE:
		case ACT_TERROR_SHOVED_RIGHTWARD_MELEE:
		case ACT_TERROR_HUNTER_POUNCE_KNOCKOFF_FORWARD:
		case ACT_TERROR_HUNTER_POUNCE_KNOCKOFF_BACKWARD:
		case ACT_TERROR_HUNTER_POUNCE_KNOCKOFF_L:
		case ACT_TERROR_HUNTER_POUNCE_KNOCKOFF_R:
			return true;
		default:
			return false;
	}
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsHangingFromLedge() const
{
#ifdef GAME_DLL
	return m_pPlayer->IsHangingFromLedge();
#else
	switch ( GetMainActivity() )
	{
		case ACT_TERROR_LEDGE_CLIMB:
		case ACT_TERROR_LEDGE_CLIMB_TO_CROUCH:
		case ACT_TERROR_LEDGE_HANG_FIRM:
		case ACT_TERROR_LEDGE_HANG_WEAK:
		case ACT_TERROR_LEDGE_HANG_DANGLE:
		case ACT_TERROR_FALL_GRAB_LEDGE:
			return true;
		default:
			return false;
	}
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsClimbingLedge() const
{
#ifdef GAME_DLL
	return m_pPlayer->IsHangingFromLedge() && ( GetMainActivity() == ACT_TERROR_LEDGE_CLIMB || GetMainActivity() == ACT_TERROR_LEDGE_CLIMB_TO_CROUCH );
#else
	return ( GetMainActivity() == ACT_TERROR_LEDGE_CLIMB || GetMainActivity() == ACT_TERROR_LEDGE_CLIMB_TO_CROUCH );
#endif
}

///////////////////////////////////////////////////////////////////////////////

bool CTerrorPlayerAnimState::IsThrowingGrenade() const
{
#ifdef GAME_DLL
	return IsGestureSlotActive( GESTURE_SLOT_GRENADE );
#else
	return m_pPlayer->IsThrowingGrenade();
#endif
}

///////////////////////////////////////////////////////////////////////////////

void CTerrorPlayerAnimState::GetAccumulatedMotion( Vector *delta ) const
{
	if ( delta )
	{
		*delta = m_accumulatedMotion;
	}
}

///////////////////////////////////////

void CTerrorPlayerAnimState::ClearAccumulatedMotion( void )
{
	m_accumulatedMotion.Init();
}

///////////////////////////////////////////////////////////////////////////////

void CTerrorPlayerAnimState::FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options )
{
	if ( event == AE_HIDE_WEAPON )
	{
		if ( !options ) return;

		float duration = atof( options );
		m_hideWeaponTimer.Start( duration );
	}
	else if ( event == AE_SHOW_WEAPON )
	{
		m_hideWeaponTimer.Invalidate();
	}
}

///////////////////////////////////////////////////////////////////////////////

int CTerrorPlayerAnimState::GetGestureSequence( int iGestureSlot, Activity iGestureActivity, CBasePlayer *pPlayer )
{
#ifdef CLIENT_DLL
	int iServerSequence = m_pPlayer->m_NetGestureSequence[ iGestureSlot ];
	if ( iServerSequence > 0 )
	{
		return iServerSequence;
	}
#endif // CLIENT_DLL

	return BaseClass::GetGestureSequence( iGestureSlot, iGestureActivity, pPlayer );
}

///////////////////////////////////////////////////////////////////////////////

void CTerrorPlayerAnimState::OnGestureStart( int iGestureSlot, Activity iGestureActivity, int iGestureSequence )
{
	BaseClass::OnGestureStart( iGestureSlot, iGestureActivity, iGestureSequence );

#ifdef GAME_DLL
	m_pPlayer->m_NetGestureSequence.Set( iGestureSlot, iGestureSequence );
	m_pPlayer->m_NetGestureActivity.Set( iGestureSlot, iGestureActivity );
	m_pPlayer->m_NetGestureStartTime.Set( iGestureSlot, gpGlobals->curtime );
#endif
}

///////////////////////////////////////

void CTerrorPlayerAnimState::OnGestureStop( int iGestureSlot )
{
	BaseClass::OnGestureStop( iGestureSlot );

#ifdef GAME_DLL
	m_pPlayer->m_NetGestureSequence.Set( iGestureSlot, -1 );
	m_pPlayer->m_NetGestureActivity.Set( iGestureSlot, ACT_INVALID );
#endif
}

///////////////////////////////////////

void CTerrorPlayerAnimState::HandleNetGesture( int gestureSlot, Activity gestureActivity )
{
	if ( gestureActivity != ACT_INVALID )
	{
		StartGesture( gestureSlot, gestureActivity );
	}
	else
	{
		StopGesture( gestureSlot, 0.5f );
	}
}

///////////////////////////////////////////////////////////////////////////////

#ifdef GAME_DLL

void CTerrorPlayerAnimState::SetCustomSequence( int nSequence, float fCycle )
{
	MDLCACHE_CRITICAL_SECTION();
	m_pPlayer->SetSequence( nSequence );
	RestartMainSequence();
	m_bCustomSequence = true;
}

///////////////////////////////////////

int CTerrorPlayerAnimState::GetCustomSequence()
{
	return IsPlayingCustomSequence() ? m_pPlayer->GetSequence() : -1;
}

///////////////////////////////////////

void CTerrorPlayerAnimState::CancelCustomSequence()
{
	m_bCustomSequence = false;
}

#endif

///////////////////////////////////////////////////////////////////////////////

float CTerrorPlayerAnimState::GetNormalizedPoseParameter( int iPoseParameter )
{
#ifdef CLIENT_DLL
	float fMin, fMax;
	GetBasePlayer()->GetPoseParameterRange( iPoseParameter, fMin, fMax );

	return fMin + ( ( fMax - fMin ) * m_pPlayer->GetPoseParameter( iPoseParameter ) );
#else
	return m_pPlayer->GetPoseParameter( iPoseParameter );
#endif

}


void CTerrorPlayerAnimState::DebugShowAnimState( int entindex, CStudioHdr *pStudioHdr, bool bServer )
{
	int iLine = bServer ? 25 : 5;

	Vector vVelocity;
	GetOuterAbsVelocity( vVelocity );

	char pType[128];
	if ( m_pPlayer->IsOnASurvivorTeam() )
	{
		Q_strncpy( pType, SurvivorCharacterDisplayName( m_pPlayer->GetCharacter() ), 128 );
	}
	else
	{
		Q_strncpy( pType, ZombieClassName( m_pPlayer->GetClass() ), 128 );
	}

	engine->Con_NPrintf( iLine++, "-------------- %s - %s (%d): frame %d (%dms) --------------", bServer ? "SERVER" : "CLIENT", pType, entindex, gpGlobals->framecount, (int)(gpGlobals->frametime * 1000.0) );
	engine->Con_NPrintf( iLine++, "%s (%2.2f) %2.2f", ActivityList_NameForIndex( GetMainActivity() ), m_pPlayer->GetCycle(), m_pPlayer->m_fServerAnimStartTime.Get() );
	engine->Con_NPrintf( iLine++, "%s (%d)", GetSequenceName( pStudioHdr, m_pPlayer->GetSequence() ), m_pPlayer->GetSequence() );
	engine->Con_NPrintf( iLine++, "Loc: %2.2f %2.2f %2.2f", m_pPlayer->GetAbsOrigin().x,  m_pPlayer->GetAbsOrigin().y, m_pPlayer->GetAbsOrigin().z );
	engine->Con_NPrintf( iLine++, "Rot: %2.2f %2.2f %2.2f", m_pPlayer->GetAbsAngles()[ROLL], m_pPlayer->GetAbsAngles()[PITCH], m_pPlayer->GetAbsAngles()[YAW] );
	engine->Con_NPrintf( iLine++, "Speed: %2.2f (%2.2f max)", vVelocity.Length2D(), GetCurrentMaxGroundSpeed() );
	engine->Con_NPrintf( iLine++, "EyeYaw: %2.2f, FeetYaw: %2.2f, GoalFeetYaw: %2.2f", m_flEyeYaw, m_flCurrentFeetYaw, m_flGoalFeetYaw );

	engine->Con_NPrintf( iLine++, "--- PoseParams ---" );
	engine->Con_NPrintf( iLine++, "Move: %2.2f %2.2f", GetNormalizedPoseParameter( m_PoseParameterData.m_iMoveX ), GetNormalizedPoseParameter( m_PoseParameterData.m_iMoveY ) );
	engine->Con_NPrintf( iLine++, "Yaw: %2.2f %2.2f", GetNormalizedPoseParameter( m_PoseParameterData.m_iHeadAimYaw), GetNormalizedPoseParameter( m_PoseParameterData.m_iBodyAimYaw ) );
	engine->Con_NPrintf( iLine++, "Pitch: %2.2f %2.2f", GetNormalizedPoseParameter( m_PoseParameterData.m_iHeadAimPitch), GetNormalizedPoseParameter( m_PoseParameterData.m_iBodyAimPitch ) );
	engine->Con_NPrintf( iLine++, "Dismount: %2.2f", GetNormalizedPoseParameter( m_PoseParameterData.m_iDismount ) );
	engine->Con_NPrintf( iLine++, "TongleAngle: %2.2f, H/V Velocities: %2.2f %2.2f", GetNormalizedPoseParameter( m_PoseParameterData.m_iTongueAngle ), GetNormalizedPoseParameter( m_PoseParameterData.m_iHorizVel ), GetNormalizedPoseParameter( m_PoseParameterData.m_iVertVel ) );

	engine->Con_NPrintf( iLine++, "--- Flags ---" );
	engine->Con_NPrintf( iLine++, "Dead: %s, InAir: %s, Stagger: %s", IsDead() ? "YES" : "NO", m_bInAir ? "YES" : "NO", IsStaggering() ? "YES" : "NO" );
	engine->Con_NPrintf( iLine++, "Charged: %s, Pummeled: %s, Pounded: %s, Pummeling: %s, Pounding: %s", IsHitByCharger() ? "YES" : "NO", IsPummeled() ? "YES" : "NO", IsPounded() ? "YES" : "NO", IsPummeling() ? "YES" : "NO", IsPounding() ? "YES" : "NO" );
	engine->Con_NPrintf( iLine++, "TankPunched: %s, Pounced: %s, Tongued: %s", IsPunchedByTank() ? "YES" : "NO", IsPouncedOn() ? "YES" : "NO", IsTongueAttacked() ? "YES" : "NO" );
	engine->Con_NPrintf( iLine++, "Pouncing: %s, Tonguing: %s, Charging: %s, TongueReeling: %s, TongueAttacking: %s", IsPouncing() ? "YES" : "NO", IsTonguing() ? "YES" : "NO", IsCharging() ? "YES" : "NO", IsTongueReelingIn() ? "YES" : "NO", IsTongueAttacking() ? "YES" : "NO" );
	engine->Con_NPrintf( iLine++, "RockThrow: %s, Climb: %s, Rage: %s", IsStaggering() ? "YES" : "NO", IsTankClimbing() ? "YES" : "NO", IsRaging() ? "YES" : "NO" );

	float flBaseSize = 10;
	float flHeight = 80;

	Vector vBasePos = GetBasePlayer()->GetAbsOrigin() + Vector( 0, 0, 3 );
	QAngle angles( 0, 0, 0 );
	Vector vForward, vRight, vUp;

	angles[YAW] = m_flCurrentFeetYaw;
	AngleVectors( angles, &vForward, &vRight, &vUp );
	debugoverlay->AddTriangleOverlay( ( vBasePos + vRight * flBaseSize / 2.0f ), ( vBasePos - vRight * flBaseSize / 2.0f ), ( vBasePos + vForward * flHeight ) , 255, 0, 0, 255, false, 0.01f );

	angles[YAW] = m_flGoalFeetYaw;
	AngleVectors( angles, &vForward, &vRight, &vUp );
	debugoverlay->AddTriangleOverlay( ( vBasePos + vRight * flBaseSize / 2.0f ), ( vBasePos - vRight * flBaseSize / 2.0f ), ( vBasePos + vForward * flHeight ) , 255, 255, 0, 255, false, 0.01f );

	angles[YAW] = m_flEyeYaw;
	vBasePos += Vector(0, 0, 50);
	AngleVectors( angles, &vForward, &vRight, &vUp );
	debugoverlay->AddTriangleOverlay( ( vBasePos + vRight * flBaseSize / 2.0f ), ( vBasePos - vRight * flBaseSize / 2.0f ), ( vBasePos + vForward * flHeight ) , 255, 255, 255, 255, false, 0.01f );
}

///////////////////////////////////////////////////////////////////////////////

static bool g_bDumpStateOnNextFrame = false;

class DumpAnimState
{
public:
	bool operator()( CTerrorPlayer *pTerrorPlayer )
	{
		pTerrorPlayer->GetPlayerAnimState()->DumpInternalState();
		return true;
	}
};

///////////////////////////////////////////////////////////////////////////////

void CTerrorPlayerAnimState::CheckDumpInternalState()
{
	if ( g_bDumpStateOnNextFrame )
	{
		DumpAnimState dumpAnimState;
		ForEachTerrorPlayer( dumpAnimState );
		g_bDumpStateOnNextFrame = false;
	}
};

///////////////////////////////////////////////////////////////////////////////

void PrintAndLog( FileHandle_t handle, const char *pMsg, ... )
{
	char str[4096];
	va_list marker;
	va_start( marker, pMsg );
	Q_vsnprintf( str, sizeof( str ), pMsg, marker );
	va_end( marker );

	Msg( str );
	if ( handle != NULL ) 
		filesystem->FPrintf( handle, "%s", str );
}

void CTerrorPlayerAnimState::DumpInternalState()
{
	CStudioHdr *pStudioHdr = m_pPlayer->GetModelPtr();
	if ( pStudioHdr == NULL) return;

	Vector vVelocity;
	GetOuterAbsVelocity( vVelocity );

	// Uncomment if you want to log to a file too
	FileHandle_t handle = NULL; // filesystem->Open( "AnimStateDump.log", "at" );

	char pType[128];
	if ( m_pPlayer->IsOnASurvivorTeam() )
	{
		Q_strncpy( pType, SurvivorCharacterDisplayName( m_pPlayer->GetCharacter() ), 128 );
	}
	else
	{
		Q_strncpy( pType, ZombieClassName( m_pPlayer->GetClass() ), 128 );
	}

	PrintAndLog( handle, "\n" );
	PrintAndLog( handle, "--- Dumping state for entity %d - (frame: %d) %s\n", m_pPlayer->entindex(), gpGlobals->framecount, m_pPlayer->IsServer() ? "SERVER" : "CLIENT" );
	PrintAndLog( handle, "   %s\n", pType );
	PrintAndLog( handle, "   %s (%2.2f) %2.2f\n", ActivityList_NameForIndex( GetMainActivity() ), m_pPlayer->GetCycle(), m_pPlayer->m_fServerAnimStartTime.Get() );
	PrintAndLog( handle, "   %s (%d)\n", GetSequenceName( pStudioHdr, m_pPlayer->GetSequence() ), m_pPlayer->GetSequence() );
	PrintAndLog( handle, "   Loc: %2.2f %2.2f %2.2f\n", m_pPlayer->GetAbsOrigin().x,  m_pPlayer->GetAbsOrigin().y, m_pPlayer->GetAbsOrigin().z );
	PrintAndLog( handle, "   Rot: %2.2f %2.2f %2.2f\n", m_pPlayer->GetAbsAngles()[ROLL], m_pPlayer->GetAbsAngles()[PITCH], m_pPlayer->GetAbsAngles()[YAW] );
	PrintAndLog( handle, "   Speed: %2.2f (%2.2f max)\n", vVelocity.Length2D(), GetCurrentMaxGroundSpeed() );
	PrintAndLog( handle, "   EyeYaw: %2.2f, FeetYaw: %2.2f, GoalFeetYaw: %2.2f\n", m_flEyeYaw, m_flCurrentFeetYaw, m_flGoalFeetYaw );
	PrintAndLog( handle, "   --- PoseParams ---\n" );
	PrintAndLog( handle, "   Move: %2.2f %2.2f\n", m_pPlayer->GetPoseParameter( m_PoseParameterData.m_iMoveX ), m_pPlayer->GetPoseParameter( m_PoseParameterData.m_iMoveY ) );
	PrintAndLog( handle, "   Yaw: %2.2f %2.2f\n", m_pPlayer->GetPoseParameter( m_PoseParameterData.m_iHeadAimYaw), m_pPlayer->GetPoseParameter( m_PoseParameterData.m_iBodyAimYaw ) );
	PrintAndLog( handle, "   Pitch: %2.2f %2.2f\n", m_pPlayer->GetPoseParameter( m_PoseParameterData.m_iHeadAimPitch), m_pPlayer->GetPoseParameter( m_PoseParameterData.m_iBodyAimPitch ) );
	PrintAndLog( handle, "   Dismount: %2.2f\n", m_pPlayer->GetPoseParameter( m_PoseParameterData.m_iDismount ) );
	PrintAndLog( handle, "   TongleAngle: %2.2f, H/V Velocities: %2.2f %2.2f\n", m_pPlayer->GetPoseParameter( m_PoseParameterData.m_iTongueAngle ), m_pPlayer->GetPoseParameter( m_PoseParameterData.m_iHorizVel ), m_pPlayer->GetPoseParameter( m_PoseParameterData.m_iVertVel ) );
	PrintAndLog( handle, "   --- Flags ---\n" );
	PrintAndLog( handle, "   Dead: %s, InAir: %s, Stagger: %s\n", IsDead() ? "YES" : "NO", m_bInAir ? "YES" : "NO", IsStaggering() ? "YES" : "NO" );
	PrintAndLog( handle, "   Charged: %s, Pummeled: %s, Pounded: %s, Pummeling: %s, Pounding: %s\n", IsHitByCharger() ? "YES" : "NO", IsPummeled() ? "YES" : "NO", IsPounded() ? "YES" : "NO", IsPummeling() ? "YES" : "NO", IsPounding() ? "YES" : "NO" );
	PrintAndLog( handle, "   TankPunched: %s, Pounced: %s, Tongued: %s\n", IsPunchedByTank() ? "YES" : "NO", IsPouncedOn() ? "YES" : "NO", IsTongueAttacked() ? "YES" : "NO" );
	PrintAndLog( handle, "   Pouncing: %s, Tonguing: %s, Charging: %s, TongueReeling: %s, TongueAttacking: %s\n", IsPouncing() ? "YES" : "NO", IsTonguing() ? "YES" : "NO", IsCharging() ? "YES" : "NO", IsTongueReelingIn() ? "YES" : "NO", IsTongueAttacking() ? "YES" : "NO" );
	PrintAndLog( handle, "   RockThrow: %s, Climb: %s, Rage: %s\n", IsStaggering() ? "YES" : "NO", IsTankClimbing() ? "YES" : "NO", IsRaging() ? "YES" : "NO" );

	if ( handle != NULL )
		filesystem->Close( handle );
}

///////////////////////////////////////////////////////////////////////////////

#ifdef CLIENT_DLL
CON_COMMAND_F( anim_dumpstate, "Dump the animation state for all the player classes.", FCVAR_CHEAT | FCVAR_CLIENTDLL | FCVAR_DEVELOPMENTONLY )
{
	// Issue corresponding command to server, too
	engine->ClientCmd( "sv_anim_dumpstate" );

	g_bDumpStateOnNextFrame = true;
}

#endif

#ifdef GAME_DLL
CON_COMMAND_F( sv_anim_dumpstate, "Dump the animation state for all the player classes.", FCVAR_CHEAT | FCVAR_GAMEDLL |  FCVAR_DEVELOPMENTONLY )
{
	g_bDumpStateOnNextFrame = true;
}
#endif

///////////////////////////////////////////////////////////////////////////////
