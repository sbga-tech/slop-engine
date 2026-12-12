// TerrorGamemovement.cpp
// Player movement for Terror
// Copyright (c) 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#ifdef GAME_DLL
#include "zoneswitches.h"
#endif
#include "terrorgamemovement.h"
#include "cs_gamerules.h"
#include "in_buttons.h"
#include "movevars_shared.h"
#include "weapons/hunterclaw.h"
#include "collisionutils.h"
#include "debugoverlay_shared.h"
#include "sharedfunctorutils.h"

#include "weapon_csbase.h"
#include "terror/terrorshared.h"
#include "abilities/baseability.h"
#include "abilities/tongue.h"
#include "func_simpleladder.h"
#include "fmtstr.h"
#include "terroractivities.h"
#include "transitioningplayer.h"
#include "terrorgamerules.h"

#ifdef CLIENT_DLL
	#include "weapons/mountedgunclient.h"
	#include "c_playerresource.h"
	#include "engine/ivdebugoverlay.h"
	#include "clientfunctorutils.h"
	#include "c_func_elevator.h"
	#include "zombiebot/clientinfected.h"
#else
	#include "escaperoute.h"
	#include "weapons/mountedgunserver.h"
	#include "keyvalues.h"

	#include "func_break.h"
	#include "func_breakablesurf.h"
	#include "zombiebot/infected/infected.h"
	#include "functorutils.h"
	#include "terrorfunctorutils.h"
	#include "func_elevator.h"
	#include "ai_basenpc.h"
	#include "nextbotinterface.h"
#endif

#include "datacache/imdlcache.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"



//--------------------------------------------------------------------------------------------------------
ConVar ZombieAvoidTeammates( "z_avoidteammates", "1", FCVAR_REPLICATED | FCVAR_CHEAT  );
ConVar ZombieAvoidForce( "z_avoidforce", "2500", FCVAR_REPLICATED | FCVAR_CHEAT  );

ConVar ZombieGhostFriction( "z_ghost_friction", "1.5", FCVAR_REPLICATED );

ConVar ZombieLungeUp( "z_lunge_up", "200", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar ZombiePlayerLungeUp( "z_player_lunge_up", "150", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar ZombieHunterGroundNormal( "z_hunter_ground_normal", "0.2", FCVAR_REPLICATED | FCVAR_CHEAT );

ConVar ZombieHulkWalkSpeed( "z_tank_walk_speed", "100", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar ZombieWalkSpeed( "z_walk_speed", "85", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar ZombieSpawnSpeed( "z_spawn_speed", "450", FCVAR_REPLICATED | FCVAR_CHEAT );

ConVar SurvivorCrouchSpeed( "survivor_crouch_speed", "75", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar ZombieCrouchSpeed( "z_crouch_speed", "75", FCVAR_REPLICATED | FCVAR_CHEAT );

ConVar SurvivorCrawlSpeed( "survivor_crawl_speed", "15", FCVAR_REPLICATED | FCVAR_CHEAT );

extern ConVar SurvivorReviveContinuousFire;
ConVar SurvivorIncapRoll( "survivor_incapacitated_roll", "20", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar SurvivorIncapacitatedEyeHeight( "survivor_incapacitated_eye_height", "24", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar SurvivorPounceVictimEyeHeight( "survivor_pounce_victim_eye_height", "12", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar ZombiePukingEyeHeight( "z_puking_eye_height", "44", FCVAR_REPLICATED | FCVAR_CHEAT );

ConVar ZombieHulkGrenadeRoll( "z_tank_grenade_roll", "-10", FCVAR_REPLICATED | FCVAR_CHEAT );

ConVar SurvivorHangingEyeHeight( "survivor_hanging_eye_height", "85", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar SurvivorHangingFromTongueEyeHeight( "survivor_hanging_from_tongue_eye_height", "40", FCVAR_REPLICATED | FCVAR_CHEAT );

ConVar ZombieMinLadderMountDot( "z_min_ladder_mount_dot", "0.5", FCVAR_REPLICATED | FCVAR_CHEAT, "Minimum 2D dot product from player's view to a ladder to be able to grab it" );

ConVar SurvivorSprintMultiplier( "survivor_sprint_multiplier", "1.5", FCVAR_CHEAT | FCVAR_REPLICATED );


#ifdef GAME_DLL
ConVar ZombieHunterLungeDistance( "z_hunter_lunge_distance", "750", 0, "Distance at which bot hunters will try to lunge", true, 1, false, 5000.0f );
ConVar ZombieHunterLungePitch( "z_hunter_lunge_pitch", "25", 0, "Extra pitch bot hunters will lunge with at their max range (goes to 0 when bots are lunging up close)" );
#endif

#define STAMINA_MAX				100.0
#define STAMINA_COST_JUMP		25.0
#define STAMINA_COST_FALL		20.0
#define STAMINA_RECOVER_RATE	19.0
#define CS_WALK_SPEED			100.0f

extern bool g_bMovementOptimizations;

extern void TracePlayerBBoxForGround( ITraceListData *pTraceListData, const Vector& start, const Vector& end, const Vector& minsSrc, const Vector& maxsSrc, unsigned int fMask, ITraceFilter *filter, trace_t& pm, float minGroundNormalZ, bool overwriteEndpos, int *pCounter );

// Expose our interface.
static CTerrorGameMovement g_GameMovement;
IGameMovement *g_pGameMovement = ( IGameMovement * )&g_GameMovement;

EXPOSE_SINGLE_INTERFACE_GLOBALVAR(CGameMovement, IGameMovement,INTERFACENAME_GAMEMOVEMENT, g_GameMovement );

//--------------------------------------------------------------------------------------------------------
CTerrorGameMovement::CTerrorGameMovement()
{
}


//--------------------------------------------------------------------------------------------------------
/**
 * Allow zombies and survivors to use different solid masks
 */
unsigned int CTerrorGameMovement::PlayerSolidMask( bool brushOnly, CBasePlayer *testPlayer ) const
{
	unsigned int uMask = 0;

	if ( !testPlayer )
		testPlayer = player;

	Assert( testPlayer != NULL );

	if ( testPlayer )
	{
		if ( testPlayer->IsGhost() )
		{
			// Nothing here - we want to not hit either team
			uMask = CONTENTS_GHOST;
		}
		else
		{
			switch( testPlayer->GetTeamNumber() )
			{
			case TEAM_SURVIVOR:
			case TEAM_L4D1_SURVIVOR:
				uMask = CONTENTS_SURVIVOR;
				break;

			case TEAM_ZOMBIE:
				uMask = CONTENTS_ZOMBIE;
				break;
			}
		}
	}

	bool isZombie = testPlayer->GetTeamNumber() == TEAM_ZOMBIE;
	bool isBot	= testPlayer->IsBot();

	if ( brushOnly )
	{
		if ( isZombie )
		{
			if ( isBot )
				return uMask | MASK_ZOMBIESOLID_BRUSHONLY ;
			else
				return uMask | MASK_ZOMBIESOLID_BRUSHONLY | CONTENTS_PZ;
		}
		else
		{
			return uMask | MASK_SURVIVORSOLID_BRUSHONLY;
		}
	}
	else
	{
		if ( isZombie )
		{
			if ( isBot )
				return uMask | MASK_ZOMBIESOLID;
			else
				return uMask | MASK_ZOMBIESOLID | CONTENTS_PZ;
		}
		else
		{
			return uMask | MASK_SURVIVORSOLID;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
unsigned int CTerrorGameMovement::LadderMask( void ) const
{
	//if ( player->GetTeamNumber() == TEAM_ZOMBIE )
	//	return MASK_ZOMBIESOLID & ( ~CONTENTS_MONSTERCLIP );

	return MASK_SURVIVORSOLID & ( ~(CONTENTS_PLAYERCLIP|CONTENTS_MONSTERCLIP) );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Allow players to walk on steeper slopes
 */
float CTerrorGameMovement::GetMinGroundNormalZ( void ) const
{
	return m_minGroundNormalZ;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::UpdateMinGroundNormalZ( void )
{
	const float DefaultGroundZ = 0.7f;

	if ( m_terrorPlayer->IsA( ZOMBIE_HUNTER ) )
	{
		if ( m_terrorPlayer->IsDucked() )
		{
			m_minGroundNormalZ = ZombieHunterGroundNormal.GetFloat();
			return;
		}
	}

	if ( m_terrorPlayer->IsTongueVictim() )
	{
		// Tongue victims can move up steep slopes until there's nothing to stand on.
		const float MaxHeightAboveGround = 24.0f;

		trace_t trace;
		Vector start = mv->GetAbsOrigin();
		Vector end = start;
		end.z -= MaxHeightAboveGround;
		ITraceFilter *pFilter = LockTraceFilter( COLLISION_GROUP_PLAYER_MOVEMENT );
		TracePlayerBBoxForGround( m_pTraceListData, start, end, GetPlayerMins(), GetPlayerMaxs(), 
			PlayerSolidMask(), pFilter, trace, DefaultGroundZ, true, &m_nTraceCount );
		UnlockTraceFilter( pFilter );
		if ( trace.plane.normal[2] >= DefaultGroundZ )
		{
			// Found standable ground, so that's it for us
			m_minGroundNormalZ = -1.0f;
			return;
		}

		m_minGroundNormalZ = DefaultGroundZ;
		return;
	}

	m_minGroundNormalZ = DefaultGroundZ;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Incapacitated players don't get stuck
 */
bool CTerrorGameMovement::CanBeStuck( void )
{
	if ( !m_terrorPlayer )
		return true;

	if ( m_terrorPlayer->IsIncapacitated() )
		return false;

	if ( m_terrorPlayer->IsHangingFromLedge() )
		return false;

	if ( m_terrorPlayer->IsPounceVictim() || m_terrorPlayer->IsPouncing() )
		return false;

	if ( m_terrorPlayer->IsJockeyVictim() || m_terrorPlayer->IsJockeyAttacker() )
		return false;

	if ( m_terrorPlayer->IsPummelVictim() || m_terrorPlayer->IsPummeling() )
		return false;

	if ( m_terrorPlayer->IsTongueVictim() || m_terrorPlayer->HasTongueVictim() )
		return false;

	if ( m_terrorPlayer->IsGettingUp() )
		return false;

	if ( m_terrorPlayer->GetMainActivity() == ACT_TERROR_CLIMB_36_FROM_STAND )
		return true;

	if ( m_terrorPlayer->IsMotionControlledXY( m_terrorPlayer->GetMainActivity() ) )
		return false;

	if ( m_terrorPlayer->IsMotionControlledZ( m_terrorPlayer->GetMainActivity() ) )
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorGameMovement::CanStayOnGround( void ) const
{
	if ( !m_terrorPlayer )
		return true;

#ifdef GAME_DLL
	return !m_terrorPlayer->IsTongueVictim() && m_terrorPlayer->GetOtherResponsibleForMovement() == NULL;
#else
	return !m_terrorPlayer->IsTongueVictim();
#endif
}

#ifdef GAME_DLL
extern ConVar JockeyBlendRate;
#endif
//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::CheckParameters( void )
{
	if ( !m_terrorPlayer )
	{
		BaseClass::CheckParameters();
		return;
	}

	MaintainAutoDuckJump();

	CTongue *tongue = NULL;
	if ( m_terrorPlayer->IsA( ZOMBIE_SMOKER ) && m_terrorPlayer->GetCustomAbility() )
	{
		tongue = dynamic_cast< CTongue * >(m_terrorPlayer->GetCustomAbility());
	}

	// Non-engaged witches have to duck and not jump
	if ( m_terrorPlayer->GetTeamNumber() == TEAM_ZOMBIE 
		&& !m_terrorPlayer->IsBot() 
		&& m_terrorPlayer->IsA(ZOMBIE_WITCH) 
		&& m_terrorPlayer->GetClassState() != ZOMBIE_STATE_ENGAGED )
	{
		mv->m_nButtons |= IN_DUCK;
		mv->m_nButtons &= ~IN_JUMP;
	}

	if ( !m_terrorPlayer->CanPlayerJump() )
	{
		// No jumping if you can't jump
		mv->m_nButtons &= ~IN_JUMP;
	}

	if ( m_terrorPlayer->IsBeingRevived() )
	{
		mv->m_nButtons &= ~(IN_JUMP|IN_FORWARD|IN_BACK|IN_USE|IN_MOVELEFT|IN_MOVERIGHT|IN_ATTACK2);
		mv->m_flForwardMove = 0.0f;
		mv->m_flUpMove = 0.0f;
		mv->m_flSideMove = 0.0f;
	}
	else if ( m_terrorPlayer->IsIncapacitated() )
	{
		// incapacitated survivors can't move
		mv->m_nButtons &= ~(IN_JUMP|IN_BACK|IN_USE|IN_MOVELEFT|IN_MOVERIGHT|IN_ATTACK2);
		mv->m_flUpMove = 0.0f;
		mv->m_flSideMove = 0.0f;

		// but they may be able to crawl
		if ( m_terrorPlayer->CanCrawl() )
		{
			if ( mv->m_flForwardMove < 0.f )
			{
				mv->m_flForwardMove = 0.f;
			}
			mv->m_flClientMaxSpeed = m_terrorPlayer->GetCrawlTopSpeed();
		}
		else
		{
			mv->m_nButtons &= ~(IN_FORWARD);
			mv->m_flForwardMove = 0.0f;
		}
	}
	else if ( m_terrorPlayer->IsRevivingSomeone() && m_terrorPlayer->GetProgressBarPercent() < 0.1f && !SurvivorReviveContinuousFire.GetBool() )
	{
		mv->m_nButtons &= ~(IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT);
		mv->m_flForwardMove = 0.0f;
		mv->m_flUpMove = 0.0f;
		mv->m_flSideMove = 0.0f;
	}
	else if ( m_terrorPlayer->GetCustomAbility() && m_terrorPlayer->GetCustomAbility()->GetSpeedOverride() >= 0.0f )
	{
		mv->m_nButtons &= ~(IN_SPEED|IN_DUCK);
		mv->m_nButtons |= IN_FORWARD;

		// CHARGER !!!HACK - This allows us to change the max speed and speed override at the same time. If this code
		// lives outside of this scope, it is mutually excluded if we have also changed the SpeedOverride() (sjb)
		if ( m_terrorPlayer->GetCustomAbility() && m_terrorPlayer->GetCustomAbility()->GetMaxSpeedOverride() > -1.0f )
		{
			if( m_terrorPlayer->IsA(ZOMBIE_CHARGER) )
			{
				mv->m_nButtons &= ~(IN_JUMP|IN_FORWARD|IN_BACK|IN_USE|IN_MOVELEFT|IN_MOVERIGHT|IN_ATTACK2|IN_DUCK);
				mv->m_flForwardMove = 0.0f;
				mv->m_flUpMove = 0.0f;
				mv->m_flSideMove = 0.0f;
			}
			mv->m_flClientMaxSpeed = m_terrorPlayer->GetCustomAbility()->GetMaxSpeedOverride();
		}

		mv->m_flForwardMove = m_terrorPlayer->GetCustomAbility()->GetSpeedOverride();
	}
	else if ( m_terrorPlayer->IsPounceVictim() || m_terrorPlayer->IsPummelVictim() )
	{
		mv->m_nButtons |= IN_DUCK;
		mv->m_nButtons &= ~(IN_JUMP|IN_FORWARD|IN_BACK|IN_USE|IN_MOVELEFT|IN_MOVERIGHT|IN_ATTACK2);
		mv->m_flForwardMove = 0.0f;
		mv->m_flUpMove = 0.0f;
		mv->m_flSideMove = 0.0f;
	}
	else if ( m_terrorPlayer->IsPouncing() )
	{
		mv->m_nButtons |= IN_DUCK;
		mv->m_nButtons &= ~(IN_JUMP|IN_FORWARD|IN_BACK|IN_USE|IN_MOVELEFT|IN_MOVERIGHT|IN_ATTACK);
		mv->m_flForwardMove = 0.0f;
		mv->m_flUpMove = 0.0f;
		mv->m_flSideMove = 0.0f;
	}
	else if ( m_terrorPlayer->IsJockeyAttacker()  )
	{
#ifdef GAME_DLL
		m_terrorPlayer->m_jockeyForwardMove = mv->m_flForwardMove / mv->m_flClientMaxSpeed;
		m_terrorPlayer->m_jockeySideMove = mv->m_flSideMove / mv->m_flClientMaxSpeed;
		m_terrorPlayer->m_jockeyYaw = m_terrorPlayer->EyeAngles()[YAW];

		m_terrorPlayer->m_jockeyDesiredMove = Vector( m_terrorPlayer->m_jockeyForwardMove, m_terrorPlayer->m_jockeySideMove, 0.0f );
		m_terrorPlayer->m_jockeyRotatedDesire = !m_terrorPlayer->IsBot();

#endif
		mv->m_nButtons &= ~(IN_JUMP|IN_FORWARD|IN_BACK|IN_USE|IN_MOVELEFT|IN_MOVERIGHT|IN_ATTACK|IN_DUCK);
		mv->m_flForwardMove = 0.0f;
		mv->m_flUpMove = 0.0f;
		mv->m_flSideMove = 0.0f;
	}
	else if ( m_terrorPlayer->IsJockeyVictim() || m_terrorPlayer->IsJockeyAttacker() )
	{
		// only allow forward and side movement when jockeyed
		mv->m_nButtons &= (IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT);
	}
	else if ( m_terrorPlayer->IsPummeling() )
	{
		mv->m_nButtons &= ~(IN_JUMP|IN_DUCK|IN_FORWARD|IN_BACK|IN_USE|IN_MOVELEFT|IN_MOVERIGHT);
		mv->m_flForwardMove = 0.0f;
		mv->m_flUpMove = 0.0f;
		mv->m_flSideMove = 0.0f;
	}
	else if ( m_terrorPlayer->IsA( ZOMBIE_SMOKER ) && tongue && tongue->IsTongueActive() )
	{
		// Can't jump or duck with someone on our tongue
		mv->m_nButtons &= ~(IN_JUMP|IN_DUCK);
	}
	else if ( ( mv->m_nButtons & IN_DUCK ) || ( player->IsDucking() ) || ( player->GetFlags() & FL_DUCKING ) )
	{
		if ( player->GetMoveType() != MOVETYPE_NOCLIP )
		{
			float maxCrouchSpeed = (m_terrorPlayer) ? m_terrorPlayer->GetCrouchTopSpeed() : ZombieCrouchSpeed.GetFloat();
			mv->m_flClientMaxSpeed = maxCrouchSpeed;
		}
	}
	else if ( mv->m_nButtons & IN_SPEED )
	{
		// set walking speed
		mv->m_flClientMaxSpeed = m_terrorPlayer->GetWalkTopSpeed();
	}
	else if ( player->GetWaterLevel() >= WL_Eyes )
	{
		if ( player->GetMoveType() != MOVETYPE_NOCLIP )
		{
			// Nobody can swim.  With no jump key, they will sink in Movement's WaterMove, and drown in Player's WaterMove.  
			mv->m_nButtons &= ~(IN_JUMP|IN_ATTACK|IN_ATTACK2);
		}
	}

	ComputeSpeeds();
	ComputeAngles();
	CheckStacking();
}

// Determine if player is in water, on ground, etc.
void CTerrorGameMovement::CategorizePosition( bool bStayOnGround /*= false*/ )
{ 
	BaseClass::CategorizePosition( bStayOnGround );

	if ( player->GetGroundEntity() )
	{
		m_terrorPlayer->UpdateLastGroundPosition( mv->GetAbsOrigin(), mv->m_vecVelocity, mv->m_vecViewAngles );
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::CategorizeGroundSurface( trace_t &pm )
{
	BaseClass::CategorizeGroundSurface( pm );

	if ( m_terrorPlayer->GetCustomAbility()  )
	{
		player->m_surfaceFriction *= m_terrorPlayer->GetCustomAbility()->GetFrictionMultiplier();
	}

	if ( m_terrorPlayer->IsGhost() )
	{
		player->m_surfaceFriction *= ZombieGhostFriction.GetFloat();
	}
}


//--------------------------------------------------------------------------------------------------------
ConVar PunchAngleDecayRate( "punch_angle_decay_rate", "20", FCVAR_REPLICATED );
void CTerrorGameMovement::DecayPunchAngle( void )
{
	if ( !m_terrorPlayer )
		return;

	float targetRoll = 0.0f;

	if ( m_terrorPlayer->IsIncapacitatedOnGround() )
	{
		// tilt viewangles while incap
		targetRoll = SurvivorIncapRoll.GetFloat();
	}
	else if ( m_terrorPlayer->IsA( ZOMBIE_TANK ) && m_terrorPlayer->GetStaggerDir() != NULL )
	{
		targetRoll = ZombieHulkGrenadeRoll.GetFloat();
	}

	if ( targetRoll == 0.0f )
	{
		BaseClass::DecayPunchAngle();
	}
	else
	{
		float	len;

		Vector vPunchAngle;

		float roll = m_terrorPlayer->m_Local.m_vecPunchAngle->z;
	
		// calc pitch and yaw together
		vPunchAngle.x = m_terrorPlayer->m_Local.m_vecPunchAngle->x;
		vPunchAngle.y = m_terrorPlayer->m_Local.m_vecPunchAngle->y;
		vPunchAngle.z = 0.0f;

		len = VectorNormalize ( vPunchAngle );
		len -= (PunchAngleDecayRate.GetFloat() + len * 0.5) * gpGlobals->frametime;
		len = MAX( len, 0.0 );
		VectorScale ( vPunchAngle, len, vPunchAngle );

		// now calc roll separately
		const float rollDecayRate = 10.0f;
		float delta = targetRoll - roll;
		delta = delta * gpGlobals->frametime * rollDecayRate;
		roll += delta;
		vPunchAngle.z = roll;

		m_terrorPlayer->m_Local.m_vecPunchAngle.Set( 0, vPunchAngle.x );
		m_terrorPlayer->m_Local.m_vecPunchAngle.Set( 1, vPunchAngle.y );
		m_terrorPlayer->m_Local.m_vecPunchAngle.Set( 2, vPunchAngle.z );
	}
}


//--------------------------------------------------------------------------------------------------------
void ComputeMoveTowardVector( CTerrorPlayer *player, const Vector &dir, CMoveData *mv )
{
	Vector forward(1,0,0);
	QAngle forwardQangle;
	VectorAngles(forward, forwardQangle);

	QAngle targetAngle;
	VectorAngles(dir, targetAngle);

	QAngle eyeAngles = player->EyeAngles();

	// Need to transform the vector leading to him in to the format our movement takes, which is eye-forward and eye-right
	forwardQangle[YAW] += eyeAngles[YAW] - targetAngle[YAW];
	AngleVectors(forwardQangle, &forward);
	forward *= player->MaxSpeed();

	mv->m_flForwardMove = forward.x;	
	mv->m_flSideMove = forward.y;
	mv->m_flUpMove = 0;
}


//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
class InfectedGroundCollector
{
	Extent m_bounds;
public:

	InfectedGroundCollector( const Extent &bounds ) : m_commonInfectedVector(0,32), m_bounds( bounds )
	{
	}

	bool operator() ( CBaseCombatCharacter *pBCC )
	{
		Infected *infected = ( pBCC ) ? pBCC->MyInfectedPointer() : NULL;
		if ( infected && !infected->IsMarkedForDeletion() )
		{
			Extent infectedBounds;
			infected->CollisionProp()->WorldSpaceAABB( &infectedBounds.lo, &infectedBounds.hi );
			if ( m_bounds.IsOverlapping( infectedBounds ) )
			{
				m_commonInfectedVector.AddToTail( infected );
			}
		}
		return true;
	}
	CUtlVector< Infected * > m_commonInfectedVector;
};
#endif


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::CheckStacking( void )
{
	// If we're standing on a player or infected, then force them off.
	if ( ( !m_terrorPlayer || !m_terrorPlayer->IsObserver() ) && player->GetMoveType() != MOVETYPE_LADDER )
	{
		CBaseEntity *ground = player->GetGroundEntity();

		// If they're stacked, slide them off.
		if ( ground && !m_terrorPlayer->IsLunging() && ground->MyCombatCharacterPointer() != NULL )
		{
			if ( ground->MyNPCPointer() )
				return;

			if ( !ground->IsPlayer() )
			{
#ifdef GAME_DLL
				Infected *groundInfected = ground->MyInfectedPointer();
				if ( groundInfected && groundInfected->IsA( ZOMBIE_NORMAL ) )
				{
					Extent bounds = { player->GetAbsOrigin() + VEC_DUCK_HULL_MIN, player->GetAbsOrigin() + VEC_DUCK_HULL_MAX };
					bounds.lo.z -= StepHeight;

					// Kill all infected underneath us if we jump on them
					InfectedGroundCollector collector( bounds );
					TheNextBots().ForEachCombatCharacter( collector );
					for ( int i=0; i<collector.m_commonInfectedVector.Count(); ++i )
					{
						Infected *infected = collector.m_commonInfectedVector[i];
						CTakeDamageInfo info( player, player, 50.0f, DMG_CLUB );
						infected->OnTakeDamage( info );
					}

					return;
				}
#else
				C_Infected *infected = ground->MyInfectedPointer();
				if ( infected && infected->GetRagdollType() == RAGDOLL_GENERIC )
				{
					return;
				}
#endif
			}

			// Keep going in the direction of our current 2D velocity, unless we hit something and stop.  Then pick a random dir.
			Vector dir = mv->m_vecVelocity;
			dir.z = 0.0f;
			if ( dir.IsZero( 0.00001f ) )
			{
				dir.x = RandomFloat( -1, 1 );
				dir.y = RandomFloat( -1, 1 );
			}
			dir.NormalizeInPlace();

			ComputeMoveTowardVector( m_terrorPlayer, dir, mv );
			mv->m_flForwardMove *= 3.0f;
			mv->m_flSideMove *= 3.0f;

			mv->m_nButtons = 0;
			mv->m_nImpulseCommand = 0;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::ProcessMovement( CBasePlayer *pBasePlayer, CMoveData *pMove )
{
	m_pushedPlayers.RemoveAll();
	m_terrorPlayer = ToTerrorPlayer( pBasePlayer );
	Assert( m_terrorPlayer );

#ifdef GAME_DLL
	m_movementCauser = m_terrorPlayer->GetOtherResponsibleForMovement();
#endif

	BaseClass::ProcessMovement( pBasePlayer, pMove );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::HandleDuckingSpeedCrop( void )
{
	return; // we now just reduce m_flClientMaxSpeed, just like walking does.
}

void CTerrorGameMovement::PlayerMove( void )
{
	MDLCACHE_CRITICAL_SECTION();

	UpdateMinGroundNormalZ();

	if ( m_terrorPlayer->IsAutoCrouched() )
	{
		mv->m_nButtons |= IN_DUCK;
	}

	if ( m_terrorPlayer->IsImmobilized() && !m_terrorPlayer->IsJockeyAttacker() )
	{
		// No voluntary movement under these conditions
		mv->m_flSideMove = 0;
		mv->m_flUpMove = 0;
		mv->m_nButtons &= ~(IN_JUMP | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT);

		if ( !m_terrorPlayer->IsIncapacitated() || !m_terrorPlayer->CanCrawl() )
		{
			mv->m_flForwardMove = 0;
			mv->m_nButtons &= ~(IN_FORWARD);
		}
	}

#ifdef GAME_DLL
	if ( m_terrorPlayer->IsJockeyVictim() )
	{
		m_terrorPlayer->AddJockeyContribution( &mv->m_flForwardMove, &mv->m_flSideMove );
	}
#endif

	
	if (m_terrorPlayer && m_terrorPlayer->IsAlive())
	{
		
#ifndef CLIENT_DLL
		// stunned players cannot move
		if (m_terrorPlayer->IsStunned())
		{
			mv->m_nButtons &= ~(IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT | IN_DUCK);
			if ( m_terrorPlayer->GetTeamNumber() == TEAM_ZOMBIE )
			{
				mv->m_nButtons &= ~(IN_ATTACK2 | IN_ATTACK);
			}
			if ( m_terrorPlayer->IsDucked() )
			{
				mv->m_nButtons |= IN_DUCK;
			}
			mv->m_flForwardMove = 0;	
			mv->m_flSideMove = 0;
			mv->m_flUpMove = 0;
		}
#endif

		if ( m_terrorPlayer->IsAirMovementRestricted() )
		{
			if ( m_terrorPlayer->GetGroundEntity() != NULL )
			{
				m_terrorPlayer->RestrictAirMovement( false );
			}
			else
			{
				mv->m_nButtons &= ~(IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT | IN_DUCK);
				mv->m_flForwardMove = 0;	
				mv->m_flSideMove = 0;
				mv->m_flUpMove = 0;
			}
		}
	}


	if ( m_terrorPlayer )
	{
		const Vector *staggerDir = m_terrorPlayer->GetStaggerDir();
		if ( staggerDir )
		{
			ComputeMoveTowardVector( m_terrorPlayer, *staggerDir, mv );
		}
	}

	CBaseEntity *pushEntity = m_terrorPlayer->GetPushEntity();
	if ( pushEntity )
	{
		mv->m_nButtons |= IN_SPEED;

		Vector testPos = mv->GetAbsOrigin();
		Vector point;
		pushEntity->CollisionProp()->CalcNearestPoint( testPos, &point );

		Vector dir = point - testPos;
		dir.z = 0;

		float idealDist = m_terrorPlayer->GetIdealPushDistance();
		float actualDist = m_terrorPlayer->GetCurrentPushDistance();

		if ( idealDist + 4 < actualDist )
		{
			ComputeMoveTowardVector( m_terrorPlayer, dir, mv );
		}
		else if ( idealDist - 4 > actualDist )
		{
			ComputeMoveTowardVector( m_terrorPlayer, -dir, mv );
		}
		else
		{
			mv->m_flForwardMove = 0.0f;
		}
	}

	CBaseMountedWeapon *pMountedWeaponEntity = m_terrorPlayer->GetMountedWeapon();
	if ( pMountedWeaponEntity )
	{
		mv->m_nButtons &= ~IN_SPEED;

		Vector testPos = mv->GetAbsOrigin();
		Vector point;
		pMountedWeaponEntity->GetStandPosition( &point );

		Vector dir = point - testPos;
		dir.z = 0;

		ComputeMoveTowardVector( m_terrorPlayer, dir, mv );
	}

	if ( m_terrorPlayer && m_terrorPlayer->GetPlayerPositionEntity() )
	{
		// Our movement code is irrelevant, we are stuck to another entity.
		m_terrorPlayer->SetGroundEntity( m_terrorPlayer->GetPlayerPositionEntity() );
	}
	else
	{
		CGameMovement::PlayerMove();
	}

	if ( m_terrorPlayer && FBitSet( m_terrorPlayer->GetFlags(), FL_ONGROUND ) )
	{
		if ( m_terrorPlayer->m_flVelocityModifier < 1.0 )
		{
			m_terrorPlayer->m_flVelocityModifier += gpGlobals->frametime / 3.0f;
		}

		if ( m_terrorPlayer->m_flVelocityModifier > 1.0 )
			 m_terrorPlayer->m_flVelocityModifier = 1.0;
	}

	UpdateViewOffset();
}


//--------------------------------------------------------------------------------------------------------
extern const Vector& GetPlayerViewOffset( CTerrorPlayer *player, bool ducked );
const Vector& CTerrorGameMovement::GetPlayerViewOffset( bool ducked ) const
{
	static Vector vecView;
	vecView = ::GetPlayerViewOffset( m_terrorPlayer, ducked );
	return vecView;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::UpdateViewOffset( void )
{
	Vector offset = m_terrorPlayer->UpdateViewOffset( mv->GetAbsOrigin(), mv->m_vecAngles );
	m_terrorPlayer->SetViewOffset( offset );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::AirMove( void )
{
	if ( m_terrorPlayer && m_terrorPlayer->IsTongueVictim() )
	{
		// Our air movement is totally overridden by a tongue pulling us.
		if ( TongueMove() )
		{
			return;
		}
	}

	// Now we do the basic AirMove, substituting out own base velocity that includes the separation velocity

	int			i;
	Vector		wishvel;
	float		fmove, smove;
	Vector		wishdir;
	float		wishspeed;
	Vector forward, right, up;

	AngleVectors (mv->m_vecViewAngles, &forward, &right, &up);  // Determine movement angles

	// Copy movement amounts
	fmove = mv->m_flForwardMove;
	smove = mv->m_flSideMove;

	// Zero out z components of movement vectors
	forward[2] = 0;
	right[2]   = 0;
	VectorNormalize(forward);  // Normalize remainder of vectors
	VectorNormalize(right);    // 

	for (i=0 ; i<2 ; i++)       // Determine x and y parts of velocity
		wishvel[i] = forward[i]*fmove + right[i]*smove;
	wishvel[2] = 0;             // Zero out z part of velocity

	VectorCopy (wishvel, wishdir);   // Determine magnitude of speed of move
	wishspeed = VectorNormalize(wishdir);

	//
	// clamp to server defined max speed
	//
	if ( wishspeed != 0 && (wishspeed > mv->m_flMaxSpeed))
	{
		VectorScale (wishvel, mv->m_flMaxSpeed/wishspeed, wishvel);
		wishspeed = mv->m_flMaxSpeed;
	}

	AirAccelerate( wishdir, wishspeed, sv_airaccelerate.GetFloat() );

	// Add in any base velocity to the current velocity.
	VectorAdd(mv->m_vecVelocity, player->GetBaseVelocity(), mv->m_vecVelocity );

	TryPlayerMove();

	// Now pull the base velocity back out.   Base velocity is set if you are on a moving object, like a conveyor (or maybe another monster?)
	VectorSubtract( mv->m_vecVelocity, player->GetBaseVelocity(), mv->m_vecVelocity );

	CheckForLadders( false );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::GetWaterCheckPosition( int waterLevel, Vector *pos )
{
	if ( !m_terrorPlayer->IsIncapacitated() )
	{
		return BaseClass::GetWaterCheckPosition( waterLevel, pos );
	}

	(*pos)[0] = mv->GetAbsOrigin()[0] + (GetPlayerMins()[0] + GetPlayerMaxs()[0]) * 0.5;
	(*pos)[1] = mv->GetAbsOrigin()[1] + (GetPlayerMins()[1] + GetPlayerMaxs()[1]) * 0.5;

	switch ( waterLevel )
	{
	case WL_Waist:
	case WL_Eyes:
		(*pos)[2] = mv->GetAbsOrigin()[2] + player->GetViewOffset()[2];
		return;

	default:
		(*pos)[2] = mv->GetAbsOrigin()[2] + GetPlayerMins()[2] + 1;
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::WaterMove( void )
{
#ifdef GAME_DLL
	m_terrorPlayer->ClearGrabTarget();
#endif

	if ( m_terrorPlayer->IsTongueVictim() )
	{
		// Our ground movement is totally overridden by a tongue pulling us.
		if ( TongueMove() )
		{
			CategorizePosition();
			return;
		}
	}

	BaseClass::WaterMove();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::WalkMove( void )
{
#ifdef GAME_DLL
	if ( player->GetGroundEntity() != NULL )
	{
		m_terrorPlayer->ClearGrabTarget();
	}
#endif

	CBaseMountedWeapon *pMountedWeaponEntity = m_terrorPlayer->GetMountedWeapon();
	if ( pMountedWeaponEntity )
	{
		Vector target;
		pMountedWeaponEntity->GetStandPosition( &target );
		target.z = mv->GetAbsOrigin().z;
		if ( target.DistToSqr( mv->GetAbsOrigin() ) > 1.0f )
		{
			UpdatePosition( target, GetMinGroundNormalZ() );
			CategorizePosition( true );
		}
		return;
	}

	if ( m_terrorPlayer && m_terrorPlayer->IsTongueVictim() )
	{
		// Our ground movement is totally overridden by a tongue pulling us.
		if ( TongueMove() )
		{
			CategorizePosition();
			return;
		}
	}

	// Survivors are not affected by "stamina", the bunnyhoppers!
	bool staminaSlows = m_terrorPlayer && m_terrorPlayer->m_flStamina > 0 && !m_terrorPlayer->IsOnASurvivorTeam();

	if ( m_terrorPlayer && m_terrorPlayer->GetCustomAbility() && m_terrorPlayer->GetCustomAbility()->GetSpeedOverride() >= 0.0f )
		staminaSlows = false;

	if ( staminaSlows )
	{
		float flRatio;

		flRatio = ( STAMINA_MAX - ( ( m_terrorPlayer->m_flStamina / 1000.0 ) * STAMINA_RECOVER_RATE ) ) / STAMINA_MAX;

		// This Goldsrc code was run with variable timesteps and it had framerate dependencies.
		// People looking at Goldsrc for reference are usually 
		// (these days) measuring the stoppage at 60fps or greater, so we need
		// to account for the fact that Goldsrc was applying more stopping power
		// since it applied the slowdown across more frames.
		float flReferenceFrametime = 1.0f / 70.0f;
		float flFrametimeRatio = gpGlobals->frametime / flReferenceFrametime;

		flRatio = pow( flRatio, flFrametimeRatio );

		mv->m_vecVelocity.x *= flRatio;
		mv->m_vecVelocity.y *= flRatio;
	}

	// Now we do the basic WalkMove, substituting out own base velocity that includes the separation velocity

	// Get the movement angles.
	Vector vecForward, vecRight, vecUp;
	AngleVectors( mv->m_vecViewAngles, &vecForward, &vecRight, &vecUp );
	vecForward.z = 0.0f;
	vecRight.z = 0.0f;		
	VectorNormalize( vecForward );
	VectorNormalize( vecRight );

	// Copy movement amounts
	float flForwardMove = mv->m_flForwardMove;
	float flSideMove = mv->m_flSideMove;

	// Find the direction,velocity in the x,y plane.
	Vector vecWishDirection( ( ( vecForward.x * flForwardMove ) + ( vecRight.x * flSideMove ) ),
		( ( vecForward.y * flForwardMove ) + ( vecRight.y * flSideMove ) ), 
		0.0f );

	// Calculate the speed and direction of movement, then clamp the speed.
	float flWishSpeed = VectorNormalize( vecWishDirection );
	flWishSpeed = clamp( flWishSpeed, 0.0f, mv->m_flMaxSpeed );

	const CTerrorPlayer *pounceVictim = m_terrorPlayer->GetPounceVictim();
	if ( pounceVictim )
	{
		vecWishDirection = pounceVictim->GetAbsOrigin() - m_terrorPlayer->GetAbsOrigin();
		vecWishDirection.z = 0.0f;

		flWishSpeed = VectorNormalize( vecWishDirection );
		flWishSpeed = clamp( flWishSpeed, 0.0f, mv->m_flMaxSpeed );
	}

	const CTerrorPlayer *pummelVictim = m_terrorPlayer->GetPummelVictim();
	if ( pummelVictim )
	{
		vecWishDirection = pummelVictim->GetAbsOrigin() - m_terrorPlayer->GetAbsOrigin();
		vecWishDirection.z = 0.0f;

		flWishSpeed = VectorNormalize( vecWishDirection );
		flWishSpeed = clamp( flWishSpeed, 0.0f, mv->m_flMaxSpeed );
	}

	// Accelerate in the x,y plane.
	mv->m_vecVelocity.z = 0;
	float fAcceleration = sv_accelerate.GetFloat();

	if ( m_terrorPlayer->IsGhost() && !m_terrorPlayer->IsDucked() && !(mv->m_nButtons & IN_SPEED) )
	{
		// Slow down the acceleration for ghosts since the top speed is so high
		if ( mv->m_vecVelocity.AsVector2D().IsLengthGreaterThan( 320 ) )
		{
			fAcceleration *= 0.8f;
		}
		else if ( mv->m_vecVelocity.AsVector2D().IsLengthGreaterThan( 220 ) )
		{
			fAcceleration *= 0.7f;
		}
		else
		{
			fAcceleration *= 0.5f;
		}
	}
	else if ( m_terrorPlayer->IsCrawling() )
	{
		// Boost acceleration - with a low wish speed, the view drift effectively
		// cancels out the acceleration because of the "veer" subtraction
		fAcceleration *= 10.f;
	}

	Accelerate( vecWishDirection, flWishSpeed, fAcceleration );

	Assert( mv->m_vecVelocity.z == 0.0f );

	// Clamp the players speed in x,y.
	float flNewSpeed = VectorLength( mv->m_vecVelocity );
	if ( flNewSpeed > mv->m_flMaxSpeed )
	{
		float flScale = ( mv->m_flMaxSpeed / flNewSpeed );
		mv->m_vecVelocity.x *= flScale;
		mv->m_vecVelocity.y *= flScale;
	}

	// Add base velocity to the player's current velocity - base velocity = velocity from conveyors, etc.
	VectorAdd( mv->m_vecVelocity, player->GetBaseVelocity(), mv->m_vecVelocity );

	// Calculate the current speed and return if we are not really moving.
	float flSpeed = VectorLength( mv->m_vecVelocity );
	if ( flSpeed < 1.0f )
	{
		// I didn't remove the base velocity here since it wasn't moving us in the first place.
		mv->m_vecVelocity.Init();
		return;
	}

	// Calculate the destination.
	Vector vecDestination;
	vecDestination.x = mv->GetAbsOrigin().x + ( mv->m_vecVelocity.x * gpGlobals->frametime );
	vecDestination.y = mv->GetAbsOrigin().y + ( mv->m_vecVelocity.y * gpGlobals->frametime );	
	vecDestination.z = mv->GetAbsOrigin().z;
	Vector oldOrigin = mv->GetAbsOrigin();

	UpdatePosition( vecDestination, GetMinGroundNormalZ() );

	// Remove base velocity.
	Vector baseVelocity = player->GetBaseVelocity();
	VectorSubtract( mv->m_vecVelocity, baseVelocity, mv->m_vecVelocity );

	// Save the wish velocity.
	mv->m_outWishVel += ( vecWishDirection * flWishSpeed );

	// Try and keep the player on the ground.
	StayOnGround();

	CheckForLadders( player->GetGroundEntity() != NULL );
}


//--------------------------------------------------------------------------------------------------------
/**
 * TERROR: Traces other player's movement + position
 */
void TraceOtherPlayerBBox( CTerrorPlayer *pCSPlayer, const Vector& start, const Vector& end, unsigned int fMask, int collisionGroup, trace_t& pm, int *pCounter )
{
	*pCounter++;
	VPROF( "TraceOtherPlayerBBox" );

	Ray_t ray;
	ray.Init( start, end, pCSPlayer->GetPlayerMins(), pCSPlayer->GetPlayerMaxs() );
	UTIL_TraceRay( ray, fMask, pCSPlayer, collisionGroup, &pm );
}

//--------------------------------------------------------------------------------------------------------
/**
 * TryPlayerMove variant for shoving players other than the one being simulated.
 */
#define	MAX_CLIP_PLANES		5
int CTerrorGameMovement::TryOtherPlayerMove( CTerrorPlayer *otherPlayer, Vector& vecAbsOrigin, Vector& vecVelocity, Vector *pFirstDest, trace_t *pFirstTrace )
{
	int			bumpcount, numbumps;
	Vector		dir;
	float		d;
	int			numplanes;
	Vector		planes[MAX_CLIP_PLANES];
	Vector		primal_velocity, original_velocity;
	Vector      new_velocity;
	int			i, j;
	trace_t	pm;
	Vector		end;
	float		time_left, allFraction;
	int			blocked;		

	numbumps  = 4;           // Bump up to four times

	blocked   = 0;           // Assume not blocked
	numplanes = 0;           //  and not sliding along any planes

	VectorCopy (vecVelocity, original_velocity);  // Store original velocity
	VectorCopy (vecVelocity, primal_velocity);

	allFraction = 0;
	time_left = gpGlobals->frametime;   // Total time for this movement operation.

	new_velocity.Init();

	for (bumpcount=0 ; bumpcount < numbumps; bumpcount++)
	{
		if ( vecVelocity.Length() == 0.0 )
			break;

		// Assume we can move all the way from the current origin to the
		//  end point.
		VectorMA( vecAbsOrigin, time_left, vecVelocity, end );

		// See if we can make it from origin to end point.
		if ( g_bMovementOptimizations )
		{
			// If their velocity Z is 0, then we can avoid an extra trace here during WalkMove.
			if ( pFirstDest && end == *pFirstDest )
				pm = *pFirstTrace;
			else
				TraceOtherPlayerBBox( otherPlayer, vecAbsOrigin, end, PlayerSolidMask( false, otherPlayer ), COLLISION_GROUP_PLAYER_MOVEMENT, pm, &m_nTraceCount );
		}
		else
		{
			TraceOtherPlayerBBox( otherPlayer, vecAbsOrigin, end, PlayerSolidMask( false, otherPlayer ), COLLISION_GROUP_PLAYER_MOVEMENT, pm, &m_nTraceCount );
		}

		allFraction += pm.fraction;

		// If we started in a solid object, or we were in solid space
		//  the whole way, zero out our velocity and return that we
		//  are blocked by floor and wall.
		if (pm.allsolid)
		{	
			// entity is trapped in another solid
			VectorCopy (vec3_origin, vecVelocity);
			return 4;
		}

		// If we moved some portion of the total distance, then
		//  copy the end position into the pmove.origin and 
		//  zero the plane counter.
		if ( pm.fraction > 0 )
		{	
			// actually covered some distance
			VectorCopy (pm.endpos, vecAbsOrigin);
			VectorCopy (vecVelocity, original_velocity);
			numplanes = 0;
		}

		// If we covered the entire distance, we are done
		//  and can return.
		if (pm.fraction == 1)
		{
			break;		// moved the entire distance
		}

		// Save entity that blocked us (since fraction was < 1.0)
		//  for contact
		// Add it if it's not already in the list!!!
//		MoveHelper( )->AddToTouched( pm, vecVelocity );

		// If the plane we hit has a high z component in the normal, then
		//  it's probably a floor
		if (pm.plane.normal[2] > GetMinGroundNormalZ())
		{
			blocked |= 1;		// floor
		}
		// If the plane has a zero z component in the normal, then it's a 
		//  step or wall
		if (!pm.plane.normal[2])
		{
			blocked |= 2;		// step / wall
		}

		// Reduce amount of m_flFrameTime left by total time left * fraction
		//  that we covered.
		time_left -= time_left * pm.fraction;

		// Did we run out of planes to clip against?
		if (numplanes >= MAX_CLIP_PLANES)
		{	
			// this shouldn't really happen
			//  Stop our movement if so.
			VectorCopy (vec3_origin, vecVelocity);
			//Con_DPrintf("Too many planes 4\n");

			break;
		}

		// Set up next clipping plane
		VectorCopy (pm.plane.normal, planes[numplanes]);
		numplanes++;

		// modify original_velocity so it parallels all of the clip planes
		//

		// relfect player velocity 
		// Only give this a try for first impact plane because you can get yourself stuck in an acute corner by jumping in place
		//  and pressing forward and nobody was really using this bounce/reflection feature anyway...
		if ( numplanes == 1 &&
			otherPlayer->GetMoveType() == MOVETYPE_WALK &&
			otherPlayer->GetGroundEntity() == NULL )	
		{
			for ( i = 0; i < numplanes; i++ )
			{
				if ( planes[i][2] > GetMinGroundNormalZ()  )
				{
					// floor or slope
					ClipVelocity( original_velocity, planes[i], new_velocity, 1 );
					VectorCopy( new_velocity, original_velocity );
				}
				else
				{
					ClipVelocity( original_velocity, planes[i], new_velocity, 1.0 + sv_bounce.GetFloat() * (1 - otherPlayer->m_surfaceFriction) );
				}
			}

			VectorCopy( new_velocity, vecVelocity );
			VectorCopy( new_velocity, original_velocity );
		}
		else
		{
			for (i=0 ; i < numplanes ; i++)
			{
				ClipVelocity (
					original_velocity,
					planes[i],
					vecVelocity,
					1);

				for (j=0 ; j<numplanes ; j++)
					if (j != i)
					{
						// Are we now moving against this plane?
						if (vecVelocity.Dot(planes[j]) < 0)
							break;	// not ok
					}
					if (j == numplanes)  // Didn't have to clip, so we're ok
						break;
			}

			// Did we go all the way through plane set
			if (i != numplanes)
			{	// go along this plane
				// pmove.velocity is set in clipping call, no need to set again.
				;  
			}
			else
			{	// go along the crease
				if (numplanes != 2)
				{
					VectorCopy (vec3_origin, vecVelocity);
					break;
				}
				CrossProduct (planes[0], planes[1], dir);
				d = dir.Dot(vecVelocity);
				VectorScale (dir, d, vecVelocity );
			}

			//
			// if original velocity is against the original velocity, stop dead
			// to avoid tiny occilations in sloping corners
			//
			d = vecVelocity.Dot(primal_velocity);
			if (d <= 0)
			{
				//Con_DPrintf("Back\n");
				VectorCopy (vec3_origin, vecVelocity);
				break;
			}
		}
	}

	if ( allFraction == 0 )
	{
		VectorCopy (vec3_origin, vecVelocity);
	}

	return blocked;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::SetGroundEntity( trace_t *pm )
{
	CBaseEntity *newGround = pm ? pm->m_pEnt : NULL;
	if ( newGround && newGround->IsPlayer() )
	{
		if ( !m_terrorPlayer || !m_terrorPlayer->IsLunging() )
		{
			newGround = NULL;
		}
#ifdef GAME_DLL
		else if ( m_terrorPlayer->IsAttemptingToPounce() && IsASurvivorTeam( newGround->GetTeamNumber() ) )
		{
			CTerrorPlayer *otherPlayer = ToTerrorPlayer( newGround );
			m_terrorPlayer->OnLungedInto( otherPlayer );
		}
#endif
	}

	BaseClass::SetGroundEntity( pm );

	if ( player->GetGroundEntity() )
	{
		m_terrorPlayer->UpdateLastGroundPosition( mv->GetAbsOrigin(), mv->m_vecVelocity, mv->m_vecViewAngles );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::PlaySwimSound( void )
{
	if ( m_terrorPlayer->IsGhost() )
		return;

	BaseClass::PlaySwimSound();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::PlayerRoughLandingEffects( float fvol )
{
	BaseClass::PlayerRoughLandingEffects( fvol );

	// footsteps are filtered out server side
	// NOTE: make these jump specific?
	if ( fvol >= 0.5 )
	{
		// copied from anim events in cs_player
		const Vector &origin = player->GetAbsOrigin();
		bool bKneesInWater = ( enginetrace->GetPointContents(origin + Vector( 0, 0, 0 ), CONTENTS_WATER) & CONTENTS_WATER ) ? true : false;
		bool bFeetInWater = bKneesInWater || ( enginetrace->GetPointContents(origin, CONTENTS_WATER) & CONTENTS_WATER );
		player->PlayFootstepSound( origin, true, bFeetInWater, bKneesInWater, true );
	}

#ifdef GAME_DLL
	if ( fvol > 0.0f )
	{
		if ( IsASurvivorTeam( player->GetTeamNumber() ) )
		{
			if( fvol > .85 )
			{
				player->EmitSound( "Player.JumpLand" );
			}
		}
		else
		{
			player->EmitSound( "PlayerZombie.JumpLand" );
		}
		if ( fvol > 0.25f && m_terrorPlayer->IsA( ZOMBIE_HUNTER ) && m_terrorPlayer->IsLunging() )
		{
			mv->m_vecVelocity.Init();
			m_terrorPlayer->DoAnimationEvent( PLAYERANIMEVENT_JUMPLAND, 1 );
		}
		else
		{
			m_terrorPlayer->DoAnimationEvent( PLAYERANIMEVENT_JUMPLAND, 0 );
		}
	}
#endif
}


//--------------------------------------------------------------------------------------------------------
/**
 * check to see if we can smash glass etc
 */
void CTerrorGameMovement::HandleCustomCollision( const Vector& start, const Vector& end, trace_t *trace )
{
#ifdef GAME_DLL
	VPROF( "CTerrorGameMovement::HandleCustomCollisions" );
	if ( !player )
		return;

	if ( m_terrorPlayer->IsGhost() )
		return;

	if ( !trace )
		return;

	CBaseEntity *other = trace->m_pEnt;
	if ( !other )
		return;

	if ( m_terrorPlayer->IsA( ZOMBIE_HUNTER ) && m_terrorPlayer->IsLunging() )
	{
		// Store off the trace that collided
		m_customCollisionTrace = *trace;

#ifdef GAME_DLL
		if ( !m_terrorPlayer->IsGhost() && !m_terrorPlayer->IsAttemptingToPounce() )
		{
			CTerrorPlayer *touchedPlayer = ToTerrorPlayer( other );
			if ( touchedPlayer && !m_pushedPlayers.HasElement( touchedPlayer ) && touchedPlayer->CanBeShoved() )
			{
				CWeaponCSBase * weapon = m_terrorPlayer->GetActiveCSWeapon();
				if ( weapon->GetWeaponID() == WEAPON_HUNTER_CLAW )
				{
					CHunterClaw *claw = (CHunterClaw *)weapon;
					claw->OnLungedPlayer();
				}

				m_pushedPlayers.AddToTail( touchedPlayer );

				// Try to move normally
				Vector vecAbsOrigin = touchedPlayer->GetAbsOrigin();
				Vector vecVelocity = mv->m_vecVelocity;
				TryOtherPlayerMove( touchedPlayer, vecAbsOrigin, vecVelocity );

				// Try to move up a step
				trace_t upTrace;
				TraceOtherPlayerBBox( touchedPlayer,
					touchedPlayer->GetAbsOrigin(),
					touchedPlayer->GetAbsOrigin() + Vector( 0, 0, touchedPlayer->GetStepSize()),
					PlayerSolidMask( false, touchedPlayer ), COLLISION_GROUP_PLAYER_MOVEMENT, upTrace, &m_nTraceCount );
				if ( upTrace.fraction > 0.0f )
				{
					// If we moved up at all, try to move from there
					Vector vecStepAbsOrigin = upTrace.endpos;
					Vector vecStepVelocity = mv->m_vecVelocity;
					TryOtherPlayerMove( touchedPlayer, vecStepAbsOrigin, vecStepVelocity );

					// Now take the move that went farther
					float stepDistSqr = vecStepAbsOrigin.DistToSqr( upTrace.endpos );
					float baseDistSqr = vecAbsOrigin.DistToSqr( touchedPlayer->GetAbsOrigin() );
					if ( stepDistSqr > baseDistSqr )
					{
						vecAbsOrigin = vecStepAbsOrigin;
					}
				}

				touchedPlayer->SetAbsOrigin( vecAbsOrigin );
				m_terrorPlayer->OnLungedInto( touchedPlayer );

				// if we hit a player, bleed off upward velocity quickly
				if ( mv->m_vecVelocity.z > 0.0f )
				{
					mv->m_vecVelocity.z *= 0.5f;
				}

				// redo the trace now that we pushed the player
				TracePlayerBBox( start, end, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, *trace );
				touchedPlayer->SetAbsVelocity( mv->m_vecVelocity );
				return;
			}
			else
			{
				Infected *infected = dynamic_cast< Infected * >(trace->m_pEnt);
				if ( infected )
				{
					infected->OnShoved( m_terrorPlayer );
					return;
				}
			}
		}
#endif
	}

	if ( FClassnameIs( other, "pipe_bomb_projectile" ) )
	{
		// try to push projectiles along in front of us without losing speed
		trace_t pushTrace;
		Vector dir( end - start );
		Vector otherStart( other->GetAbsOrigin() );
		Vector otherEnd( otherStart + dir );
		UTIL_TraceEntity( other, otherStart, otherEnd, other->PhysicsSolidMaskForEntity(), other, other->GetCollisionGroup(), &pushTrace );

		if ( pushTrace.fraction > 0.0f && !pushTrace.startsolid )
		{
			other->SetAbsOrigin( otherEnd );

			// redo the trace now that we pushed the projectile
			TracePlayerBBox( start, end, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, *trace );
		}
		return;
	}

	const float WalkSpeedPlusFudge = 120.0f; // walk speed is 100, run speeds are > 200
	if ( !mv->m_vecVelocity.IsLengthGreaterThan( WalkSpeedPlusFudge ) )
		return;

	Vector forceDir = (trace->endpos - trace->startpos);
	forceDir.NormalizeInPlace();

	if ( m_terrorPlayer->GetCustomAbility() && m_terrorPlayer->GetCustomAbility()->HandleCustomCollision( other, trace->endpos, forceDir, trace, mv ) )
	{
		// Custom ability handled the collision!  Redo the trace now that we broke something.
		TracePlayerBBox( start, end, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, *trace );
		return;
	}

	if ( !IsFlimsy( other ) )
		return;

	CTakeDamageInfo damageInfo( player, player, 10.0f, DMG_CRUSH );
	CalculateExplosiveDamageForce( &damageInfo, forceDir, trace->endpos );
	CDisablePredictionFiltering sendToMovePlayer;
	other->TakeDamage( damageInfo );

	// redo the trace now that we broke a window
	TracePlayerBBox( start, end, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, *trace );
#endif
}


//--------------------------------------------------------------------------------------------------------
/**
 * if the player is falling, play sounds based on the player's velocity
 */
void CTerrorGameMovement::CheckFalling( void )
{
	if ( m_terrorPlayer && player->GetGroundEntity() == NULL &&
		!IsDead() &&
		player->m_Local.m_flFallVelocity >= PLAYER_MAX_SAFE_FALL_SPEED )
	{
		m_terrorPlayer->OnFalling();
	}

#ifdef GAME_DLL
	if ( m_movementCauser != NULL && player->GetGroundEntity() != NULL &&
		!IsDead() && player->m_Local.m_flFallVelocity >= PLAYER_FALL_PUNCH_THRESHOLD )
	{
		m_terrorPlayer->SetResponsibleForAirMovement( m_movementCauser );
	}
#endif

	BaseClass::CheckFalling();
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorGameMovement::OnLadder( trace_t &trace )
{
	if ( trace.fraction == 1.0f )
		return false;

	// No ladders while staggering!
	if ( m_terrorPlayer->GetStaggerDir() != NULL )
		return false;

	if ( !m_terrorPlayer->IsAbleToMove() )
		return false;

	// No ladders while flying or recovering from a tank punch
	Activity mainActivity = m_terrorPlayer->GetMainActivity();
	switch ( mainActivity )
	{
		case ACT_TERROR_HIT_BY_TANKPUNCH:
		case ACT_TERROR_IDLE_FALL_FROM_TANKPUNCH:
		case ACT_TERROR_IDLE_FALL_FROM_CHARGERHIT:
		case ACT_TERROR_TANKPUNCH_LAND:
		case ACT_TERROR_CHARGERHIT_LAND_SLOW:
		case ACT_TERROR_HIT_BY_CHARGER:
			return false;

		default:
			break;
	}

	/* TODO: allow hunters to "climb" on any surface normal
	if ( m_terrorPlayer->IsA( ZOMBIE_HUNTER ) )
	{
		Vector traceNormal = trace.plane.normal;
		if ( traceNormal.z < m_minGroundNormalZ )
		{
			return true;
		}
	}
	*/

	if ( !BaseClass::OnLadder( trace ) )
		return false;

	CFuncSimpleLadder *ladder = dynamic_cast< CFuncSimpleLadder * >( trace.m_pEnt );
	if ( ladder )
	{
		if ( ladder->GetTeamNumber() != TEAM_UNASSIGNED && ladder->GetTeamNumber() != player->GetTeamNumber() )
		{
			// we don't pass the team restriction
			return false;
		}

		Vector ladderNormal = ladder->GetClimbableNormal();
		Vector traceNormal = trace.plane.normal;
		if ( ladderNormal.z < 1.0f && traceNormal.z < 1.0f )
		{
			ladderNormal.z = traceNormal.z = 0.0f;
			ladderNormal.NormalizeInPlace();
			traceNormal.NormalizeInPlace();
			if ( ladderNormal.z < 1.0f && ladderNormal.Dot( traceNormal ) < 0.9f )
			{
				// we're hitting the wrong side of the ladder
				return false;
			}
		}
	}
	else
	{
		// This is a surface that's climbable purely by virtue of its texture.  But it's not necessarily
		// climbable by everyone -- anything that's "climb_versus" is supposed to only be climbable by the 
		// infected and not the survivors, and sadly we have no way to check for that short of looking at
		// the surface name explicitly and doing a team check.  

		// Added a check for surface "noclimb", which is a nodraw surface. Some infected ladders have nodraw textures on the sides,
		// but since the entire brush has CONTENTS_LADDER, the nodraw faces are climbable by survivors. Now those surfaces get
		// replaced on load with "noclimb" so we can check them here and prevent the survivors from climbing. (KWD 4/12)
		if ( ( IsASurvivorTeam( player->GetTeamNumber() ) && ( ( V_strcmp( trace.surface.name, "TOOLS/CLIMB_VERSUS" ) == 0 ) || ( V_strcmp( trace.surface.name, "noclimb" ) == 0 ) ) ) )
		{
			return false;
		}
	}

	// We can't grab a ladder if tongued, and a tongue makes us let go as well.
	if ( ToTerrorPlayer(player) && ToTerrorPlayer(player)->IsTongueVictim() )
		return false;

	// if we're already on, we can look away
	if ( player->GetMoveType() == MOVETYPE_LADDER )
		return true;

	// Grab nearby ladders if we're in the air
	if ( player->GetGroundEntity() == NULL )
		return true;

	// if we're not already on a ladder, we have to be facing it in 2D
	Vector forward;
	AngleVectors( mv->m_vecAngles, &forward );
	if ( fabs( forward.z ) == 1.0f )
		return false;

	Vector2D forward2D = forward.AsVector2D();
	forward2D.NormalizeInPlace();

	Vector2D dirToLadder = -trace.plane.normal.AsVector2D();
	dirToLadder.NormalizeInPlace();

	float dot = forward2D.Dot( dirToLadder );
	if ( dot < ZombieMinLadderMountDot.GetFloat() )
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorGameMovement::LadderMove( void )
{
	if ( !m_terrorPlayer )
	{
		return BaseClass::LadderMove();
	}

	// incap'd players let go of ladders
	if ( m_terrorPlayer->IsIncapacitated() )
	{
		return false;
	}

	// pounced players let go of ladders
	if ( m_terrorPlayer->IsPounceVictim() || m_terrorPlayer->IsPouncing() )
	{
		return false;
	}

	// charged players let go of ladders
	if ( m_terrorPlayer->IsCarryVictim() || m_terrorPlayer->IsCarryAttacker() )
	{
		return false;
	}

	// pummeled players let go of ladders
	if ( m_terrorPlayer->IsPummelVictim() || m_terrorPlayer->IsPummeling() )
	{
		return false;
	}

	// jockeyed players let go of ladders
	if ( m_terrorPlayer->IsJockeyVictim() || m_terrorPlayer->IsJockeyAttacker() )
	{
		return false;
	}

	if ( m_terrorPlayer->IsUsingMountedWeapon() )
		return false;

	bool ret = BaseClass::LadderMove();
#ifdef GAME_DLL
	if ( ret )
	{
		m_terrorPlayer->ClearGrabTarget();
	}
#endif
	return ret;
}


//--------------------------------------------------------------------------------------------------------
float CTerrorGameMovement::ClimbSpeed( void ) const
{
	if ( m_terrorPlayer->IsGhost() )
	{
		return 200.0f;
	}

	return CS_WALK_SPEED;	// ladders are slow
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::CheckForLadders( bool wasOnGround )
{
	VPROF( "CTerrorGameMovement::CheckForLadders" );

	if ( !m_terrorPlayer )
		return;

	if ( m_terrorPlayer->IsIncapacitated() || !m_terrorPlayer->IsAlive() || m_terrorPlayer->IsFallingFromLedge() )
		return;

#ifdef GAME_DLL
	if ( g_Zone.SurvivorLaddersOnly && !m_terrorPlayer->IsOnASurvivorTeam() )
		return;
#endif
	if ( !m_terrorPlayer->IsOnASurvivorTeam() && !m_terrorPlayer->IsA( ZOMBIE_BOOMER ) )
		return;

	if ( !m_terrorPlayer->IsJockeyVictim() && !m_terrorPlayer->IsJockeyAttacker() && !m_terrorPlayer->IsCarryVictim() )
	{
		BaseClass::CheckForLadders( wasOnGround );
	}

#ifdef GAME_DLL
	CheckForLedges();
#endif
}

void CTerrorGameMovement::CheckWaterJump( void )
{
	// Only allow water jumping if we are actively trying to jump.
	if ( mv->m_nButtons & IN_JUMP )
	{
		BaseClass::CheckWaterJump();
	}
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorGameMovement::CheckJumpButton( void )
{
	if (m_terrorPlayer && m_terrorPlayer->pl.deadflag)
	{
		mv->m_nOldButtons |= IN_JUMP ;	// don't jump again until released
		return false;
	}

	// See if we are waterjumping.  If so, decrement count and return.
	if (player->GetWaterJumpTime())
	{
		player->SetWaterJumpTime( player->GetWaterJumpTime() - gpGlobals->frametime );
		if (player->GetWaterJumpTime() < 0)
			player->SetWaterJumpTime( 0 );
		
		return false;
	}

	// If we are in the water most of the way...
	if ( player->GetWaterLevel() >= WL_Eyes && !CanPlayerSwim() )
	{
		// If they can't swim, their jump button won't make them go up.
		return false;
	}
	else if ( ( player->GetWaterLevel() >= WL_Waist ) && CanPlayerSwim() )
	{	
		// swimming, not jumping
		SetGroundEntity( NULL );

		if (player->GetWaterType() == CONTENTS_WATER)    // We move up a certain amount
			mv->m_vecVelocity[2] = 100;
		else if (player->GetWaterType() == CONTENTS_SLIME)
			mv->m_vecVelocity[2] = 80;
				
		// play swiming sound
		if ( player->GetSwimSoundTime() <= 0 )
		{
			// Don't play sound again for 1 second
			player->SetSwimSoundTime( 1000 );
			PlaySwimSound();
		}

		return false;
	}

	// No more effect
 	if (player->GetGroundEntity() == NULL)
	{
		mv->m_nOldButtons |= IN_JUMP;
		return false;		// in air, so no effect
	}

	if ( mv->m_nOldButtons & IN_JUMP )
		return false;		// don't pogo stick

	DoJump( NULL );

#ifndef CLIENT_DLL
	// We jumped on purpose, so forget about anyone who threw us before.
	m_terrorPlayer->SetResponsibleForAirMovement( NULL );
#endif

	// Flag that we jumped.
	mv->m_nOldButtons |= IN_JUMP;	// don't jump again until released
	return true;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::DoJump( Vector *lungeVector )
{
	// In the air now.
	SetGroundEntity( NULL );

	//MoveHelper()->PlayerSetAnimation( PLAYER_JUMP );
	m_pCSPlayer->DoAnimationEvent( PLAYERANIMEVENT_JUMP );

	float flGroundFactor = 1.0f;
	if (player->GetSurfaceData())
	{
		flGroundFactor = player->GetSurfaceData()->game.jumpFactor; 
	}

	double flJumpHeight = 57.0;

	// This makes characters pop a lot when jumping and doesn't actually seem to help
	// getting up on stuff, so I'm disabling it.  (ccarollo 2-24-09)

	// Always try to do a crouch jump programatically
	//if ( !(mv->m_nButtons & IN_DUCK) )
	{
		m_pCSPlayer->m_duckUntilOnGround = true;
		
		float oldZ = mv->GetAbsOrigin().z;
		if ( HandleFastDuck( true ) )
		{
			float zDelta = mv->GetAbsOrigin().z - oldZ;

			// FIXME: is it possible to find a spot where the trace in HandleFastDuck fails, but then you hit the crouch button and get to jump > 57 units.
			// I don't think so, since we're imparting the velocity here, but not 100% sure.
			flJumpHeight -= (double)zDelta;
		}
	}

	// Accelerate upward
	// d = desired "jump height"
	// d = 0.5 * g * t^2		- distance traveled with linear accel
	// t = sqrt(2.0 * d / g)	- how long to fall d units
	// v = g * t				- velocity at the end (just invert it to jump up that high)
	// v = g * sqrt(2.0 * d / g )
	// v^2 = g * g * 2.0 * d / g
	// v = sqrt( g * 2.0 * d )

	float startz = mv->m_vecVelocity[2];
	mv->m_vecVelocity[2] = flGroundFactor * sqrt( 2 * 800 * flJumpHeight );

	if ( m_terrorPlayer )
	{
		if (lungeVector)
		{
			mv->m_vecVelocity[0] = lungeVector->x;
			mv->m_vecVelocity[1] = lungeVector->y;
			// Player zombies get a shallower jump, should help them aim better.
			mv->m_vecVelocity[2] = lungeVector->z + ( m_terrorPlayer->IsBot() ? ( ZombieLungeUp.GetFloat() ) : ( ZombiePlayerLungeUp.GetFloat() ) );
		}

		if ( m_terrorPlayer->m_flStamina > 0 )
		{
			float flRatio;

			flRatio = ( STAMINA_MAX - ( ( m_terrorPlayer->m_flStamina  / 1000.0 ) * STAMINA_RECOVER_RATE ) ) / STAMINA_MAX;

			mv->m_vecVelocity[2] *= flRatio;
		}

		// Still need stamina for PZs and after lunges, since that's also how being shoved works
		if ( lungeVector || ( player->GetTeamNumber() == TEAM_ZOMBIE && !player->IsBot() ) )
		{
			// Jockeys don't get slowed down post-leap
			if ( !m_terrorPlayer->IsA( ZOMBIE_JOCKEY ) )
			{
				m_terrorPlayer->m_flStamina = ( STAMINA_COST_JUMP / STAMINA_RECOVER_RATE ) * 1000.0;
			}
		}
	}

	FinishGravity();

	mv->m_outWishVel.z += mv->m_vecVelocity[2] - startz;
	mv->m_outStepHeight += 0.1f;

#ifndef CLIENT_DLL
	// allow bots to react
	IGameEvent * event = gameeventmanager->CreateEvent( "player_jump" );
	if ( event )
	{
		event->SetInt( "userid", player->GetUserID() );
		gameeventmanager->FireEvent( event );
	}
#endif
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::CheckLungeButton( void )
{
	if ( m_terrorPlayer && !m_terrorPlayer->GetShoveForce().IsZero() )
	{
		if ( m_terrorPlayer->IsPounceVictim() )
		{
			m_terrorPlayer->SetShoveForce( vec3_origin ); // don't be shoved if someone's smacking the hunter off of us
		}
		else if ( !m_terrorPlayer->IsPouncing() )
		{
			if ( player->GetMoveType() == MOVETYPE_LADDER )
			{
				player->SetMoveType( MOVETYPE_WALK );
				player->SetMoveCollide( MOVECOLLIDE_DEFAULT );
			}

			// We just don't run this code anymore, it causes us nothing but sorrow because of the direct call
			// to DoJump() which circumvents all code that attempts to immobilize special infected during 
			// certain phases of their attack. With this code enabled, boomers can scratch chargers that are
			// busy pummeling people and shove them along 20 feet at a time by inciting them to jump.
			//Vector lungeVector = m_terrorPlayer->GetShoveForce();
			//DoJump( &lungeVector );
			//m_terrorPlayer->RestrictAirMovement( true );
			m_terrorPlayer->SetShoveForce( vec3_origin );
			return;
		}
	}

	CBaseAbility *ability = m_terrorPlayer->GetCustomAbility();
	Vector *queuedLunge = (ability) ? ability->GetJumpVector( true ) : NULL;
	if (m_terrorPlayer && m_terrorPlayer->pl.deadflag)
	{
		if ( queuedLunge && !queuedLunge->IsZero() )
		{
			queuedLunge->Init();
		}

		mv->m_nOldButtons |= IN_ATTACK;	// don't lunge again until released
		return;
	}

	if ( player->GetWaterLevel() > WL_Waist )
	{
		if ( queuedLunge && !queuedLunge->IsZero() )
		{
			queuedLunge->Init();
		}

		return;
	}

	Vector lungeVector;
	if ( !ability )
		return;

	if ( !queuedLunge || queuedLunge->IsZero() )
		return;

	lungeVector = *queuedLunge;
	queuedLunge->Init();

	if ( player->GetMoveType() == MOVETYPE_LADDER )
	{
		player->SetMoveType( MOVETYPE_WALK );
		player->SetMoveCollide( MOVECOLLIDE_DEFAULT );
	}

	if ( player->IsDucked() )
	{
		// We're lunging from a crouch.  Try to move us up some.
		trace_t trace;
		const float StartHeight = 20.0f;
		Vector dest = mv->GetAbsOrigin() + Vector( 0, 0, StartHeight );
		TracePlayerBBox( mv->GetAbsOrigin(), dest, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, trace );
		if ( trace.fraction > 0.0f )
		{
			mv->SetAbsOrigin( trace.endpos );
		}
	}

	float viewPitch = AngleNormalize( mv->m_vecAbsViewAngles[PITCH] );
	if ( viewPitch > -20.f )
	{
		// We're looking down.  Try to move us forward some.
		trace_t trace;
		Vector forward;
		Vector right;
		Vector up;
		AngleVectors( mv->m_vecAbsViewAngles, &forward, &right, &up );
		if ( !up.IsZero() )
		{
			up.NormalizeInPlace();
			Vector pos( mv->GetAbsOrigin() );
			float fraction = 0.0f;
			for ( float offsetAmount = 0.0f; offsetAmount <= 64.0f; offsetAmount += 8.0f )
			{
				Vector offset = up * offsetAmount;
				Vector dest = mv->GetAbsOrigin() + offset;
				TracePlayerBBox( mv->GetAbsOrigin(), dest, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, trace );
				if ( !trace.startsolid && trace.fraction > 0.0f )
				{
					dest = mv->GetAbsOrigin() + ( offset * trace.fraction );
					Vector test = dest + forward * 128.0f;
					TracePlayerBBox( dest, test, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, trace );
					if ( !trace.startsolid && trace.m_pEnt && trace.m_pEnt->IsPlayer() && IsASurvivorTeam( trace.m_pEnt->GetTeamNumber() ) )
					{
						fraction = 1.0f;
						pos = dest;
						break;
					}

					if ( !trace.startsolid && trace.fraction > fraction )
					{
						fraction = trace.fraction;
						pos = dest;

						if ( fraction == 1.0f )
							break;
					}
				}
			}

			if ( fraction < 1 )
			{
				right.NormalizeInPlace();
				for ( float offsetAmount = -32.0f; offsetAmount <= 32.0f; offsetAmount += 8.0f )
				{
					Vector offset = right * offsetAmount;
					Vector dest = mv->GetAbsOrigin() + offset;
					TracePlayerBBox( mv->GetAbsOrigin(), dest, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, trace );
					if ( !trace.startsolid && trace.fraction > 0.0f )
					{
						dest = mv->GetAbsOrigin() + ( offset * trace.fraction );
						Vector test = dest + forward * 128.0f;
						TracePlayerBBox( dest, test, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, trace );
						if ( !trace.startsolid && trace.m_pEnt && trace.m_pEnt->IsPlayer() && IsASurvivorTeam( trace.m_pEnt->GetTeamNumber() ) )
						{
							fraction = 1.0f;
							pos = dest;
							break;
						}

						if ( !trace.startsolid && trace.fraction > fraction )
						{
							fraction = trace.fraction;
							pos = dest;

							if ( fraction == 1.0f )
								break;
						}
					}
				}
			}

			if ( fraction > 0 )
			{
				mv->SetAbsOrigin( pos );
			}
		}
	}

	DoJump( &lungeVector );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::FullCustomMove( void )
{
	if ( !m_terrorPlayer )
	{
		player->SetMoveType( MOVETYPE_WALK );
		return;
	}

	if ( m_terrorPlayer->IsHangingFromLedge() )
	{
		LedgeMove();
	}
	else if ( ( m_terrorPlayer->IsMotionControlledXY( m_terrorPlayer->GetMainActivity() ) || m_terrorPlayer->IsMotionControlledZ( m_terrorPlayer->GetMainActivity() ) ) && !m_terrorPlayer->GetStaggerDir() )
	{
		Vector delta;
		m_terrorPlayer->GetPlayerAnimState()->GetAccumulatedMotion( &delta );
		m_terrorPlayer->GetPlayerAnimState()->ClearAccumulatedMotion();

		bool isNoclipping = false;
		if ( m_terrorPlayer->IsA( ZOMBIE_TANK ) )
		{
			switch ( m_terrorPlayer->GetMainActivity() )
			{
			case ACT_TERROR_CLIMB_38_FROM_STAND:
			case ACT_TERROR_CLIMB_50_FROM_STAND:
			case ACT_TERROR_CLIMB_70_FROM_STAND:
			case ACT_TERROR_CLIMB_115_FROM_STAND:
			case ACT_TERROR_CLIMB_130_FROM_STAND:
			case ACT_TERROR_CLIMB_150_FROM_STAND:
			case ACT_TERROR_CLIMB_166_FROM_STAND:
				isNoclipping = true;
				break;

			default:
				break;
			}
		}

		if ( isNoclipping )
		{
			// for now, when the Tank climbs, he doesn't collide with anything until he finishes the climb
			mv->SetAbsOrigin( mv->GetAbsOrigin() + delta );
			mv->m_vecVelocity = (delta) / gpGlobals->frametime; // Maintain the velocity vector, so when we let go they keep going.
		}
		else
		{
			UpdatePosition( mv->GetAbsOrigin() + delta, GetMinGroundNormalZ() );
		}

		if ( !m_terrorPlayer->IsMotionControlledZ( m_terrorPlayer->GetMainActivity() ) )
		{
			StayOnGround();
		}

		CategorizePosition();
		return;
	}
	else
	{
		if ( m_terrorPlayer->IsStaggering() )
		{
			Vector delta;
			m_terrorPlayer->GetPlayerAnimState()->GetAccumulatedMotion( &delta );
			m_terrorPlayer->GetPlayerAnimState()->ClearAccumulatedMotion();
			UpdatePosition( mv->GetAbsOrigin() + delta, GetMinGroundNormalZ() );
			StayOnGround();

			CategorizePosition();
			if ( m_terrorPlayer->GetGroundEntity() == NULL )
			{
#ifdef GAME_DLL
				m_terrorPlayer->CancelStagger();
#endif
			}

			return;
		}

		player->SetMoveType( MOVETYPE_WALK );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::LedgeMove( void )
{
	mv->m_vecVelocity.Init();

#ifdef GAME_DLL
	if ( !m_terrorPlayer->IsHangingFromLedge() )
	{
		player->SetMoveType( MOVETYPE_WALK );
		return;
	}

	CBaseEntity *grabbedEntity = m_terrorPlayer->GetGrabbedEntity();
	if ( !grabbedEntity ||
		grabbedEntity->GetAbsOrigin() != m_terrorPlayer->GetGrabbedEntityOrigin() ||
		grabbedEntity->GetAbsAngles() != m_terrorPlayer->GetGrabbedEntityAngles() )
	{
		m_terrorPlayer->OnLedgeMoved();
		return;
	}

	// Lerp our origin to where we're hanging from
	if ( m_terrorPlayer->GetHangingTime() < 1.0f )
	{
		float distance = mv->GetAbsOrigin().DistTo( m_terrorPlayer->GetHangPosition() );
		if ( distance > 1.0f )
		{
			const float frac = 0.8f;
			mv->SetAbsOrigin( m_terrorPlayer->GetHangPosition() * frac + mv->GetAbsOrigin() * (1-frac) );
		}
		else
		{
			mv->SetAbsOrigin( m_terrorPlayer->GetHangPosition() );
		}
	}
	else
	{
		if ( m_terrorPlayer->GetPlayerAnimState()->IsClimbingLedge() )
		{
			Vector delta;
			m_terrorPlayer->GetPlayerAnimState()->GetAccumulatedMotion( &delta );
			m_terrorPlayer->GetPlayerAnimState()->ClearAccumulatedMotion();

			QAngle facing;
			VectorAngles( -m_terrorPlayer->GetHangNormal(), facing );
			VectorYawRotate( delta, facing[YAW], delta );

			mv->SetAbsOrigin( mv->GetAbsOrigin() + delta );
		}
		else
		{
			mv->SetAbsOrigin( m_terrorPlayer->GetHangPosition() );
		}
	}
#else
	if ( m_terrorPlayer->GetPlayerAnimState()->IsClimbingLedge() )
	{
		Vector delta;
		m_terrorPlayer->GetPlayerAnimState()->GetAccumulatedMotion( &delta );
		m_terrorPlayer->GetPlayerAnimState()->ClearAccumulatedMotion();

		QAngle facing;
		VectorAngles( -m_terrorPlayer->GetHangNormal(), facing );
		VectorYawRotate( delta, facing[YAW], delta );

		mv->SetAbsOrigin( mv->GetAbsOrigin() + delta );
	}
	else
	{
		mv->SetAbsOrigin( m_terrorPlayer->GetHangPosition() );
	}
#endif
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorGameMovement::CanPlayerSwim( void )
{
	if ( m_terrorPlayer && ( m_terrorPlayer->IsOnASurvivorTeam() || m_terrorPlayer->GetTeamNumber() == TEAM_ZOMBIE ) )
		return false;

	return BaseClass::CanPlayerSwim();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::FinishUnDuck( void )
{
	BaseClass::FinishUnDuck();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::FinishDuck( void )
{
	BaseClass::FinishDuck();

	m_terrorPlayer->OnCrouched();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::OnCrouchStart( void )
{
	m_terrorPlayer->OnCrouchStart();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::PlayerMovementTraceHull( const Vector &start, const Vector &end, const Vector &mins, const Vector &maxs, unsigned int solidMask, ITraceFilter *filter, trace_t *pTrace )
{
	GameMovementTraceHull( start, end, mins, maxs, solidMask, filter, pTrace );

	if ( !pTrace->startsolid && pTrace->fraction < 1.0f )
	{
		// resolve custom collisions
		HandleCustomCollision( start, end, pTrace );
	}
}


//--------------------------------------------------------------------------------------------------------
class CTraceFilterPlayerMovement : public CTraceFilterSkipTwoEntities
{
	bool m_isGhost;

public:
	// It does have a base, but we'll never network anything below here..
	DECLARE_CLASS( CTraceFilterPlayerMovement, CTraceFilterSkipTwoEntities );

	CTraceFilterPlayerMovement( const IHandleEntity *passentity = NULL, const IHandleEntity *passentity2 = NULL, int collisionGroup = COLLISION_GROUP_NONE ) : CTraceFilterSkipTwoEntities( passentity, passentity2, collisionGroup )
	{
		const CBaseEntity *pEntity = passentity ? EntityFromEntityHandle( passentity ) : NULL;
		m_isGhost = pEntity && pEntity->IsPlayer() && ToTerrorPlayer( pEntity )->IsGhost();
	}

	virtual void SetPassEntity( const IHandleEntity *pPassEntity )
	{
		BaseClass::SetPassEntity( pPassEntity );
		const CBaseEntity *pEntity = pPassEntity ? EntityFromEntityHandle( pPassEntity ) : NULL;
		m_isGhost = pEntity && pEntity->IsPlayer() && ToTerrorPlayer( pEntity )->IsGhost();
	}

	virtual bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
	{
		bool shouldHit = BaseClass::ShouldHitEntity( pHandleEntity, contentsMask );
		if ( !shouldHit || !m_isGhost )
			return false;

		// ghosts don't collide with doors and flimsy breakables
		CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );
		if ( !pEntity )
			return true;

		if ( pEntity->PhysicsSolidMaskForEntity() & CONTENTS_IGNORE_GHOSTS )
			return false;

#ifdef GAME_DLL
		const float maxBumpDamage = 30.0f;
		if ( pEntity->m_takedamage == DAMAGE_YES && pEntity->GetHealth() <= maxBumpDamage )
		{
			if ( FClassnameIs( pEntity, "func_breakable_surf" ) )
			{
				return false;
			}

			CBreakableProp *prop = dynamic_cast< CBreakableProp * >( pEntity );
			if ( prop != NULL && !prop->HasInteraction( PROPINTER_BREAK_TANK_ONLY ) )
			{
				// a breakable prop of some kind with very low health - walk through it
				return false;
			}

			CBreakable *breakable = dynamic_cast< CBreakable * >( pEntity );
			if ( breakable != NULL && !breakable->HasInteraction( PROPINTER_BREAK_TANK_ONLY ) )
			{
				// a breakable prop of some kind with very low health - walk through it
				return false;
			}
		}
#endif

		return true;
	}
};


//----------------------------------------------------------------------------
enum
{
	MAX_NESTING = 8,
};
				  
static CTraceFilterPlayerMovement s_TraceFilterPlayerMovement[MAX_NESTING];
static CTraceFilterNoNPCsOrPlayer s_TraceFilterNoNPCsOrPlayer[MAX_NESTING];
static CTraceFilterSkipTwoEntities s_TraceFilterSkipTwoEntities[MAX_NESTING];
static int s_nTraceFilterCount = 0;
static CBaseEntity *s_pIgnoreEntity = NULL;

ITraceFilter *CTerrorGameMovement::LockTraceFilter( int collisionGroup )
{
	CBaseEntity *pStuckEntity = player->GetStuckCharacter();
	if ( m_bInStuckTest )
	{
		pStuckEntity = NULL;
	}

	if ( s_pIgnoreEntity )
	{
		pStuckEntity = s_pIgnoreEntity;
	}

	Assert( s_nTraceFilterCount < MAX_NESTING );
	if ( s_nTraceFilterCount >= MAX_NESTING )
		return NULL;

	if ( m_terrorPlayer )
	{
		if ( m_terrorPlayer->IsGhost() )
		{
			CTraceFilterPlayerMovement *pFilter = &s_TraceFilterPlayerMovement[ s_nTraceFilterCount++ ];
			pFilter->SetPassEntity( player );
			pFilter->SetPassEntity2( pStuckEntity );
			pFilter->SetCollisionGroup( collisionGroup );
			return pFilter;
		}
		if ( m_terrorPlayer->IsIncapacitatedRevivable() )
		{
			CTraceFilterNoNPCsOrPlayer *pFilter = &s_TraceFilterNoNPCsOrPlayer[ s_nTraceFilterCount++ ];
			pFilter->SetPassEntity( pStuckEntity );
			pFilter->SetCollisionGroup( collisionGroup );
			return pFilter;
		}
		if ( m_terrorPlayer->IsJockeyVictim() )
		{
			// Don't collide against our attacker while we're being ridden
			CTraceFilterNoNPCsOrPlayer *pFilter = &s_TraceFilterNoNPCsOrPlayer[ s_nTraceFilterCount++ ];
			pFilter->SetPassEntity( player );
			pFilter->SetCollisionGroup( collisionGroup );
			return pFilter;
		}
		if ( m_terrorPlayer->IsCarryVictim() )
		{
			// Don't collide against our carrier
			CTraceFilterSkipTwoEntities *pFilter = &s_TraceFilterSkipTwoEntities[ s_nTraceFilterCount++ ];
			pFilter->SetPassEntity( player );
			pFilter->SetPassEntity2( m_terrorPlayer->GetCarryAttacker() );
			pFilter->SetCollisionGroup( collisionGroup );
			return pFilter;
		}
		else if ( m_terrorPlayer->IsCarryAttacker() )
		{
			// Don't collide against our passenger
			CTraceFilterSkipTwoEntities *pFilter = &s_TraceFilterSkipTwoEntities[ s_nTraceFilterCount++ ];
			pFilter->SetPassEntity( player );
			pFilter->SetPassEntity2( m_terrorPlayer->GetCarryVictim() );
			pFilter->SetCollisionGroup( collisionGroup );
			return pFilter;
		}
		else if ( m_terrorPlayer->GetQueuedPummelVictim() )
		{
			// Don't collide against the person we were just interpenetrating (during the carry)
			CTraceFilterSkipTwoEntities *pFilter = &s_TraceFilterSkipTwoEntities[ s_nTraceFilterCount++ ];
			pFilter->SetPassEntity( player );
			pFilter->SetPassEntity2( m_terrorPlayer->GetQueuedPummelVictim() );
			pFilter->SetCollisionGroup( collisionGroup );
			return pFilter;
		}
		if ( m_terrorPlayer->IsPummelVictim() )
		{
			// Don't collide against our attacker while we're being pummeled.
			CTraceFilterSkipTwoEntities *pFilter = &s_TraceFilterSkipTwoEntities[ s_nTraceFilterCount++ ];
			pFilter->SetPassEntity( player );
			pFilter->SetPassEntity2( m_terrorPlayer->GetPummelAttacker() );
			pFilter->SetCollisionGroup( collisionGroup );
			return pFilter;
		}
	}

	CTraceFilterSkipTwoEntities *pFilter = &s_TraceFilterSkipTwoEntities[ s_nTraceFilterCount++ ];
	pFilter->SetPassEntity( player );
	pFilter->SetPassEntity2( pStuckEntity );
	pFilter->SetCollisionGroup( collisionGroup );
	return pFilter;
}

void CTerrorGameMovement::UnlockTraceFilter( ITraceFilter *&pFilter )
{
	Assert(s_nTraceFilterCount);
	--s_nTraceFilterCount;
	Assert( &s_TraceFilterPlayerMovement[s_nTraceFilterCount] == pFilter ||
		&s_TraceFilterNoNPCsOrPlayer[s_nTraceFilterCount] == pFilter ||
		&s_TraceFilterSkipTwoEntities[s_nTraceFilterCount] == pFilter );
	pFilter = NULL;
}


//----------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::AdjustPosture( const trace_t &originalTrace, const Vector &moveGoal, ITraceFilter *filter, bool isStepUpTrace )
{
	if ( player->IsDucked() )
	{
		// don't waste the tracehull if we're already crouched
		return;
	}

	if ( !m_terrorPlayer->IsAutoCrouchEnabled() )
	{
		return;
	}

	if ( originalTrace.endpos.AsVector2D().DistToSqr( moveGoal.AsVector2D() ) < 0.01f )
	{
		// we moved as far as we wanted as-is, so don't bother auto-crouching
		return;
	}

	for ( int i=0; i<m_touchedEntities.Count(); ++i )
	{
		CBaseEntity *ent = m_touchedEntities[i];
		if ( ent && m_terrorPlayer->IsUseableEntity( ent, 0 ) )
		{
			return;
		}
	}

	// crouch hull check
	trace_t trace;
	Vector mins(VEC_HULL_MIN.x, VEC_HULL_MIN.y, VEC_DUCK_HULL_MIN.z );
	Vector maxs(VEC_HULL_MAX.x, VEC_HULL_MAX.y, VEC_DUCK_HULL_MAX.z );
	Vector start = originalTrace.startpos;
	Vector end = moveGoal;

	if ( !isStepUpTrace && (gpGlobals->tickcount % 2) )
	{
		// Try stepping up also, so we can auto-crouch over obstacles in low ceiling areas
		start.z += player->GetStepSize();
		end.z += player->GetStepSize();
	}
	PlayerMovementTraceHull( start, end, mins, maxs, PlayerSolidMask(), filter, &trace );
	if ( trace.fraction >= 1.0f && !trace.startsolid )
	{
		if ( !isStepUpTrace && (gpGlobals->tickcount % 2) )
		{
			// Trace back down to make sure we don't autocrouch when we bump up against a steep slope
			start = end = trace.endpos;
			end.z -= player->GetStepSize();
			PlayerMovementTraceHull( start, end, mins, maxs, PlayerSolidMask(), filter, &trace );
			if ( trace.fraction < 1 && trace.plane.normal.z < 0.7f )
			{
				return;
			}
		}

		// we could have moved where we wanted to go crouched, so auto-crouch
		m_terrorPlayer->OnAutoCrouch();
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::UpdatePosition( const Vector &idealDestination, float impassableSlope )
{
	ITraceFilter *filter = LockTraceFilter( COLLISION_GROUP_PLAYER_MOVEMENT );

	m_touchedEntities.RemoveAll();

	trace_t trace;
	Vector velocity = mv->m_vecVelocity;
	UpdatePosition( m_terrorPlayer, mv->GetAbsOrigin(), idealDestination, impassableSlope, &velocity, &trace, filter, PlayerSolidMask(), NULL );

	if ( !(trace.endpos - idealDestination).IsZero() )
	{
		trace_t stepTrace;
		Vector stepVelocity = mv->m_vecVelocity;
		const float StepHeight = player->m_Local.m_flStepSize;
		Vector stepAmount( 0, 0, StepHeight );
		UpdatePosition( m_terrorPlayer, mv->GetAbsOrigin(), idealDestination, impassableSlope, &stepVelocity, &stepTrace, filter, PlayerSolidMask(), &stepAmount );
		if ( stepTrace.plane.normal.z > impassableSlope && stepVelocity.LengthSqr() > velocity.LengthSqr() )
		{
#ifdef GAME_DLL
			// allow bot to approve position change for intentional movement
			if ( ToTerrorPlayer( player )->GetOtherResponsibleForMovement() == NULL )
			{
				INextBot *bot = player->MyNextBotPointer();
				if ( bot && bot->GetIntentionInterface()->IsPositionAllowed( bot, stepTrace.endpos ) == ANSWER_NO )
				{
					// rejected - stay put
					UnlockTraceFilter( filter );
					return;
				}
			}
#endif
			AdjustPosture( stepTrace, idealDestination, filter, true );
			mv->SetAbsOrigin( stepTrace.endpos );
			mv->m_vecVelocity = stepVelocity;
			UnlockTraceFilter( filter );
			return;
		}
	}

#ifdef GAME_DLL
	// allow bot to approve position change for intentional movement
	if ( ToTerrorPlayer( player )->GetOtherResponsibleForMovement() == NULL )
	{
		INextBot *bot = player->MyNextBotPointer();
		if ( bot && bot->GetIntentionInterface()->IsPositionAllowed( bot, trace.endpos ) == ANSWER_NO )
		{
			// rejected - stay put
			UnlockTraceFilter( filter );
			return;
		}
	}
#endif

	AdjustPosture( trace, idealDestination, filter, false );
	mv->SetAbsOrigin( trace.endpos );
	mv->m_vecVelocity = velocity;
	UnlockTraceFilter( filter );
}


//--------------------------------------------------------------------------------------------------------
#define SLIDE_MOVEMENT_EPSILON 0.25

void CTerrorGameMovement::UpdatePosition( CTerrorPlayer *movingPlayer, const Vector &currentPosition, const Vector &idealDestination, float impassableSlope, Vector *velocity, trace_t *trace, ITraceFilter *filter, int mask, Vector *stepDir )
{
	// Trace a move hull from here to there.  This trace will skid across the ground instead of penetrating by using the normal
	// of the surface it hits until it reaches the desired length.  Paradigum is from ZombieBotLocomotion::UpdatePosition.
	Vector fullDelta = idealDestination - currentPosition;
	Vector destination = idealDestination;

	Vector mins(VEC_HULL_MIN.x, VEC_HULL_MIN.y, movingPlayer->IsDucked() ? VEC_DUCK_HULL_MIN.z : VEC_HULL_MIN.z );
	Vector maxs(VEC_HULL_MAX.x, VEC_HULL_MAX.y, movingPlayer->IsDucked() ? VEC_DUCK_HULL_MAX.z : VEC_HULL_MAX.z );

	Vector start = currentPosition;
	Vector stepAmount( vec3_origin );
	if ( stepDir != NULL )
	{
		Vector stepUpPos = currentPosition + *stepDir;
		GameMovementTraceHull( start, stepUpPos, mins, maxs, mask, filter, trace );
		if ( trace->fraction > 0 && !trace->startsolid )
		{
			start = trace->endpos;
			stepAmount = start - currentPosition;
			destination += stepAmount;
		}
	}

	if ( m_bProcessingMovement )
	{
		PlayerMovementTraceHull( start, destination, mins, maxs, mask, filter, trace );
	}
	else
	{
		GameMovementTraceHull( start, destination, mins, maxs, mask, filter, trace );
	}

	if ( trace->fraction < 1.0f )
	{
		// Hit something, try to slide off.
		if ( trace->m_pEnt && m_bProcessingMovement )
		{
			m_touchedEntities.AddToTail( trace->m_pEnt );
			MoveHelper()->AddToTouched( *trace, *velocity );
		}

		if ( trace->plane.normal.z < impassableSlope )
		{
			trace->plane.normal.z = 0.0f;
			trace->plane.normal.NormalizeInPlace();
		}

		Vector remainder = fullDelta * (1.0f - trace->fraction);// How much movement we still want to achieve
		float blocked = DotProduct( trace->plane.normal, remainder );// How directly we slammed in to something

		// The remaining movement, now adjusted to slide along the surface.  
		// This is lossy, in that we didn't rotate Remainder, we took the slide-wise component.
		// Also: Back off by epsilon to avoid precision issues
		Vector vecStartPos = trace->endpos; // + SLIDE_MOVEMENT_EPSILON * trace->plane.normal;
		Vector unconstrained = remainder - blocked * trace->plane.normal;
		if ( m_bProcessingMovement )
		{
			PlayerMovementTraceHull( vecStartPos, vecStartPos + unconstrained, mins, maxs, mask, filter, trace );
		}
		else
		{
			GameMovementTraceHull( vecStartPos, vecStartPos + unconstrained, mins, maxs, mask, filter, trace );
		}

		if ( trace->fraction == 0.0f && unconstrained.z < 0.0f )
		{
			unconstrained.z = 0.0f;
			if ( m_bProcessingMovement )
			{
				PlayerMovementTraceHull( vecStartPos, vecStartPos + unconstrained, mins, maxs, mask, filter, trace );
			}
			else
			{
				GameMovementTraceHull( vecStartPos, vecStartPos + unconstrained, mins, maxs, mask, filter, trace );
			}
		}

		if ( trace->fraction < 1.0f )
		{
			// Do the same adjustment again since the slide hit something too.
			if ( trace->m_pEnt && m_bProcessingMovement )
			{
				m_touchedEntities.AddToTail( trace->m_pEnt );
				MoveHelper()->AddToTouched( *trace, *velocity );
			}

			remainder = unconstrained * (1.0f - trace->fraction);
			blocked = DotProduct( trace->plane.normal, remainder );
			unconstrained = remainder - blocked * trace->plane.normal;
			vecStartPos = trace->endpos; // + SLIDE_MOVEMENT_EPSILON * trace->plane.normal;
			if ( m_bProcessingMovement )
			{
				PlayerMovementTraceHull( vecStartPos, vecStartPos + unconstrained, mins, maxs, mask, filter, trace );
			}
			else
			{
				GameMovementTraceHull( vecStartPos, vecStartPos + unconstrained, mins, maxs, mask, filter, trace );
			}
		}
	}

	if ( !stepAmount.IsZero() )
	{
		Vector start = trace->endpos;
		Vector end = start;
		end -= stepAmount;
		GameMovementTraceHull( start, end, mins, maxs, mask, filter, trace );
	}

	Vector deltaPos = trace->endpos - currentPosition;

	if ( !movingPlayer->IsMotionControlledZ( movingPlayer->GetMainActivity() ) && !movingPlayer->IsTongueVictim() )
	{
		deltaPos.z = 0.0f;
	}

	if ( gpGlobals->frametime > 0 )
	{
		*velocity = (deltaPos) / gpGlobals->frametime; // Maintain the velocity vector, so when we let go they keep going.
	}
	else
	{
		*velocity = vec3_origin;
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::UnblockPusher( CBasePlayer *pPlayer, CBaseEntity *pPusher )
{
	CTerrorPlayer *pTerrorPlayer = ToTerrorPlayer( pPlayer );
	if ( !pTerrorPlayer || !pPusher )
		return;

	CTerrorPlayer *savedPlayer = m_terrorPlayer;
	player = m_terrorPlayer = pTerrorPlayer; // set player/m_terrorPlayer (this gets called outside gamemovement usually, but LockTraceFilter needs player set)
	s_pIgnoreEntity = pPusher;
	ITraceFilter *filter = LockTraceFilter( COLLISION_GROUP_PLAYER_MOVEMENT );
	s_pIgnoreEntity = NULL;
	player = m_terrorPlayer = savedPlayer;	// restore player/m_terrorPlayer (bots using doors can call this inside gamemovement, so we can't just blow it away)

	trace_t trace;
	Vector velocity = pPlayer->GetAbsVelocity();
	Vector start( pPlayer->GetAbsOrigin() );
	Vector dir = pPlayer->WorldSpaceCenter() - pPusher->WorldSpaceCenter();
	dir.z = 0.0f;
	if ( dir.IsZero() )
	{
		UnlockTraceFilter( filter );
		return;
	}

	const float PushDistance = 18.0f;
	dir.NormalizeInPlace();
	Vector idealDestination( start + dir * PushDistance );

	const float impassableSlope = 0.7f;
	int mask = PlayerSolidMask( false, pPlayer );

	// Try moving the player directly
	UpdatePosition( pTerrorPlayer, start, idealDestination, impassableSlope, &velocity, &trace, filter, mask, NULL );

	if ( !(trace.endpos - idealDestination).IsZero() )
	{
		// Try moving the player up, then in cardinal directions to see if that can help unstick him
		const int NumSteps = 5;
		const float StepHeight = pTerrorPlayer->m_Local.m_flStepSize;
		Vector stepAmount[NumSteps] = {
			Vector( 0, 0, StepHeight ),
			Vector( StepHeight, 0, 0 ),
			Vector( -StepHeight, 0, 0 ),
			Vector( 0, StepHeight, 0 ),
			Vector( 0, -StepHeight, 0 ),
		};

		Vector bestEndpos( trace.endpos );
		Vector bestVelocity( velocity );
		Vector bestStepAmount( vec3_origin );

		for ( int i=0; i<NumSteps; ++i )
		{
			trace_t stepTrace;
			Vector stepVelocity = velocity;
			UpdatePosition( pTerrorPlayer, start, idealDestination, impassableSlope, &stepVelocity, &stepTrace, filter, mask, &(stepAmount[i]) );
			if ( stepVelocity.LengthSqr() > bestVelocity.LengthSqr() )
			{
				bestEndpos = stepTrace.endpos;
				bestVelocity = stepVelocity;
				bestStepAmount = stepAmount[i];
			}
		}

		if ( !bestStepAmount.IsZero() )
		{
			pPlayer->SetAbsOrigin( bestEndpos );
			UnlockTraceFilter( filter );
			return;
		}
	}

	pPlayer->SetAbsOrigin( trace.endpos );
	UnlockTraceFilter( filter );
}


//--------------------------------------------------------------------------------------------------------
float CTerrorGameMovement::GetVelocityModifier( void )
{
	// Tanks in Versus! - Don't apply the slowdown due to damage or attacking if we're ducked, it just makes us too slow
	// this set of conditions should be same as we use to check when applying the duck speed fraction
	if ( m_terrorPlayer->IsA( ZOMBIE_TANK ) &&  
		CTerrorGameRules::HasPlayerControlledZombies() &&
		( ( mv->m_nButtons & IN_DUCK ) || ( player->IsDucking() ) || ( player->GetFlags() & FL_DUCKING ) ) )
	{
		return 1.0f;
	}

	return BaseClass::GetVelocityModifier();
}
