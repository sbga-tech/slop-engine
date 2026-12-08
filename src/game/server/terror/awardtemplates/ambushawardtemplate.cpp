// AmbushAwardTemplate.cpp
// An award given for killing a zombie with a rear-melee
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "ambushawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define MUGGER_COUNT 5

//-----------------------------------------------------------------------------------------------------------
CAmbushAwardTemplate::CAmbushAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_checkpointCount = 0;
	m_seenCheckpointWithoutMugger = false;
	m_everDied = false;
}

//-----------------------------------------------------------------------------------------------------------
CAmbushAwardTemplate::~CAmbushAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CAmbushAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_first_spawn" );
	ListenForGameEvent( "melee_kill" );
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "finale_win" );
	ListenForGameEvent( "player_death" );
}

//-----------------------------------------------------------------------------------------------------------
void CAmbushAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "melee_kill") )
	{
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( attacker && attacker == owner )
		{
			// This award is granted for meleeing an unaware infected to kill him
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Ambush- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_AMBUSH );
			m_checkpointCount++;
		}
	}
	else if( FStrEq(eventName, "map_transition") )
	{
		CheckAndAwardMugger();
	}
	else if( FStrEq(eventName, "finale_win") )
	{
		CheckAndAwardMugger();

		if( m_everDied )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Assassin- Failed: Died.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( m_seenCheckpointWithoutMugger )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Assassin- Failed: Missed a Mugger award.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( !m_playedWholeMission )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Assassin- Failed: Didn't play whole mission.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Assassin- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_ASSASSIN );
		}
	}
	else if( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner == player )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Mugger- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_checkpointCount = 0;

			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Assassin- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_seenCheckpointWithoutMugger = false;
			m_everDied = false;

			if( owner->GetSpawnArea() && owner->GetSpawnArea()->HasSpawnAttributes(TerrorNavArea::SPAWN_PLAYER_START) )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Assassin- First spawn in player start.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_playedWholeMission = true;
			}
			else
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Assassin- First spawn not in player start.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_playedWholeMission = false;
			}
		}
	}
	else if( FStrEq(eventName, "player_death") )
	{		
		CBaseEntity *victim = NULL;
		if( event->GetInt( "userid" ) )
			victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		else
			return;

		if( victim && (victim == owner) )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Assassin- I died.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_everDied = true;
		}
	}
}

//-----------------------------------------------------------------------------------------------------------
void CAmbushAwardTemplate::CheckAndAwardMugger( void )
{
	CTerrorPlayer *owner = GetOwner();
	NOTE_UNUSED(owner);

	if( m_checkpointCount >= MUGGER_COUNT )
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Mugger- SUCCESS for %d kills.\n", owner->GetPlayerName(), owner->GetUserID(), m_checkpointCount ) );
		OnConditionsMet( AWARD_MUGGER );
	}
	else
	{
		m_seenCheckpointWithoutMugger = true;
	}

	AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Mugger- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
	m_checkpointCount = 0;
}

