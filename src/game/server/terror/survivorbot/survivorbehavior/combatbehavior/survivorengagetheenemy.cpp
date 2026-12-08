// SurvivorEngageTheEnemy.cpp	
// Engage threats and handle tactics
// Author: Michael Booth, July 2008

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivorengagetheenemy.h"
#include "terrorfunctorutils.h"
#include "abilities/baseability.h"

#include "survivorbot/survivorbehavior/survivorcollectobject.h"
#include "survivorbot/survivorbehavior/combatbehavior/survivorattack.h"

#include "zombiebot/infected/infected.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"



//----------------------------------------------------------------------------------------------
/**
 * Engaging is a superset of Attacking
 */
SurvivorAction *SurvivorEngageTheEnemy::InitialContainedAction( SurvivorBot *me )
{
	return new SurvivorAttack;	
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorEngageTheEnemy::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	m_killCount = 0;
	m_safeTimer.Start( 5.0f );

	return Continue();
}


//----------------------------------------------------------------------------------------------
/**
 * Engage the enemy
 */
SurvivorActionResult SurvivorEngageTheEnemy::Update( SurvivorBot *me, float interval )
{
	const SurvivorTeamSituation &team = me->GetTeamSituation();
	const RecognizedActor *threat = me->GetIntentionInterface()->GetThreat();


	// if someone is in big trouble, help them
	PERFORM( SaveFriendsInImmediateTrouble );


	// is our threat a current danger to myself or my friends
	bool isThreatDangrous = false;

	if ( threat && threat->GetHiddenDuration() < 3.0f )
	{
		// is it dangerous to me?
		isThreatDangrous = threat->WasEverVisible() && me->GetIntentionInterface()->IsDangerousTo( me, threat->GetActor() ) && threat->IsHiddenLessThan( 5.0f );

		// is it dangerous to my friends?
		if ( !isThreatDangrous )
		{
			for( int i=0; i<team.m_friendCount; ++i )
			{
				CTerrorPlayer *buddy = team.m_friend[i];

				if ( me->GetIntentionInterface()->IsDangerousTo( buddy, threat->GetActor() ) )
				{
					isThreatDangrous = true;
					break;
				}
			}
		}
	}

	// help friends who cant help themselves if we're not in immediate danger
	if ( !threat || !threat->GetActor() || !me->GetIntentionInterface()->IsImmediatelyDangerousTo( me, threat->GetActor() ) )
	{
		PERFORM( RescueImmobilizedFriends );
	}

	if ( isThreatDangrous )
	{
		// threat is imminent - we're not safe
		m_safeTimer.Reset();
	}
	else
	{
		if ( m_safeTimer.IsElapsed() )
		{
			// no threats for a short while - we're done for now

			// if we took out a lot of enemies, celebrate
			if ( m_killCount > 5 && !team.m_closestInCombat && !me->IsIncapacitated() )
			{
				me->Say( "SurvivorBotHurrahManyKills", SurvivorBot::SAY_BORING, RandomFloat( 0.0f, 1.0f ) );
			}

			return Done( "No visible threats" );
		}
		else
		{
			// wait a moment in case another threat shows up
			return Continue();
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
void SurvivorEngageTheEnemy::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorEngageTheEnemy::OnInjured( SurvivorBot *me, const CTakeDamageInfo &info )
{
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorEngageTheEnemy::OnContact( SurvivorBot *me, CBaseEntity *other, CGameTrace *result /*= NULL */ )
{
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorEngageTheEnemy::OnShoved( SurvivorBot *me, CBaseEntity *pusher )
{
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorEngageTheEnemy::OnThreatChanged( SurvivorBot *me, CBaseEntity *threat )
{
	// stay on target
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorEngageTheEnemy::OnOtherKilled( SurvivorBot *me, CBaseCombatCharacter *victim, const CTakeDamageInfo &info )
{
	if ( victim && me->IsEnemy( victim ) )
	{
		switch( me->ClassifyZombie( victim ) )
		{
		case ZOMBIE_TANK:
		case ZOMBIE_WITCH:
			m_killCount += 10;
			break;

		case ZOMBIE_HUNTER:
		case ZOMBIE_SMOKER:
		case ZOMBIE_BOOMER:
		case ZOMBIE_CHARGER:
		case ZOMBIE_SPITTER:
		case ZOMBIE_JOCKEY:
			m_killCount += 2;

		default:
			++m_killCount;
		}
	}

	return TryToSustain();
}




























