// ZombieBotLocomotion.cpp
// Implementation of Zombie Bot locomotion
// Author: Michael Booth, April 2005
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"
#include "serverhooks.h"

#include "func_break.h"
#include "func_breakablesurf.h"
#include "activitylist.h"
#include "basepropdoor.h"

#include "nav.h"
#include "nextbot.h"
#include "zombiebotlocomotion.h"
#include "zombiebotbody.h"
#include "terrorshared.h"
#include "terrornav.h"
#include "nextbotutil.h"
#include "functorutils.h"
#include "sharedfunctorutils.h"

#include "infected/infected.h"

#include "terrorgamerules.h"

#include "tier0/vprof.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#pragma warning( disable : 4355 )			// warning 'this' used in base member initializer list - we're using it safely


// BHaType 1.8 (b8dfb351893689e56a2ce06440e03934947a6da2). No change to stock locomotion without the extension.
static ConVar z_resolve_collision( "z_resolve_collision", "1", FCVAR_RELEASE,
	"Zombie collisions: 0 original, 1 fixed, 2 original tolerances, 3 skip" );
static ConVar z_resolve_collision_debug( "z_resolve_collision_debug", "0", FCVAR_RELEASE );
static ConVar z_resolve_zombie_collision( "z_resolve_zombie_collision", "1", FCVAR_RELEASE );
static ConVar z_resolve_zombie_collision_multiplier( "z_resolve_zombie_collision_multiplier", "1.0", FCVAR_RELEASE );
static ConVar z_resolve_zombie_climb_up_ledge( "z_resolve_zombie_climb_up_ledge", "1", FCVAR_RELEASE );
static ConVar z_resolve_zombie_climb_up_ledge_debug( "z_resolve_zombie_climb_up_ledge_debug", "0", FCVAR_RELEASE );

static bool UseCollisionFix()
{
	return g_ServerGamePoints.m_ResolveBotCollision.Invoke( [] { return false; } );
}

ConVar NextBotPlayerWalk( "nb_player_walk", "0", FCVAR_CHEAT, "Force bots to walk" );
ConVar NextBotPlayerCrouch( "nb_player_crouch", "0", FCVAR_CHEAT, "Force bots to crouch" );
ConVar NextBotPlayerMove( "nb_player_move", "1", FCVAR_CHEAT, "Prevents bots from moving" );

ConVar NextBotGravity( "nb_gravity", "1000", FCVAR_CHEAT );
ConVar NextBotAcceleration( "nb_acceleration", "500", FCVAR_CHEAT );		// 1500
ConVar NextBotFrictionForward( "nb_friction_forward", "0", FCVAR_CHEAT );	// 3
ConVar NextBotFrictionSideways( "nb_friction_sideways", "3", FCVAR_CHEAT );	// 3
ConVar NextBotYawRate( "nb_yaw_rate", "250", FCVAR_CHEAT );

ConVar NextBotLeanForwardAccel( "nb_lean_forward_accel", "100", FCVAR_CHEAT );
ConVar NextBotLeanMaxAngle( "nb_lean_max_angle", "30", FCVAR_CHEAT );
ConVar NextBotLeanRate( "nb_lean_rate", "3", FCVAR_CHEAT );

ConVar NextBotAvoid( "nb_avoid", "2", FCVAR_NONE, "0=no avoidance, 1=avoid nearest, 2=avoid all" );
ConVar NextBotAvoidInterval( "nb_avoid_interval", "0.5", FCVAR_NONE, "Interval to update nearest for avoidance" );

ConVar ZombieDebugClimb( "z_debug_climb", "0", FCVAR_CHEAT );


//----------------------------------------------------------------------------------------------------------
ZombieBotLocomotion::ZombieBotLocomotion( INextBot *bot ) : ILocomotion( bot )
{
	m_nextBot = NULL;
	m_ladder = NULL;
	m_desiredLean.x = 0.0f;
	m_desiredLean.y = 0.0f;
	m_desiredLean.z = 0.0f;
	
	m_bRecomputePostureOnCollision = false;
	m_ignorePhysicsPropTimer.Invalidate();
	m_maxRunSpeed = RandomFloat( 0.9f, 1.1f ) * ZombieSpeed.GetFloat();	
}


//----------------------------------------------------------------------------------------------------------
ZombieBotLocomotion::~ZombieBotLocomotion()
{
}


//----------------------------------------------------------------------------------------------------------
/**
 * Reset locomotor to initial state
 */
void ZombieBotLocomotion::Reset( void )
{
	BaseClass::Reset();
	m_bRecomputePostureOnCollision = false;
	m_ignorePhysicsPropTimer.Invalidate();

	m_nextBot = static_cast< NextBotCombatCharacter * >( GetBot()->GetEntity() );
	
	m_desiredSpeed = 0.0f;
	m_velocity = vec3_origin;
	m_acceleration = vec3_origin;

	m_desiredLean.x = 0.0f;
	m_desiredLean.y = 0.0f;
	m_desiredLean.z = 0.0f;
	
	m_ladder = NULL;

	m_isJumping = false;
	m_isJumpingAcrossGap = false;
	m_ground = NULL;
	m_groundNormal = Vector( 0, 0, 1.0f );
	m_isClimbingUpToLedge = false;
	m_ClimbSlopeGrace.Invalidate();
	m_isUsingFullFeetTrace = false;

	m_moveVector = Vector( 1, 0, 0 );
	
	m_priorPos = m_nextBot->GetPosition();
	m_lastValidPos = m_nextBot->GetPosition();

	m_inhibitObstacleAvoidanceTimer.Invalidate();

	m_accumApproachVectors = vec3_origin;
	m_accumApproachWeights = 0.0f;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Move the bot along a ladder
 */
bool ZombieBotLocomotion::TraverseLadder( void )
{
	IBody *body = GetBot()->GetBodyInterface();

	// ladder motion	
	if ( body && m_ladder )
	{
		if ( !body->IsActivity( ACT_TERROR_LADDER_DISMOUNT ) )
		{
			// ladders may be sloped - assign XY based on current Z position on ladder
			float t = ( GetFeet().z - m_ladder->m_bottom.z ) / ( m_ladder->m_top.z - m_ladder->m_bottom.z );

			// find position on ladder at our Z
			Vector onLadder = m_ladder->m_bottom + t * ( m_ladder->m_top - m_ladder->m_bottom );

			// snap us to the ladder
			const float offset = ( body ) ? ( 0.75f * body->GetHullWidth() ) : 10.0f;
			Vector mountSpot = onLadder + m_ladder->GetNormal() * offset;

			// nasty hack - need to go thru proper channels here
			Vector pos = m_nextBot->GetAbsOrigin();
			pos.x = mountSpot.x;
			pos.y = mountSpot.y;

			UpdatePosition( pos );

			/// @todo set pitch to match ladder tilt
			QAngle angles;
			VectorAngles( -m_ladder->GetNormal(), angles );
			m_nextBot->SetAbsAngles( angles );
		}


		// check if reached end of ladder
		// must use dismount goal area to determine actual top of ladder
		// in case of rough terrain at the end of the ladder
		if ( m_isGoingUpLadder )
		{
			// dismount goal area may be below top of actual ladder
			Vector floor;
			m_ladderDismountGoal->GetClosestPointOnArea( m_ladder->m_top, &floor );
			float dismountZ = MAX( floor.z, m_ladder->m_top.z );
			
			const float dismountHeight = body->GetStandHullHeight();
			if ( dismountZ - GetFeet().z < dismountHeight )
			{ 
				if ( !body->IsActivity( ACT_TERROR_LADDER_DISMOUNT ) )
				{
					body->StartActivity( ACT_TERROR_LADDER_DISMOUNT, IBody::MOTION_CONTROLLED_XY | IBody::MOTION_CONTROLLED_Z );
				}
				//FaceTowards( m_ladder->m_top - 100.0f * m_ladder->GetNormal() );
				FaceTowards( m_ladderDismountGoal->GetCenter() );
			}
			else
			{
				FaceTowards( m_ladder->m_top );
			}
		}
		else	// climbing down
		{
			FaceTowards( m_ladder->m_bottom );

			if ( GetFeet().z < m_ladderDismountGoal->GetCenter().z + GetStepHeight() )
			{
				// reached bottom
				m_ladder = NULL;
				return false;
			}
		}
		
		m_velocity = vec3_origin;
		m_acceleration = vec3_origin;
		
		return true;
	}
	
	// not climbing a ladder right now
	return false;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Update internal state
 */
void ZombieBotLocomotion::Update( void )
{
	VPROF_BUDGET( "ZombieBotLocomotion::Update", "NextBot" );

	BaseClass::Update();

	const float deltaT = GetUpdateInterval();

	// apply accumulated position changes
	ApplyAccumulatedApproach();

	// need to do this first thing, because ground constraints, etc, can change it
	Vector origPos = GetFeet();

	IBody *body = GetBot()->GetBodyInterface();

	if ( TraverseLadder() )
	{
		// bot is climbing a ladder
		return;
	}

	if ( !body->IsPostureMobile() )
	{
		// sitting/lying on the ground - no slip
		m_acceleration.x = 0.0f;
		m_acceleration.y = 0.0f;
		m_velocity.x = 0.0f;
		m_velocity.y = 0.0f;
	}

	bool wasOnGround = IsOnGround();

	if ( !body->HasActivityType( IBody::MOTION_CONTROLLED_Z ) )
	{
		float flSaveAccelerationZ = m_acceleration.z;

		// fall if in the air
		if ( !IsOnGround() )
		{
			// no ground below us - fall
			m_acceleration.z -= NextBotGravity.GetFloat();
		}

		if ( !IsClimbingOrJumping() || m_velocity.z <= 0.0f )
		{
			// keep us on the ground
			UpdateGroundConstraint();

			if ( IsOnGround() )
			{
				m_acceleration.z = flSaveAccelerationZ;
			}
		}
	}

	Vector newPos = GetFeet();

	//
	// Update position physics
	//
	Vector right( m_moveVector.y, -m_moveVector.x, 0.0f );

	if ( IsOnGround() ) // || m_isClimbingUpToLedge )
	{
		float forwardSpeed = DotProduct( m_velocity, m_moveVector );
		Vector forwardVelocity = forwardSpeed * m_moveVector;
		Vector sideVelocity = DotProduct( m_velocity, right ) * right;

		Vector frictionAccel = vec3_origin;

		// only apply friction along forward direction if we are sliding backwards
		if ( forwardSpeed < 0.0f )
		{
			frictionAccel = -NextBotFrictionForward.GetFloat() * forwardVelocity;
		}

		// always apply lateral friction to counteract sideslip		
		frictionAccel += -NextBotFrictionSideways.GetFloat() * sideVelocity;

		m_acceleration.x += frictionAccel.x;
		m_acceleration.y += frictionAccel.y;
	}

	// compute new position, taking into account MOTION_CONTROLLED animations in progress
	if ( body->HasActivityType( IBody::MOTION_CONTROLLED_XY ) )
	{
		m_acceleration.x = 0.0f;
		m_acceleration.y = 0.0f;
		m_velocity.x = GetBot()->GetEntity()->GetAbsVelocity().x;
		m_velocity.y = GetBot()->GetEntity()->GetAbsVelocity().y;
	}
	else
	{
		// euler integration
		m_velocity.x += m_acceleration.x * deltaT;
		m_velocity.y += m_acceleration.y * deltaT;

		// euler integration		
		newPos.x += m_velocity.x * deltaT;
		newPos.y += m_velocity.y * deltaT;
	}

	if ( body->HasActivityType( IBody::MOTION_CONTROLLED_Z ) )
	{
		m_acceleration.z = 0.0f;
		m_velocity.z = GetBot()->GetEntity()->GetAbsVelocity().z;
	}
	else
	{
		// euler integration
		m_velocity.z += m_acceleration.z * deltaT;

		// euler integration		
		newPos.z += m_velocity.z * deltaT;
	}
	
	// move bot to new position, resolving collisions along the way
	UpdatePosition( newPos );


	// set actual velocity based on position change after collision resolution step
	Vector adjustedVelocity = ( GetFeet() - origPos ) / deltaT;

	if ( !body->HasActivityType( IBody::MOTION_CONTROLLED_XY ) )
	{
		m_velocity.x = adjustedVelocity.x;
		m_velocity.y = adjustedVelocity.y;
	}

	if ( !body->HasActivityType( IBody::MOTION_CONTROLLED_Z ) )
	{
		m_velocity.z = adjustedVelocity.z;
	}


	// collision resolution may create very high instantaneous velocities, limit it
	Vector2D groundVel = m_velocity.AsVector2D();
	m_actualSpeed = groundVel.NormalizeInPlace();

	if ( IsOnGround() )
	{
		if ( m_actualSpeed > GetRunSpeed() )
		{
			m_actualSpeed = GetRunSpeed();
			m_velocity.x = m_actualSpeed * groundVel.x;
			m_velocity.y = m_actualSpeed * groundVel.y;
		}

		// remove downward velocity when landing on the ground
		if ( !wasOnGround )
		{
			m_velocity.z = 0.0f;
			m_acceleration.z = 0.0f;
		}
	}
	else
	{
		// we're falling. if our velocity has become zero for any reason, shove it forward
		const float epsilon = 1.0f;
		if ( m_velocity.IsLengthLessThan( epsilon ) )
		{
			m_velocity = GetRunSpeed() * GetGroundMotionVector();
		}
	}

	// update entity velocity to that of locomotor
	m_nextBot->SetAbsVelocity( m_velocity );


	// lean sideways proportional to lateral acceleration
	QAngle lean = GetDesiredLean();
	
	float sideAccel = DotProduct( right, m_acceleration );
	float slide = sideAccel / NextBotAcceleration.GetFloat();

	// max lean depends on how fast we're actually moving
	float maxLeanAngle = NextBotLeanMaxAngle.GetFloat() * m_actualSpeed / GetRunSpeed();

	// actual lean angle is proportional to lateral acceleration (sliding)
	float desiredSideLean = -maxLeanAngle * slide;
	
	lean.y += ( desiredSideLean - lean.y ) * NextBotLeanRate.GetFloat() * deltaT;

	SetDesiredLean( lean );

	// reset acceleration accumulation
	m_acceleration = vec3_origin;

	// debug display
	if ( GetBot()->IsDebugging( NEXTBOT_LOCOMOTION ) )
	{
		// track position over time
		if ( IsOnGround() )
		{
			NDebugOverlay::Cross3D( GetFeet(), 1.0f, 0, 255, 0, true, 15.0f );
		}
		else
		{
			NDebugOverlay::Cross3D( GetFeet(), 1.0f, 0, 255, 255, true, 15.0f );
		}
	}
}


//----------------------------------------------------------------------------------------------------------
/**
 * Move directly towards given position.
 * We need to do this in-air as well to land jumps.
 */
void ZombieBotLocomotion::Approach( const Vector &rawPos, float goalWeight )
{
	BaseClass::Approach( rawPos );

	m_accumApproachVectors += ( rawPos - GetFeet() ) * goalWeight;
	m_accumApproachWeights += goalWeight;
	m_bRecomputePostureOnCollision = true;
}


//----------------------------------------------------------------------------------------------------------
void ZombieBotLocomotion::ApplyAccumulatedApproach( void )
{
	VPROF_BUDGET( "ZombieBotLocomotion::ApplyAccumulatedApproach", "NextBot" );

	Vector rawPos = GetFeet();

	const float deltaT = GetUpdateInterval();

	if ( deltaT <= 0.0f )
		return;

	if ( m_accumApproachWeights > 0.0f )
	{
		Vector approachDelta = m_accumApproachVectors / m_accumApproachWeights;

		// limit total movement to our max speed
		float maxMove = GetRunSpeed() * deltaT;

		float desiredMove = approachDelta.NormalizeInPlace();
		if ( desiredMove > maxMove )
		{
			desiredMove = maxMove;
		}

		rawPos += desiredMove * approachDelta;

		m_accumApproachVectors = vec3_origin;
		m_accumApproachWeights = 0.0f;
	}

	// can only move in 2D - geometry moves us up and down
	Vector pos( rawPos.x, rawPos.y, GetFeet().z );
		
	if ( !GetBot()->GetBodyInterface()->IsPostureMobile() )
	{
		// body is not in a movable state right now
		return;
	}

	Vector currentPos = m_nextBot->GetPosition();

	// compute unit vector to goal position
	m_moveVector = pos - currentPos;
	m_moveVector.z = 0.0f;
	float change = m_moveVector.NormalizeInPlace();

	const float epsilon = 0.001f;
	if ( change < epsilon )
	{
		// no motion
		m_forwardLean = 0.0f;
		m_sideLean = 0.0f;
		return;
	}

/*	
	// lean forward/backward based on acceleration
	float desiredLean = m_acceleration / NextBotLeanForwardAccel.GetFloat();

	QAngle lean = GetDesiredLean();

	lean.x = NextBotLeanMaxAngle.GetFloat() * clamp( desiredLean, -1.0f, 1.0f );	

	SetDesiredLean( lean );
*/	

	Vector newPos;

	// if we just started a jump, don't snap to the ground - let us get in the air first
	if ( DidJustJump() || !IsOnGround() )
	{
		if ( false && m_isClimbingUpToLedge )	// causes bots to hang in air stuck against edges
		{
			// drive towards the approach position in XY to help reach ledge
			m_moveVector = m_ledgeJumpGoalPos - currentPos;
			m_moveVector.z = 0.0f;
			m_moveVector.NormalizeInPlace();
			
			m_acceleration += NextBotAcceleration.GetFloat() * m_moveVector;
		}
	}
	else if ( IsOnGround() )
	{
		// on the ground - move towards the approach position
		m_isClimbingUpToLedge = false;
		
		// snap forward movement vector along floor
		const Vector &groundNormal = GetGroundNormal();
		
		Vector left( -m_moveVector.y, m_moveVector.x, 0.0f );
		m_moveVector = CrossProduct( left, groundNormal );
		m_moveVector.NormalizeInPlace();
		
		// limit maximum forward speed from self-acceleration
		float forwardSpeed = DotProduct( m_velocity, m_moveVector );
		
		float maxSpeed = MIN( m_desiredSpeed, GetSpeedLimit() );
		
		if ( forwardSpeed < maxSpeed )
		{
			float ratio = ( forwardSpeed <= 0.0f ) ? 0.0f : ( forwardSpeed / maxSpeed );
			float governor = 1.0f - ( ratio * ratio * ratio * ratio );
			
			// accelerate towards goal
			float newAccel = governor * GetGroundAcceleration();
			if (deltaT > 0.0f && newAccel * deltaT + forwardSpeed > maxSpeed)
			{
				// clamp acceleration to only reach maxSpeed during this interval
				newAccel = (maxSpeed - forwardSpeed) / deltaT;
			}
			m_acceleration += newAccel * m_moveVector;
		}
	}
}


//----------------------------------------------------------------------------------------------------------
/**
 * Move the bot to the precise given position immediately, 
 */
void ZombieBotLocomotion::DriveTo( const Vector &pos )
{
	BaseClass::DriveTo( pos );
	m_bRecomputePostureOnCollision = true;
	UpdatePosition( pos );
}


//--------------------------------------------------------------------------------------------
/*
 * Trace filter solely for use with common zombie's DetectCollision() below.
 * This is for the lowest level position updating of the common horde (and the Witch).
 */
class ZombieBotCollisionTraceFilter : public CTraceFilterSimple
{
public:
	ZombieBotCollisionTraceFilter( const IHandleEntity *passentity, int collisionGroup ) : CTraceFilterSimple( passentity, collisionGroup )
	{
	}

	virtual bool ShouldHitEntity( IHandleEntity *pServerEntity, int contentsMask )
	{
		if ( CTraceFilterSimple::ShouldHitEntity( pServerEntity, contentsMask ) )
		{
			CBaseEntity *entity = EntityFromEntityHandle( pServerEntity );
			CBasePlayer *player = ToBasePlayer( entity );
			if ( player && player->IsGhost() )
				return false;

			// Skip zombie players - they're not solid to us, and we'll avoid them
			if ( player && player->GetTeamNumber() == TEAM_ZOMBIE )
				return false;

			// Don't collide with other zombie horde			
			if ( entity && entity->MyNextBotPointer() && entity->GetTeamNumber() == TEAM_ZOMBIE )
				return false;

			return true;
		}
		return false;
	}
};


//----------------------------------------------------------------------------------------------------------
/**
 * Check for collisions during move and attempt to resolve them
 */

bool ZombieBotLocomotion::DetectCollision( trace_t *pTrace, int &nDestructionAllowed, const Vector &from, const Vector &to, const Vector &vecMins, const Vector &vecMaxs )
{
	CBaseEntity *ignore = m_ignorePhysicsPropTimer.IsElapsed() ? NULL : m_ignorePhysicsProp;
	ZombieBotCollisionTraceFilter filter( ignore, COLLISION_GROUP_NONE );

	IBody *body = GetBot()->GetBodyInterface();
	TraceHull( from, to, vecMins, vecMaxs, body->GetSolidMask(), &filter, pTrace );
	if ( z_resolve_collision_debug.GetBool() && UseCollisionFix() && z_resolve_collision.GetBool() )
	{
		int shade = pTrace->DidHit() ? 25 : 255;
		NDebugOverlay::SweptBox( from, to, vecMins, vecMaxs, vec3_angle, 255, shade, shade, 255, 0.1f );
	}

	if ( !pTrace->DidHit() )
		return false;

	//
	// A collision occurred - resolve it
	//

	// bust through "flimsy" breakables and keep on going
	if ( pTrace->DidHitNonWorldEntity() && pTrace->m_pEnt != NULL )
	{
		CBaseEntity *other = pTrace->m_pEnt;

		if ( !other->MyCombatCharacterPointer() && IsEntityTraversable( other, IMMEDIATELY ) && IsFlimsy( other ) )
		{
			if ( nDestructionAllowed <= 0 ) 
				return true;
			--nDestructionAllowed;

			// break the weak breakable we collided with
			CTakeDamageInfo damageInfo( GetBot()->GetEntity(), GetBot()->GetEntity(), 100.0f, DMG_CRUSH );
			CalculateExplosiveDamageForce( &damageInfo, GetMotionVector(), pTrace->endpos );
			other->TakeDamage( damageInfo );

			// retry trace now that the breakable is out of the way
			return DetectCollision( pTrace, nDestructionAllowed, from, to, vecMins, vecMaxs );
		}
	}

	/// @todo Only invoke OnContact() and Touch() once per collision pair
	// inform other components of collision
	if ( GetBot()->ShouldTouch( pTrace->m_pEnt ) )
	{
		GetBot()->OnContact( pTrace->m_pEnt, pTrace );
	}

	INextBot *them = dynamic_cast< INextBot * >( pTrace->m_pEnt );
	if ( them && them->ShouldTouch( m_nextBot ) )
	{
		/// @todo construct mirror of trace
		them->OnContact( m_nextBot );
	}
	else
	{
		pTrace->m_pEnt->Touch( GetBot()->GetEntity() );
	}

	if ( body->HasActivityType( IBody::MOTION_CONTROLLED_Z ) && pTrace->m_pEnt->IsPlayer() && 
		 IsASurvivorTeam( pTrace->m_pEnt->GetTeamNumber() ) && pTrace->m_pEnt->GetMoveType() == MOVETYPE_LADDER )
	{
		float deltaZ = m_nextBot->GetPosition().z - pTrace->m_pEnt->GetAbsOrigin().z;
		if ( deltaZ > 0.0f )
		{
			pTrace->m_pEnt->SetMoveType( MOVETYPE_WALK );
		}
	}

	return true;
}

Vector ZombieBotLocomotion::ResolveCollision( const Vector &from, const Vector &to, int recursionLimit )
{
	VPROF_BUDGET( "ZombieBotLocomotion::ResolveCollision", "NextBotExpensive" );

	const int mode = UseCollisionFix() ? z_resolve_collision.GetInt() : 0;
	if ( mode == 3 )
		return to;
	if ( mode && z_resolve_collision_debug.GetInt() == 2 )
		debugoverlay->ClearAllOverlays();
	// At short update intervals the whole move can be under one unit. Keep sliding until the
	// recursion bound instead of discarding that move at either proximity test.
	const bool useTolerance = mode == 0 || mode == 2;

	IBody *body = GetBot()->GetBodyInterface();
	if ( body == NULL || recursionLimit < 0 )
	{
		Assert( !m_bRecomputePostureOnCollision );
		return to;
	}

	// Only bother to recompute posture if we're currently standing or crouching
	if ( m_bRecomputePostureOnCollision )
	{
		if ( !body->IsActualPosture( IBody::STAND ) && !body->IsActualPosture( IBody::CROUCH ) )
		{
			m_bRecomputePostureOnCollision = false;
		}
	}

	// get bounding limits, ignoring step-upable height
	bool bPerformCrouchTest = false;
	Vector mins;
	Vector maxs;
	bool bFullFeet = m_isUsingFullFeetTrace;
	if ( !mode && !bFullFeet )
	{
		if ( m_ladder && !m_isGoingUpLadder && body->HasActivityType( IBody::MOTION_CONTROLLED_Z ) )
		{
			bFullFeet = true;
		}
	}
	if ( bFullFeet )
	{
		mins = body->GetHullMins();
	}
	else
	{
		mins = body->GetHullMins() + Vector( 0, 0, GetStepHeight() );
	}
	if ( !m_bRecomputePostureOnCollision )
	{
		maxs = body->GetHullMaxs();
		if ( mins.z >= maxs.z )
		{
			// if mins.z is greater than maxs.z, the engine will Assert 
			// in UTIL_TraceHull, and it won't work as advertised.
			mins.z = maxs.z - 2.0f;	
		}
	}
	else
	{
		const float halfSize = body->GetHullWidth() / 2.0f;
		maxs.Init( halfSize, halfSize, body->GetStandHullHeight() );
		bPerformCrouchTest = true;
	}

	trace_t trace;
	Vector desiredGoal = to;
	Vector resolvedGoal;
	IBody::PostureType nPosture = IBody::STAND;
	while( true )
	{
		bool bCollided = DetectCollision( &trace, recursionLimit, from, desiredGoal, mins, maxs );
		if ( !bCollided )
		{
			resolvedGoal = desiredGoal;
			break;
		}

		// If we hit really close to our target, then stop
		if ( useTolerance && !trace.startsolid && desiredGoal.DistToSqr( trace.endpos ) < 1.0f )
		{
			resolvedGoal = trace.endpos;
			break;
		}

		// Check for crouch test, if it's necessary
		// Don't bother about checking for crouch if we hit an actor 
		// Also don't bother checking for crouch if we hit a plane that pushes us upwards 
		if ( bPerformCrouchTest )
		{
			// Don't do this work twice
			bPerformCrouchTest = false;

			nPosture = body->GetDesiredPosture();

			if ( !trace.m_pEnt->MyNextBotPointer() && !trace.m_pEnt->IsPlayer() )
			{
				// Here, our standing trace hit the world or something non-breakable
				// If we're not currently crouching, then see if we could travel
				// the entire distance if we were crouched
				if ( nPosture != IBody::CROUCH )
				{
					trace_t crouchTrace;
					NextBotTraversableTraceFilter crouchFilter( GetBot(), ILocomotion::IMMEDIATELY );
					Vector vecCrouchMax( maxs.x, maxs.y, body->GetCrouchHullHeight() );
					TraceHull( from, desiredGoal, mins, vecCrouchMax, body->GetSolidMask(), &crouchFilter, &crouchTrace );
					if ( crouchTrace.fraction >= 1.0f && !crouchTrace.startsolid )
					{
						nPosture = IBody::CROUCH;
					}
				}
			}
			else if ( nPosture == IBody::CROUCH )
			{
				// Here, our standing trace hit an actor

				// NOTE: This test occurs almost never, based on my tests
				// Converts from crouch to stand in the case where the player
				// is currently crouching, *and* his first trace (with the standing hull)
				// hits an actor *and* if he didn't hit that actor, he could have
				// moved standing the entire way to his desired endpoint
				trace_t standTrace;
				NextBotTraversableTraceFilter standFilter( GetBot(), ILocomotion::IMMEDIATELY );
				TraceHull( from, desiredGoal, mins, maxs, body->GetSolidMask(), &standFilter, &standTrace );
				if ( standTrace.fraction >= 1.0f && !standTrace.startsolid )
				{
					nPosture = IBody::STAND;
				}
			}

			// Our first trace was based on the standing hull.
			// If we need be crouched, the trace was bogus; we need to do another
			if ( nPosture == IBody::CROUCH )
			{
				maxs.z = body->GetCrouchHullHeight();
				continue;
			}
		}

		if ( trace.startsolid )
		{
			// stuck inside solid; don't move

			if ( trace.m_pEnt && !trace.m_pEnt->IsWorld() )
			{
				// only ignore physics props that are not doors
				if ( dynamic_cast< CPhysicsProp * >( trace.m_pEnt ) != NULL && dynamic_cast< CBasePropDoor * >( trace.m_pEnt ) == NULL )
				{
					IPhysicsObject *physics = trace.m_pEnt->VPhysicsGetObject();
					if ( physics && physics->IsMoveable() )
					{
						// we've intersected a (likely moving) physics prop - ignore it for awhile so we can move out of it
						m_ignorePhysicsProp = trace.m_pEnt;
						m_ignorePhysicsPropTimer.Start( 1.0f );
					}
				}
			}

			// return to last known non-interpenetrating position
			resolvedGoal = m_lastValidPos;

			break;
		}
		
		if ( --recursionLimit <= 0 )
		{
			// reached recursion limit, no more adjusting allowed
			resolvedGoal = trace.endpos;
			break;
		}
		
		// never slide downwards/concave to avoid getting stuck in the ground
		if ( trace.plane.normal.z < 0.0f )
		{
			trace.plane.normal.z = 0.0f;
			trace.plane.normal.NormalizeInPlace();	
		}

		// slide off of surface we hit
		Vector fullMove = desiredGoal - from;
		Vector leftToMove = fullMove * ( 1.0f - trace.fraction );

		// obey climbing slope limit
		if ( !body->HasActivityType( IBody::MOTION_CONTROLLED_Z ) && 
			 trace.plane.normal.z < GetTraversableSlopeLimit() && 
			 fullMove.z > 0.0f )
		{
			fullMove.z = 0.0f;
			trace.plane.normal.z = 0.0f;
			trace.plane.normal.NormalizeInPlace();
		}

		float blocked = DotProduct( trace.plane.normal, leftToMove );

		Vector unconstrained = fullMove - blocked * trace.plane.normal;

		if ( GetBot()->IsDebugging( NEXTBOT_LOCOMOTION ) )
		{
			NDebugOverlay::Line( trace.endpos, 
								 trace.endpos + 20.0f * trace.plane.normal, 
								 255, 0, 150, true, 15.0f );
		}

		// check for collisions along remainder of move
		// But don't bother if we're not going to deflect much
		Vector remainingMove = from + unconstrained;
		if ( useTolerance && remainingMove.DistToSqr( trace.endpos ) < 1.0f )
		{
			resolvedGoal = trace.endpos;
			break;
		}

		desiredGoal = remainingMove;
	}

	if ( !trace.startsolid )
	{
		// Only the start was proven free of interpenetration.
		m_lastValidPos = mode ? from : resolvedGoal;
	}

	if ( m_bRecomputePostureOnCollision )
	{
		m_bRecomputePostureOnCollision = false;
		if ( !body->IsActualPosture( nPosture ) )
		{
			body->SetDesiredPosture( nPosture );
		}
	}

	return resolvedGoal;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Collect the closest actors
 */
class ClosestActorsScan
{
public:
	ClosestActorsScan( const Vector &spot, int team, float maxRange = 0.0f, CBaseCombatCharacter *ignore = NULL )
	{
		m_spot = spot;
		m_team = team;
		m_close = NULL;
		
		if ( maxRange > 0.0f )
		{
			m_closeRangeSq = maxRange * maxRange;
		}
		else
		{
			m_closeRangeSq = 999999999.9f;
		}
		
		m_ignore = ignore;
	}
	
	bool operator() ( CBaseCombatCharacter *actor )
	{
		if (actor == m_ignore)
			return true;
			
		if (actor->IsAlive() && (m_team == TEAM_ANY || actor->GetTeamNumber() == m_team))
		{
			Vector to = actor->WorldSpaceCenter() - m_spot;
			float rangeSq = to.LengthSqr();
			if (rangeSq < m_closeRangeSq)
			{
				m_closeRangeSq = rangeSq;
				m_close = actor;
			}
		}
		return true;
	}
	
	CBaseCombatCharacter *GetActor( void ) const
	{
		return m_close;
	}
	
	bool IsCloserThan( float range )
	{
		return (m_closeRangeSq < (range * range));
	}

	bool IsFartherThan( float range )
	{
		return (m_closeRangeSq > (range * range));
	}
	
	Vector m_spot;
	int m_team;
	CBaseCombatCharacter *m_close;
	float m_closeRangeSq;
	CBaseCombatCharacter *m_ignore;
};


//----------------------------------------------------------------------------------------------------------
/**
 * Push away zombies that are interpenetrating
 */
Vector ZombieBotLocomotion::ResolveZombieCollisions( const Vector &pos )
{
	Vector adjustedNewPos = pos;

	Infected *me = m_nextBot->MyInfectedPointer();
	const float hullWidth = GetBot()->GetBodyInterface()->GetHullWidth();

	// only avoid if we're actually trying to move somewhere, and are enraged
	if ( me != NULL && !IsUsingLadder() && !IsClimbingOrJumping() && IsOnGround() && m_nextBot->IsAlive() && IsAttemptingToMove() /*&& GetBot()->GetBodyInterface()->IsArousal( IBody::INTENSE )*/ )
	{
		VPROF_BUDGET( "ZombieBotLocomotion::ResolveZombieCollisions", "NextBot" );

		const CUtlVector< CHandle< Infected > > &neighbors = me->GetNeighbors();
		Vector avoid = vec3_origin;
		float avoidWeight = 0.0f;

		FOR_EACH_VEC( neighbors, it )
		{
			Infected *them = neighbors[ it ];

			if ( them )
			{
				Vector toThem = them->GetAbsOrigin() - me->GetAbsOrigin();
				toThem.z = 0.0f;

				float range = toThem.NormalizeInPlace();

				if ( range < hullWidth )
				{
					// these two infected are in contact
					me->Touch( them );

					// move out of contact
					float penetration = hullWidth - range;

					float weight = 1.0f + ( 2.0f * penetration/hullWidth );
					avoid += -weight * toThem;
					avoidWeight += weight;
				}
			}
		}

		if ( avoidWeight > 0.0f )
		{
			const bool adjust = UseCollisionFix() && z_resolve_zombie_collision.GetInt() == 1;
			float scale = adjust ? z_resolve_zombie_collision_multiplier.GetFloat() : 3.0f;
			adjustedNewPos += scale * ( avoid / avoidWeight );
		}
	}

	return adjustedNewPos;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Move to newPos, resolving any collisions along the way
 */
void ZombieBotLocomotion::UpdatePosition( const Vector &newPos )
{
	VPROF_BUDGET( "ZombieBotLocomotion::UpdatePosition", "NextBot" );

	if ( NextBotStop.GetBool() || (m_nextBot->GetFlags() & FL_FROZEN) != 0 )
	{
		return;
	}

	// avoid very nearby Actors to simulate "mushy" collisions between actors in contact with each other
	Vector adjustedNewPos = ResolveZombieCollisions( newPos );

	// check for collisions during move and resolve them	
	const int recursionLimit = 3;
	Vector safePos = ResolveCollision( m_nextBot->GetPosition(), adjustedNewPos, recursionLimit );

	// set the bot's position
	m_nextBot->SetPosition( safePos );
}


//----------------------------------------------------------------------------------------------------------
/** 
 * Prevent bot from sliding through floor, and snap to the ground if we're very near it
 */
void ZombieBotLocomotion::UpdateGroundConstraint( void )
{
	VPROF_BUDGET( "ZombieBotLocomotion::UpdateGroundConstraint", "NextBotExpensive" );

	// if we're up on the upward arc of our jump, don't interfere by snapping to ground
	// don't do ground constraint if we're climbing a ladder
	if ( DidJustJump() || IsAscendingOrDescendingLadder() )
	{
		m_isUsingFullFeetTrace = false;
		return;
	}
		
	IBody *body = GetBot()->GetBodyInterface();
	if ( body == NULL )
	{
		return;
	}

	float halfWidth = body->GetHullWidth()/2.0f;
	
	// since we only care about ground collisions, keep hull short to avoid issues with low ceilings
	/// @TODO: We need to also check actual hull height to avoid interpenetrating the world
	float hullHeight = GetStepHeight();
	
	// always need tolerance even when jumping/falling to make sure we detect ground penetration
	// must be at least step height to avoid 'falling' down stairs
	const float stickToGroundTolerance = GetStepHeight() + 0.01f;

	trace_t ground;
	NextBotTraceFilterIgnoreActors filter( m_nextBot, COLLISION_GROUP_NONE );

	TraceHull( m_nextBot->GetPosition() + Vector( 0, 0, GetStepHeight() + 0.001f ),
					m_nextBot->GetPosition() + Vector( 0, 0, -stickToGroundTolerance ), 
					Vector( -halfWidth, -halfWidth, 0 ), 
					Vector( halfWidth, halfWidth, hullHeight ), 
					body->GetSolidMask(), &filter, &ground );

	if ( ground.startsolid )
	{
		// we're inside the ground - bad news
		if ( GetBot()->IsDebugging( NEXTBOT_LOCOMOTION ) && !( gpGlobals->framecount % 60 ) )
		{
			DevMsg( "%3.2f: Inside ground, ( %.0f, %.0f, %.0f )\n", gpGlobals->curtime, m_nextBot->GetPosition().x, m_nextBot->GetPosition().y, m_nextBot->GetPosition().z );
		}
		return;
	}

	if ( ground.fraction < 1.0f )
	{
		// there is ground below us
		m_groundNormal = ground.plane.normal;

		m_isUsingFullFeetTrace = false;
		
		// zero velocity normal to the ground
		float normalVel = DotProduct( m_groundNormal, m_velocity );
		m_velocity -= normalVel * m_groundNormal;
		
		// check slope limit
		const bool grace = !m_ClimbSlopeGrace.IsElapsed() && z_resolve_zombie_climb_up_ledge.GetBool()
			&& UseCollisionFix();
		if ( ground.plane.normal.z < ( grace ? 0.0f : GetTraversableSlopeLimit() ) )
		{
			// too steep to stand here

			// too steep to be ground - treat it like a wall hit
			if ( ( m_velocity.x * ground.plane.normal.x + m_velocity.y * ground.plane.normal.y ) <= 0.0f )
			{
				GetBot()->OnContact( ground.m_pEnt, &ground );			
			}
			
			// we're contacting some kind of ground
			// zero accelerations normal to the ground

			float normalAccel = DotProduct( m_groundNormal, m_acceleration );
			m_acceleration -= normalAccel * m_groundNormal;

			if ( GetBot()->IsDebugging( NEXTBOT_LOCOMOTION ) )
			{
				DevMsg( "%3.2f: ZombieBotLocomotion - Too steep to stand here\n", gpGlobals->curtime );
				NDebugOverlay::Line( GetFeet(), GetFeet() + 20.0f * ground.plane.normal, 255, 150, 0, true, 5.0f );
			}

			// clear out upward velocity so we don't walk up lightpoles
			m_velocity.z = MIN( 0, m_velocity.z );
			m_acceleration.z = MIN( 0, m_acceleration.z );

			return;
		}
		
		// inform other components of collision if we didn't land on the 'world'
		if ( ground.m_pEnt && !ground.m_pEnt->IsWorld() )
		{
			Infected *them = dynamic_cast< Infected * >( ground.m_pEnt );
			if ( them )
			{
				// landed on another Infected - kill them
				CTakeDamageInfo info( m_nextBot, m_nextBot, 1000.0f, DMG_CRUSH );
				
				them->GetEntity()->OnTakeDamage( info );
				
				return;
			}
			
			GetBot()->OnContact( ground.m_pEnt, &ground );
		}

		// snap us to the ground 
		m_nextBot->SetPosition( ground.endpos );

		if ( !IsOnGround() || 
			( m_nextBot->GetGroundEntity() != ground.m_pEnt ) )
		{
			// just landed or changed ground entities
			m_nextBot->SetGroundEntity( ground.m_pEnt );
			m_ground = ground.m_pEnt;

			// landing stops any jump in progress
			m_isJumping = false;
			m_isJumpingAcrossGap = false;

			GetBot()->OnLandOnGround( ground.m_pEnt );
		}
	}
	else
	{
		// not on the ground
		if ( IsOnGround() )
		{
			GetBot()->OnLeaveGround( m_nextBot->GetGroundEntity() );
			if ( !IsClimbingUpToLedge() && !IsJumpingAcrossGap() )
			{
				m_isUsingFullFeetTrace = true; // We're in the air and there's space below us, so use the full trace
				m_acceleration.z -= NextBotGravity.GetFloat(); // start our gravity now
			}
		}		
	}
}


//----------------------------------------------------------------------------------------------------------
/*
void ZombieBotLocomotion::StandUp( void )
{
	// make sure there is room to stand
	trace_t result;
	const float halfSize = GetHullWidth()/3.0f;
	Vector standHullMin( -halfSize, -halfSize, GetStepHeight() + 0.1f );
	Vector standHullMax( halfSize, halfSize, GetStandHullHeight() );
	
	TraceHull( GetFeet(), GetFeet(), standHullMin, standHullMax, MASK_NPCSOLID, m_nextBot, MASK_DEFAULTPLAYERSOLID, &result );

	if ( result.fraction >= 1.0f && !result.startsolid )
	{
		m_isCrouching = false;
	}
}
*/


//----------------------------------------------------------------------------------------------------------
/**
 * Initiate a climb to an adjacent high ledge
 */
bool ZombieBotLocomotion::ClimbUpToLedge( const Vector &landingGoal, const Vector &landingForward, const CBaseEntity *obstacle )
{
	if ( ZombieDebugClimb.GetBool() )
	{
		NDebugOverlay::Cross3D( GetFeet(), 5.0f, 0, 255, 0, true, 10.0f );
		NDebugOverlay::Cross3D( landingGoal, 5.0f, 0, 255, 0, true, 10.0f );
		NDebugOverlay::Line( GetFeet(), landingGoal, 0, 255, 0, true, 10.0f );
		NDebugOverlay::HorzArrow( landingGoal, landingGoal + 10.0f * landingForward, 2.0f, 0, 255, 0, 255, true, 10.0f );
	}

	// can only jump if we're on the ground
	if ( !IsOnGround() || m_isClimbingUpToLedge )
	{
		return false;
	}

	IBody *body = GetBot()->GetBodyInterface();
	float ledgeHeight = landingGoal.z - GetFeet().z;

	// select closest ledge climb activity
	Activity climbActivity = ACT_INVALID;
	const float fudge = 6.0f;
	float heightError = 0.0f;		// how much our fixed-height animation differs from the actual ledge height

	if ( ledgeHeight < 24.0f + fudge )
	{
		climbActivity = ACT_TERROR_CLIMB_24_FROM_STAND;
		heightError = ledgeHeight - 24.0f;
	}
	else if ( ledgeHeight < 36.0f + fudge )
	{
		climbActivity = ACT_TERROR_CLIMB_36_FROM_STAND;
		heightError = ledgeHeight - 36.0f;
	}
	else if ( ledgeHeight < 48.0f + fudge )
	{
		climbActivity = ACT_TERROR_CLIMB_48_FROM_STAND;
		heightError = ledgeHeight - 48.0f;
	}
	else if ( ledgeHeight < 60.0f + fudge )
	{
		climbActivity = ACT_TERROR_CLIMB_60_FROM_STAND;
		heightError = ledgeHeight - 60.0f;
	}
	else if ( ledgeHeight < 72.0f + fudge )
	{
		climbActivity = ACT_TERROR_CLIMB_72_FROM_STAND;
		heightError = ledgeHeight - 72.0f;
	}
	else if ( ledgeHeight < 84.0f + fudge )
	{
		climbActivity = ACT_TERROR_CLIMB_84_FROM_STAND;
		heightError = ledgeHeight - 84.0f;
	}
	else if ( ledgeHeight < 96.0f + fudge )
	{
		climbActivity = ACT_TERROR_CLIMB_96_FROM_STAND;
		heightError = ledgeHeight - 96.0f;
	}
	else if ( ledgeHeight < 108.0f + fudge )
	{
		climbActivity = ACT_TERROR_CLIMB_108_FROM_STAND;
		heightError = ledgeHeight - 108.0f;
	}
	else if ( ledgeHeight < 120.0f + fudge )
	{
		climbActivity = ACT_TERROR_CLIMB_120_FROM_STAND;
		heightError = ledgeHeight - 120.0f;
	}
	else if ( ledgeHeight < 132.0f + fudge )
	{
		climbActivity = ACT_TERROR_CLIMB_132_FROM_STAND;
		heightError = ledgeHeight - 132.0f;
	}
	else if ( ledgeHeight < 144.0f + fudge )
	{
		climbActivity = ACT_TERROR_CLIMB_144_FROM_STAND;
		heightError = ledgeHeight - 144.0f;
	}
	else if ( ledgeHeight < 156.0f + fudge )
	{
		climbActivity = ACT_TERROR_CLIMB_156_FROM_STAND;
		heightError = ledgeHeight - 156.0f;
	}
	else
	{
		climbActivity = ACT_TERROR_CLIMB_168_FROM_STAND;
		heightError = ledgeHeight - 168.0f;
	}


	// find actual climbing surface - use narrow hull for more accuracy with shallow glancing hits
	float hullWidth = body->GetHullWidth();
	const bool fixClimb = UseCollisionFix() && z_resolve_zombie_climb_up_ledge.GetBool();
	Vector hullBottom( -1.0f, -1.0f, GetStepHeight() + ( fixClimb ? 0.0f : 0.1f ) );
	Vector hullTop( 1.0f, 1.0f, landingGoal.z - GetFeet().z );
	if ( hullTop.z < hullBottom.z )
	{
		V_swap( hullTop.z, hullBottom.z );
	}
	trace_t result;
	NextBotTraversableTraceFilter filter( GetBot(), ILocomotion::IMMEDIATELY );

	result.startsolid = true;
	float backup;
	const float maxBackup = 3.0f * hullWidth;

	// this holds the position of the base of vertical ledge face we need to climb over
	Vector ledgePos( landingGoal.x, landingGoal.y, GetFeet().z );

	// find the surface normal of the ledge we must climb
	Vector ledgeNormal;

	// start right at climb destination and work backwards to find the ledge normal
	for( backup = 0.0f; backup <= maxBackup && ( result.startsolid || !result.DidHit() ); backup += hullWidth/2.0f )
	{
		// find actual position of ledge face
		TraceHull( ledgePos - backup * landingForward,
						GetFeet() + 10.0f * hullWidth * landingForward,
						hullBottom, hullTop, body->GetSolidMask(), &filter, &result );

		ledgeNormal = result.plane.normal;

		if ( ZombieDebugClimb.GetBool() )
		{
			 NDebugOverlay::SweptBox( ledgePos - backup * landingForward,
			 						  GetFeet() + 10.0f * hullWidth * landingForward,
			 						  hullBottom, hullTop, vec3_angle, result.startsolid ? 255 : 0, 255, 0, 255, 15.0f );
		}
	}

/*
	if ( DotProduct( landingForward, ledgeNormal ) > -0.5f )
	{
		// this ledge does not line up
		return;
	}
*/

	if ( backup <= maxBackup && result.DidHit() )
	{
		// make sure ledge normal is well behaved
		ledgeNormal.z = 0.0f;
		ledgeNormal.NormalizeInPlace();

		// position and orient for the climb animation

		// make sure the "sky" is open for us to climb up
		trace_t upResult;
		// A step-height gap under the hull lets the climb start inside a ledge.
		NextBotTraversableTraceFilter upFilter( GetBot(), fixClimb ? ILocomotion::EVENTUALLY : ILocomotion::IMMEDIATELY );
		Vector upMins = body->GetHullMins();
		if ( !fixClimb )
			upMins.z += GetStepHeight() + 0.1f;
		for( backup = 0.0f; backup <= maxBackup; backup += hullWidth/4.0f )
		{
			Vector start = ledgePos + backup * ledgeNormal;
			Vector end( start.x, start.y, landingGoal.z );
			TraceHull( start, end, upMins, body->GetHullMaxs(), body->GetSolidMask(), &upFilter, &upResult );

			if ( ZombieDebugClimb.GetBool() )
			{
				NDebugOverlay::SweptBox( ledgePos + backup * result.plane.normal, 
										 Vector( ledgePos.x + backup * ledgeNormal.x, ledgePos.y + backup * ledgeNormal.y, landingGoal.z ),
										 body->GetHullMins(), body->GetHullMaxs(), vec3_angle, upResult.DidHit() ? 255 : 0, 0, 255, 255, 15.0f );
			}

			if ( !upResult.DidHit() )
			{
				// can climb up here
				ledgePos += backup * ledgeNormal;
				break;
			}
		}

		// match ledge orientation
		QAngle angles;
		VectorAngles( -ledgeNormal, angles );
		m_nextBot->SetAbsAngles( angles );

		// match hands to ledge
		//const float fudge = 5.0f; // 1.0f;
		Vector startPos = ledgePos; // result.endpos + ( fudge + hullWidth/2.0f ) * result.plane.normal;
		startPos.z += heightError;

		DriveTo( startPos );

		if ( m_nextBot->IsDebugging( NEXTBOT_PATH ) )
		{
			NDebugOverlay::HorzArrow( ledgePos, ledgePos + 25.0f * ledgeNormal, 2.0f, 255, 255, 0, 255, true, 15.0f );
			NDebugOverlay::Circle( ledgePos, Vector( 1, 0, 0 ), Vector( 0, -1, 0 ), 3.0f, 255, 0, 0, 255, true, 15.0f );
		}
	}
	else 
	{
		if ( m_nextBot->IsDebugging( NEXTBOT_PATH ) )
		{
			DevMsg( "%3.2f: Can't find climb surface normal\n", gpGlobals->curtime );
		}

		// its better to be stuck than to climb thru thin air

		// stand still so stuck monitor will fire
//		m_desiredSpeed = 0.0f; // UNDONE: This makes the stuck monitor think the bot isn't trying to move, therefore he isn't stuck. (KWD)
		m_velocity = vec3_origin;
		m_acceleration = vec3_origin;

		return false;
	}


	if ( !body->StartActivity( climbActivity, IBody::MOTION_CONTROLLED_XY | IBody::MOTION_CONTROLLED_Z | IBody::ACTIVITY_TRANSITORY ) )
	{
		// body can't jump right now
		return false;
	}

	m_isJumping = true;
	m_isClimbingUpToLedge = true;
	m_ledgeJumpGoalPos = landingGoal;
	if ( fixClimb )
	{
		m_ClimbSlopeGrace.Start( 2.0f );
		if ( z_resolve_zombie_climb_up_ledge_debug.GetBool() )
			NDebugOverlay::Line( GetFeet(), landingGoal, 0, 255, 0, true, 15.0f );
	}

	// use crouch hull in case we're climbing into a small opening
	body->SetDesiredPosture( IBody::CROUCH );

	GetBot()->OnLeaveGround( m_nextBot->GetGroundEntity() );

	return true;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Initiate a jump across an empty volume of space to far side
 */
void ZombieBotLocomotion::JumpAcrossGap( const Vector &landingGoal, const Vector &landingForward )
{
	// can only jump if we're on the ground
	if ( !IsOnGround() )
	{
		return;
	}

	IBody *body = GetBot()->GetBodyInterface();
	if ( body )
	{
		if (!body->StartActivity( ACT_TERROR_JUMP_OVER_GAP ))
		{
			// body can't jump right now
			return;
		}
	}
	

	// scale impulse to land on target
	Vector toGoal = landingGoal - GetFeet();
	
	// equation doesn't work if we're jumping upwards
	float height = toGoal.z;
	toGoal.z = 0.0f;
	
	float range = toGoal.NormalizeInPlace();

	// jump out at 45 degree angle
	const float cos45 = 0.7071f;
	
	// avoid division by zero
	if ( height > 0.9f * range )
	{
		height = 0.9f * range;
	}
	
	// ballistic equation to find initial velocity assuming 45 degree inclination and landing at give range and height
	float launchVel = ( range / cos45 ) / sqrt( ( 2.0f * ( range - height ) ) / NextBotGravity.GetFloat() );

	Vector up( 0, 0, 1 );
	Vector ahead = up + toGoal;	
	ahead.NormalizeInPlace();

	//m_velocity = cos45 * launchVel * ahead;
	m_velocity = launchVel * ahead;
	m_acceleration = vec3_origin;
			
	m_isJumping = true;
	m_isJumpingAcrossGap = true;
	m_isClimbingUpToLedge = false;

	GetBot()->OnLeaveGround( m_nextBot->GetGroundEntity() );
}


//----------------------------------------------------------------------------------------------------------
/**
 * Initiate a simple undirected jump in the air
 */
void ZombieBotLocomotion::Jump( void )
{
	// can only jump if we're on the ground
	if ( !IsOnGround() )
	{
		return;
	}

	IBody *body = GetBot()->GetBodyInterface();
	if ( body )
	{
		if ( !body->StartActivity( ACT_TERROR_JUMP ) )
		{
			// body can't jump right now
			return;
		}
	}

	// jump straight up
	m_velocity.z = sqrt( 2.0f * NextBotGravity.GetFloat() * GetMaxJumpHeight() );
			
	m_isJumping = true;
	m_isClimbingUpToLedge = false;

	GetBot()->OnLeaveGround( m_nextBot->GetGroundEntity() );
}


//----------------------------------------------------------------------------------------------------------
/**
 * Set movement speed to running
 */
void ZombieBotLocomotion::Run( void )
{
	m_desiredSpeed = GetRunSpeed();
}


//----------------------------------------------------------------------------------------------------------
/**
 * Set movement speed to walking
 */
void ZombieBotLocomotion::Walk( void )
{
	m_desiredSpeed = GetWalkSpeed();
}


//----------------------------------------------------------------------------------------------------------
/**
 * Set movement speed to stopeed
 */
void ZombieBotLocomotion::Stop( void )
{
	m_desiredSpeed = 0.0f;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return true if standing on something
 */
bool ZombieBotLocomotion::IsOnGround( void ) const
{
	return (m_nextBot->GetGroundEntity() != NULL);
}


//----------------------------------------------------------------------------------------------------------
/**
 * Invoked when bot leaves ground for any reason
 */
void ZombieBotLocomotion::OnLeaveGround( CBaseEntity *ground )
{
	m_nextBot->SetGroundEntity( NULL );
	m_ground = NULL;

	if ( GetBot()->IsDebugging( NEXTBOT_LOCOMOTION ) )
	{
		DevMsg( "%3.2f: ZombieBotLocomotion::OnLeaveGround\n", gpGlobals->curtime );
	}
}


//----------------------------------------------------------------------------------------------------------
/** 
 * Invoked when bot lands on the ground after being in the air
 */
void ZombieBotLocomotion::OnLandOnGround( CBaseEntity *ground )
{
	if ( GetBot()->IsDebugging( NEXTBOT_LOCOMOTION ) )
	{
		DevMsg( "%3.2f: ZombieBotLocomotion::GetBot()->OnLandOnGround\n", gpGlobals->curtime );
	}
}


//----------------------------------------------------------------------------------------------------------
/**
 * Get maximum speed bot can reach, regardless of desired speed
 */
float ZombieBotLocomotion::GetSpeedLimit( void ) const
{
	// if we're crouched, move at reduced speed
	if ( !GetBot()->GetBodyInterface()->IsActualPosture( IBody::STAND ) )
	{
		return 0.75f * GetRunSpeed();
	}

	// no limit
	return 99999999.9f;
}



//----------------------------------------------------------------------------------------------------------
/**
 * get the linear acceleration over 1 second while on ground
 */
float ZombieBotLocomotion::GetGroundAcceleration( void ) const
{
	return NextBotAcceleration.GetFloat();
}



//----------------------------------------------------------------------------------------------------------
/**
 * get the constant turning degrees per second
 */
float ZombieBotLocomotion::GetYawRate( void ) const
{
	return NextBotYawRate.GetFloat();
}


//----------------------------------------------------------------------------------------------------------
/**
 * Climb the given ladder to the top and dismount
 */
void ZombieBotLocomotion::ClimbLadder( const CNavLadder *ladder, const CNavArea *dismountGoal )
{
	// if we're already climbing this ladder, don't restart
	if ( m_ladder == ladder && m_isGoingUpLadder )
	{
		return;
	}
	
	m_ladder = ladder;
	m_ladderDismountGoal = dismountGoal;
	m_isGoingUpLadder = true;

	IBody *body = GetBot()->GetBodyInterface();
	if ( body )
	{
		// line them up to climb in XY
		Vector mountSpot = m_ladder->m_bottom + m_ladder->GetNormal() * (0.75f * body->GetHullWidth());
		mountSpot.z = GetBot()->GetPosition().z;
		
		UpdatePosition( mountSpot );
		
		body->StartActivity( ACT_CLIMB_UP, IBody::MOTION_CONTROLLED_Z );
	}
}


//----------------------------------------------------------------------------------------------------------
/**
 * Descend the given ladder to the bottom and dismount
 */
void ZombieBotLocomotion::DescendLadder( const CNavLadder *ladder, const CNavArea *dismountGoal )
{
	// if we're already descending this ladder, don't restart
	if ( m_ladder == ladder && !m_isGoingUpLadder )
	{
		return;
	}

	m_ladder = ladder;
	m_ladderDismountGoal = dismountGoal;
	m_isGoingUpLadder = false;

	IBody *body = GetBot()->GetBodyInterface();
	if ( body )
	{
		// line them up to climb in XY
		Vector mountSpot = m_ladder->m_top + m_ladder->GetNormal() * (0.75f * body->GetHullWidth());
		mountSpot.z = GetBot()->GetPosition().z;

		UpdatePosition( mountSpot );

		float ladderYaw = UTIL_VecToYaw( -m_ladder->GetNormal() );

		QAngle angles = m_nextBot->GetLocalAngles();
		angles.y = ladderYaw;
		
		m_nextBot->SetLocalAngles( angles );

		body->StartActivity( ACT_CLIMB_DOWN, IBody::MOTION_CONTROLLED_Z );
	}
}


//----------------------------------------------------------------------------------------------------------
bool ZombieBotLocomotion::IsUsingLadder( void ) const
{
	return ( m_ladder != NULL );
}


//----------------------------------------------------------------------------------------------------------
/**
 * We are actually on the ladder right now, either climbing up or down
 */
bool ZombieBotLocomotion::IsAscendingOrDescendingLadder( void ) const
{
	return IsUsingLadder();
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return position of "feet" - point below centroid of bot at feet level
 */
const Vector &ZombieBotLocomotion::GetFeet( void ) const
{
	return m_nextBot->GetPosition();
}


//----------------------------------------------------------------------------------------------------------
void ZombieBotLocomotion::SetAcceleration( const Vector &accel )
{
	m_acceleration = accel;
}


//----------------------------------------------------------------------------------------------------------
void ZombieBotLocomotion::SetVelocity( const Vector &vel )
{
	m_velocity = vel;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return current world space velocity
 */
const Vector &ZombieBotLocomotion::GetVelocity( void ) const
{
	return m_velocity;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return true if given area can be used for navigation
 */
bool ZombieBotLocomotion::IsAreaTraversable( const CNavArea *baseArea ) const
{
	const TerrorNavArea *area = (TerrorNavArea *)baseArea;

	if (area->GetAttributes() & TerrorNavArea::NAV_TANK_ONLY)
	{
		return false;
	}

	if ( area->IsBlocked( TEAM_ZOMBIE ) )
	{
		return false;
	}

	if (area->GetAttributes() & TerrorNavArea::NAV_MOB_ONLY)
	{
		IBody *body = GetBot()->GetBodyInterface();
		return ( body && body->IsArousal( IBody::INTENSE ) );
	}

	return true;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return true if the given entity can be ignored during locomotion
 */
bool ZombieBotLocomotion::IsEntityTraversable( CBaseEntity *obstacle, TraverseWhenType when ) const
{
	if ( obstacle == NULL )
	{
		return false;
	}

	if ( obstacle->GetSpawnFlags() & SF_BREAK_HULK_ONLY )
	{
		return false;
	}
	
	if ( obstacle->GetSpawnFlags() & SF_BREAK_MOB_ONLY )
	{
		return false;
	}

	// ignore "flimsy" breakables
	if ( IsFlimsy( obstacle ) )
	{
		return true;
	}

	return ILocomotion::IsEntityTraversable( obstacle, when );
}


//----------------------------------------------------------------------------------------------------------
/**
 * Invoked when an bot reaches its MoveTo goal
 */
void ZombieBotLocomotion::OnMoveToSuccess( const Path *path )
{
	// stop
	m_velocity = vec3_origin;
	m_acceleration = vec3_origin;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Invoked when an bot fails to reach a MoveTo goal
 */
void ZombieBotLocomotion::OnMoveToFailure( const Path *path, MoveToFailureType reason )
{
	// stop
	m_velocity = vec3_origin;
	m_acceleration = vec3_origin;

	if ( reason == FAIL_NO_PATH_EXISTS )
	{
		// Add a small chunk to the exploit tracker (used in Survival mode)
		TerrorGameRules()->IncreaseSurvivalExploitAmount( 0.8f, ( path ? path->GetSubject() : NULL ) );
	}
}


//----------------------------------------------------------------------------------------------------------
/**
 * When bot enters a new navigation area
 */
void ZombieBotLocomotion::OnNavAreaChanged( CNavArea *newArea, CNavArea *oldArea )
{
}


//----------------------------------------------------------------------------------------------------------
void ZombieBotLocomotion::OnAnimationActivityComplete( int activity )
{
	if ( m_ladder && activity == ACT_TERROR_LADDER_DISMOUNT )
	{
		// reset pitch
		QAngle angles = m_nextBot->GetAbsAngles();
		angles.x = 0.0f;
		m_nextBot->SetAbsAngles( angles );

		// we're off the ladder
		m_ladder = NULL;		
	}
}


//----------------------------------------------------------------------------------------------------------
void ZombieBotLocomotion::OnContact( CBaseEntity *other, CGameTrace *result /*= NULL */ )
{

}


//----------------------------------------------------------------------------------------------------------
bool ZombieBotLocomotion::DidJustJump( void ) const
{
	return IsClimbingOrJumping() && (m_nextBot->GetAbsVelocity().z > 0.0f);
}


//----------------------------------------------------------------------------------------------------------
/**
 * Rotate body to face towards "target"
 */
void ZombieBotLocomotion::FaceTowards( const Vector &target )
{
	const float deltaT = GetUpdateInterval();
	
	QAngle angles = m_nextBot->GetLocalAngles();
	
	float desiredYaw = UTIL_VecToYaw( target - GetFeet() );

	float angleDiff = UTIL_AngleDiff( desiredYaw, angles.y );
	
	float deltaYaw = GetYawRate() * deltaT;
	
	if (angleDiff < -deltaYaw)
	{
		angles.y -= deltaYaw;
	}
	else if (angleDiff > deltaYaw)
	{
		angles.y += deltaYaw;
	}
	else
	{
		angles.y = desiredYaw;
	}
	
	m_nextBot->SetLocalAngles( angles );
}



