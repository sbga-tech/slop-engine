// BoomerAttack.cpp	
// The Boomer is attacking
// Author: Michael Booth, May 2008

#include "cbase.h"

#include "obstacle_pushaway.h"	// for isbreakableentity()

#include "director.h"
#include "abilities/baseability.h"

#include "nextbot/nextbotbodyinterface.h"
#include "nextbot/nextbotvisioninterface.h"
#include "nextbot/nextbotlocomotioninterface.h"

#include "../boomer.h"
#include "boomerattack.h"
#include "boomerassault.h"
#include "boomervomitonvictim.h"
#include "boomerretreattocover.h"
#include "boomerselfdestruct.h"
#include "nextbot/behavior/behaviormoveto.h"

#include "particle_parse.h"

#include "zombiebot/infected/infected.h"		// for path cost

#include "director_scriptedevents.h"
#include "director_survival.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieAllowAIToUseAbilities;
extern ConVar ZombieVomitRange;

ConVar ZombieAttackFlowRange( "z_attack_flow_range", "1500", FCVAR_CHEAT );

ConVar BoomerExposedTimeTolerance( "boomer_exposed_time_tolerance", "1.0", FCVAR_CHEAT, "How long an out-of-range Boomer will tolerate being visible before fleeing" );


//----------------------------------------------------------------------------------------------
BoomerAttack::BoomerAttack( void ) : m_chasePath( ChasePath::LEAD_SUBJECT )
{
	m_victim = NULL;
}


//----------------------------------------------------------------------------------------------
ActionResult< Boomer > BoomerAttack::OnStart( Boomer *me, Action< Boomer > *priorAction )
{
	IBody *body = me->GetBodyInterface();
	body->SetArousal( IBody::INTENSE );
	body->SetDesiredPosture( IBody::STAND );

	m_exposedTimer.Invalidate();

	return Continue();
}

//----------------------------------------------------------------------------------------------
ActionResult< Boomer > BoomerAttack::Update( Boomer *me, float interval )
{
	IBody *body = me->GetBodyInterface();
	ILocomotion *mover = me->GetLocomotionInterface();

	// select our victim
	m_victim = me->ChooseVictim( m_victim );

	if ( m_victim.Get() == NULL || !m_victim->IsAlive() )
	{
		return Continue();
	}

	CBaseAbility *ability = me->GetCustomAbility();
	if ( ability == NULL )
	{
		return Done( "No ability!" );
	}

	// if we're on a ladder, just follow our path until we're off of it
	if ( m_chasePath.IsValid() && me->GetLocomotionInterface()->IsUsingLadder() )
	{
		InfectedPathCost cost( me );
		m_chasePath.Update( me, m_victim, cost );
		return Continue();
	}

	// watch our victim
	body->AimHeadTowards( m_victim, IBody::IMPORTANT, 1.0f );

	if ( me->GetVariantType() == VARIANT_BOOMER_LEAKER ) 
	{
		if( me->GetCustomAbility() && me->GetCustomAbility()->IsAbilityReadyToFire() )
		{
			if ( me->IsRangeLessThan( m_victim, 5.0f * 12.0f ) && me->GetVisionInterface()->IsAbleToSee( m_victim, IVision::DISREGARD_FOV ) )
			{
				return SuspendFor( new BoomerSelfDestruct );
			}
		}
	}

	// keep track of who can see me
	bool isExposed = me->ShouldBackOff() || TheDirector->GetTacticalServices()->IsVisibleToTeam( me, TEAM_SURVIVOR, 0, 0.0f, me->GetLastKnownArea() );

	if ( isExposed )
	{
		if ( !m_exposedTimer.HasStarted() )
		{
			m_exposedTimer.Start();
		}
	}
	else
	{
		m_exposedTimer.Invalidate();
	}

	bool isEnemyAwareOfMe = m_exposedTimer.HasStarted() && m_exposedTimer.IsGreaterThen( BoomerExposedTimeTolerance.GetFloat() );

	// vomit on them when we can
	if ( ZombieAllowAIToUseAbilities.GetBool() )
	{
		if ( me->GetVariantType() == VARIANT_NORMAL && ability->IsAbilityReadyToFire() && 
			 me->IsRangeLessThan( m_victim, ZombieVomitRange.GetFloat() ) && 
			 me->GetVisionInterface()->IsAbleToSee( m_victim, IVision::DISREGARD_FOV ) )
		{
			return SuspendFor( new BoomerVomitOnVictim( m_victim ), "Launching vomit attack!" );
		}
	}	

	// if we're out of sight of the Survivors and our vomit is not ready, just wait here
	if ( me->GetVariantType() != VARIANT_BOOMER_LEAKER && !ability->IsAbilityReadyToFire() && !isExposed )
	{
		// just wait here
		return Continue();
	}

	// if we're exposed to the survivors but not in a good position to attack, flee to cover
	// if our victim is attacking something, opportunistically press the attack
	if ( me->GetVariantType() != VARIANT_BOOMER_LEAKER && isExposed && !m_victim->IsInCombat() )
	{
		if ( m_inhibitRetreatTimer.IsElapsed() )
		{
			char *escapeReason = NULL;

			const float fleeTolerance = 250.0f;
			if ( isEnemyAwareOfMe && me->IsRangeGreaterThan( m_victim, ZombieVomitRange.GetFloat() + fleeTolerance ) && !TheDirector->IsFinale() )
			{
				escapeReason = "I'm exposed and too far away";
			}
			else if ( !ability->IsAbilityReadyToFire() && TheDirector->GetTacticalServices()->GetClosestCharacterWhoIsIT( me ) == NULL )
			{
				escapeReason = "I'm exposed and my vomit is recharging";
			}
			else if ( me->ShouldBackOff() )
			{
				escapeReason = "The Director says its relax time";
			}

			if ( escapeReason )
			{
				// find an area that we can see, but the fewest other Survivors can

				// only flee if we can reach cover faster than we can reach our victim
				float maxRange = 1.5f * me->GetRangeTo( m_victim );

				EscapeScan escape( me );
				SearchSurroundingAreas( me->GetLastKnownArea(), me->GetAbsOrigin(), escape, maxRange );

				if ( escape.m_escapeArea && escape.m_visibleEnemyCount == 0 )
				{
					// found somewhere to escape to 
					return SuspendFor( new BoomerRetreatToCover( escape.m_escapeArea ), escapeReason );
				}

				// its either faster to just attack, or there is no place around to hide - continue to attack
				// don't try escaping again for a bit so we don't hammer the CPU
				m_inhibitRetreatTimer.Start( 1.0f );
			}
		}
	}
	else // not exposed
	{
		// In survival mode we never wait, because the survivors aren't likely to advance to our position
		if ( !me->ShouldAdvanceOnSurvivors() && ( me->GetFlowDistance() - ZombieAttackFlowRange.GetFloat() > m_victim->GetFlowDistance() ) )
		{
			// we're out of sight and the Director says to back off, so just wait here
			// or if we're ahead of our victim by quite a bit, wait for them to approach
			return Continue();
		}
	}


	// chase our victim
	const float chaseRange = 30.0f;
	if ( me->IsRangeGreaterThan( m_victim, chaseRange ) )
	{
		if ( !TheDirector->IsFinale() && !TheDirector->GetScriptedEventManager()->IsBattlefieldPanicEventActive() && !me->IsBehind( m_victim ) )
		{
			// wait just out of sight so we can ambush the Survivors
			TerrorNavArea *myArea = me->GetLastKnownArea();
			const Path::Segment *goal = m_chasePath.GetCurrentGoal();
			if ( myArea && goal )
			{
				TerrorNavArea *goalArea = (TerrorNavArea *)goal->area;
				if ( goalArea && 
					 goalArea != myArea && 
					 !myArea->IsCompletelyVisibleToSurvivorTeam() &&
					 goalArea->IsCompletelyVisibleToSurvivorTeam() )
				{
					if ( !isExposed )
					{
						// just on the edge of being visible - wait here
						return Continue();
					}
				}
			}
		}


		// get them!
		InfectedPathCost cost( me );
		m_chasePath.Update( me, m_victim, cost );

		if ( !m_chasePath.IsValid() )
		{
			// no valid path - just move directly towards them
			me->GetLocomotionInterface()->Approach( m_victim->GetAbsOrigin() );
		}
	}

	// opportunistically swipe at victims
	// don't attack while climbing a ladder
	if ( !mover->IsUsingLadder() )
	{
		// start swinging if we get close 
		const float attackRange = 50.0f;
		if ( me->IsRangeLessThan( m_victim, attackRange ) )
		{
			me->PressMeleeButton();
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Boomer > BoomerAttack::OnInjured( Boomer *me, const CTakeDamageInfo &info )
{
	// keep on attacking
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Boomer > BoomerAttack::OnContact( Boomer *me, CBaseEntity *other, CGameTrace *result )
{
	CTerrorPlayer *player = ToTerrorPlayer( other );
	if ( player && player->GetTeamNumber() == TEAM_SURVIVOR && !player->IsIncapacitated() )
	{
		// don't change targets if our victim is "IT"
		if ( m_victim.Get() == NULL || !m_victim->IsPlayer() || !ToTerrorPlayer( m_victim )->IsIT() )
		{
			// change targets
			m_victim = player;
		}
	}

	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Boomer > BoomerAttack::OnShoved( Boomer *me, CBaseEntity *pusher )
{
	// keep on attacking
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
/**
 * Commanded to attack, probably due to Boomer vomit IT
 */
EventDesiredResult< Boomer > BoomerAttack::OnCommandAttack( Boomer *me, CBaseEntity *victim )
{
	if ( victim->IsPlayer() && victim->GetTeamNumber() != TEAM_L4D1_SURVIVOR )
	{
		m_victim = ToTerrorPlayer( victim );

		// don't change targets for a bit
		//m_reconsiderAttackTargetTimer.Start( 3.0f );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * Move in to attack at all cost
 */
EventDesiredResult< Boomer > BoomerAttack::OnCommandAssault( Boomer *me )
{
	return TryChangeTo( new BoomerAssault, RESULT_CRITICAL, "Assault!" );
}


//----------------------------------------------------------------------------------------------
/**
 * For debugging
 */
EventDesiredResult< Boomer > BoomerAttack::OnCommandApproach( Boomer *me, const Vector &pos, float range )
{
	return TrySuspendFor( new BehaviorMoveTo< Boomer, InfectedPathCost >( pos ), RESULT_CRITICAL, "Debug move to" );
}
