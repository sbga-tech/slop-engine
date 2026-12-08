// InfectedBehavior.cpp	
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "activitylist.h"

#include "infected.h"
#include "infectedbehavior.h"

#include "infectedchangeposture.h"
#include "infecteddying.h"
#include "infectedbackoff.h"
#include "infectedburn.h"
#include "infectedwander.h"
#include "infectedshoved.h"
#include "infectedambientmob.h"

#include "nextbotpathfollow.h"
#include "nextbot/behavior/behaviormoveto.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieInvulnerability;

//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
/**
 * Drive the bot to the marked position for testing
 */
class DebugMoveTo : public ZombieAction
{
public:
	DebugMoveTo( const Vector &pos );

	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );

	virtual ZombieEventDesiredResult OnContact( Infected *me, CBaseEntity *other, CGameTrace *result = NULL );

	virtual const char *GetName( void ) const	{ return "DebugMoveTo"; }

	virtual bool IsAbleToBlockMovementOf( const INextBot *botInMotion ) const	{ return false; }

private:
	Vector m_goal;
	PathFollower m_path;
	CountdownTimer m_timeoutTimer;
};


//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
DebugMoveTo::DebugMoveTo( const Vector &pos )
{
	m_goal = pos;
}


//----------------------------------------------------------------------------------------------
ZombieActionResult DebugMoveTo::OnStart( Infected *me, ZombieAction *priorAction )
{
	InfectedPathCost cost( me );
	m_path.Compute( me, m_goal, cost );

	me->GetBodyInterface()->SetArousal( IBody::ALERT );
	
	m_timeoutTimer.Start( 20.0f );
	me->ClearImmobileStatus();

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult DebugMoveTo::Update( Infected *me, float interval )
{
	IBody *body = me->GetBodyInterface();
	ILocomotion *mover = me->GetLocomotionInterface();

	// make sure we're standing
	if ( body->IsActualPosture( IBody::SIT ) || body->IsActualPosture( IBody::LIE ) )
	{
		return SuspendFor( new InfectedChangePosture( IBody::STAND ) );
	}

	// move along our current path
	m_path.Update( me );
	
	const float close = 20.0f;
	if ( m_timeoutTimer.IsElapsed() || !m_path.IsValid() || ( me->GetAbsOrigin() - m_goal ).IsLengthLessThan( close ) )
	{
		return Done();
	}

	if ( me->IsImmobile() && me->GetImmobileDuration() > 5.0f )
	{
		// can't reach goal - get mad
		if ( !body->IsActivity( ACT_TERROR_UNABLE_TO_REACH_TARGET ) )
		{
			body->StartActivity( ACT_TERROR_UNABLE_TO_REACH_TARGET, IBody::MOTION_CONTROLLED_XY );
		}

		return Done();
	}

	if ( me->IsDebugging( NEXTBOT_PATH ) )
	{
		m_path.Draw();
	}

	// set animation state	
	if ( !mover->IsClimbingOrJumping() && !mover->IsUsingLadder() && mover->IsOnGround() )
	{	
		if ( body->IsActualPosture( IBody::STAND ) )
		{
			if ( !body->IsActivity( ACT_TERROR_RUN_INTENSE ) )
			{
				body->StartActivity( ACT_TERROR_RUN_INTENSE );
			}
		}
		else if ( !body->IsActivity( ACT_TERROR_CROUCH_RUN_INTENSE ) )
		{
			body->StartActivity( ACT_TERROR_CROUCH_RUN_INTENSE );
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult DebugMoveTo::OnContact( Infected *me, CBaseEntity *other, CGameTrace *result )
{
	return TryContinue();
}



//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
InfectedBehavior::InfectedBehavior( void )
{
	// randomize the number of melee hits to kill us
	m_meleeStruckCount = RandomInt( 2, 5 );
}


//----------------------------------------------------------------------------------------------
ZombieAction *InfectedBehavior::InitialContainedAction( Infected *me )
{
	return new InfectedWander;
}


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedBehavior::Update( Infected *me, float interval )
{
	// TODO: Figure out why some zombies are not dying
	if ( me->GetHealth() <= 0.0f )
	{
		UTIL_Remove( me );
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
/**
 * Invoked when we catch on fire!
 */
ZombieEventDesiredResult InfectedBehavior::OnIgnite( Infected *me )
{
	ILocomotion *mover = me->GetLocomotionInterface();
	if ( mover )
	{
		// We just go into ragdoll instead of dying, so just kill ourselves now since it's the only chance we got! 
		me->m_iHealth = -1;
		return TryChangeTo( new InfectedBurn, RESULT_CRITICAL );
	}
	
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * Invoked when bot is damaged by something
 */
ZombieEventDesiredResult InfectedBehavior::OnInjured( Infected *me, const CTakeDamageInfo &info )
{
	if ( me->IsAlive() && !ZombieInvulnerability.GetBool() )
	{
		// headshots are lethal, BUT NOT FOR JIMMY EFFIN GIBBS
		if ( ( me->GetLastHitGroup() == HITGROUP_HEAD ) && ( me->GetGender() != GENDER_JIMMY ) )
		{
			bool bHeadshotKills = true;
			if ( me->GetGender() == GENDER_FALLEN )
			{
				// For the fallen survivor, headshots only kill if you catch him in an idle state
				bHeadshotKills = me->IsNeutral();
			}

			if ( bHeadshotKills )
			{
				return TryChangeTo( me->CreateDeathAction( info ), RESULT_CRITICAL );
			}
		}

		// stun the Infected if it's hit with a close-range shotgun blast
		if ( info.GetDamageType() & DMG_BUCKSHOT )
		{
			CBaseEntity *inflictor = info.GetInflictor();
			const float ShotgunShoveRange = 250.0f;
			if ( (inflictor->GetAbsOrigin() - me->GetAbsOrigin()).IsLengthLessThan( ShotgunShoveRange ) )
			{
				return TrySuspendFor( new InfectedShoved( inflictor ) );
			}
		}
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedBehavior::OnKilled( Infected *me, const CTakeDamageInfo &info )
{
	if ( info.GetAttacker() && 
		 IsASurvivorTeam( info.GetAttacker()->GetTeamNumber() ) && 
		 info.GetDamageType() == DMG_CLUB )
	{
		// died by melee beatdown - add a blood splash behind their head
		Vector to = me->EyePosition() - info.GetAttacker()->EyePosition();
		to.NormalizeInPlace();

		const float splatterRange = 100.0f;
		trace_t trace;
		UTIL_TraceLine( me->EyePosition(), me->EyePosition() + splatterRange * to, MASK_SOLID, me, COLLISION_GROUP_NONE, &trace );

		UTIL_BloodDecalTrace( &trace, me->BloodColor() );
	}

	return TryChangeTo( me->CreateDeathAction( info ), RESULT_CRITICAL );
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedBehavior::OnShoved( Infected *me, CBaseEntity *pusher )
{
	if (me->ShouldDoBashSideEffects())
	{
		me->RemoveInfectedFlags( INFECTED_FLAG_NEVER_BEEN_BASHED );

		// if we're melee'd too many times, we die, unless we're armored.
		if ( --m_meleeStruckCount < 0 && !me->HasInfectedFlags( INFECTED_FLAG_CHEST_PROTECTED ) && ( me->GetGender() != GENDER_JIMMY ) )
		{
			// beaten down
			me->OnAmbushed( ToTerrorPlayer( pusher ) );
		}
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * For debugging
 */
ZombieEventDesiredResult InfectedBehavior::OnCommandApproach( Infected *me, const Vector &pos, float range )
{
	return TrySuspendFor( new DebugMoveTo( pos ), RESULT_CRITICAL, "Debug move to" );
}

ZombieEventDesiredResult InfectedBehavior::OnCommandApproach( Infected *me, CBaseEntity *pGoal )
{
	return TrySuspendFor( new InfectedAmbientMob( pGoal ), RESULT_CRITICAL, "Running in ambient mob" );
}
