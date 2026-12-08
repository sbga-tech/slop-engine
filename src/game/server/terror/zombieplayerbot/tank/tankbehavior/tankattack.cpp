// TankAttack.cpp	
// The Tank is attacking
// Author: Michael Booth, May 2008

#include "cbase.h"

#include "obstacle_pushaway.h"	// for isbreakableentity()

#include "director.h"
#include "abilities/baseability.h"
#include "terrorgamerules.h"

#include "nextbot/nextbotbodyinterface.h"
#include "nextbot/nextbotvisioninterface.h"
#include "nextbot/nextbotlocomotioninterface.h"

#include "../tank.h"
#include "tankattack.h"
#include "nextbot/behavior/behaviormoveto.h"

#include "zombiebot/infected/infected.h"		// for path cost

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieAllowAIToUseAbilities;
extern ConVar NextBotBlind;

ConVar TankThrowLoftRate( "tank_throw_loft_rate", ".01", FCVAR_CHEAT, "Beyond no-loft range, Tank adds this angle/distance when throwing" );		// 0.025 for old underhand toss
ConVar TankThrowMaxLoftAngle( "tank_throw_max_loft_angle", "30", FCVAR_CHEAT, "Maximum loft angle for Tank throw angle adjustment" );
ConVar TankThrowLeadTimeFactor( "tank_throw_lead_time_factor", "0.5", FCVAR_CHEAT, "How much to lead a moving target" );
ConVar TankThrowAllowRange( "tank_throw_allow_range", "250", FCVAR_CHEAT, "How far away our victim must be before we'll try to throw debris at them" );
ConVar TankThrowMinInterval( "tank_throw_min_interval", "8", FCVAR_CHEAT, "Minimum interval between Tank rock throws" );
ConVar TankThrowAimError( "tank_throw_aim_error", "100", FCVAR_CHEAT, "Margin of error for Easy mode Tank rock throws" );

ConVar TankStuckFailsafe( "tank_stuck_failsafe", "1", FCVAR_CHEAT );
ConVar TankStuckTimeChooseNewTarget( "tank_stuck_time_choose_new_target", "2", FCVAR_CHEAT );
ConVar TankStuckVisibilityToleranceChooseNewTarget( "tank_stuck_visibility_tolerance_choose_new_target", "5", FCVAR_CHEAT );
ConVar TankStuckTimeTimeSuicide( "tank_stuck_time_suicide", "10", FCVAR_CHEAT );
ConVar TankStuckVisibilityToleranceSuicide( "tank_stuck_visibility_tolerance_suicide", "15", FCVAR_CHEAT );
ConVar TankVisibilityToleranceSuicide( "tank_visibility_tolerance_suicide", "60", FCVAR_CHEAT );
ConVar TankStasisTimeSuicide( "tank_stasis_time_suicide", "30", FCVAR_CHEAT );


//----------------------------------------------------------------------------------------------
TankAttack::TankAttack( void ) : m_chasePath( ChasePath::LEAD_SUBJECT )
{
	m_victim = NULL;
}


//--------------------------------------------------------------------------------------------------------
// start the boss approaching music for all Survivors (alive or dead)
class TankAttackMusic
{
public:
	bool operator() ( CTerrorPlayer *survivor )
	{
		if( !CTerrorGameRules::HasPlayerControlledZombies() && survivor->GetTeamNumber() != TEAM_SURVIVOR )
			return true;

		if ( survivor->GetMusic() )
		{
			survivor->GetMusic()->OnBossApproaching();
		}
		return true;
	}
};


//----------------------------------------------------------------------------------------------
ActionResult< Tank > TankAttack::OnStart( Tank *me, Action< Tank > *priorAction )
{
	IBody *body = me->GetBodyInterface();
	body->SetArousal( IBody::INTENSE );
	body->SetDesiredPosture( IBody::STAND );

	m_attackTimer.Start();
	m_stuckTimer.Invalidate();
	m_throwTimer.Invalidate();
	UpdateThrowAimError();

	// start the Tank battle music
	TankAttackMusic music;			
	ForEachTerrorPlayer( music );

	return Continue();
}


//----------------------------------------------------------------------------------------------
void TankAttack::UpdateThrowAimError( void )
{
	if ( GetDifficulty() != DIFFICULTY_EASY )
	{
		m_throwAimError = 0.0f;
		return;
	}

	m_throwAimError = RandomFloat( -M_PI, M_PI ) * 0.5f;
}


//----------------------------------------------------------------------------------------------
void TankAttack::TryToThrowRock( Tank *me )
{
	// use our special ability
	if ( !ZombieAllowAIToUseAbilities.GetBool() )
	{
		return;
	}

	// on easier settings, don't immediately throw a rock when we start our attack - wait a bit
	// ...unless we're in the finale!
	if ( !TheDirector->IsFinale() )
	{
		if ( GetDifficulty() == DIFFICULTY_EASY || GetDifficulty() == DIFFICULTY_NORMAL )
		{
			const float inhibitRockThrowDuration = 10.0f;
			if ( m_attackTimer.IsLessThen( inhibitRockThrowDuration ) )
			{
				return;
			}
		}
	}

	CBaseAbility *ability = me->GetCustomAbility();
	if ( ability == NULL )
	{
		return;
	}

	// if we just threw a rock, wait for a bit
	if ( !m_throwTimer.IsElapsed() )
	{
		if ( ability->IsActive() )
		{
			// "loft" our aim for far away targets
			float loftAngle = 0.0f;
			float range = me->GetDistanceBetween( m_victim );

			loftAngle = range * TankThrowLoftRate.GetFloat();

			if ( loftAngle > TankThrowMaxLoftAngle.GetFloat() )
			{
				loftAngle = TankThrowMaxLoftAngle.GetFloat();
			}

			Vector lead;

			if ( GetDifficulty() != DIFFICULTY_EASY )
			{
				// estimate time to reach them
				const float projectileSpeed = ZombieTankThrowForce.GetFloat();
				float leadTime = TankThrowLeadTimeFactor.GetFloat() + ( range / projectileSpeed );

				// lead victim
				lead = m_victim->GetAbsVelocity() * leadTime;
				lead.z = 0.0f;
			}
			else
			{
				// Easy mode aims in an arc around the victim - unless the tank lookat twitches,
				// we'll never hit a stationary target, but we will scare him plenty.
				Vector to( m_victim->GetAbsOrigin() - me->GetAbsOrigin() );
				Vector right, up;
				VectorVectors( to, right, up );

				float s, c;
				SinCos( m_throwAimError, &s, &c );
				lead = (right * s + up * c) * TankThrowAimError.GetFloat();
			}

			me->GetBodyInterface()->AimHeadTowards( m_victim->WorldSpaceCenter() + Vector( lead.x, lead.y, lead.z + range * tan( DEG2RAD( loftAngle ) ) ), IBody::CRITICAL, 4.0f, NULL, "Throw loft angle" );

			me->GetLocomotionInterface()->ClearStuckStatus( "Throwing rock" );
		}
		return;
	}

	// don't throw a rock if we're crouched or otherwise not standing
	if ( me->IsDucked() )
	{
		return;
	}

	if ( !me->GetLocomotionInterface()->IsOnGround() || me->GetLocomotionInterface()->IsClimbingOrJumping() )
	{
		// don't throw a rock if we're not on the ground
		return;
	}

	// if victim is incapacitated, don't throw rocks at them, just pound them
	if ( m_victim->IsPlayer() && ToTerrorPlayer( m_victim )->IsIncapacitated() )
	{
		return;
	}

	if ( me->IsRangeLessThan( m_victim, TankThrowAllowRange.GetFloat() ) )
	{
		// too close to rock them
		return;
	}

	if ( !me->GetVisionInterface()->IsLineOfSightClearToEntity( m_victim ) )
	{
		// if victim is not visible to us, don't throw yet
		return;
	}

	// if ability is ready to fire and we're aiming at our victim, use it
	if ( ability->IsAbilityReadyToFire() && ability->HasAbilityTarget() && me->GetVisionInterface()->IsLookingAt( m_victim ) )
	{
		me->PressMeleeButton();
		m_throwTimer.Start( TankThrowMinInterval.GetFloat() );
		UpdateThrowAimError();
		me->GetLocomotionInterface()->ClearStuckStatus( "Throwing rock" );
	}
}


//----------------------------------------------------------------------------------------------
class MinigunnerScan
{
public:
	MinigunnerScan( void )
	{
		m_minigunner = NULL;
	}

	bool operator() ( CTerrorPlayer *survivor )
	{
		if ( survivor->IsUsingMountedWeapon() )
		{
			m_minigunner = survivor;
		}
		return true;
	}

	CTerrorPlayer *m_minigunner;
};


//----------------------------------------------------------------------------------------------
ActionResult< Tank > TankAttack::Update( Tank *me, float interval )
{
	IBody *body = me->GetBodyInterface();

	if ( TankStuckFailsafe.GetBool() )
	{
		if ( me->IsMotionControlledXY( me->GetMainActivity() ) || me->IsMotionControlledZ( me->GetMainActivity() ) )
		{
			me->GetLocomotionInterface()->ClearStuckStatus( "Motion controlled animation" );
			m_stuckTimer.Invalidate();
		}
		
		bool suicide = false;
		if ( me->IsInStasis() )
		{
			me->GetLocomotionInterface()->ClearStuckStatus( "In Stasis" );
			m_stuckTimer.Invalidate();

			if ( !m_stasisTimer.HasStarted() )
			{
				m_stasisTimer.Start();
			}
			else if ( m_stasisTimer.GetElapsedTime() > TankStasisTimeSuicide.GetFloat() )
			{
				m_stasisTimer.Invalidate();
				suicide = true;
			}
		}

		float timeSinceSurvivorsVisible = me->GetVisionInterface()->GetTimeSinceVisible( TEAM_SURVIVOR );
		if ( m_stuckTimer.HasStarted() )
		{
			if ( m_stuckTimer.GetElapsedTime() > TankStuckTimeChooseNewTarget.GetFloat() && timeSinceSurvivorsVisible < TankStuckVisibilityToleranceChooseNewTarget.GetFloat() )
			{
				// If I've been stuck only a bit and have seen the players, try and pick a new victim
				m_stuckTimer.Invalidate();
				m_chasePath.Invalidate();
				m_victim = NULL;
			}
			else if ( ( m_stuckTimer.GetElapsedTime() > TankStuckTimeTimeSuicide.GetFloat() && ( timeSinceSurvivorsVisible == VISION_NEVER_SEEN || timeSinceSurvivorsVisible > TankStuckVisibilityToleranceSuicide.GetFloat() ) ) )
			{
				// If I've been stuck for ten seconds and haven't seen the survivors recently, or I've got a very long time 
				// without seeing the survivors, kill myself
				suicide = true;
			}
		}

		if ( timeSinceSurvivorsVisible != VISION_NEVER_SEEN && timeSinceSurvivorsVisible > TankVisibilityToleranceSuicide.GetFloat() )
		{
			suicide = true;
		}

		if ( suicide )
		{
			me->LeaveStasis();
			const Vector& vOrigin = me->GetAbsOrigin();
			Msg( "Tank committing suicide at %f %f %f\n", vOrigin.x, vOrigin.y, vOrigin.z );
			CTakeDamageInfo info( me, me, me->GetHealth(), DMG_BULLET );
			me->TakeDamage( info );
			m_stuckTimer.Invalidate();
			return Done( "Killing self" );
		}
	}

	if ( me->IsInStasis() )
		return Continue();

	// if we're on a ladder, just follow our path until we're off of it
	if ( me->GetLocomotionInterface()->IsUsingLadder() && m_victim.Get() != NULL && m_chasePath.IsValid() )
	{
		InfectedPathCost cost( me );
		m_chasePath.Update( me, m_victim, cost );
		return Continue();
	}

	if ( m_victim != NULL )
	{
		if ( me->GetEntity()->GetPlayerAnimState()->GetMainActivity() == ACT_TERROR_RAGE_AT_ENEMY  ||
			 me->GetEntity()->GetPlayerAnimState()->GetMainActivity() == ACT_TERROR_RAGE_AT_KNOCKDOWN )
		{
			// look towards the source of our rage
			Vector forward = m_victim->GetAbsOrigin() - me->GetPosition();
			QAngle angles;
			VectorAngles( forward, angles );
			me->GetEntity()->SetAbsAngles( angles );
		}
	}

	// Select our victim...
	// ... but don't change victims mid rock throw
	CBaseAbility *ability = me->GetCustomAbility();
	if ( !ability || !ability->IsActive() )
	{
		// if someone is on the minigun, that's who the Tank attacks
		MinigunnerScan gunner;
		ForEachSurvivor( gunner );
		if ( gunner.m_minigunner )
		{
			m_victim = gunner.m_minigunner;
		}
		else
		{
			m_victim = me->ChooseVictim( m_victim, CHOOSE_VICTIM_IGNORE_INCAP );
		}
	}

	if ( m_victim.Get() != NULL && m_victim->IsAlive() )
	{		
		TryToThrowRock( me );

		// watch our victim
		body->AimHeadTowards( m_victim, IBody::IMPORTANT, .2f, NULL, "Looking at my victim", false, 0.08f );

		// chase our victim
		const float chaseRange = 30.0f;
		if ( me->IsRangeGreaterThan( m_victim, chaseRange ) || !me->GetLocomotionInterface()->IsPotentiallyTraversable( me->GetAbsOrigin(), m_victim->GetAbsOrigin() ) )
		{
			// get them!
			InfectedPathCost cost( me );
			m_chasePath.Update( me, m_victim, cost );

			if ( !m_chasePath.IsValid() )
			{
				// no valid path - just move directly towards them
				// this lets the smoker on non-nav'd rooftops give chase
				me->GetLocomotionInterface()->Approach( m_victim->GetAbsOrigin() );
			}
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Tank > TankAttack::OnMoveToSuccess( Tank *me, const Path *path )
{
	m_stuckTimer.Invalidate();
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Tank > TankAttack::OnMoveToFailure( Tank *me, const Path *path, MoveToFailureType reason )
{
	if ( !m_stuckTimer.HasStarted() )
	{
		m_stuckTimer.Start();
	}

	if ( reason == FAIL_NO_PATH_EXISTS )
	{
		// Add a large chunk to the exploit tracker (used in Survival mode)
		TerrorGameRules()->IncreaseSurvivalExploitAmount( 3.2f, ( path ? path->GetSubject() : NULL ) );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Tank > TankAttack::OnStuck( Tank *me )
{
	if ( !m_stuckTimer.HasStarted() )
	{
		m_stuckTimer.Start();
	}
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Tank > TankAttack::OnUnStuck( Tank *me )
{
	m_stuckTimer.Invalidate();
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Tank > TankAttack::OnInjured( Tank *me, const CTakeDamageInfo &info )
{
	// Send the 'tank_ignited' event if we get burn damage
	if ( info.GetDamageType() & DMG_BURN )
	{
		const CTerrorPlayer *attackingPlayer = ToTerrorPlayer( info.GetAttacker() );

		if ( attackingPlayer )
		{
			m_stuckTimer.Invalidate();
			// Send a burning witch event
			IGameEvent *event = gameeventmanager->CreateEvent( "zombie_ignited" );
			if ( event )
			{
				event->SetInt( "userid", attackingPlayer->GetUserID() );
				event->SetInt( "entityid", me->entindex() );
				event->SetString( "victimname", "Tank" );
				gameeventmanager->FireEvent( event );
			}
		}
	}

	// keep on attacking
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Tank > TankAttack::OnContact( Tank *me, CBaseEntity *other, CGameTrace *result )
{
	CTerrorPlayer *player = ToTerrorPlayer( other );
	if ( player )
	{
		m_stuckTimer.Invalidate();
		
		if ( player->GetTeamNumber() == TEAM_SURVIVOR && !player->IsIncapacitated() )
		{
			// don't change targets if our victim is "IT"
			if ( m_victim.Get() == NULL || !m_victim->IsPlayer() || !ToTerrorPlayer( m_victim )->IsIT() )
			{
				// change targets
				m_victim = player;
			}
		}
	}

	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Tank > TankAttack::OnShoved( Tank *me, CBaseEntity *pusher )
{
	m_stuckTimer.Invalidate();
	// keep on attacking
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
/**
 * Commanded to attack, probably due to Boomer vomit IT
 */
EventDesiredResult< Tank > TankAttack::OnCommandAttack( Tank *me, CBaseEntity *victim )
{
	if ( victim->IsPlayer() && victim->GetTeamNumber() != TEAM_L4D1_SURVIVOR )
	{
		CTerrorPlayer *pPlayer = ToTerrorPlayer( victim );
		if ( pPlayer && !pPlayer->IsA( ZOMBIE_TANK ) )
		{
			m_victim = ToTerrorPlayer( victim );
		}

		// don't change targets for a bit
		//m_reconsiderAttackTargetTimer.Start( 3.0f );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * For debugging
 */
EventDesiredResult< Tank > TankAttack::OnCommandApproach( Tank *me, const Vector &pos, float range )
{
	return TrySuspendFor( new BehaviorMoveTo< Tank, InfectedPathCost >( pos ), RESULT_CRITICAL, "Debug move to" );
}
