// EarlyMourningAwardTemplate.cpp
// An award given for hanging around an incap'd friend who dies and there are no baddies around
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "earlymourningawardtemplate.h"

#include "functorutils.h"
#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CEarlyMourningAwardTemplate::CEarlyMourningAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_lastEnemyKilledTime = 0.0f;
}

//-----------------------------------------------------------------------------------------------------------
CEarlyMourningAwardTemplate::~CEarlyMourningAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CEarlyMourningAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_death" );
	ListenForGameEvent( "map_transition" );
}

//-----------------------------------------------------------------------------------------------------------
void CEarlyMourningAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "player_death") )
	{
		CBaseEntity *victim = NULL;
		if( event->GetInt( "userid" ) )
			victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		else if( event->GetInt( "entityid" ) )
			victim = UTIL_EntityByIndex( event->GetInt( "entityid" ) );
		else
			return;

		if( victim == NULL )
			return;

		if( victim->GetTeamNumber() != owner->GetTeamNumber() )
		{
			// We track enemy deaths, so we can make sure that the bleeding fellow had time to be saved.
			m_lastEnemyKilledTime = gpGlobals->curtime;
			return;
		}

		// We get this award if when a friend dies, it was from incap bleeding, and there are no bad guys around.
		// To keep it from being cheap, we will also forgive if an enemy was killed recently.

		if( owner->IsIncapacitated() || !owner->IsAlive() )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -EarlyMourning- Failure. We are in no shape to save them anyway.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			return;
		}

		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if ( victim == attacker )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -EarlyMourning- Failure. Player suicided.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			return;
		}

		float timeSinceBaddieKilled = gpGlobals->curtime - m_lastEnemyKilledTime;
		if( timeSinceBaddieKilled < 5.0f )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -EarlyMourning- Failure. There just wasn't enough time (%.1f) between last baddie killed and death.\n", owner->GetPlayerName(), owner->GetUserID(), timeSinceBaddieKilled ) );
		}
		else
		{
			ClosestActorScan enemyFinder( victim->GetAbsOrigin(), TEAM_ZOMBIE, 500.0f );
			ForEachActor( enemyFinder );

			if( enemyFinder.GetClosestActor() != NULL )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -EarlyMourning- Failure. There is an enemy nearby.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else if( owner->GetDistanceToEntity( victim ) > 300.0f )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -EarlyMourning- Failure. We were too far away.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else if( attacker && attacker->GetTeamNumber() == victim->GetTeamNumber() && attacker != victim )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -EarlyMourning- Failure. Death by ally.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -EarlyMourning- SUCCESS since there are no badguys near, and there haven't been for %.1f when he died.\n", owner->GetPlayerName(), owner->GetUserID(), timeSinceBaddieKilled ) );
				OnConditionsMet( AWARD_EARLY_MOURNING );
			}
		}
	}
	else if( FStrEq(eventName, "map_transition") )
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -EarlyMourning- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		m_lastEnemyKilledTime = 0.0f;
	}
}




