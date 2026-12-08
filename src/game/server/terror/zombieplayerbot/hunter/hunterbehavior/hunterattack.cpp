// HunterAttack.cpp	
// The Hunter is attacking
// Author: Michael Booth, May 2008

#include "cbase.h"

#include "obstacle_pushaway.h"	// for isbreakableentity()

#include "director.h"
#include "abilities/baseability.h"

#include "nextbot/nextbotbodyinterface.h"
#include "nextbot/nextbotvisioninterface.h"
#include "nextbot/nextbotlocomotioninterface.h"

#include "../hunter.h"
#include "hunterattack.h"
#include "hunterassault.h"
#include "hunterlungeatvictim.h"
#include "hunterleaptocover.h"
#include "nextbot/behavior/behaviormoveto.h"

#include "zombiebot/infected/infected.h"		// for path cost

#include "director_scriptedevents.h"
#include "director_survival.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieAllowAIToUseAbilities;
extern ConVar ZombieHunterLungeDistance;
extern ConVar ZombieAttackFlowRange;

ConVar HunterPounceReadyRange( "hunter_pounce_ready_range", "500", FCVAR_CHEAT, "If victim is this close, crouch and get ready" );
ConVar HunterCommittedAttackRange( "hunter_committed_attack_range", "75", FCVAR_CHEAT );

//----------------------------------------------------------------------------------------------
HunterAttack::HunterAttack( void ) : m_chasePath( ChasePath::LEAD_SUBJECT )
{
	m_victim = NULL;
}


//----------------------------------------------------------------------------------------------
ActionResult< Hunter > HunterAttack::OnStart( Hunter *me, Action< Hunter > *priorAction )
{
	IBody *body = me->GetBodyInterface();
	body->SetArousal( IBody::INTENSE );
	body->SetDesiredPosture( IBody::STAND );

	return Continue();
}


//----------------------------------------------------------------------------------------------
ActionResult< Hunter > HunterAttack::Update( Hunter *me, float interval )
{
	IBody *body = me->GetBodyInterface();
	ILocomotion *mover = me->GetLocomotionInterface();

	// select our victim
	m_victim = me->ChooseVictim( m_victim, CHOOSE_VICTIM_IGNORE_INCAP );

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

	bool isExposed = TheDirector->GetTacticalServices()->IsVisibleToTeam( me, TEAM_SURVIVOR );

	if ( !isExposed && !me->IsOnFire() )
	{
		// In survival mode we never wait, because the survivors aren't likely to advance to our position
		if ( !me->ShouldAdvanceOnSurvivors() && ( me->GetFlowDistance() - ZombieAttackFlowRange.GetFloat() > m_victim->GetFlowDistance() ) )
		{
			// we're out of sight and ahead of our victim by quite a bit, wait for them to approach
			return Continue();
		}
	}

	if ( m_victim->IsRevivingSelf() )
	{
		// get outta there!
		return SuspendFor( new HunterLeapToCover, "Let the survivor get back up!" );
	}

	if ( me->ShouldRetreatToCover() )
	{
		// get outta there!
		return SuspendFor( new HunterLeapToCover, "Director told me to retreat!" );
	}

	// pounce on them when we can
	if ( ZombieAllowAIToUseAbilities.GetBool() )
	{
		// if the Survivors are near, crouch and get ready to Pounce, unless we are far behind them
		CTerrorPlayer *closeVictim = TheDirector->GetTacticalServices()->GetClosestSurvivor( me );
		
		// There are situations in which we won't pounce the closest victim. Like if they are being pummeled, carried or dragged.
		bool bCloseVictimIsDominated = false;

		if( closeVictim != NULL )
		{
			bCloseVictimIsDominated = closeVictim->IsCarryVictim() || closeVictim->IsPummelVictim() || closeVictim->IsTongueVictim();
		}
		
		if ( closeVictim && !bCloseVictimIsDominated && me->IsRangeLessThan( closeVictim, HunterPounceReadyRange.GetFloat() ) &&
			 me->GetFlowDistance() + 500.0f >= closeVictim->GetFlowDistance() )
		{
			me->PressCrouchButton();
		}
		else if ( closeVictim != NULL && !bCloseVictimIsDominated && me->IsRangeLessThan( closeVictim, ZombieHunterLungeDistance.GetFloat() ) &&
				  me->GetVisionInterface()->IsAbleToSee( m_victim, IVision::USE_FOV ) )
		{
			// in pounce range, and we can see our victim
			me->PressCrouchButton();
		}

		if ( me->IsDucked() &&
			 ability->IsAbilityReadyToFire() && 
			 me->IsRangeLessThan( m_victim, ZombieHunterLungeDistance.GetFloat() ) && 
			 me->GetVisionInterface()->IsAbleToSee( m_victim, IVision::USE_FOV ) )
		{
			// can't use potentially traversable because we can pounce much higher than we can jump
			trace_t result;
			NextBotTraversableTraceFilter filter( me, ILocomotion::IMMEDIATELY );

			// use a small hull since we cannot simulate collision resolution and avoidance along the way
			const float probeSize = 0.25f * me->GetBodyInterface()->GetHullWidth();
			const float probeZ = me->GetLocomotionInterface()->GetStepHeight();

			Vector hullMin( -probeSize, -probeSize, probeZ );
			Vector hullMax( probeSize, probeSize, me->GetBodyInterface()->GetCrouchHullHeight() );
			UTIL_TraceHull( me->GetAbsOrigin(), m_victim->EyePosition(), hullMin, hullMax, me->GetBodyInterface()->GetSolidMask(), &filter, &result );

			if ( !result.DidHit() )
			{
				return SuspendFor( new HunterLungeAtVictim( m_victim ), "Launching Lunge/Pounce attack!" );
			}
		}
	}	

	// chase our victim
	const float chaseRange = 30.0f;
	if ( me->IsRangeGreaterThan( m_victim, chaseRange ) )
	{
		if ( !m_victim->IsInCombat() && 
			 !me->IsOnFire() && 
			 !TheDirector->IsFinale() && 
			 !TheDirector->GetScriptedEventManager()->IsBattlefieldPanicEventActive() && 
			 !me->IsBehind( m_victim ) )
		{
			// wait just out of sight so we can ambush the Survivors
			TerrorNavArea *myArea = me->GetLastKnownArea();
			const Path::Segment *goal = m_chasePath.GetCurrentGoal();
			if ( myArea && goal )
			{
				TerrorNavArea *goalArea = (TerrorNavArea *)goal->area;
				if ( goalArea && 
					 goalArea != myArea && 
					 !myArea->IsPotentiallyVisibleToSurvivorTeam() &&
					 goalArea->IsPotentiallyVisibleToSurvivorTeam() )
				{
					if ( !TheDirector->GetTacticalServices()->IsVisibleToTeam( me, TEAM_SURVIVOR, VMT_DISREGARD_LIGHT ) )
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
	if ( !mover->IsUsingLadder() && !me->IsPouncing() )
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
EventDesiredResult< Hunter > HunterAttack::OnInjured( Hunter *me, const CTakeDamageInfo &info )
{
	// if I'm hurt badly or out of range, retreat
	// if ( me->GetHealth() < 0.5f * me->GetMaxHealth() || ( m_victim && me->IsRangeGreaterThan( m_victim, ZombieHunterLungeDistance.GetFloat() ) ) )

	// ignore fire for retreating purposes
	if ( !( info.GetDamageType() & DMG_BURN ) )
	{
		// if I'm really close, don't retreat, go for it
		if ( !m_victim || me->IsRangeGreaterThan( m_victim, HunterCommittedAttackRange.GetFloat() ) )
		{
			// get outta there!
			return TrySuspendFor( new HunterLeapToCover, RESULT_IMPORTANT, "Ouch! Fleeing to cover!" );
		}
	}

	// take it and attack anyway
	return TryToSustain( RESULT_IMPORTANT );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Hunter > HunterAttack::OnContact( Hunter *me, CBaseEntity *other, CGameTrace *result )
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
EventDesiredResult< Hunter > HunterAttack::OnShoved( Hunter *me, CBaseEntity *pusher )
{
	const CTerrorPlayer *attackingPlayer = ToTerrorPlayer( pusher );

	if ( attackingPlayer && m_victim.Get() && m_victim.Get()->IsImmobilized() )
	{
		// Send a hunter punched event
		IGameEvent *event = gameeventmanager->CreateEvent( "hunter_punched" );
		if ( event )
		{
			event->SetInt( "userid", attackingPlayer->GetUserID() );
			event->SetInt( "hunteruserid", me->GetUserID() );
			event->SetBool( "islunging", false );
			gameeventmanager->FireEvent( event );
		}
	}

	// get outta there!
	return TrySuspendFor( new HunterLeapToCover, RESULT_IMPORTANT, "Ooof! Fleeing to cover!" );
}


//----------------------------------------------------------------------------------------------
/**
 * Commanded to attack, probably due to Hunter vomit IT
 */
EventDesiredResult< Hunter > HunterAttack::OnCommandAttack( Hunter *me, CBaseEntity *victim )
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
EventDesiredResult< Hunter > HunterAttack::OnCommandAssault( Hunter *me )
{
	return TryChangeTo( new HunterAssault, RESULT_CRITICAL, "Assault!" );
}

//----------------------------------------------------------------------------------------------
/**
 * For debugging
 */
EventDesiredResult< Hunter > HunterAttack::OnCommandApproach( Hunter *me, const Vector &pos, float range )
{
	return TrySuspendFor( new BehaviorMoveTo< Hunter, InfectedPathCost >( pos ), RESULT_CRITICAL, "Debug move to" );
}
