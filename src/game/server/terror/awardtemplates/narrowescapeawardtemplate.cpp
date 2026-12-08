// NarrowEscapeAwardTemplate.cpp
// An award given for making a transition on your third strike (black and white mode)
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "narrowescapeawardtemplate.h"

#include "functorutils.h"
#include "zombiebot/infected/infected.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar SurvivorLimpHealth;

//-----------------------------------------------------------------------------------------------------------
// Our job is to make sure someone is limping, and see if anyone is dead.
class NarrowEscapeSurvivorConsideration
{
public:
	NarrowEscapeSurvivorConsideration()
	{
		m_lowHealth = 100;
		m_anybodyDead = false;
		m_lowestLivingFlow = 99999;
	}

	bool operator() (CTerrorPlayer *player)
	{
		if( player->GetHealth() < m_lowHealth  &&  player->IsAlive() )
		{
			m_lowHealth = player->GetHealth();
		}

		if( !player->IsAlive() )
		{
			m_anybodyDead = true;
		}
		else
		{
			if( player->GetFlowDistance() < m_lowestLivingFlow )
				m_lowestLivingFlow = player->GetFlowDistance();
		}

		return true;
	}

	int m_lowHealth;
	bool m_anybodyDead;
	int m_lowestLivingFlow;
};

//-----------------------------------------------------------------------------------------------------------
// Our job is to count the zombies that are close behind the survivors
class NarrowEscapeZombieConsideration
{
public:
	NarrowEscapeZombieConsideration()
	{
		m_chasingZombies = 0;
		m_highestChasingFlow = 0;
	}

	bool operator() (CBaseCombatCharacter *player)
	{
		if( player->GetTeamNumber() != TEAM_ZOMBIE )
			return true;

		if( ToTerrorPlayer( player ) )
		{
			m_chasingZombies += 1;
			return true;
		}

		Infected *asInfected = dynamic_cast<Infected *>(player);
		if( asInfected )
		{
			if( asInfected->GetBodyInterface()->GetArousal() == IBody::INTENSE )
			{
				m_chasingZombies += 1;

				if( asInfected->GetFlowDistance() > m_highestChasingFlow )
					m_highestChasingFlow = asInfected->GetFlowDistance();
			}
		}

		return true;
	}

	int m_chasingZombies; // Zombies that aren't alert or only standing around.  Must be awake.  PZs count too.
	int m_highestChasingFlow; // The flow of the zombie (but not PZ here) closest to the survivors.
};

//-----------------------------------------------------------------------------------------------------------
CNarrowEscapeAwardTemplate::CNarrowEscapeAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CNarrowEscapeAwardTemplate::~CNarrowEscapeAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CNarrowEscapeAwardTemplate::OnCreate()
{
	ListenForGameEvent( "map_transition" );
}

//-----------------------------------------------------------------------------------------------------------
void CNarrowEscapeAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "map_transition") )
	{
		// This award is earned by every survivor that makes the transition alive when someone is limping, and there are enemies nearby behind.
		// If everybody is alive, they'll get the Team version instead.
		NarrowEscapeSurvivorConsideration survivorConsiderator;
		ForEachSurvivor( survivorConsiderator );
		if( survivorConsiderator.m_lowHealth < SurvivorLimpHealth.GetInt() )
		{
			// Easy to check health first.  Now look for threatening enemies.
			const int CHASE_DISTANCE = 250;
			const int CHASE_COUNT = 5;
			NarrowEscapeZombieConsideration zombieConsiderator;
			ForEachActor( zombieConsiderator );
			if( zombieConsiderator.m_chasingZombies < CHASE_COUNT )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -NarrowEscape- Failure, only %d chasing zombies.\n", owner->GetPlayerName(), owner->GetUserID(), zombieConsiderator.m_chasingZombies ) );
			}
			else if( survivorConsiderator.m_lowestLivingFlow - zombieConsiderator.m_highestChasingFlow > CHASE_DISTANCE )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -NarrowEscape- Failure, closest zombie is %d flow away.\n", owner->GetPlayerName(), owner->GetUserID(), survivorConsiderator.m_lowestLivingFlow - zombieConsiderator.m_highestChasingFlow ) );
			}
			else
			{
				if( survivorConsiderator.m_anybodyDead && owner->IsAlive() )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -NarrowEscape- SUCCESS for surviving a narrow escape.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_NARROW_ESCAPE );
				}
				else if( !survivorConsiderator.m_anybodyDead )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -NarrowEscape- SUCCESS FULL for everyone surviving a narrow escape.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_TEAM_NARROW_ESCAPE );
				}
			}
		}
		else
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -NarrowEscape- Failure, nobody limping.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
	}
}



