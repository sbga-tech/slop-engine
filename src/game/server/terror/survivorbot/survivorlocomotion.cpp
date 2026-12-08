// SurvivorLocomotion.cpp
// Implementation of SurvivorBot locomotion
// Author: Michael Booth, November 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"
#include "obstacle_pushaway.h"	// for isbreakableentity()

#include "survivorbot/survivorbot.h"
#include "survivorbot/survivorlocomotion.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


ConVar SurvivorBotLocomotionWaitThreshold( "sb_locomotion_wait_threshold", "10", FCVAR_CHEAT );
ConVar SurvivorBotDebugLocomotion( "sb_debug_locomotion", "0", FCVAR_CHEAT );
extern ConVar NextBotPlayerMove;
extern ConVar ZombieGunDamage;

//-----------------------------------------------------------------------------------------------------
SurvivorLocomotion::SurvivorLocomotion( INextBot *bot ) : PlayerLocomotion( bot ) 
{ 
	m_approachAccum = vec3_origin;
	m_approachAccumWeight = 0;
	m_approachCount = 0;
	m_lastPos = vec3_origin;
	m_wasMoving = false;
	m_stopTimer.Invalidate();
}


//-----------------------------------------------------------------------------------------------------
void SurvivorLocomotion::Reset( void )
{
	BaseClass::Reset();

	m_approachAccum = vec3_origin;
	m_approachAccumWeight = 0;
	m_approachCount = 0;
	m_wasMoving = false;
	m_lastPos = vec3_origin;
	m_stopTimer.Invalidate();
}


//-----------------------------------------------------------------------------------------------------
// Update internal state
void SurvivorLocomotion::Update( void )
{
	BaseClass::Update();

	CTerrorPlayer *player = (CTerrorPlayer *)GetBot()->GetEntity();

	// if stop timer is running, our accumulated motion has neared zero.
	// to avoid "dithering" and vibrating very close to zero velocity, we just
	// stop moving for a short time.
	if ( !m_stopTimer.IsElapsed() ||
		!player->IsAbleToMove() ||	// incap, tongue/pounce victim, etc
		player->IsImmobilized() ||	// healing, using minigun, etc
		//player->m_flVelocityModifier < 1.0f ||	// pounded on by infected
		player->IsStaggering() ||	// staggering from explosion
		!NextBotPlayerMove.GetBool() )	// debug stoppage
	{
		// only stop if we're on the ground, otherwise falling perfectly balanced onto steep slopes can stop/stick us
		if ( IsOnGround() )
		{
			m_approachAccum = vec3_origin;
			m_approachAccumWeight = 0;
			m_approachCount = 0;
			m_wasMoving = false;
			m_lastPos = GetFeet();

			ClearStuckStatus();

			return;
		}
	}

	if ( m_approachAccumWeight > 0.0f )
	{
		// Only pause movement as a result of blending several Approach() calls.
		if ( m_approachCount > 1 && GetUpdateInterval() > 0.0f && !IsUsingLadder() && IsOnGround() )
		{
			// because we only have data from Approach() calls, and not collision
			// reaction forces, we have to compare the actual change in position
			// from last frame to know if we're stopped
			float velocity = ( GetFeet() - m_lastPos ).Length() / GetUpdateInterval();

			if ( velocity > SurvivorBotLocomotionWaitThreshold.GetFloat() )
			{
				// we're moving
				m_wasMoving = true;
			}
			else
			{
				// stopped or moving very slowly - are we starting or stopping?
				if ( m_wasMoving )
				{
					// we're stopping, so stop completely and wait for a moment
					m_stopTimer.Start( RandomFloat( 2.0f, 3.0f ) );
					ClearStuckStatus();
					return;
				}
			}
		}

		// move to weighted sum of Approach() calls since last update
		m_approachAccum /= m_approachAccumWeight;

		if ( SurvivorBotDebugLocomotion.GetBool() && GetUpdateInterval() > 0 )
		{
			NDebugOverlay::HorzArrow( GetFeet(), GetFeet() + m_approachAccum/ GetUpdateInterval(), 5.0f, 255, 0, 0, 255, true, 0.1f );
		}

		m_lastPos = GetFeet();

		Vector goal = GetFeet() + m_approachAccum;

		// if this approach would move us into a "damaging" area, wait, unless we are already burning
		CNavArea *myArea = player->GetLastKnownArea();
		CNavArea *newArea = TheNavMesh->GetNavArea( goal );
		if ( myArea && newArea && !myArea->IsDamaging() && newArea->IsDamaging() && player->GetTimeSinceBurned() < 10.0f )
		{
			m_stopTimer.Start( RandomFloat( 2.0f, 3.0f ) );
			ClearStuckStatus();
			return;
		}

		PlayerLocomotion::Approach( goal );

		m_approachAccum = vec3_origin;
		m_approachAccumWeight = 0;
		m_approachCount = 0;
	}

	// look ahead for breakables in our path
	IBody *body = GetBot()->GetBodyInterface();

	// don't use NextBotTraversableTraceFilter here, since it will totally skip "flimsy" breakables, etc
	NextBotTraceFilterIgnoreActors filter( GetBot()->GetEntity(), COLLISION_GROUP_NONE );
	trace_t result;

	Vector mins( -1.0f, -1.0f, -1.0f );
	Vector maxs( 1.0f, 1.0f, 1.0f );
	const Vector &center = GetBot()->GetEntity()->WorldSpaceCenter();

	Vector ahead = center + 50.0f * GetGroundMotionVector();

	UTIL_TraceHull( center, ahead, mins, maxs, body->GetSolidMask(), &filter, &result );

	if ( result.DidHitNonWorldEntity() )
	{
		// We need to package along the amount and type of damage we intend to do
		CTakeDamageInfo info( player, player, player->GetActiveWeapon(), vec3_origin, vec3_origin, ZombieGunDamage.GetFloat(), DMG_CLUB );
		if ( IsBreakableEntity( result.m_pEnt, false, false, &info ) )
		{
			SurvivorBot *me = static_cast< SurvivorBot * >( GetBot()->GetEntity() );

			// look at the breakable in our way and smash it
			me->GetBodyInterface()->AimHeadTowards( me->WorldSpaceCenter() + 50.0f * GetGroundMotionVector(), IBody::CRITICAL, 0.5f, &g_SurvivorBotMeleeOnReply, "Looking toward breakable for melee swing" );
		}
	}
}


//-----------------------------------------------------------------------------------------------------
// Move directly towards the given position
void SurvivorLocomotion::Approach( const Vector &goalPos, float goalWeight )
{
	// accumulate a weighted sum of desired movements that will be applied next Update()
	Vector to = goalPos - GetFeet();
	to.NormalizeInPlace();

	m_approachAccum += goalWeight * to;
	m_approachAccumWeight += goalWeight;
	++m_approachCount;

	if ( SurvivorBotDebugLocomotion.GetBool() )
	{
		float width = MIN( 5.0f * goalWeight, 10.0f );
		NDebugOverlay::HorzArrow( GetFeet(), GetFeet() + 25.0f * to, width, 255, 255, 0, 255, true, 0.1f );
	}
}


//-----------------------------------------------------------------------------------------------------
bool SurvivorLocomotion::IsAreaTraversable( const CNavArea *baseArea ) const
{
	const TerrorNavArea *area = static_cast< const TerrorNavArea * >( baseArea );
	
	if ( area->HasAttributes( TerrorNavArea::NAV_MOB_ONLY | TerrorNavArea::NAV_TANK_ONLY ) )
	{
		return false;
	}

	if ( area->IsBlocked( TEAM_SURVIVOR ) )
	{
		return false;
	}

	return true;
}


//-----------------------------------------------------------------------------------------------------
/**
 * Return true if the given entity can be ignored during locomotion
 */
bool SurvivorLocomotion::IsEntityTraversable( CBaseEntity *obstacle, TraverseWhenType when ) const
{
	// ignore "flimsy" obstacles
	if ( IsFlimsy( obstacle ) )
	{
		return true;
	}

	return BaseClass::IsEntityTraversable( obstacle, when );
}


//----------------------------------------------------------------------------------------------------
/**
* Is in the middle of a complex action (climbing a ladder, climbing a ledge, jumping, etc) that shouldn't be interrupted
*/
bool SurvivorLocomotion::IsScrambling( void ) const
{
	// consider players who are dismounting from a ladder to still be "scrambling"
	if ( ( (CTerrorPlayer *)GetBot()->GetEntity() )->GetTimeSinceLastOnLadder() < 1.0f )
	{
		return true;
	}

	return BaseClass::IsScrambling();
}

