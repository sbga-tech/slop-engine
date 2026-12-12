// SharedTerrorPlayer.cpp
// Shared player class for Terror
// Copyright (c) 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#ifdef GAME_DLL
#include "namedpoints.h"
#endif

#ifdef CLIENT_DLL
	#include "weapons/mountedgunclient.h"
	#include "clientterrorplayer.h"
	#include "c_basedoor.h"
	#include "debugoverlay_shared.h"
	#include "c_team.h"
	#define CTeam C_Team
#else
	#include "weapons/mountedgunserver.h"
	#include "terrorplayer.h"
	#include "music.h"
	#include "terrorfunctorutils.h"
	#include "team.h"
#endif

#include "terrorshared.h"
#include "terrorgamerules.h"
#include "terrorgamemovement.h"
#include "abilities/baseability.h"
#include "abilities/tongue.h"
#include "in_buttons.h"
#include "datacache/imdlcache.h"
#include "collisionutils.h"
#include "terroractivities.h"
#include "weapons/terrorweapon.h"
#include "weapons/firstaidkit.h"
#include "fmtstr.h"
#include "ammodef.h"

#include "igamemovement.h"
#include "tier0/vprof.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------

// for unsticking players
extern IGameMovement *g_pGameMovement;

//--------------------------------------------------------------------------------------------------------
ConVar ViewOffsetDown( "view_offset_down", "16", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar ViewOffsetForward( "view_offset_forward", "8", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar ViewOffsetUp( "view_offset_up", "-16", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar ViewOffset( "view_offset", "0", FCVAR_REPLICATED );

extern ConVar SurvivorIncapacitatedEyeHeight;
extern ConVar SurvivorHangingEyeHeight;
extern ConVar SurvivorHangingFromTongueEyeHeight;
extern ConVar SurvivorPounceVictimEyeHeight;
ConVar SurvivorReviveContinuousFire( "survivor_revive_continuous_fire", "1", FCVAR_REPLICATED, "Players need to hold +attack to revive" );
ConVar SurvivorReviveAfterDrag( "survivor_revive_after_drag", "0", FCVAR_REPLICATED, "Standing still after dragging someone will start reviving him" );
ConVar SurvivorDragContinuousFire( "survivor_drag_continuous_fire", "1", FCVAR_REPLICATED, "Survivors need to hold +attack2 to drag incapacitated survivors" );

ConVar SurvivorAllowCrawling( "survivor_allow_crawling", "0", FCVAR_REPLICATED );

ConVar ZombieScrimmageCreepDelay( "z_scrimmage_creep_delay", "30", FCVAR_REPLICATED );
ConVar ZombieScrimmageCreepRate( "z_scrimmage_creep_rate", "50", FCVAR_REPLICATED );

ConVar z_splatterdistance("z_splatterdistance", "100", FCVAR_REPLICATED );

ConVar SurvivorItDuration( "survivor_it_duration", "20", FCVAR_CHEAT | FCVAR_REPLICATED );

ConVar SurvivorDragSpeedMultiplier( "survivor_drag_speed_multiplier", ".5", FCVAR_REPLICATED | FCVAR_CHEAT, "Multiplier to speed when we are dragging somebody.");

ConVar SurvivorUnstoppableSpeed( "survivor_unstoppable_speed", "150", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar SurvivorSpeedBoostFactor( "survivor_speed_boost_factor", "1.2", FCVAR_CHEAT | FCVAR_REPLICATED, "Speed boost from upgrade" );

ConVar ZombieNoiseLevelHoldTime("z_noise_level_hold_time", "0.5", FCVAR_CHEAT | FCVAR_REPLICATED, "How long we hold a given noise level before it starts to fade." );
ConVar ZombieNoiseLevelFadeRate("z_noise_level_fade_rate", "40", FCVAR_CHEAT | FCVAR_REPLICATED, "How much noise we lose each tick, after hold_time expires." );
ConVar ZombieNoiseLevelMax("z_noise_level_max", "135", FCVAR_CHEAT | FCVAR_REPLICATED, "The highest the noise level can go." );

#ifdef CLIENT_DLL
ConVar ZombieMaxPlayerZombies( "z_max_player_zombies", "4", FCVAR_REPLICATED, "Max number of humans that can be controlling zombies at one time.", true, 0, true, MAX_INFECTED );
ConVar ZombieViewDistance( "z_view_distance", "0", FCVAR_CHEAT, "Default camera distance when in-eye (non-zero is pulled back like staggering, hanging, etc)" );
#else
extern void MaxPlayerZombieCallback( IConVar *var, const char *pOldValue, float flOldValue );
ConVar ZombieMaxPlayerZombies( "z_max_player_zombies", "4", FCVAR_REPLICATED, "Max number of humans that can be controlling zombies at one time.", true, 0, true, MAX_INFECTED, MaxPlayerZombieCallback );
extern ConVar DirectorNoSpecials;
#endif

extern ConVar ZombieRoundStartAttackPrevention;

ConVar SurvivorLimpHealth( "survivor_limp_health", "40", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar SurvivorLimpWalkSpeed( "survivor_limp_walk_speed", "85", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar SurvivorFumesWalkSpeed( "survivor_fumes_walk_speed", "85", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar arenaline_run_speed( "adrenaline_run_speed", "260", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar ZombieTankSpeed( "z_tank_speed", "210", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar ZombieTankSpeedVs( "z_tank_speed_vs", "210", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar ZombieExplodingSpeed( "z_exploding_speed", "175", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar ZombieGasSpeed( "z_gas_speed", "210", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar ZombieHunterSpeed( "z_hunter_speed", "300", FCVAR_REPLICATED | FCVAR_CHEAT ); // 260
ConVar ZombieGhostSpeed( "z_ghost_speed", "450", FCVAR_REPLICATED | FCVAR_CHEAT );

ConVar ZombieSpitterSpeed("z_spitter_speed", "210", FCVAR_REPLICATED|FCVAR_CHEAT );

ConVar ZombieJockeySpeed( "z_jockey_speed", "250.0", FCVAR_REPLICATED | FCVAR_CHEAT );
#ifdef GAME_DLL
ConVar JockeyBlendRate( "z_jockey_blend_rate", "1.0", FCVAR_CHEAT );
#endif

ConVar ZombieJockeyMinMountedSpeed( "z_jockey_min_mounted_speed", "0.6", FCVAR_REPLICATED | FCVAR_CHEAT ); // minimum proportion of top speed a jockeyed survivior runs at


// this was 300 for the old CSBot infected, but the animations look better at 230
ConVar ZombieSpeed( "z_speed", "250", FCVAR_REPLICATED | FCVAR_CHEAT );

ConVar sb_pushscale( "sb_pushscale", "1.0", FCVAR_REPLICATED | FCVAR_CHEAT );

extern ConVar ZombieHulkWalkSpeed;
extern ConVar ZombieWalkSpeed;
extern ConVar SurvivorCrouchSpeed;
extern ConVar ZombieCrouchSpeed;
extern ConVar SurvivorCrawlSpeed;
extern ConVar TongueVictimMaxSpeed;

ConVar StillVelLimit( "still_vel_limit", "5", FCVAR_REPLICATED, "if player velocity is lower than this, he is 'still'" );
ConVar StillViewAccelLimit( "still_view_accel_limit", "1500", FCVAR_REPLICATED, "if player's view is accelerating less than this, his view is 'still'" );

ConVar ZombieGhostAheadFlow( "z_ghost_ahead_flow", "500", FCVAR_REPLICATED, "Ghosts must be this far ahead of the survivors to materialize" );

#ifdef CLIENT_DLL
ConVar player_max_separation_force ( "cl_player_max_separation_force", "500", FCVAR_DEVELOPMENTONLY );
#else
ConVar player_max_separation_force ( "sv_player_max_separation_force", "500", FCVAR_DEVELOPMENTONLY );
#endif
ConVar cl_sidespeed( "z_sidespeed", "450", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar cl_forwardspeed( "z_forwardspeed", "450", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar cl_backspeed( "z_backspeed", "450", FCVAR_REPLICATED | FCVAR_CHEAT );

ConVar versus_shove_hunter_fov( "versus_shove_hunter_fov", "90", FCVAR_REPLICATED | FCVAR_CHEAT, "Angle that survivor shove will hit hunters" );
ConVar versus_shove_hunter_fov_pouncing( "versus_shove_hunter_fov_pouncing", "45", FCVAR_REPLICATED | FCVAR_CHEAT, "Angle that survivor shove will hit hunters while pouncing" );

ConVar sv_infinite_primary_ammo( "sv_infinite_primary_ammo", "0", FCVAR_CHEAT | FCVAR_REPLICATED, "Player's primary weapon will never run out of ammo" );

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::CanAttack( void ) const
{
	// restrict survivors after Spawn for ZombieRoundStartAttackPrevention seconds
	if ( IsOnASurvivorTeam() )
	{
		if ( gpGlobals->curtime < GetLastSpawnTime( TEAM_SURVIVOR ) + ZombieRoundStartAttackPrevention.GetFloat() )
		{
			return false;
		}
	}

	if( IsA( ZOMBIE_HUNTER )  &&  !(GetFlags() & FL_ONGROUND) )
		return false; // Hunters cannot attack in the air.

	if( IsHangingFromTongue() )
		return false;

	if ( IsGettingUp() && m_knockdownReason == KNOCKDOWN_TANK_ROCK )
		return false;

	if ( GetStaggerDir() )
		return false;

	if ( IsPounceVictim() )
		return false;

	if ( IsJockeyVictim() )
		return false;

	if ( IsPummelVictim() )
		return false;

	if ( IsMotionControlledXY( GetMainActivity() ) )
		return false;

	if ( IsPerformingAction( USE_ACTION_TIMED_BUTTON ) || IsPerformingAction( USE_ACTION_SCRIPT_OBJECT ) )
		return false;

	Activity mainActivity = GetMainActivity();
	switch ( mainActivity )
	{
	case ACT_TERROR_HIT_BY_TANKPUNCH:
	case ACT_TERROR_HIT_BY_CHARGER:
	case ACT_TERROR_IDLE_FALL_FROM_TANKPUNCH:
	case ACT_TERROR_IDLE_FALL_FROM_CHARGERHIT:
	case ACT_TERROR_TANKPUNCH_LAND:
	case ACT_TERROR_CHARGERHIT_LAND_SLOW:
	case ACT_TERROR_POUNCED_TO_STAND:
		return false;

	default:
		break;
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateStillTimer( void )
{
	if ( !IsAlive() )
	{
		return;
	}

	// compute eye angular velocity and accelerations
	float deltaT = gpGlobals->realtime - m_eyeTimestamp;
	if ( deltaT > 0.0f )
	{
		VPROF( "CTerrorPlayer::PostThink(eye speed)" );

		const QAngle &eyeAngles = EyeAngles();

		QAngle newEyeVel;
		newEyeVel.x = AngleDiff( eyeAngles.x, m_eyePriorAngles.x ) / deltaT;
		newEyeVel.y = AngleDiff( eyeAngles.y, m_eyePriorAngles.y ) / deltaT;
		newEyeVel.z = 0.0f;

		m_eyeAccel = (newEyeVel - m_eyeVel) / deltaT;
		m_eyeVel = newEyeVel;
		m_eyePriorAngles = eyeAngles;
		m_eyeTimestamp = gpGlobals->realtime;
	}

	// track when player is still and his view is not changing quickly
	if ( ( ( GetFlags() & FL_ONGROUND ) && GetAbsVelocity().IsLengthLessThan( StillVelLimit.GetFloat() ) ) ||
		IsIncapacitated() || IsHangingFromTongue() || IsHangingFromLedge() )
	{
		if ( !m_stillMovementTimer.HasStarted() )
		{
			m_stillMovementTimer.Start();
		}
	}
	else
	{
		m_stillMovementTimer.Invalidate();
	}

// #ifdef GAME_DLL
// 	engine->Con_NPrintf( entindex(), "%.2f", GetEyeAngleAccel().Length() * GetDefaultFOV() / GetFOV() );
// #endif

	// And check if our head is still too
	if( GetEyeAngleAccel().Length() * GetDefaultFOV() / GetFOV() < StillViewAccelLimit.GetFloat() )
	{
		if (!m_stillVisionTimer.HasStarted())
		{
			m_stillVisionTimer.Start();
		}
	}
	else
	{
		m_stillVisionTimer.Invalidate();
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::KickBack( float up_base, float lateral_base, float up_modifier, float lateral_modifier, float up_max, float lateral_max, int direction_change )
{
	BaseClass::KickBack( up_base, lateral_base, up_modifier, lateral_modifier, up_max, lateral_max, direction_change );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return true if this player is held in place or otherwise immobile this frame
 */
bool CTerrorPlayer::IsImmobilized( void ) const
{
	if ( IsIncapacitated() )
	{
		return true;
	}

	if ( IsPlayingDeathAnim() )
	{
		return true;
	}

	if ( IsOnASurvivorTeam() )
	{
		if ( IsPounceVictim() )
		{
			return true;
		}

		if ( IsPummelVictim() )
		{
			return true;
		}

		if ( IsTongueVictim() )
		{
			return true;
		}

		if ( IsRevivingSomeone() )
		{
			return true;
		}

		// healing, being healed, giving ammo, getting ammo etc.
		if ( GetCurrentUseAction() != USE_ACTION_NONE )
		{
			return true;
		}

		Activity mainActivity = GetMainActivity();
		switch ( mainActivity )
		{
		case ACT_TERROR_HIT_BY_TANKPUNCH:
		case ACT_TERROR_IDLE_FALL_FROM_TANKPUNCH:
		case ACT_TERROR_IDLE_FALL_FROM_CHARGERHIT:
		case ACT_TERROR_TANKPUNCH_LAND:
		case ACT_TERROR_CHARGERHIT_LAND_SLOW:
		case ACT_TERROR_POUNCED_TO_STAND:
		case ACT_TERROR_HIT_BY_CHARGER:
		case ACT_TERROR_SLAMMED_WALL:
		case ACT_TERROR_SLAMMED_GROUND:
			return true;

		default:
			break;
		}

		// getting up from a pounce, tank rock, etc
		float duration = 0.75f; // hold survivors in place for this long while standing up from a pounce
		if ( m_knockdownReason == KNOCKDOWN_TANK_ROCK )
		{
			duration = 1.5f;
		}
		else if ( m_knockdownReason == KNOCKDOWN_NONE )
		{
			duration = 0.5f;
		}

		if ( m_knockdownTimer.HasStarted() && m_knockdownTimer.IsLessThen( duration ) )
		{
			return true;
		}
	}

	if( IsPummeling() )
	{
		return true;
	}

	const CBaseAbility *ability = GetCustomAbility();
	if ( ability && !ability->CanPlayerMove() )
	{
		return true;
	}

	CTerrorWeapon *activeWeapon = GetActiveTerrorWeapon();
	if ( activeWeapon && !activeWeapon->CanPlayerMove() )
	{
		return true;
	}

	if ( IsUsingMountedWeapon() )
	{
		return true;
	}

	if ( GetPlayerPositionEntity() != NULL )
	{
		// on rescue vehicle
		return true;
	}

	// Stamina is only valid for the local player on the client
#ifdef CLIENT_DLL
	if ( !C_BasePlayer::IsLocalPlayer( this ) )
	{
		return BaseClass::IsImmobilized();
	}
#endif

	if ( m_flStamina > 2000 )
	{
		return true;
	}

	return BaseClass::IsImmobilized();
}


//--------------------------------------------------------------------------------------------------------
/**
 * Can VOLUNTARILY move - does not include involuntary motion like being pulled by a Smoker
 */
bool CTerrorPlayer::IsAbleToMove( void ) const
{
	if ( IsIncapacitated() )
	{
		return false;
	}

	if ( IsPlayingDeathAnim() )
	{
		return true;
	}

	if ( IsPounceVictim() || IsPouncing() || IsPummelVictim() || IsPummeling() || IsJockeyAttacker() || IsCarryVictim() )
	{
		return false;
	}

	if ( IsTongueVictim() )
	{
		// being pulled and/or choked
		return false;
	}

	CTerrorWeapon *activeWeapon = GetActiveTerrorWeapon();
	if ( activeWeapon && !activeWeapon->CanPlayerMove() )
	{
		return false;
	}

	if ( GetCurrentUseAction() != USE_ACTION_NONE )
	{
		return false;
	}

	// can move voluntarily
	return true;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsActionBeingPerformedOnMe( TerrorPlayerUseAction action /* = USE_ACTION_NONE */ ) const
{
	if ( action == USE_ACTION_NONE )
	{
		return ( m_iCurrentUseAction != USE_ACTION_NONE && m_useActionOwner.Get() != this && ToTerrorPlayer( m_useActionTarget.Get() ) == this );
	}

	return ( m_iCurrentUseAction == action && m_useActionOwner.Get() != this && ToTerrorPlayer( m_useActionTarget.Get() ) == this );
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsPerformingAction( TerrorPlayerUseAction action /* = USE_ACTION_NONE */ ) const
{
	// default param means "are we performing any action?"
	if ( action == USE_ACTION_NONE )
	{
		return ( m_iCurrentUseAction != USE_ACTION_NONE && m_useActionOwner.Get() == this );
	}

	return ( m_iCurrentUseAction == action && m_useActionOwner.Get() == this );
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsPerformingActionOnSelf( TerrorPlayerUseAction action /* = USE_ACTION_NONE */ ) const
{
	if ( action == USE_ACTION_NONE )
	{
		return ( m_iCurrentUseAction != USE_ACTION_NONE && m_useActionOwner.Get() == this && ToTerrorPlayer( m_useActionTarget.Get() ) == this );
	}

	return ( m_iCurrentUseAction == action && m_useActionOwner.Get() == this && ToTerrorPlayer( m_useActionTarget.Get() ) == this );
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsPerformingActionOnSomeoneElse( TerrorPlayerUseAction action /* = USE_ACTION_NONE */ ) const
{
	if ( action == USE_ACTION_NONE )
	{
		return ( m_iCurrentUseAction != USE_ACTION_NONE && m_useActionOwner.Get() == this && ToTerrorPlayer( m_useActionTarget.Get() ) != this );
	}

	return ( m_iCurrentUseAction == action && m_useActionOwner.Get() == this && ToTerrorPlayer( m_useActionTarget.Get() ) != this );
}

//--------------------------------------------------------------------------------------------------------
TerrorPlayerUseAction CTerrorPlayer::GetCurrentUseAction( void ) const
{
	return (TerrorPlayerUseAction)m_iCurrentUseAction.m_Value;
}

//--------------------------------------------------------------------------------------------------------
CBaseEntity *CTerrorPlayer::GetEntityIAmPerformingActionOn( void ) const
{
	return m_useActionTarget.Get();
}

//--------------------------------------------------------------------------------------------------------
CTerrorPlayer *CTerrorPlayer::GetPlayerPerformingActionOnMe( void ) const
{
	return m_useActionOwner.Get();
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsGettingUp( void ) const
{
	if ( m_knockdownReason == KNOCKDOWN_NONE )
	{
		return false;
	}

	float duration = 2.0f;
	if ( m_knockdownReason == KNOCKDOWN_TANK_ROCK )
	{
		duration = 1.5f;
	}
	if( m_knockdownReason == KNOCKDOWN_CHARGER_IMPACT )
	{
		duration = 2.5;
	}
	if ( !IsIncapacitated() )
	{
		if ( GetPounceAttacker() == NULL && GetPounceVictim() == NULL && m_knockdownTimer.HasStarted() && m_knockdownTimer.IsLessThen( duration ) )
			return true;

		Activity mainActivity = GetMainActivity();
		if ( mainActivity == ACT_TERROR_POUNCED_TO_STAND )
		{
			return true;
		}
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::ShouldCollide( int collisionGroup, int contentsMask ) const
{
	if ( ( collisionGroup == COLLISION_GROUP_PLAYER_MOVEMENT || collisionGroup == COLLISION_GROUP_PLAYER ) && ZombieAvoidTeammates.GetBool() )
	{
		if ( IsGhost() )
			return false;

		switch( GetTeamNumber() )
		{
		case TEAM_SURVIVOR:
		case TEAM_L4D1_SURVIVOR:
			if ( !( contentsMask & CONTENTS_ZOMBIE ) )
				return false;

			if ( ( GetPounceAttacker() != NULL || IsGettingUp() ) && !( contentsMask & CONTENTS_SURVIVOR ) )
				return false;
			break;

		case TEAM_ZOMBIE:
			if ( !( contentsMask & CONTENTS_SURVIVOR ) )
				return false;

			if ( ( GetPounceVictim() != NULL || IsGettingUp() ) && !( contentsMask & CONTENTS_ZOMBIE ) )
				return false;
			break;
		}

		CTerrorPlayer *movingPlayer = ToTerrorPlayer( g_pGameMovement->GetMovingPlayer() );
		if ( movingPlayer )
		{
			if ( movingPlayer->IsIncapacitatedRevivable() )
			{
				return false;
			}

			if ( movingPlayer->IsPounceVictim() && GetPounceVictim() == movingPlayer )
			{
				return false;
			}
		}
	}

#ifdef CLIENT_DLL
	if ( ( IsIncapacitatedRevivable() && IsOnASurvivorTeam() ) || m_StuckLast )
	{
		if ( contentsMask & (CONTENTS_PLAYERCLIP|CONTENTS_MONSTERCLIP) )
		{
			return false;
		}
	}
#else
	bool unstick = false;
	if ( IsIncapacitatedRevivable() && IsOnASurvivorTeam() )
	{
		unstick = true;
		CTerrorPlayer *movingPlayer = ToTerrorPlayer( g_pGameMovement->GetMovingPlayer() );
		if ( movingPlayer )
		{
			if ( movingPlayer->IsAttemptingToPounce() )
			{
				unstick = false;
			}
		}
	}
	if ( g_pGameMovement->IsMovingPlayerStuck() )
	{
		unstick = true;
	}

	if ( unstick && (contentsMask & (CONTENTS_PLAYERCLIP|CONTENTS_MONSTERCLIP)) )
	{
		return false;
	}
#endif

#ifdef CLIENT_DLL
	return C_BaseEntity::ShouldCollide( collisionGroup, contentsMask );
#else
	return BaseClass::ShouldCollide( collisionGroup, contentsMask );
#endif
}


//--------------------------------------------------------------------------------------------------------
const char *CTerrorPlayer::GetFootstepSound( const char *baseSound, bool rightFoot, float speed, bool jumping ) const
{
	static char s_footstepSound[64];
	if( IsA( ZOMBIE_HUNTER ) )
	{
		return "";
	}
	else if ( IsA( ZOMBIE_TANK ) )
	{
		V_snprintf( s_footstepSound, sizeof( s_footstepSound ), "Tank.%s", baseSound );
		return s_footstepSound;
	}
	else if ( IsA( ZOMBIE_BOOMER ) )
	{
		V_snprintf( s_footstepSound, sizeof( s_footstepSound ), "Boomer.%s", baseSound );
		return s_footstepSound;
	}
	else if ( IsA( ZOMBIE_JOCKEY ) )
	{
		V_snprintf( s_footstepSound, sizeof( s_footstepSound ), "Jockey.%s", baseSound );
		return s_footstepSound;
	}
	else if ( IsA( ZOMBIE_CHARGER ) )
	{
		V_snprintf( s_footstepSound, sizeof( s_footstepSound ), "Charger.Default.%s", ( rightFoot ? "RunRight" : "RunLeft" ) );
		return s_footstepSound;	

	}
	else if ( GetTeamNumber() == TEAM_ZOMBIE )
	{
		V_snprintf( s_footstepSound, sizeof( s_footstepSound ), "Infected.%s", baseSound );
		return s_footstepSound;
	}
	else
	{
		V_snprintf( s_footstepSound, sizeof( s_footstepSound ), "Survivor.%s", baseSound );
		return s_footstepSound;
	}

}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::AreFootstepsAudible( void ) const
{
	if( IsGhost() )
	{
		return false;
	}

	if( (GetFlags() & FL_ATCONTROLS) )
	{
		return false;
	}

	if( (GetFlags() & FL_FROZEN) && !IsA( ZOMBIE_CHARGER )  )
	{
		return false;
	}

	return !IsGhost();
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsFootstepAudible( float speed, bool jumping ) const
{
	if ( IsGhost() )
	{
		return false;
	}

	if ( IsA( ZOMBIE_HUNTER ) )
	{
		return false;
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnSpawn( void )
{
	// note when we spawned in
	m_lastSpawnTime[ GetTeamNumber() % MAX_NAV_TEAMS ] = gpGlobals->curtime;

	GetPlayerAnimState()->ClearAnimationState();

	m_jumpSupressedUntil = -1;

	m_TimeForceExternalView = -1;

#ifdef CLIENT_DLL

	// Clear the punch angles and velocity.
	m_Local.m_vecPunchAngle = vec3_angle;
	m_Local.m_vecPunchAngleVel = vec3_angle;

	// reset view angle roll in case we were previously 1st person spec'ing an incapped survivor
	QAngle eyeAngles = vec3_angle;
	ResetViewAngleRoll( eyeAngles );

	SetLastShoveTime( gpGlobals->curtime );

	CEG_PROTECT_VIRTUAL( CTerrorPlayer_OnSpawn );
#endif

	m_iShovePenalty = 0;
	m_flNextShoveTime = 0.0f;

	// Brock H. - TRS - 07/28/2010
	// We use large trigger_playermovement triggers in this campaign, which set these flags. 
	// If a player is touching one when the round restarts, they will not get untouch events 
	// correctly and these force flags will still be set. 
	UnforceButtons( IN_SPEED );
	UnforceButtons( IN_DUCK );
	EnableButtons( IN_JUMP );
}

//--------------------------------------------------------------------------------------------------------
Vector CTerrorPlayer::GetTongueDestination( bool bActual ) const
{
	if( m_tongueOwner.Get() == NULL )
		return vec3_origin;

	CTongue *tongueAbility = dynamic_cast<CTongue *>((m_tongueOwner.Get())->GetCustomAbility());
	if( tongueAbility == NULL )
		return vec3_origin;

	return tongueAbility->GetTonguePullDestination( bActual );
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsAbleToAvoidTeammates( void ) const
{
	return !m_noAvoidanceTimer.HasStarted() || m_noAvoidanceTimer.IsElapsed();
}


//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetFriction( void ) const
{
	if ( IsTongueVictim() )
		return 0.0f;

	return BaseClass::GetFriction();
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsLunging( void ) const
{
	CBaseAbility *ability = const_cast< CTerrorPlayer * >(this)->GetCustomAbility();
	if ( !ability )
		return false;

	if ( !FStrEq( ability->GetClassname(), "ability_lunge" ) )
		return false;

	if ( ability->IsActive() )
		return true;

	return false;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::CanBeShoved( void )
{
	if( (GetTeamNumber() == TEAM_ZOMBIE) && (GetClass() != ZOMBIE_NORMAL) )
	{
		return false;
	}

	if ( IsIncapacitatedRevivable() )
	{
		return false;
	}

	if ( IsPlayingDeathAnim() )
	{
		return false;
	}

	if ( IsHangingFromLedge() )
	{
		return false;
	}

#ifdef GAME_DLL
	if ( IsInvulnerable() )
	{
		return false;
	}
#endif

	if( GetPlayerPositionEntity() )
	{
		// Can't be shoved if something is moving us around.
		return false;
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateCollisionBounds( void )
{
	if ( IsHangingFromLedge() )
	{
		SetCollisionBounds( VEC_HULL_MIN, VEC_HULL_MAX );
	}
	else if ( GetFlags() & FL_DUCKING )
	{
		SetCollisionBounds( VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX );
	}
	else
	{
		// Extend the bbox of the jockey upwards a bit when he's on top of someone's shoulders
		if ( IsJockeyAttacker() )
		{
			SetCollisionBounds( VEC_HULL_MIN, VEC_HULL_MAX + Vector( 0.0f, 0.0f, 32.0f ) );
		}
		else
		{
			SetCollisionBounds( VEC_HULL_MIN, VEC_HULL_MAX );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
CTerrorWeapon* CTerrorPlayer::GetActiveTerrorWeapon() const
{
	return assert_cast< CTerrorWeapon* >( GetActiveWeapon() );
}


//--------------------------------------------------------------------------------------------------------
CTerrorWeapon* CTerrorPlayer::GetTerrorWeapon( CSWeaponID id ) const
{
	int slot = m_weaponIDToIndex[id];
	if ( slot )
	{
		return assert_cast< CTerrorWeapon * >(GetWeapon(slot-1));
	}
	return NULL;
}


//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetRunTopSpeed( void ) const
{
#ifdef GAME_DLL
	return Named::CTerrorPlayer_GetRunTopSpeed.Invoke( [&]() -> float
	{
#endif
	if ( IsGhost() )
	{
		return ZombieGhostSpeed.GetFloat();
	}

	if ( IsObserver() || m_lifeState != LIFE_ALIVE )
	{
		// Player gets speed bonus in observer mode
		return 900;
	}

	float speed = 1;

	if ( IsOnASurvivorTeam() )
	{
		if ( IsTongueVictim() )
		{
			return TongueVictimMaxSpeed.GetFloat();
		}

		if ( IsJockeyVictim() )
		{
			// If you're in the water, just use wade speed, which is already pretty slow
			if ( GetWaterLevel() >= WL_Feet )
			{
				return SURVIVOR_WADE_SPEED;
			}
			else
			{
				// Jockey victims slow down linearly with their health, but bottom out at 60% runspeed
				return ( SURVIVOR_RUN_SPEED * MAX( ZombieJockeyMinMountedSpeed.GetFloat(), ( (float)GetHealth() / (float)GetMaxHealth() ) ) );
			}
		}

		const bool isWading = GetWaterLevel() >= WL_Feet;
		const bool isLimping =  ( GetHealth() + GetHealthBuffer() ) < SurvivorLimpHealth.GetFloat();
		if ( IsAdrenalineActive() )
		{
			// adrenaline gives us full speed running always
			speed = arenaline_run_speed.GetFloat();
		}
		else if ( IsOnFumes() )
		{
			// if "running on fumes", we're really slow		
			speed = SURVIVOR_FUMES_RUN_SPEED;
		}
		else if ( isWading && isLimping )	// if we're limping through water, make sure we don't speed up compared to limping on ground... 
		{
			const float wadeSpeed = CTerrorGameRules::HasPlayerControlledZombies()  ? SURVIVOR_WADE_SPEED_VS : SURVIVOR_WADE_SPEED;
			speed = MIN( SURVIVOR_LIMP_RUN_SPEED, wadeSpeed );
		}
		else if( isWading )
		{
			// Faster than fumes but slower than limping.
			if ( !CTerrorGameRules::HasPlayerControlledZombies() )
			{
				speed = SURVIVOR_WADE_SPEED;
			}
			else
			{
				speed = SURVIVOR_WADE_SPEED_VS;
			}
		}
		else if ( isLimping )
		{
			// if on blue health, we're slow
			speed = SURVIVOR_LIMP_RUN_SPEED;
		}
		else
		{
			// normal survivor run speed
			speed = SURVIVOR_RUN_SPEED;
		}

		if ( GetFOV() < GetDefaultFOV() )
		{
			// We only walk when zoomed in
			speed = MIN( speed, SURVIVOR_WALK_SPEED );
		}
#ifdef GAME_DLL
		if( m_dragTarget.Get() )
		{
			speed *= SurvivorDragSpeedMultiplier.GetFloat();
		}
#endif
	}
	else if (GetTeamNumber() == TEAM_ZOMBIE)
	{
		switch( GetClass() )
		{
		case ZOMBIE_TANK:
			if ( GetCustomAbility() && GetCustomAbility()->GetSpeedOverride() >= 0.0f )
			{
				speed = GetCustomAbility()->GetSpeedOverride();
			}
			else
			{
				if ( CTerrorGameRules::HasPlayerControlledZombies() )
				{
					speed = ZombieTankSpeedVs.GetFloat();
				}
				else
				{
					speed = ZombieTankSpeed.GetFloat();
				}
			}
			break;

		case ZOMBIE_JOCKEY:
			speed = ZombieJockeySpeed.GetFloat();
			break;

		case ZOMBIE_SPITTER:
			speed = ZombieSpitterSpeed.GetFloat();
			break;

		case ZOMBIE_BOOMER:
			speed = ZombieExplodingSpeed.GetFloat();
			if ( m_flStamina > 2500 )
			{
				speed = 1; // we are vomiting, so we can't move
			}
			break;

		case ZOMBIE_SMOKER:
			{
				CTongue *tonguePower = (CTongue *)GetCustomAbility();
				if( tonguePower && tonguePower->IsTongueActive() )
				{
					speed = 1;	// We are sucking someone in, so we can't move
				}
				else if ( m_flStamina > 2500 )
				{
					speed = 1; // we are coughing, so we can't move
				}
				else
				{
					speed = ZombieGasSpeed.GetFloat();
				}
				break;
			}
		
		case ZOMBIE_CHARGER:
			{
				if ( IsPummeling() )
				{
					speed = 1;
				}
				else
				{
					speed = ZombieSpeed.GetFloat();
				}
			}
			break;

		default:
			speed = ZombieSpeed.GetFloat();
			break;
		}
	}

	return speed;
#ifdef GAME_DLL
	}, this );
#endif
}


//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetWalkTopSpeed( void ) const
{
#ifdef GAME_DLL
	return Named::CTerrorPlayer_GetWalkTopSpeed.Invoke( [&]() -> float
	{
#endif
	if ( m_lifeState != LIFE_ALIVE )
		return GetRunTopSpeed();

	if ( IsOnASurvivorTeam() )
	{
		if ( IsTongueVictim() )
			return GetRunTopSpeed();

#ifdef GAME_DLL
		if ( GetStaggerDir() )
			return GetRunTopSpeed();
#endif

		if ( IsAdrenalineActive() )
		{
			return SURVIVOR_WALK_SPEED;
		}
		else if ( IsOnFumes() )
		{
			return SurvivorFumesWalkSpeed.GetFloat();
		}
		else if ( IsGoingToDie() )
		{
			return SurvivorLimpWalkSpeed.GetFloat();
		}
		else
		{
			return SURVIVOR_WALK_SPEED;
		}
	}
	else
	{
		switch ( GetClass() )
		{
		case ZOMBIE_TANK:
			if ( GetCustomAbility() && GetCustomAbility()->GetSpeedOverride() >= 0.0f )
			{
				return GetCustomAbility()->GetSpeedOverride();
			}
			else
			{
				return ZombieHulkWalkSpeed.GetFloat();
			}

		case ZOMBIE_HUNTER:
			return SURVIVOR_WALK_SPEED;

		default:
			return ZombieWalkSpeed.GetFloat();
		}
	}
#ifdef GAME_DLL
	}, this );
#endif
}


//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetCrouchTopSpeed( void ) const
{
#ifdef GAME_DLL
	return Named::CTerrorPlayer_GetCrouchTopSpeed.Invoke( [&]() -> float
	{
#endif
	if ( m_lifeState != LIFE_ALIVE )
		return GetRunTopSpeed();

	if ( GetTeamNumber() == TEAM_ZOMBIE )
		return ZombieCrouchSpeed.GetFloat();

#ifdef GAME_DLL
	if ( GetStaggerDir() )
		return SURVIVOR_RUN_SPEED;
#endif

	return SurvivorCrouchSpeed.GetFloat();
#ifdef GAME_DLL
	}, this );
#endif
}


//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetCrawlTopSpeed( void ) const
{
	return SurvivorCrawlSpeed.GetFloat();
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::CanCrawl( void ) const
{
	return SurvivorAllowCrawling.GetBool(); 
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsCrawling( void ) const
{
	return (IsIncapacitatedOnGround() && (m_nButtons & IN_FORWARD) && CanCrawl()); 
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ItemPostFrame( void )
{
	CBaseAbility *ability = GetCustomAbility();
	if ( ability )
	{
		// Abilities are triggered by edge cases on Attack2.
		if ( m_afButtonPressed & ability->GetButton() )
		{
			ability->OnButtonPressed();
		}

		if( m_afButtonReleased & ability->GetButton() )
		{
			ability->OnButtonReleased();
		}

		// We are also in charge of calling the update on our ability.
		ability->UpdateAbility();
	}

	UpdateStillTimer();

#ifdef CLIENT_DLL
	UpdateFlashlightImpulse();
#endif

#ifdef GAME_DLL
	char const *pchMessageNames[] =
	{
		"Fade",
		"Damage",
	};

	// Only allow one of the above messages per recipient within this scope
	CAutoUserMessageThrottle guard( this, pchMessageNames, ARRAYSIZE( pchMessageNames ) );

	// @HOLDOUT_HACK: Forcing a panel to show up with the price of an item when it's moused over. 
	// Do this staggered and somewhat infrequently since it's just for display purposes and runs a trace.
	if ( IsNetClient() && (gpGlobals->tickcount + entindex()) % TIME_TO_TICKS( 0.25f ) == 0 )
	{
		TraceForBuildableButtonUseEnt();
	}

#endif
	BaseClass::ItemPostFrame();
}


//--------------------------------------------------------------------------------------------------------
// Returns true if we're staggering
bool CTerrorPlayer::IsStaggering( void ) const
{
#ifdef GAME_DLL
	if ( m_iQueuedStaggerType != -1 )
	{
		return true;
	}


	return GetStaggerDir() != NULL;
#else
	// On the client we're staggering if we're playing a stagger animation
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


//--------------------------------------------------------------------------------------------------------
/**
 * Returns the vector we should move if staggering, or NULL
 */
const Vector *CTerrorPlayer::GetStaggerDir( void ) const
{
#ifdef CLIENT_DLL
	if ( !IsStaggering() ) return NULL;
#endif

	// time cap
	if ( m_staggerTimer.IsElapsed() )
	{
		return NULL;
	}

	// distance cap
	if ( m_staggerDist < GetAbsOrigin().DistTo( m_staggerStart ) )
	{
		return NULL;
	}

	return &m_staggerDir.Get();
}


//--------------------------------------------------------------------------------------------------------
/**
* Returns the vector we should move if we've been tugged, or NULL
*/
const Vector *CTerrorPlayer::GetTugDir( void ) const
{
	// time cap
	if ( m_tugTimer.IsElapsed() )
	{
		return NULL;
	}

	// distance cap
	if ( m_tugDist < GetAbsOrigin().DistTo( m_tugStart ) )
	{
		return NULL;
	}

	return &m_tugDir.Get();
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsProgressBarActive( void ) const
{
	if( m_flProgressBarDuration <= 0 )
		return false;	//the old check

	if( !IsA(ZOMBIE_HUNTER) && ( ( m_flProgressBarStartTime + m_flProgressBarDuration ) < gpGlobals->curtime) )
		return false;	// the new safety for a progress bar that was abandoned.

	return true;
}


//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetProgressBarPercent( void ) const
{
	if ( !IsProgressBarActive() )
		return 0.0f;

	if ( m_flProgressBarStartTime + m_flProgressBarDuration < m_flSimulationTime )
		return 1.0f;

	return ( m_flSimulationTime - m_flProgressBarStartTime ) / m_flProgressBarDuration;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::CanPlayerJump( void ) const
{
	// Survivors get their jump turned off from getting punched.
	if ( IsOnASurvivorTeam() && (m_jumpSupressedUntil > gpGlobals->curtime) )
		return false;

	return true;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsExternalViewDesired( Activity activity ) const
{
	switch( activity )
	{
	case ACT_TANK_OVERHEAD_THROW:
	case ACT_TERROR_CHARGERHIT_LAND_SLOW:
		return true;
	}

	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsMotionControlledXY( Activity activity ) const
{
#ifdef GAME_DLL
	return Named::CTerrorPlayer_IsMotionControlledXY.Invoke( [&]() -> bool
	{
#endif
	switch( activity )
	{
		case ACT_TERROR_LEDGE_CLIMB:
		case ACT_TERROR_LEDGE_CLIMB_TO_CROUCH:
		case ACT_TERROR_CLIMB_36_FROM_STAND:
		case ACT_TERROR_CLIMB_38_FROM_STAND:
		case ACT_TERROR_CLIMB_50_FROM_STAND:
		case ACT_TERROR_CLIMB_70_FROM_STAND:
		case ACT_TERROR_CLIMB_115_FROM_STAND:
		case ACT_TERROR_CLIMB_130_FROM_STAND:
		case ACT_TERROR_CLIMB_150_FROM_STAND:
		case ACT_TERROR_CLIMB_166_FROM_STAND:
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
		case ACT_TERROR_TUGGED_FORWARD:
		case ACT_TERROR_TUGGED_BACKWARD:
		case ACT_TERROR_TUGGED_LEFTWARD:
		case ACT_TERROR_TUGGED_RIGHTWARD:
		case ACT_TERROR_HULK_VICTORY:
		case ACT_TERROR_HULK_VICTORY_B:
		case ACT_TERROR_DIE_FROM_STAND:
		case ACT_TERROR_DIE_WHILE_RUNNING:
		case ACT_TERROR_RAGE_AT_ENEMY:
		case ACT_TERROR_RAGE_AT_KNOCKDOWN:
		case ACT_TERROR_HUNTER_POUNCE_KNOCKOFF_L:
		case ACT_TERROR_HUNTER_POUNCE_KNOCKOFF_R:
		case ACT_TERROR_HUNTER_POUNCE_KNOCKOFF_FORWARD:
		case ACT_TERROR_HUNTER_POUNCE_KNOCKOFF_BACKWARD:
			return true;
	}

	return false;
#ifdef GAME_DLL
	}, this, activity );
#endif
}


//--------------------------------------------------------------------------------------------------------
/**
 * Will this activity drive our Z position
 */
bool CTerrorPlayer::IsMotionControlledZ( Activity activity ) const
{
	switch( activity )
	{
		case ACT_TERROR_LEDGE_CLIMB:
		case ACT_TERROR_LEDGE_CLIMB_TO_CROUCH:
		case ACT_TERROR_CLIMB_36_FROM_STAND:
		case ACT_TERROR_CLIMB_38_FROM_STAND:
		case ACT_TERROR_CLIMB_50_FROM_STAND:
		case ACT_TERROR_CLIMB_70_FROM_STAND:
		case ACT_TERROR_CLIMB_115_FROM_STAND:
		case ACT_TERROR_CLIMB_130_FROM_STAND:
		case ACT_TERROR_CLIMB_150_FROM_STAND:
		case ACT_TERROR_CLIMB_166_FROM_STAND:
			return true;
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetCurrentPushDistance( void ) const
{
	CBaseEntity *pushEntity = GetPushEntity();
	if ( !pushEntity )
		return 0.0f;

	Vector testPos = GetAbsOrigin();
	Vector point;
	pushEntity->CollisionProp()->CalcNearestPoint( testPos, &point );

	return testPos.DistTo( point );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Allow bots etc to use slightly different solid masks
 * TERROR: zombies and survivors use different clipbrushes, not bots vs humans
 */
unsigned int CTerrorPlayer::PlayerSolidMask( bool brushOnly ) const
{
	bool isZombie = GetTeamNumber() == TEAM_ZOMBIE;
	bool isBot = IsBot();

	if ( brushOnly )
	{
		if ( isZombie )
		{
			if ( isBot )
				return MASK_ZOMBIESOLID_BRUSHONLY ;
			else
				return MASK_ZOMBIESOLID_BRUSHONLY | CONTENTS_PZ;
		}
		else
		{
			return MASK_SURVIVORSOLID_BRUSHONLY;
		}
	}
	else
	{
		if ( isZombie )
		{
			if ( isBot )
				return MASK_ZOMBIESOLID;
			else
				return MASK_ZOMBIESOLID | CONTENTS_PZ;
		}
		else
		{
			return MASK_SURVIVORSOLID;
		}
	}
}

bool CTerrorPlayer::IsAbleToAutoCenterOnLadders( void ) const
{
	if ( !IsBot() && GetTeamNumber() == TEAM_ZOMBIE )
		return false;

	return BaseClass::IsAbleToAutoCenterOnLadders();
}


//--------------------------------------------------------------------------------------------------------
CPropMountedGun *CTerrorPlayer::GetMountedGun( void ) const 
{
	if ( IsUsingMountedGun() )
	{
		return dynamic_cast< CPropMountedGun * >( GetUseEntity() );
	}

	return NULL;
}


//--------------------------------------------------------------------------------------------------------
CBaseMountedWeapon *CTerrorPlayer::GetMountedWeapon( void ) const 
{
	if ( IsUsingMountedWeapon() )
	{
		return dynamic_cast< CBaseMountedWeapon * >( GetUseEntity() );
	}

	return NULL;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsGhost( void ) const
{
	return m_isGhost;
}


//--------------------------------------------------------------------------------------------------------
int CTerrorPlayer::GetGhostPausedSpawnState( void ) const
{
	return m_ghostSpawnState & GHOST_SPAWN_PAUSED_MASK;
}


//--------------------------------------------------------------------------------------------------------
int CTerrorPlayer::GetGhostLocationSpawnState( void ) const
{
	return m_ghostSpawnState & GHOST_SPAWN_LOCATION_MASK;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsReadyToShove( void )
{
	if ( m_flNextShoveTime == 0.0f )
		return true;

	return ( m_flNextShoveTime < gpGlobals->curtime );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::SetNextShoveTime( float flNextShoveTime )
{
	if ( m_flNextShoveTime < flNextShoveTime )
	{
		m_flNextShoveTime = flNextShoveTime;
	}
}

//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetNextShoveTime( void )
{
	return m_flNextShoveTime;
}

//--------------------------------------------------------------------------------------------------------
int CTerrorPlayer::GetShovePenalty( void )
{
	return m_iShovePenalty;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::SetShovePenalty( int iShovePenalty )
{
	m_iShovePenalty = iShovePenalty;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::PlayWadeSound( void )
{
	if ( IsGhost() )
		return;

	BaseClass::PlayWadeSound();
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsAutoCrouchEnabled( void ) const
{
	return m_isAutoCrouchEnabled || IsBot();
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsAutoCrouched( void ) const
{
	const float AutoCrouchDuration = 0.75f;
	return m_autoCrouchTimer.HasStarted() && m_autoCrouchTimer.GetElapsedTime() < AutoCrouchDuration;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnAutoCrouch( void )
{
	m_autoCrouchTimer.Start();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnCrouched( void )
{
	CBaseAbility *ability = GetCustomAbility();
	if ( ability )
	{
		ability->OnCrouched();
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnCrouchStart( void )
{
	CBaseAbility *ability = GetCustomAbility();
	if ( ability )
	{
		ability->OnCrouchStart();
	}
}


//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetIdealViewDistance( void ) const
{
#ifdef CLIENT_DLL
	float idealOffset = ZombieViewDistance.GetFloat();
#else
	float idealOffset = 0.0f;
#endif

	Activity mainActivity = GetMainActivity();
	if ( IsHangingFromLedge() )
	{
		idealOffset = -64.0f;
	}
	else if ( IsHangingFromTongue() )
	{
		idealOffset = -100.0f;
	}
	else if ( IsDraggingFromTongueParalyzed() )
	{
		idealOffset = -100.0f;
	}
	else if ( IsPouncing() )
	{
		idealOffset = -86.0f;
	}
	else if ( IsPounceVictim() || IsPummelVictim() )
	{
		idealOffset = -86.0f;
	}
	else if ( IsJockeyVictim() || IsJockeyAttacker() )
	{
#ifdef CLIENT_DLL
		if ( gpGlobals->curtime > m_fJockeyAttachTime )
#endif
		{
			idealOffset = -86.0f;
		}
	}
	else if ( IsPummelVictim() || IsPummeling() )
	{
		idealOffset = -86.0f;
	}
	else if ( IsCarryVictim() || mainActivity == ACT_TERROR_SLAMMED_WALL || mainActivity == ACT_TERROR_SLAMMED_GROUND )
	{
		idealOffset = -240.0f;	
	}
	else if ( mainActivity == ACT_TERROR_POUNCED_TO_STAND )
	{
		idealOffset = -86.0f;
	}
	else if ( IsIncapacitated() && IsA( ZOMBIE_TANK ) )
	{
		// Bigger, so zoom back more
		idealOffset = -128.0f;
	}
	else if ( GetStaggerDir() != NULL && GetTeamNumber() == TEAM_ZOMBIE )
	{
		idealOffset = -64.0f;
	}
	else if ( IsPerformingActionOnSomeoneElse() )
	{
		idealOffset = GetCurrentUseAction() != USE_ACTION_TIMED_BUTTON ? -128.0f : -86.0f;
	}
	else if ( IsPerformingActionOnSelf() || IsRevivingSomeone() )
	{
		idealOffset = -64.0f;
	}
	else if ( IsA( ZOMBIE_SMOKER ) )
	{
		const CTongue *tongue = dynamic_cast< const CTongue * >(GetCustomAbility());
		if ( tongue && tongue->IsTongueThirdPerson() )
		{
			idealOffset = -64.0f;
		}
	}
	else if ( IsA( ZOMBIE_BOOMER ) )
	{
		if( GetVariantType() == VARIANT_BOOMER_LEAKER && GetCustomAbility() && GetCustomAbility()->IsActive() )
		{
			idealOffset = -128.0f;
		}
	}
	else if ( IsA( ZOMBIE_HUNTER ) )
	{

	}
	else if ( IsA( ZOMBIE_CHARGER ) )
	{
		// If we're a charger that is charging, then show from a chase cam.
		// Also do so if we're pummeling someone.
		if( (GetCustomAbility() && GetCustomAbility()->IsActive()) )
		{
			idealOffset = -240.0f;
		}
		else if( IsPummeling() )
		{
			idealOffset = -128.0f;
		}
	}
	else if ( IsMotionControlledXY( GetMainActivity() ) || IsExternalViewDesired( GetMainActivity() ) )
	{
		if ( IsA( ZOMBIE_TANK ) )
		{
			// Bigger, so zoom back more
			idealOffset = -96.0f;
		}
		else
		{
			idealOffset = -64.0f;
		}
	}
	else if ( m_TimeForceExternalView > gpGlobals->curtime )
	{
		// All other reasons for external camera view trump this one.
		idealOffset = -128.0f;
	}

	return idealOffset;
}


//--------------------------------------------------------------------------------------------------------
class CTraceFilterViewOffset : public CTraceFilterNoNPCsOrPlayer
{
public:
	CTraceFilterViewOffset( const IHandleEntity *passentity, int collisionGroup )
		: CTraceFilterNoNPCsOrPlayer( passentity, collisionGroup )
	{
	}

	virtual bool ShouldHitEntity( IHandleEntity *pServerEntity, int contentsMask )
	{
		if ( CTraceFilterNoNPCsOrPlayer::ShouldHitEntity( pServerEntity, contentsMask ) )
		{
			CBaseEntity *pEntity = EntityFromEntityHandle( pServerEntity );
			if ( pEntity && pEntity->MyCombatWeaponPointer() )
				return false;

			return true;
		}

		return false;
	}
};


//--------------------------------------------------------------------------------------------------------
float CalcForwardViewOffset( const QAngle &angles, bool isPounceVictim )
{
	QAngle eyeAngles( angles );

	// Offset the view N units along the forward 2D dir, based on pitch.
	// This keeps the view on the centered eye position most of the time,
	// but moves it forward when you look down, so you're not clipping
	// through the model.
	if ( eyeAngles[PITCH] > 180.0f )
		eyeAngles[PITCH] -= 360.0f;

	const float downOffset = ViewOffsetDown.GetFloat();
	const float flatOffset = ViewOffsetForward.GetFloat();
	float upOffset = ViewOffsetUp.GetFloat();
	if ( isPounceVictim )
	{
		upOffset = -32.0f;
	}

	float offset = flatOffset;
	if ( eyeAngles[PITCH] > 0.0f )
	{
		// looking down
		float frac = eyeAngles[PITCH]/90.0f;
		offset = downOffset * frac + flatOffset * (1.0f - frac);
	}
	else if ( eyeAngles[PITCH] < 0.0f )
	{
		// looking up
		float frac = -eyeAngles[PITCH]/90.0f;
		offset = upOffset * frac + flatOffset * (1.0f - frac);
	}

	return offset;
}


//--------------------------------------------------------------------------------------------------------
Vector CalcLeanViewOffset( const Vector &origin, const QAngle &angles, float zOffset, bool isPounceVictim )
{
	const float eyeSpacing = 16.0f;	// need this much space around the eye in case we lean out past the bbox
	const float eyeSpacingZ = 6.0f;
	static Vector WALL_MIN( -eyeSpacing,-eyeSpacing,-eyeSpacingZ );
	static Vector WALL_MAX(  eyeSpacing, eyeSpacing, eyeSpacingZ );

	Vector viewOffset( 0, 0, zOffset );
	if ( !ViewOffset.GetBool() )
		return viewOffset;

	// Offset the view N units along the forward 2D dir, based on pitch.
	// This keeps the view on the centered eye position most of the time,
	// but moves it forward when you look down, so you're not clipping
	// through the model.
	QAngle yawAngles( angles );
	yawAngles[PITCH] = 0;
	Vector forward;
	AngleVectors( yawAngles, &forward );
	forward.NormalizeInPlace();

	float offset = CalcForwardViewOffset( angles, isPounceVictim );
	forward *= offset;
	forward.z = 0.0f;

	trace_t trace;
	CTraceFilterViewOffset filter( NULL, COLLISION_GROUP_NONE );
	UTIL_TraceHull( origin + viewOffset, origin + viewOffset + forward, WALL_MIN, WALL_MAX, MASK_L4D_VISION | CONTENTS_OPAQUE | CONTENTS_GRATE | CONTENTS_WINDOW, &filter, &trace );
	viewOffset = trace.endpos - origin;

	return viewOffset;
}


//--------------------------------------------------------------------------------------------------------
const Vector& GetPlayerViewOffset( CTerrorPlayer *player, bool ducked )
{
	// Preserve x & y
	static Vector crouchedView;
	static Vector standingView;

	if ( player->IsUsingMountedWeapon() )
	{
		if ( ducked )
		{
			crouchedView = player->GetViewOffset();
			return crouchedView;
		}
		else
		{
			standingView = player->GetViewOffset();
			return standingView;
		}
	}

	if ( ducked && !player->IsIncapacitated() )
	{
		crouchedView = player->GetViewOffset();
		crouchedView.z = VEC_DUCK_VIEW.z;
		return crouchedView;
	}

	standingView = player->GetViewOffset();

	if ( player->IsIncapacitatedOnGround() )
	{
		float incapEyeheight = SurvivorIncapacitatedEyeHeight.GetFloat();
		float duckEyeheight = VEC_DUCK_VIEW.z;

		float targetPercent = player->GetProgressBarPercent();
		standingView.z = duckEyeheight * targetPercent + incapEyeheight * (1-targetPercent);
		return standingView;
	}

	standingView.z = VEC_VIEW.z;
	return standingView;
}

//--------------------------------------------------------------------------------------------------------
Vector CTerrorPlayer::UpdateViewOffset( const Vector &playerOrigin, const QAngle &eyeAngles )
{
	Vector viewOffset = GetViewOffset();
	viewOffset.x = viewOffset.y = 0.0f;

	CBaseMountedWeapon *pMountedWeapon = GetMountedWeapon();
	if ( pMountedWeapon != NULL )
	{
		const float DepressedEyeHeight = 62.0f;
		const float LevelEyeHeight = 54.0f;

		float eyePitch = eyeAngles[PITCH];
		if ( eyePitch > 180.0f )
			eyePitch -= 360.0f;

		float eyeHeight = LevelEyeHeight;
		if ( eyePitch > 0 )
		{
			float percent = eyePitch / 90.0f;
			eyeHeight = DepressedEyeHeight * percent + LevelEyeHeight * ( 1.0f - percent );
		}

		Vector minigunPos = pMountedWeapon->EyePosition();

		// Minigun eyepos needs to be rotated on the escape vehicle (helicopter banks etc)
		Vector idealOffset( 0, 0, eyeHeight );
		QAngle minigunAngles = pMountedWeapon->GetAbsAngles();
		VectorRotate( idealOffset, minigunAngles, viewOffset );

		viewOffset.x += minigunPos.x - playerOrigin.x;
		viewOffset.y += minigunPos.y - playerOrigin.y;

		return viewOffset;
	}
	else if ( IsAlive() && IsHangingFromLedge() )
	{
		viewOffset.z = SurvivorHangingEyeHeight.GetFloat();
	}
	else if ( IsAlive() && IsHangingFromTongue() )
	{
		viewOffset.z = SurvivorHangingFromTongueEyeHeight.GetFloat();
	}
	else if ( IsIncapacitated() )
	{
		viewOffset.z = GetPlayerViewOffset( this, false ).z;
	}
	else if ( IsPounceVictim() )
	{
		viewOffset.z = SurvivorPounceVictimEyeHeight.GetFloat();
	}
	else if ( IsJockeyVictim() )
	{
#ifdef CLIENT_DLL
		if ( gpGlobals->curtime > m_fJockeyAttachTime ) 
		{
			viewOffset.z = SurvivorPounceVictimEyeHeight.GetFloat();
		}
		else
		{
			viewOffset.z = VEC_VIEW.z;
		}
#endif
	}
	else if ( IsAlive() && !IsEFlagSet( EFL_NOCLIP_ACTIVE ) )
	{
		if ( !IsDucking() )
		{
			if ( ( GetFlags() & FL_DUCKING ) == 0 && !IsDucked() )
			{
				viewOffset.z = VEC_VIEW.z;
			}
			else if ( IsDucked() )
			{
				viewOffset.z = VEC_DUCK_VIEW.z;
			}
		}
	}
	else if ( IsAlive() )
	{
		if ( viewOffset.z < VEC_VIEW.z )
		{
			viewOffset.z = VEC_VIEW.z;
		}
	}

	if ( !IsAlive() )
	{
		if ( GetObserverMode() == OBS_MODE_ROAMING )
		{
			return VEC_DEAD_VIEWHEIGHT;
		}
		else
		{
			return viewOffset;
		}
	}

	viewOffset = CalcLeanViewOffset( playerOrigin, eyeAngles, viewOffset.z, IsPounceVictim() );
	return viewOffset;
}


//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetScrimmageSphereRadius( void ) const
{
	float radius = m_scrimmageSphereInitialRadius;
	if ( m_scrimmageStartTime <= 0.0f )
		return radius;

	float decayTime = gpGlobals->curtime - m_scrimmageStartTime - ZombieScrimmageCreepDelay.GetFloat();
	if (decayTime <= 0 )
		return radius;

	float decayAmount = decayTime * ZombieScrimmageCreepRate.GetFloat();
	radius -= decayAmount;
	radius = MAX( 10, radius );

	return radius;
}


//--------------------------------------------------------------------------------------------------------
const Vector &CTerrorPlayer::GetScrimmageSphereCenter( void ) const
{
	return m_scrimmageSphereCenter;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::CanUseWeapon( CSWeaponID weaponID ) const
{
	CCSWeaponInfo *pWeaponInfo = GetWeaponInfo( weaponID );
	if ( !pWeaponInfo )
	{
		// It's a 'fake' weapon id. allow it
		return true;
	}

	int iTeam = GetTeamNumber();
	if ( IsOnASurvivorTeam() )
		iTeam = TEAM_SURVIVOR;	// allow TEAM_L4D1_SURVIVOR to use TEAM_SURVIVOR weapons

	if ( pWeaponInfo->m_iTeam != TEAM_UNASSIGNED && pWeaponInfo->m_iTeam != iTeam )
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsZoomed( void )
{
	return GetFOV() != GetDefaultFOV();
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsPlayingDeathAnim( void ) const
{
	return GetMainActivity() == ACT_TERROR_DIE_FROM_STAND || GetMainActivity() == ACT_TERROR_DIE_WHILE_RUNNING;
}


//--------------------------------------------------------------------------------------------------------
const char *CTerrorPlayer::GetCharacterDisplayName()
{
	if ( IsOnASurvivorTeam() )
	{
		return SurvivorCharacterDisplayName( GetCharacter() );
	}
	else
	{
		return ZombieClassName( GetClass() );
	}
}

extern CBaseEntity *FindPickerEntityClass( CBasePlayer *pPlayer, char *classname );

#ifdef GAME_DLL

extern ConVar ZombieJockeyControlVariance;
extern ConVar ZombieJockeyControlMin;
extern ConVar ZombieJockeyControlMax;

CON_COMMAND_F( jockey, "Giddyup.", FCVAR_CHEAT )
{
	CTerrorPlayer *pPlayer = (CTerrorPlayer *)UTIL_GetCommandClient();
	CTerrorPlayer *pTarget = (CTerrorPlayer *)( FindPickerEntityClass( pPlayer, "player" ) );
	
	if ( ( pTarget == NULL ) || ( pTarget->GetTeamNumber() != TEAM_SURVIVOR ) ) return;

	pTarget->SetJockeyAttacker( pPlayer );
	pPlayer->SetJockeyVictim( pTarget );
}

CON_COMMAND_F( jockeyme, "Giddyup.", FCVAR_CHEAT )
{
	CTerrorPlayer *pPlayer = (CTerrorPlayer *)UTIL_GetCommandClient();
	CTerrorPlayer *pTarget = (CTerrorPlayer *)( FindPickerEntityClass( pPlayer, "player" ) );

	if ( ( pTarget == NULL ) || ( pTarget->GetTeamNumber() != TEAM_SURVIVOR ) ) return;

	pPlayer->SetJockeyAttacker( pTarget );
	pTarget->SetJockeyVictim( pPlayer );
}

extern ConVar ZombieJockeyStaggerAmount;

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::AddJockeyContribution( float *pForwardSpeed, float *pStrafeSpeed )
{
	CTerrorPlayer *pJockey = GetJockeyAttacker();

	if ( pJockey == NULL ) 
		return;

	float eyeRad = DEG2RAD( EyeAngles()[YAW] );
	float sinYaw = sin( eyeRad );
	float cosYaw = cos( eyeRad );

	float jockeyForward = cosYaw * pJockey->m_jockeyForwardMove + sinYaw * pJockey->m_jockeySideMove;
	float jockeySide = cosYaw * -pJockey->m_jockeySideMove + sinYaw * pJockey->m_jockeyForwardMove;

	if ( pJockey->IsBot() )
	{
		jockeyForward = pJockey->m_jockeyForwardMove;
		jockeySide = pJockey->m_jockeySideMove;
	}

	//Msg( " jm: %2.2f %2.2f, jfs: %2.2f %2.2f\n", pJockey->m_jockeyForwardMove, pJockey->m_jockeySideMove, jockeyForward, jockeySide );

	// Normalize the jockey's desired movement
	float jockeyLen = sqrt ( ( jockeyForward * jockeyForward ) + (jockeySide * jockeySide ) );
	if ( jockeyLen > 0.001f )
	{
		jockeyForward /= jockeyLen;
		jockeySide /= jockeyLen;
	}

	float fScaledSinVal = ( sin( pJockey->m_jockeyStaggerValues.z ) * ZombieJockeyControlVariance.GetFloat() ) / 2.0f;
	float fHealthFraction = (float)GetHealth() / (float)GetMaxHealth();

	float fBlendAmount = ZombieJockeyControlMin.GetFloat() + ( ( ZombieJockeyControlMax.GetFloat() - ZombieJockeyControlMin.GetFloat() ) * ( 1.0f - fHealthFraction ) ) + fScaledSinVal;

	fBlendAmount = MIN( 1.0f, fBlendAmount );
	fBlendAmount = MAX( 0.0f, fBlendAmount );

	//Msg( "BlendAmount: %2.2f\n", fBlendAmount );

	float fMyForward = *pForwardSpeed / 250.0f; //cl_forwardspeed.GetFloat();
	float fMySide = *pStrafeSpeed / 250.0f; //cl_sidespeed.GetFloat();

	// Normalize our desired movement
	float fMyLen = sqrt ( ( fMyForward * fMyForward ) + ( fMySide * fMySide ) );
	if ( fMyLen > 0.001f )
	{
		fMyForward /= fMyLen;
		fMySide /= fMyLen;
	}

	*pForwardSpeed = ( jockeyForward * fBlendAmount ) + ( fMyForward * ( 1.0f - fBlendAmount ) );
	*pStrafeSpeed = ( jockeySide * fBlendAmount ) + ( fMySide * ( 1.0f - fBlendAmount ) );

	*pForwardSpeed *= 250.0f; //cl_forwardspeed.GetFloat();
	*pStrafeSpeed *= 250.0f; //cl_sidespeed.GetFloat();

	*pForwardSpeed += ( cos( pJockey->m_jockeyStaggerValues.x ) * ZombieJockeyStaggerAmount.GetFloat() );
	*pStrafeSpeed += ( cos( pJockey->m_jockeyStaggerValues.y ) * ZombieJockeyStaggerAmount.GetFloat() );

	//Msg( "Jockey: %02d%, Survivor: %02d% (m: %2.2f/%2.2f, j:%2.2f/%2.2f, resulting: %2.2f/%2.2f)\n", (int)(fBlendAmount * 100.0f), (int)( ( 1.0f - fBlendAmount ) * 100.0f ), fMyForward, fMySide, jockeyForward, jockeySide, *pForwardSpeed, *pStrafeSpeed );

	//Msg( "Net eye angles: %2.2f (%2.2f %2.2f), blend: %2.2f\n", EyeAngles()[YAW] - pJockey->m_jockeyYaw, sinYaw, cosYaw, fBlendAmount );
	//Msg( "speed: %2.2f %2.2f\n", *pForwardSpeed, *pStrafeSpeed );
}

#endif

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::AvoidPlayers( CUserCmd *pCmd )
{
	// Don't test if the player doesn't exist or is dead.
	if ( IsAlive() == false )
		return;

	if ( !IsAbleToAvoidTeammates() )
		return;

	if ( GetPlayerAnimState()->IsHealing() )
		return;

	if ( IsPounceVictim() )
		return;

	if ( IsPummelVictim() )
		return;

	if ( IsJockeyAttacker() || IsJockeyVictim() )
		return;

	if ( IsIncapacitatedRevivable() )
		return;

	//Don't do player push as a ghost.
	if ( IsGhost() == true )
		return;

	CTeam *pTeam = ( CTeam * )GetTeam();
	if ( !pTeam )
		return;

	// Up vector.
	static Vector vecUp( 0.0f, 0.0f, 1.0f );

	Vector vecPlayerCenter = GetAbsOrigin();
	Vector vecPlayerMin = GetPlayerMins();
	Vector vecPlayerMax = GetPlayerMaxs();
	float flZHeight = vecPlayerMax.z - vecPlayerMin.z;
	vecPlayerCenter.z += 0.5f * flZHeight;
	VectorAdd( vecPlayerMin, vecPlayerCenter, vecPlayerMin );
	VectorAdd( vecPlayerMax, vecPlayerCenter, vecPlayerMax );

	// Find an intersecting player or object.
	CTerrorPlayer *pIntersectPlayer = NULL;
	float flAvoidRadius = 0.0f;

	Vector vecAvoidCenter, vecAvoidMin, vecAvoidMax;
	for ( int i = 0; i < pTeam->GetNumPlayers(); ++i )
	{
		CTerrorPlayer *pAvoidPlayer = static_cast< CTerrorPlayer * >( pTeam->GetPlayer( i ) );
		if ( pAvoidPlayer == NULL )
			continue;

		// Is the avoid player me?
		if ( pAvoidPlayer == this )
			continue;

		// Don't check incapacitated players
 		if ( pAvoidPlayer->IsIncapacitatedRevivable() )
 			continue;

		if ( pAvoidPlayer->IsGhost() )
			continue;

#ifdef CLIENT_DLL
		// Check to see if the avoid player is dormant.
		if ( pAvoidPlayer->IsDormant() )
			continue;
#endif

		// Is the avoid player solid?
		if ( pAvoidPlayer->IsSolidFlagSet( FSOLID_NOT_SOLID ) )
			continue;

		Vector t1, t2;

		vecAvoidCenter = pAvoidPlayer->GetAbsOrigin();
		vecAvoidMin = pAvoidPlayer->GetPlayerMins();
		vecAvoidMax = pAvoidPlayer->GetPlayerMaxs();
		flZHeight = vecAvoidMax.z - vecAvoidMin.z;
		vecAvoidCenter.z += 0.5f * flZHeight;
		VectorAdd( vecAvoidMin, vecAvoidCenter, vecAvoidMin );
		VectorAdd( vecAvoidMax, vecAvoidCenter, vecAvoidMax );

		if ( IsBoxIntersectingBox( vecPlayerMin, vecPlayerMax, vecAvoidMin, vecAvoidMax ) )
		{
			// Need to avoid this player.
			if ( !pIntersectPlayer )
			{
				pIntersectPlayer = pAvoidPlayer;
				break;
			}
		}
	}

	// Anything to avoid?
	if ( !pIntersectPlayer )
	{
		return;
	}

	// Don't allow bots to push around players.
	if ( !IsBot() && pIntersectPlayer->IsBot() )
		return;

	// If a bot is in a player, in order to avoid clipping place issues from happening often push the bots a little harder.
	bool bPushScale = ( IsBot() && !pIntersectPlayer->IsBot() );

	// Calculate the push strength and direction.
	Vector vecDelta;

	// Avoid a player.
	VectorSubtract( pIntersectPlayer->WorldSpaceCenter(), vecPlayerCenter, vecDelta );

	Vector vRad = pIntersectPlayer->WorldAlignMaxs() - pIntersectPlayer->WorldAlignMins();
	vRad.z = 0;

	flAvoidRadius = vRad.Length();

	float flPushStrength = RemapValClamped( vecDelta.Length(), flAvoidRadius, 0, 0, player_max_separation_force.GetInt() ); //flPushScale;
	if ( bPushScale )
	{
		flPushStrength *= sb_pushscale.GetFloat();
	}

	//Msg( "PushScale = %f\n", flPushStrength );

	// Check to see if we have enough push strength to make a difference.
	if ( flPushStrength < 0.01f )
		return;

	Vector vecPush;
	if ( GetAbsVelocity().Length2DSqr() > 0.1f )
	{
		Vector vecVelocity = GetAbsVelocity();
		vecVelocity.z = 0.0f;
		CrossProduct( vecUp, vecVelocity, vecPush );
		VectorNormalize( vecPush );
	}
	else
	{
		// We are not moving, but we're still intersecting.
		QAngle angView = pCmd->viewangles;
		angView.x = 0.0f;
		AngleVectors( angView, NULL, &vecPush, NULL );
	}

	// Move away from the other player.
	Vector vecSeparationVelocity;
	if ( vecDelta.Dot( vecPush ) < 0 )
	{
		vecSeparationVelocity = vecPush * flPushStrength;
	}
	else
	{
		vecSeparationVelocity = vecPush * -flPushStrength;
	}

	// Don't allow the max push speed to be greater than the max player speed.
	float flMaxPlayerSpeed = MaxSpeed();
	float flCropFraction = 1.33333333f;

	if ( ( GetFlags() & FL_DUCKING ) && ( GetGroundEntity() != NULL ) )
	{	
		flMaxPlayerSpeed *= flCropFraction;
	}	

	float flMaxPlayerSpeedSqr = flMaxPlayerSpeed * flMaxPlayerSpeed;

	if ( vecSeparationVelocity.LengthSqr() > flMaxPlayerSpeedSqr )
	{
		vecSeparationVelocity.NormalizeInPlace();
		VectorScale( vecSeparationVelocity, flMaxPlayerSpeed, vecSeparationVelocity );
	}

	QAngle vAngles = pCmd->viewangles;
	vAngles.x = 0;
	Vector currentdir;
	Vector rightdir;

	AngleVectors( vAngles, &currentdir, &rightdir, NULL );

	Vector vDirection = vecSeparationVelocity;

	VectorNormalize( vDirection );

	// Don't avoid off of ledges
	const float DropCheckDistance = 20.0f; // don't let us get within this far of falling off.  HalfHumanWidth = 16, but isn't available to the client...
	trace_t result;
	CTraceFilterNoNPCsOrPlayer filter( NULL, COLLISION_GROUP_PLAYER_MOVEMENT );
	UTIL_TraceHull( GetAbsOrigin() + vDirection * DropCheckDistance,
		GetAbsOrigin() + Vector( 0, 0, -m_Local.m_flStepSize ) + vDirection * DropCheckDistance,
		GetPlayerMins(),
		GetPlayerMaxs(),
		PlayerSolidMask(),
		&filter,
		&result );
	if ( !result.DidHit() )
	{
		return;
	}

	float fwd = currentdir.Dot( vDirection );
	float rt = rightdir.Dot( vDirection );

	float forward = fwd * flPushStrength;
	float side = rt * flPushStrength;

	//Msg( "fwd: %f - rt: %f - forward: %f - side: %f\n", fwd, rt, forward, side );

	pCmd->forwardmove	+= forward;
	pCmd->sidemove		+= side;

	// Clamp the move to within legal limits, preserving direction. This is a little
	// complicated because we may have different limits for forward, back, and side

	//Msg( "PRECLAMP: forwardmove=%f, sidemove=%f\n", pCmd->forwardmove, pCmd->sidemove );

	float flForwardScale = 1.0f;
	if ( pCmd->forwardmove > fabs( cl_forwardspeed.GetFloat() ) )
	{
		flForwardScale = fabs( cl_forwardspeed.GetFloat() ) / pCmd->forwardmove;
	}
	else if ( pCmd->forwardmove < -fabs( cl_backspeed.GetFloat() ) )
	{
		flForwardScale = fabs( cl_backspeed.GetFloat() ) / fabs( pCmd->forwardmove );
	}

	float flSideScale = 1.0f;
	if ( fabs( pCmd->sidemove ) > fabs( cl_sidespeed.GetFloat() ) )
	{
		flSideScale = fabs( cl_sidespeed.GetFloat() ) / fabs( pCmd->sidemove );
	}

	float flScale = MIN( flForwardScale, flSideScale );
	pCmd->forwardmove *= flScale;
	pCmd->sidemove *= flScale;

	//Msg( "Pforwardmove=%f, sidemove=%f\n", pCmd->forwardmove, pCmd->sidemove );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::MakeTracer( const Vector &vecTracerSrc, const trace_t &tr, int iTracerType )
{
	CTerrorWeapon *pWeapon = GetActiveTerrorWeapon();
	if ( pWeapon )
	{
		if ( pWeapon->HasUpgrade( UPGRADE_WEAPON_INCENDIARY_AMMO ) )
		{
			iTracerType = TRACER_INCENDIARY;
		}
		else if ( pWeapon->HasUpgrade( UPGRADE_WEAPON_EXPLOSIVE_AMMO ) )
		{
			iTracerType = TRACER_EXPLOSIVE;
		}
	}

	if ( GetActiveWeapon() )
	{
		GetActiveWeapon()->MakeTracer( vecTracerSrc, tr, iTracerType );
		return;
	}

	BaseClass::MakeTracer( vecTracerSrc, tr, iTracerType );
}


//--------------------------------------------------------------------------------------------------------
// Returns true if we're being held helpless (dominated) by the attack of one of the special infected
//--------------------------------------------------------------------------------------------------------
 bool CTerrorPlayer::IsDominatedBySpecialInfected( void ) const
{
#ifdef GAME_DLL
	return Named::CTerrorPlayer_IsDominatedBySpecialInfected.Invoke( [&]() -> bool
	{
#endif
	if ( IsPummelVictim() )
		return true;

	if ( IsPounceVictim() )
		return true;

	if ( IsTongueVictim() )
		return true;

	if ( IsJockeyVictim() )
		return true;

	if ( IsCarryVictim() )
		return true;

	return false;
#ifdef GAME_DLL
	}, this );
#endif
}

 //--------------------------------------------------------------------------------------------------------
 // Without caring HOW we are dominated, provide a pointer to the special infected which has us dominated
 //--------------------------------------------------------------------------------------------------------
 CTerrorPlayer *CTerrorPlayer::GetSpecialInfectedDominatingMe( void )
 {
	 Assert( IsOnASurvivorTeam() );

	 if ( IsPummelVictim() )
		 return GetPummelAttacker();

	 if ( IsPounceVictim() )
		 return GetPounceAttacker();

	 if ( IsTongueVictim() )
		 return GetTongueOwner();

	 if ( IsJockeyVictim() )
		 return GetJockeyAttacker();

	 if ( IsCarryVictim() )
		 return GetCarryAttacker();

	 return NULL;
 }


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsAdrenalineActive( void ) const
{
	return m_bAdrenalineActive;
}

//-----------------------------------------------------------------------------
bool CTerrorPlayer::WeaponHasInfiniteAmmo( CBaseCombatWeapon *pWeapon )
{
	if ( pWeapon->GetSlot() == WEAPON_SLOT_PRIMARY && sv_infinite_primary_ammo.GetBool() )
		return true;

	return BaseClass::WeaponHasInfiniteAmmo( pWeapon );
}
