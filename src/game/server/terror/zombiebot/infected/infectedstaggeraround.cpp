// InfectedStaggerAround.cpp	
// Stumble around randomly
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"
#include "vprof.h"
#include "activitylist.h"

#include "terrorshared.h"

#include "infected.h"
#include "infectedstaggeraround.h"

#include "infectedstandingactivity.h"
#include "infectedstanddazed.h"
#include "infectedalert.h"

#include "nextbotutil.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


ConVar StumbleMaxCurveRate( "z_stumble_max_curve_rate", "10", FCVAR_CHEAT, "Maximum degrees/sec turning while stumbling forward" );
ConVar StumbleMaxCurveAccel( "z_stumble_max_curve_accel", "5", FCVAR_CHEAT, "Rate of turn increase per second" );
ConVar ZombieLeanWallAlignSpeed( "z_lean_wall_align_speed", "300", FCVAR_CHEAT );


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedStaggerAround::OnStart( Infected *me, ZombieAction *priorAction )
{
	StartStaggering( me );
	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedStaggerAround::Update( Infected *me, float interval )
{
	VPROF_BUDGET( "InfectedStaggerAround::Update", "NextBot" );

	// curve a bit while wandering
	m_curve += interval * StumbleMaxCurveAccel.GetFloat();
	if ( m_curve > m_curveLimit )
	{
		m_curve = m_curveLimit;
	}
	
	me->SetLocalAngles( me->GetLocalAngles() + QAngle( 0, m_curve * interval, 0 ) );

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedStaggerAround::OnResume( Infected *me, ZombieAction *interruptingAction )
{
	StartStaggering( me );
	
	return Continue();
}


//----------------------------------------------------------------------------------------------
void InfectedStaggerAround::StartStaggering( Infected *me )
{
	me->GetBodyInterface()->StartActivity( ACT_TERROR_WALK_NEUTRAL, IBody::MOTION_CONTROLLED_XY );

	m_curveLimit = RandomFloat( -StumbleMaxCurveRate.GetFloat(), StumbleMaxCurveRate.GetFloat() );
	m_curve = 0.0f;
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedStaggerAround::OnContact( Infected *me, CBaseEntity *other, CGameTrace *result )
{
	if ( other == NULL || ( result && result->startsolid ) )
	{
		return TryContinue();
	}
	
	CBaseCombatCharacter *actor = other->MyCombatCharacterPointer();
	if ( actor && IsASurvivorTeam( actor->GetTeamNumber() ) && me->ReactToSurvivorContact() )
	{
		// bumped into a Survivor!
		return TryChangeTo( new InfectedAlert( actor->WorldSpaceCenter(), InfectedAlert::HEARD_NOISE ) );
	}
	
	if ( IsSuspended() )
	{
		// already doing something else, don't try to avoid the wall again
		return TryContinue();
	}
	
	// bumped into a wall or something
	if ( result->plane.normal.z < 0.1f && ( !other || other->IsWorld() ) )
	{
		return TrySuspendFor( new InfectedLeanOnWall( result ), RESULT_TRY, "Bumped into a wall" );
	}

	return TrySuspendFor( new InfectedStandingActivity( ACT_TERROR_ABOUT_FACE_NEUTRAL ), RESULT_TRY, "Bumped into something" );
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedStaggerAround::OnAnimationActivityComplete( Infected *me, int activity )
{
	if ( activity == ACT_TERROR_WALK_NEUTRAL )
	{
		// done with our stagger - stand for a moment
		return TryChangeTo( new InfectedStandDazed );
	}
	
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
InfectedLeanOnWall::InfectedLeanOnWall( CGameTrace *result )
{
	m_wallNormal = result->plane.normal;
}


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedLeanOnWall::OnStart( Infected *me, ZombieAction *priorAction )
{
	QAngle alignAngles;
	Vector forward, right, up;
	me->GetVectors( &forward, &right, &up );

	const float c45 = 0.7071f;
	float dot = DotProduct( forward, m_wallNormal );
	if ( dot < -c45 )
	{
		m_desiredActivity = ACT_TERROR_LEAN_FORWARD_IDLE;

		// match wall orientation
		VectorAngles( -m_wallNormal, alignAngles );
	}
	else if ( dot > c45 )
	{
		m_desiredActivity = ACT_TERROR_LEAN_BACKWARD_IDLE;

		// match wall orientation
		VectorAngles( m_wallNormal, alignAngles );
	}
	else
	{
		if ( DotProduct( right, m_wallNormal ) > 0.0f )
		{
			m_desiredActivity = ACT_TERROR_LEAN_LEFTWARD_IDLE;

			// match wall orientation
			VectorAngles( Vector( -m_wallNormal.y, m_wallNormal.x, 0.0f ), alignAngles );
		}
		else
		{
			m_desiredActivity = ACT_TERROR_LEAN_RIGHTWARD_IDLE;

			// match wall orientation
			VectorAngles( Vector( m_wallNormal.y, -m_wallNormal.x, 0.0f ), alignAngles );
		}
	}


	// verify there is something to lean on 
	trace_t supportResult;
	NextBotTraversableTraceFilter filter( me, ILocomotion::IMMEDIATELY );

	const float halfSize = me->GetBodyInterface()->GetHullWidth()/2.0f;
	const float hullWidth = 0.5f * halfSize;
	Vector mins, maxs;

	if ( m_desiredActivity == ACT_TERROR_LEAN_BACKWARD_IDLE )
	{
		// hip height support
		mins = Vector( -hullWidth, -hullWidth, 0.4f * me->GetBodyInterface()->GetStandHullHeight() );
		maxs = Vector( hullWidth, hullWidth, 0.6f * me->GetBodyInterface()->GetStandHullHeight() );
	}
	else
	{
		// shoulder height support
		mins = Vector( -hullWidth, -hullWidth, 0.75f * me->GetBodyInterface()->GetStandHullHeight() );
		maxs = Vector( hullWidth, hullWidth, me->GetBodyInterface()->GetStandHullHeight() );
	}

	UTIL_TraceHull( me->GetPosition(), me->GetPosition() - halfSize * m_wallNormal, mins, maxs, me->GetBodyInterface()->GetSolidMask(), &filter, &supportResult );

	if ( !supportResult.DidHit() )
	{
		// no support - turn around
		return ChangeTo( new InfectedStandingActivity( ACT_TERROR_ABOUT_FACE_NEUTRAL ), "No support for lean" );
	}


	m_desiredYaw = alignAngles.y;

	me->GetBodyInterface()->StartActivity( m_desiredActivity, IBody::MOTION_CONTROLLED_XY );

	m_timer.Start( RandomFloat( 5.0f, 20.0f ) );

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedLeanOnWall::Update( Infected *me, float interval )
{
	if ( m_timer.IsElapsed() )
	{
		if ( m_desiredActivity == ACT_TERROR_LEAN_BACKWARD_IDLE )
		{
			// don't need to turn around - we're facing away from the wall
			return Done();
		}

		return ChangeTo( new InfectedStandingActivity( ACT_TERROR_ABOUT_FACE_NEUTRAL ), "Finished with lean" );
	}

	const QAngle &currentAngles = me->GetAbsAngles();
	QAngle desiredAngles( currentAngles.x, m_desiredYaw, 0.0f );
	QAngle alignAngles;

	alignAngles.y = ApproachAngle( desiredAngles.y, currentAngles.y, ZombieLeanWallAlignSpeed.GetFloat() * interval );
	alignAngles.x = ApproachAngle( desiredAngles.x, currentAngles.x, ZombieLeanWallAlignSpeed.GetFloat() * interval );
	alignAngles.z = 0.0f;

	me->SetAbsAngles( alignAngles );

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedLeanOnWall::OnResume( Infected *me, ZombieAction *interruptingAction )
{
	return Done();
}

