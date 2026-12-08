// TankLocomotion.cpp
// Implementation of Tank locomotion
// Author: Michael Booth, May 2008

#include "cbase.h"
#include "func_break.h"
#include "terrornav.h"
#include "activitylist.h"
#include "cs_gamerules.h" // for entityplacementtest

#include "tank.h"
#include "tanklocomotion.h"
#include "abilities/baseability.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------
TankLocomotion::TankLocomotion( INextBot *bot ) : PlayerLocomotion( bot ) 
{ 
}


//-----------------------------------------------------------------------------------------------------
/**
 * Reset to initial state
 */
void TankLocomotion::Reset( void )
{
	m_flFacingEaseInTime = 0.08f;
}


//-----------------------------------------------------------------------------------------------------
/**
 * Update internal state
 */
void TankLocomotion::Update( void )
{
	PlayerLocomotion::Update();
}


//-----------------------------------------------------------------------------------------------------
bool TankLocomotion::IsAreaTraversable( const CNavArea *baseArea ) const
{
	const TerrorNavArea *area = (TerrorNavArea *)baseArea;

	if ( area->GetAttributes() & TerrorNavArea::NAV_TANK_ONLY )
	{
		return true;
	}

	if ( area->GetAttributes() & TerrorNavArea::NAV_MOB_ONLY )
	{
		return false;
	}

	if ( area->IsBlocked( TEAM_ZOMBIE ) )
	{
		return false;
	}

	return true;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return true if the given entity can be ignored during locomotion
 */
bool TankLocomotion::IsEntityTraversable( CBaseEntity *obstacle, TraverseWhenType when ) const
{
	if ( obstacle->GetSpawnFlags() & SF_BREAK_HULK_ONLY )
	{
		return true;
	}

	// Tanks ignore physics props they can slug around
	IPhysicsObject *physicsProp = obstacle->VPhysicsGetObject();
	if ( physicsProp && obstacle->GetMoveType() == MOVETYPE_VPHYSICS && physicsProp->IsMoveable() )
	{
		return true;
	}

	if ( obstacle->GetSpawnFlags() & SF_BREAK_MOB_ONLY )
	{
		return true;
	}

	// ignore "flimsy" obstacles
	if ( IsFlimsy( obstacle ) )
	{
		return true;
	}

	// Tanks ignore objects parented to physics props they can slug around.
	// This is for windshield dynamic props parented to physics cars.
	CBaseEntity *obstacleParent = obstacle->GetParent();
	if ( obstacleParent )
	{
		IPhysicsObject *parentPhysicsObject = obstacleParent->VPhysicsGetObject();
		if ( parentPhysicsObject && obstacleParent->GetMoveType() == MOVETYPE_VPHYSICS && parentPhysicsObject->IsMoveable() )
		{
			return true;
		}
	}

	return ILocomotion::IsEntityTraversable( obstacle, when );
}


//----------------------------------------------------------------------------------------------------------
/**
 * Initiate a jump to an adjacent high ledge, return false if climb can't start
 */
bool TankLocomotion::ClimbUpToLedge( const Vector &landingGoal, const Vector &landingForward, const CBaseEntity *obstacle )
{
	if ( !IsOnGround() || IsClimbingOrJumping() )
	{
		// already climbing or otherwise not on the ground
		return false;
	}

	if ( !IsClimbPossible( GetBot(), obstacle ) )
	{
		return false;
	}

	CTerrorPlayer *player = static_cast< CTerrorPlayer * >( GetBot()->GetEntity() );
	Tank *me = (Tank *)GetBot()->GetEntity();

	CBaseAbility *ability = me->GetCustomAbility();
	if ( ability && ability->IsActive() )
	{
		// throwing a rock - don't climb
		return false;
	}

	Vector startingFeet = GetFeet();
	Vector toGoal = landingGoal - startingFeet;

	// find actual climbing surface - use narrow hull for more accuracy with shallow glancing hits
	Vector hullBottom( -1.0f, -1.0f, GetStepHeight() + 0.1f );
	Vector hullTop( 1.0f, 1.0f, 30.0f + landingGoal.z - GetFeet().z );		// there must be room above the ledge for us to stand
	if ( hullTop.z < hullBottom.z )
	{
		V_swap( hullTop.z, hullBottom.z );
	}
	trace_t result;
	NextBotTraversableTraceFilter filter( GetBot(), ILocomotion::IMMEDIATELY );

	const float ledgeHeight = toGoal.z;

	const float lowLedgeMinHeight = 30.0f;
	if ( ledgeHeight < lowLedgeMinHeight )
	{
		// just jump
		// call base class to set state flags, etc
		return PlayerLocomotion::ClimbUpToLedge( landingGoal, landingForward, obstacle );
	}

	// the first time this is ever run, cache off the possible climb heights. (hint: they don't quite match the values in the activity name!)
	struct TankJumpAnimHeightType
	{
		Activity activity;
		float height;
	};
	static TankJumpAnimHeightType climbActivities[] =
	{
		{ACT_TERROR_CLIMB_36_FROM_STAND, 0},
		{ACT_TERROR_CLIMB_38_FROM_STAND, 0},
		{ACT_TERROR_CLIMB_50_FROM_STAND, 0},
		{ACT_TERROR_CLIMB_70_FROM_STAND, 0},
		{ACT_TERROR_CLIMB_115_FROM_STAND, 0},
		{ACT_TERROR_CLIMB_130_FROM_STAND, 0},
		{ACT_TERROR_CLIMB_150_FROM_STAND, 0},
		{ACT_TERROR_CLIMB_166_FROM_STAND, 0},
	};
	const int nNumClimbActivities = ARRAYSIZE( climbActivities );
	static bool bClimbActivitiesInitialized = false;
	if ( !bClimbActivitiesInitialized )
	{
		bClimbActivitiesInitialized = true;
		for ( int i = 0; i < nNumClimbActivities; ++i )
		{
			int climbSequence = player->SelectWeightedSequence( climbActivities[i].activity );
			Vector climbDelta;
			player->GetSequenceLinearMotion( climbSequence, &climbDelta );
			climbActivities[i].height = climbDelta.z;
		}
	}

	// select best ledge climb activity. The ledge will be at or above the climb z distance, so the tank will
	// interpolate up to the initial climb position. Note that it's possible for the tank to move down slightly if the ledge height
	// is between the 36 and 38 climb heights.
	int iWhichClimb = 1;
	for ( int i = nNumClimbActivities - 1; i > 1; --i )
	{
		if ( ledgeHeight >= climbActivities[i].height )
		{
			iWhichClimb = i;
			break;
		}
	}
	if ( iWhichClimb == 1 && ledgeHeight < climbActivities[0].height ) // special case "jump" climb, as it can only climb ledges lower than its z distance.
		iWhichClimb = 0;

	Activity climbActivity = climbActivities[iWhichClimb].activity;

	Vector landingForward2D( landingForward.x, landingForward.y, 0.f );
	landingForward2D.NormalizeInPlace();
	QAngle landingForwardAngles;
	VectorAngles( landingForward2D, landingForwardAngles );
	float ang = landingForwardAngles.y;
	
	m_isClimbingUpToLedge = true;
	m_landingGoal = landingGoal;
	m_hasLeftTheGround = false;

	// duck while climbing because the climb hull uses our duck hull size. Otherwise we get stuck in certain narrow climb areas
	player->m_Local.m_bDucked = true;
	player->m_Local.m_bDucking = false;
	player->AddFlag( FL_DUCKING );
	player->UpdateCollisionBounds();

	player->GetPlayerAnimState()->StopAllGestures();
	player->DoAnimationEvent( PLAYERANIMEVENT_TANK_CLIMB, iWhichClimb );
	player->SetHangNormal( -landingForward2D );

	player->SetAbsVelocity( Vector( 0.f, 0.f, 0.f ) );
	player->SetAbsAngles( QAngle( 0.f, ang, 0.f ) );

	if( climbActivity != ACT_TERROR_CLIMB_36_FROM_STAND ) // mantle up is handled differently than other climbs
	{		
		int climbSequence = player->SelectWeightedSequence( climbActivity ); //player->GetSequence();
		Vector climbDelta;
		player->GetSequenceLinearMotion( climbSequence, &climbDelta );
		VectorYawRotate( climbDelta, ang, climbDelta );
		
		player->SetMoveType( MOVETYPE_CUSTOM ); // prevents snapping back to ground
		player->SetAbsOrigin( landingGoal - climbDelta ); // put in correct position to reach landing position
	}

	if ( GetBot()->IsDebugging( NEXTBOT_LOCOMOTION ) )
	{
		NDebugOverlay::HorzArrow( landingGoal, landingGoal + 50.0f * -landingForward2D, 10.0f, 255, 255, 0, 255, true, 10.0f );
		NDebugOverlay::Box( landingGoal, VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX, 0, 255, 0, 10, 10.0f );
	}

	// make a noise
	player->EmitSound( "HulkZombie.StartLedgeClimb" );

	return true;
}


//----------------------------------------------------------------------------------------------------
/**
 * Return true if standing on something
 */
bool TankLocomotion::IsOnGround( void ) const
{
	Tank *me = (Tank *)GetBot()->GetEntity();

	if ( me->IsMotionControlledZ( me->GetMainActivity() ) )
	{
		// can't be on ground while Z is controlled by animation
		return false;
	}

	return PlayerLocomotion::IsOnGround();
}


//-----------------------------------------------------------------------------------------------------
// This method appears to never be called. Was its underlying mechanism disabled at some point? (ryant 8/19/09)
void TankLocomotion::OnAnimationActivityComplete( int activity )
{
	Tank *me = (Tank *)GetBot()->GetEntity();

	switch ( activity )
	{
	case ACT_TERROR_CLIMB_36_FROM_STAND:
	case ACT_TERROR_CLIMB_38_FROM_STAND:
	case ACT_TERROR_CLIMB_50_FROM_STAND:
	case ACT_TERROR_CLIMB_70_FROM_STAND:
	case ACT_TERROR_CLIMB_115_FROM_STAND:
	case ACT_TERROR_CLIMB_130_FROM_STAND:
	case ACT_TERROR_CLIMB_150_FROM_STAND:
	case ACT_TERROR_CLIMB_166_FROM_STAND:
		{
			// all but the _36 activity noclip, and that one can bonk against the world, so unstick us at the end
			// at the start of the climb, we knew m_landingGoal was good, so use that spot.
			me->SetAbsOrigin( m_landingGoal );

			trace_t result;
			CTraceFilterNoNPCsOrPlayer filter( me, COLLISION_GROUP_PLAYER_MOVEMENT );
			const Vector &mins = me->GetPlayerMins();
			const Vector &maxs = me->GetPlayerMaxs();

			UTIL_TraceHull( m_landingGoal, m_landingGoal, mins, maxs, me->PlayerSolidMask(), &filter, &result );

			// Tanks ignore MOB_ONLY breakable railings when finding climbing spots, because the filter for that ignores
			// immediately traversable entities.  When we're done with the climb, break the railing so we're not stuck
			// in it forever.
			bool shouldBreak = result.m_pEnt && IsEntityTraversable( result.m_pEnt, IMMEDIATELY );
			if ( shouldBreak )
			{
				float damage = TheDirector->GetTankDamage( result.m_pEnt );
				if ( damage > 0.0f )
				{
					CTakeDamageInfo damageInfo( me, me, damage, DMG_CLUB );
					CalculateMeleeDamageForce( &damageInfo, me->GetAbsVelocity(), me->Weapon_ShootPosition(), 1.0f );
					ClearMultiDamage();
					result.m_pEnt->DispatchTraceAttack( damageInfo, me->GetAbsVelocity(), &result ); 
					ApplyMultiDamage();
				}
			}
		}
		break;

	default:
		break;
	}
}

//-----------------------------------------------------------------------------------------------------
void TankLocomotion::OnAnimationActivityInterrupted( int activity )
{
	Tank *me = (Tank *)GetBot()->GetEntity();

	switch ( activity )
	{
		// these activities noclip, so unstick us at the end
	case ACT_TERROR_CLIMB_38_FROM_STAND:
	case ACT_TERROR_CLIMB_50_FROM_STAND:
	case ACT_TERROR_CLIMB_70_FROM_STAND:
	case ACT_TERROR_CLIMB_115_FROM_STAND:
	case ACT_TERROR_CLIMB_130_FROM_STAND:
	case ACT_TERROR_CLIMB_150_FROM_STAND:
	case ACT_TERROR_CLIMB_166_FROM_STAND:
		{
			const Vector &origin = me->GetAbsOrigin();
			trace_t result;
			UTIL_TraceEntity( me, origin, origin, me->PlayerSolidMask(), &result );
			if ( result.startsolid )
			{
				// We were interrupted (by a pipe bomb) mid-climb, which can no-clip through the world.
				// We need to fix up the movement with a big hammer like EntityPlacementTest to avoid being
				// stuck forever.
				Vector outPos;
				if ( EntityPlacementTest( me, origin, outPos, false ) )
				{
					me->SetAbsOrigin( outPos );
				}
			}
		}
		break;

	default:
		break;
	}
}
