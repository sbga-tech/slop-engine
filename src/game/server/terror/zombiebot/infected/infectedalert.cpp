// InfectedAlert.cpp	
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"
#include "activitylist.h"

#include "director.h"
#include "director_tactical.h"

#include "infected.h"
#include "infectedalert.h"

#include "infectedwander.h"
#include "infectedattack.h"
#include "infectedchangeposture.h"
#include "infectedshoved.h"
#include "infectedblinded.h"
#include "infectedflee.h"

#include "terrorplayer.h"

#include "director_survival.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieForceAttackFromSoundRange;

ConVar AcquireTimeVarianceFactor( "z_acquire_time_variance_factor", "0.25", FCVAR_CHEAT );
ConVar NearAcquireTime( "z_acquire_near_time", "0.5", FCVAR_CHEAT );
ConVar NearAcquireRange( "z_acquire_near_range", "200", FCVAR_CHEAT );
ConVar FarAcquireTime( "z_acquire_far_time", "5.0", FCVAR_CHEAT );
ConVar FarAcquireRange( "z_acquire_far_range", "2500", FCVAR_CHEAT );


//----------------------------------------------------------------------------------------------
InfectedAlert::InfectedAlert( const Vector &interestingSpot, AlertCauseType cause )
{
	m_interestingSpot = interestingSpot;
	m_cause = cause;
}


//----------------------------------------------------------------------------------------------
bool InfectedAlert::LookTowardsDisturbance( Infected *me )
{
	ZombieBotBody *body = me->GetBodyInterface();

	// look toward the disturbance
	Vector to = m_interestingSpot - me->GetAbsOrigin();
	to.z = 0.0f;
	to.NormalizeInPlace();

	Vector forward = me->GetEntity()->BodyDirection2D();

	const float c45 = 0.7071f;
	float dotForward = DotProduct( to, forward );

	if ( dotForward > c45 )
	{
		if ( !body->StartActivity( m_cause == WAS_INJURED ? ACT_TERROR_IDLE_ALERT_INJURED_AHEAD : ACT_TERROR_IDLE_ALERT_AHEAD, IBody::MOTION_CONTROLLED_XY | IBody::ENTINDEX_PLAYBACK_RATE ) )
		{
			return false;
		}
	}
	else if ( dotForward < -c45 )
	{
		if ( !body->StartActivity( m_cause == WAS_INJURED ? ACT_TERROR_IDLE_ALERT_INJURED_BEHIND : ACT_TERROR_IDLE_ALERT_BEHIND, IBody::MOTION_CONTROLLED_XY | IBody::ENTINDEX_PLAYBACK_RATE ) )
		{
			return false;
		}
	}
	else
	{
		Vector side( -forward.y, forward.x, 0.0f );

		if ( DotProduct( to, side ) > c45 )
		{
			if ( !body->StartActivity( m_cause == WAS_INJURED ? ACT_TERROR_IDLE_ALERT_INJURED_LEFT : ACT_TERROR_IDLE_ALERT_LEFT, IBody::MOTION_CONTROLLED_XY | IBody::ENTINDEX_PLAYBACK_RATE ) )
			{
				return false;
			}
		}
		else
		{
			if ( !body->StartActivity( m_cause == WAS_INJURED ? ACT_TERROR_IDLE_ALERT_INJURED_RIGHT : ACT_TERROR_IDLE_ALERT_RIGHT, IBody::MOTION_CONTROLLED_XY | IBody::ENTINDEX_PLAYBACK_RATE ) )
			{
				return false;
			}
		}
	}

	m_attendTimer.Start( RandomFloat( 1.0f, 2.0f ) );
	m_maxAlertTimer.Start( RandomFloat( 5.0f, 15.0f ) );

	return true;
}


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedAlert::OnStart( Infected *me, ZombieAction *priorAction )
{
	ZombieBotBody *body = me->GetBodyInterface();

	// become alert
	body->SetArousal( IBody::ALERT );

	me->EmitSound( "Zombie.BecomeAlert" );
	m_rageTimer.Start( RandomFloat( 2.0f, 4.0f ) );

	// get to our feet quickly!
	if ( body->IsActualPosture( IBody::SIT ) || body->IsActualPosture( IBody::LIE ) )
	{
		return SuspendFor( new InfectedChangePosture( IBody::STAND ) );
	}

	if ( LookTowardsDisturbance( me ) )
	{
		m_acquireTimer.Invalidate();
		return Continue();
	}

	// something went wrong...	
	return ChangeTo( new InfectedWander );
}


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedAlert::Update( Infected *me, float interval )
{
	VPROF_BUDGET( "InfectedAlert::Update", "NextBot" );

	// always attack if we are in the finale or survival mode
	if ( TheDirector->IsFinale() || TheDirector->GetSurvivalMode()->IsSurvivalRoundActive() )
	{
		CTerrorPlayer *victim = TheDirector->GetTacticalServices()->GetRandomSurvivor();
		if ( victim )
		{
			return ChangeTo( new InfectedAttack( victim ) );
		}
	}

	if ( m_rageTimer.IsElapsed() )
	{
		me->Vocalize( "Zombie.Alert" );
		m_rageTimer.Start( RandomFloat( 2.0f, 4.0f ) );
	}

	// if something has re-alerted us, react to it once our reaction time is up
	if ( m_reorientTimer.HasStarted() && m_reorientTimer.IsElapsed() )
	{
		LookTowardsDisturbance( me );
		m_reorientTimer.Invalidate();
	}

	// track any victims we notice
	CTerrorPlayer *victim = (CTerrorPlayer *)me->GetVisionInterface()->GetPrimaryRecognizedThreat();

	if ( victim )
	{
		if ( IsAcquiring() )
		{
			// look at our victim
			me->GetBodyInterface()->AimHeadTowards( victim, IBody::IMPORTANT, 0.1f, NULL, "Watch our victim" );

			if ( m_acquireTimer.IsElapsed() )
			{
				return ChangeTo( new InfectedAttack( victim ) );
			}
		}
		else
		{
			float range = me->GetRangeTo( victim ) - TheDirector->GetNearAcquireRange();
			float t = range / ( TheDirector->GetFarAcquireRange() - TheDirector->GetNearAcquireRange() );
			t = clamp( t, 0.0f, 1.0f );
			
			float time = TheDirector->GetNearAcquireTime() + t * (TheDirector->GetFarAcquireTime() - TheDirector->GetNearAcquireTime());
			time *= RandomFloat( 1.0f - AcquireTimeVarianceFactor.GetFloat(), 1.0f + AcquireTimeVarianceFactor.GetFloat() );
			
			m_acquireTimer.Start( time );

			// watch them
			ZombieBotBody *body = me->GetBodyInterface();
			if ( !body->IsActivity( ACT_TERROR_IDLE_ACQUIRE ) )
			{
				body->StartActivity( ACT_TERROR_IDLE_ACQUIRE, IBody::MOTION_CONTROLLED_XY );			
			}

			me->SetAlertBodyGroupVariant( "Head", "Head" );
		}
	}
	else
	{
		if ( IsAcquiring() )
		{
			// lost our acquire - start looking around again
			m_acquireTimer.Invalidate();

			ZombieBotBody *body = me->GetBodyInterface();
			if ( body )
			{
				body->StartActivity( ACT_TERROR_IDLE_ALERT, IBody::MOTION_CONTROLLED_XY );
			}

			me->SetIdleBodyGroupVariant( "Head", "Head" );
		}
	}
		
	if ( m_maxAlertTimer.IsElapsed() ) 
	{
		// didnt notice anything after awhile - calm down
		ZombieBotBody *body = me->GetBodyInterface();
		if ( !body->IsActivity( ACT_TERROR_ALERT_TO_NEUTRAL ) )
		{
			body->StartActivity( ACT_TERROR_ALERT_TO_NEUTRAL, IBody::MOTION_CONTROLLED_XY );
		}
	}
	
	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedAlert::OnResume( Infected *me, ZombieAction *interruptingAction )
{
	if ( LookTowardsDisturbance( me ) )
	{
		m_maxAlertTimer.Start( RandomFloat( 8.0f, 12.0f ) );
		return Continue();
	}

	return ChangeTo( new InfectedWander );
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedAlert::OnShoved( Infected *me, CBaseEntity *pusher )
{
	CTerrorPlayer *playerPusher = ToTerrorPlayer( pusher );

	// if a Survivor whacks us in the back, die
	if ( me->ShouldDoBashSideEffects() && playerPusher && playerPusher->IsOnASurvivorTeam() && !me->IsLookingTowards( pusher, -0.3f ) )
	{
		me->OnAmbushed( playerPusher );
	}
	else
	{
		return TrySuspendFor( new InfectedShoved( pusher ) );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * Blinded by the light
 */
ZombieEventDesiredResult InfectedAlert::OnBlinded( Infected *me, CBaseEntity *blinder )
{
	// become alert after blindness wears off
	Vector lookat = blinder ? blinder->WorldSpaceCenter() : me->WorldSpaceCenter();
	return TryChangeTo( new InfectedBlinded( new InfectedAlert( lookat, InfectedAlert::WAS_INJURED ), "Zombie.IgniteScream" ) );
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedAlert::OnInjured( Infected *me, const CTakeDamageInfo &info )
{
	CBaseEntity *attacker = info.GetAttacker();
	if ( attacker )
	{
		INextBot *them = dynamic_cast< INextBot * >( attacker );
		if ( them )
		{
			// an infected slugged us - retaliate
			return TryChangeTo( new InfectedAttack( them->GetEntity() ) );
		}			
		else
		{
			if ( me->HasInfectedFlags( INFECTED_FLAG_FLEE ) )
			{
				return TryChangeTo( new InfectedFlee() );
			}
		}

// 		if ( attacker->IsPlayer() && ( info.GetDamageType() & DMG_BULLET ) )
// 		{
// 			return TrySuspendFor( new InfectedShoved( info.GetAttacker() ) );
// 		}
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedAlert::OnContact( Infected *me, CBaseEntity *other, CGameTrace *result )
{
	if ( other && other->IsAlive() )
	{
		if ( other->IsPlayer() )
		{
			CTerrorPlayer *player = ToTerrorPlayer( other );

			if ( player->IsOnASurvivorTeam() )
			{
				// wake up - a survivor bumped into me!
				if ( me->HasInfectedFlags( INFECTED_FLAG_FLEE ) )
				{
					return TryChangeTo( new InfectedFlee() );
				}
				else
				{
					if ( me->ReactToSurvivorContact() )
					{
						return TryChangeTo( new InfectedAttack( player ) );
					}
				}
			}
			else
			{
				// get out of the way of PZs
				return TrySuspendFor( new InfectedShoved( other ) );
			}
		}
	}
	
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedAlert::OnAnimationActivityComplete( Infected *me, int activity )
{
	if ( activity == ACT_TERROR_NEUTRAL_TO_ALERT )
	{
		// continue alert animation sequence
		me->GetBodyInterface()->StartActivity( ACT_TERROR_IDLE_ALERT, IBody::MOTION_CONTROLLED_XY );
	}
	else if ( activity == ACT_TERROR_IDLE_ALERT_AHEAD ||
			  activity == ACT_TERROR_IDLE_ALERT_BEHIND ||
			  activity == ACT_TERROR_IDLE_ALERT_LEFT ||
			  activity == ACT_TERROR_IDLE_ALERT_RIGHT )
	{
		// never noticed an enemy - relax
		me->GetBodyInterface()->StartActivity( ACT_TERROR_ALERT_TO_NEUTRAL, IBody::MOTION_CONTROLLED_XY );
	}
	else if ( activity == ACT_TERROR_ALERT_TO_NEUTRAL )
	{
		// give up looking around
		return TryChangeTo( new InfectedWander );
	}
		
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedAlert::OnPostureChanged( Infected *me )
{
	// finished standing up - become alert
	ZombieBotBody *body = me->GetBodyInterface();
	if ( body )
	{
		body->StartActivity( ACT_TERROR_IDLE_ALERT, IBody::MOTION_CONTROLLED_XY );
	}
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedAlert::OnOtherKilled( Infected *me, CBaseCombatCharacter *victim, const CTakeDamageInfo &info )
{
	if ( !IsAcquiring() && m_reorientTimer.IsElapsed() && m_attendTimer.IsElapsed() && victim && victim->GetTeamNumber() == TEAM_ZOMBIE )
	{
		if ( info.GetAttacker() && IsASurvivorTeam( info.GetAttacker()->GetTeamNumber() ) )
		{
			// ignore melee stealth kills unless they are very close
			const float noticeAmbushRange = 300.0f;
			if ( info.GetDamageType() == DMG_CLUB && me->IsRangeGreaterThan( victim, noticeAmbushRange ) )
			{
				return TryToSustain();
			}

			if ( !me->IsHiddenByFog( victim ) )
			{
				if ( me->GetVisionInterface()->IsLineOfSightClearToEntity( victim ) )
				{
					// we noticed a friend die at a Survivor's hand - become alert
					m_interestingSpot = victim->WorldSpaceCenter();
					m_reorientTimer.Start( RandomFloat( 0.3f, 2.0f ) );
				}
			}
		}
	}

	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedAlert::OnSound( Infected *me, CBaseEntity *source, const Vector &pos, KeyValues *keys )
{
	// attack pipe bombs
	if ( keys && !me->HasInfectedFlags( INFECTED_FLAG_UNDISTRACTABLE ) )
	{
		KeyValues *reaction = keys->FindKey( "Reaction" );

		if ( reaction )
		{
			if ( ( FStrEq( "SeekAndDestroy", reaction->GetString() ) && me->IsRangeLessThan( source, ZombieForceAttackFromSoundRange.GetFloat() ) ) ||
				 FStrEq( "ChaseFromAnywhere", reaction->GetString() ) )
			{
				// an entity has emitted a sound that causes us to attack it. 
				if( source->GetParent() && ( source->GetParent()->GetGender() == GENDER_CLOWN || source->GetParent()->GetGender() == GENDER_JIMMY ) )
				{
					// The source is attached to a clown!  Or OMG IT'S JIMMY GIBBS.
					if( me->GetGender() == GENDER_CLOWN || me->GetGender() == GENDER_JIMMY || !me->IsLineOfSightClear( source->GetParent() ) )
					{
						// Commons do not chase clowns they cannot see
						// Clowns do not chase themselves or other clowns.
						// Jimmy does not chase himself.
						return TryToSustain();
					}
				}

				return TryChangeTo( new InfectedAttack( source ), RESULT_IMPORTANT, "Heard a sound that forced me to attack its source" );
			}
		}
	}

	if ( !IsAcquiring() && m_reorientTimer.IsElapsed() && m_attendTimer.IsElapsed() && source && source->IsAlive() && IsASurvivorTeam( source->GetTeamNumber() ) )
	{
		const float closeRange = 50.0f;

		// is this the same threat we're already looking towards?
		if ( ( m_interestingSpot - pos ).IsLengthGreaterThan( closeRange ) )
		{
			// look at new threat
			m_interestingSpot = pos;
			m_reorientTimer.Start( RandomFloat( 0.3f, 2.0f ) );
		}
	}

	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
/**
 * Ordered to attack something
 */
ZombieEventDesiredResult InfectedAlert::OnCommandAttack( Infected *me, CBaseEntity *victim )
{
	if ( victim && victim->IsAlive() )
	{
		return TryChangeTo( new InfectedAttack( victim ) );
	}

	return TryContinue();
}


