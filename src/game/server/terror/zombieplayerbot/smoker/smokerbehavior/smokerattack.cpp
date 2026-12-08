// SmokerAttack.cpp	
// The Smoker is attacking
// Author: Michael Booth, May 2008

#include "cbase.h"

#include "obstacle_pushaway.h"	// for isbreakableentity()

#include "director.h"
#include "abilities/baseability.h"

#include "nextbot/nextbotbodyinterface.h"
#include "nextbot/nextbotvisioninterface.h"
#include "nextbot/nextbotlocomotioninterface.h"

#include "../smoker.h"
#include "smokerattack.h"
#include "smokerassault.h"
#include "smokermovetoattackposition.h"
#include "smokerretreattocover.h"
#include "nextbot/behavior/behaviormoveto.h"

#include "zombiebot/infected/infected.h"		// for path cost
#include "director_survival.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieAllowAIToUseAbilities;
extern ConVar TongueRange;
extern ConVar ZombieAttackFlowRange;

//----------------------------------------------------------------------------------------------
SmokerAttack::SmokerAttack( void ) : m_chasePath( ChasePath::LEAD_SUBJECT )
{
	m_victim = NULL;
}


//----------------------------------------------------------------------------------------------
ActionResult< Smoker > SmokerAttack::OnStart( Smoker *me, Action< Smoker > *priorAction )
{
	IBody *body = me->GetBodyInterface();
	body->SetArousal( IBody::INTENSE );
	body->SetDesiredPosture( IBody::STAND );

	return Continue();
}


//----------------------------------------------------------------------------------------------
ActionResult< Smoker > SmokerAttack::Update( Smoker *me, float interval )
{
	IBody *body = me->GetBodyInterface();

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
		SmokerPathCost cost( me, m_victim );
		m_chasePath.Update( me, m_victim, cost );
		return Continue();
	}

	// watch our victim
	body->AimHeadTowards( m_victim, IBody::IMPORTANT, 1.0f );

	bool isExposed = TheDirector->GetTacticalServices()->IsVisibleToTeam( me, TEAM_SURVIVOR );

	if ( !isExposed )
	{
		// In survival mode we never wait, because the survivors aren't likely to advance to our position
		if ( !me->ShouldAdvanceOnSurvivors() && ( me->GetFlowDistance() - ZombieAttackFlowRange.GetFloat() > m_victim->GetFlowDistance() ) )
		{
			// we're out of sight and ahead of our victim by quite a bit, wait for them to approach
			return Continue();
		}
	}

	// tongue them when we can
	if ( ability->IsAbilityReadyToFire() && ZombieAllowAIToUseAbilities.GetBool() && !me->ShouldRetreatToCover() )
	{
		return SuspendFor( new SmokerMoveToAttackPosition( m_victim ), "Moving into attack position..." );
	}

	// tongue attack is not ready...

	// if we're out of sight of the Survivors and our tongue is not ready, just wait here
	if ( !TheDirector->GetTacticalServices()->IsVisibleToTeam( me, TEAM_SURVIVOR, VMT_DISREGARD_FOV ) )
	{
		// just wait here
		return Continue();
	}

	// they can see us, retreat to cover
	return SuspendFor( new SmokerRetreatToCover );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Smoker > SmokerAttack::OnInjured( Smoker *me, const CTakeDamageInfo &info )
{
	// keep on attacking
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Smoker > SmokerAttack::OnContact( Smoker *me, CBaseEntity *other, CGameTrace *result )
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
EventDesiredResult< Smoker > SmokerAttack::OnShoved( Smoker *me, CBaseEntity *pusher )
{
	// keep on attacking
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
/**
 * Commanded to attack, probably due to Smoker vomit IT
 */
EventDesiredResult< Smoker > SmokerAttack::OnCommandAttack( Smoker *me, CBaseEntity *victim )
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
EventDesiredResult< Smoker > SmokerAttack::OnCommandAssault( Smoker *me )
{
	return TryChangeTo( new SmokerAssault, RESULT_CRITICAL, "Assault!" );
}


//----------------------------------------------------------------------------------------------
/**
 * For debugging
 */
EventDesiredResult< Smoker > SmokerAttack::OnCommandApproach( Smoker *me, const Vector &pos, float range )
{
	return TrySuspendFor( new BehaviorMoveTo< Smoker, InfectedPathCost >( pos ), RESULT_CRITICAL, "Debug move to" );
}
