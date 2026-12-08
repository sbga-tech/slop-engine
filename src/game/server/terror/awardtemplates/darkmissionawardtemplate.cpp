// DarkMissionAwardTemplate.cpp
// An award given for winning the game without using your flashlight
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "darkmissionawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CDarkMissionAwardTemplate::CDarkMissionAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_playedWholeMission = false;
	m_everDied = false;
}

//-----------------------------------------------------------------------------------------------------------
CDarkMissionAwardTemplate::~CDarkMissionAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CDarkMissionAwardTemplate::OnCreate()
{
	ListenForGameEvent( "finale_win" );
	ListenForGameEvent( "player_first_spawn" );
	ListenForGameEvent( "player_death" );
}

//-----------------------------------------------------------------------------------------------------------
void CDarkMissionAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "finale_win") )
	{
		if( m_everDied )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -DarkMission- Failed: Died.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( !m_playedWholeMission )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -DarkMission- Failed: Didn't play whole mission.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( owner->HasUsedFlashlight() )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -DarkMission- Failed: Used flashlight.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else
		{
			// This award is triggered if we are alive at the end of the game and we never turned on our flashlight.
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -DarkMission- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_DARK_MISSION );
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
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -DarkMission- I died.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_everDied = true;
		}
	}
	else if( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner == player )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -DarkMission- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_everDied = false;

			if( owner->GetSpawnArea() && owner->GetSpawnArea()->HasSpawnAttributes(TerrorNavArea::SPAWN_PLAYER_START) )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -DarkMission- First spawn in player start.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_playedWholeMission = true;
			}
			else
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -DarkMission- First spawn not in player start.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_playedWholeMission = false;
			}
		}
	}
}



