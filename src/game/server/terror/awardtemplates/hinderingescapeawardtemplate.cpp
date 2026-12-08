// HinderingEscapeAwardTemplate.cpp
// An award given for someone getting hurt after yelling at you to move
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "hinderingescapeawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define TIME_WE_REMAIN_GUILTY (1.5f)

//-----------------------------------------------------------------------------------------------------------
CHinderingEscapeAwardTemplate::CHinderingEscapeAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	for( int playerIndex = 0; playerIndex < MAX_PLAYERS; playerIndex++ )
	{
		m_timeSinceBlocking[playerIndex].Invalidate();
	}
}

//-----------------------------------------------------------------------------------------------------------
CHinderingEscapeAwardTemplate::~CHinderingEscapeAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CHinderingEscapeAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_blocked" );
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "player_first_spawn" );
}

//-----------------------------------------------------------------------------------------------------------
void CHinderingEscapeAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "player_blocked") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *blocker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "blocker" ) );
		if( victim && blocker && (blocker == owner) && (victim->GetTeamNumber() == blocker->GetTeamNumber()) )
		{
			m_timeSinceBlocking[victim->entindex()].Start();
		}
	}
	else if( FStrEq(eventName, "player_hurt") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( victim && (victim != owner) && victim->GetTeamNumber() == owner->GetTeamNumber() )
		{
			if( m_timeSinceBlocking[victim->entindex()].HasStarted() && m_timeSinceBlocking[victim->entindex()].GetElapsedTime() < TIME_WE_REMAIN_GUILTY )
			{
				// This award is triggered if somebody is hurt soon after we got in their way
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -HinderingEscape- SUCCESS for incap.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_HINDERING_ESCAPE );
				m_timeSinceBlocking[victim->entindex()].Invalidate();
			}
		}
	}
	else if( FStrEq(eventName, "player_incapacitated") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( victim && (victim != owner) && victim->GetTeamNumber() == owner->GetTeamNumber() )
		{
			if( m_timeSinceBlocking[victim->entindex()].HasStarted() && m_timeSinceBlocking[victim->entindex()].GetElapsedTime() < TIME_WE_REMAIN_GUILTY )
			{
				// This award is triggered if somebody is incapp'd soon after we got in their way
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -HinderingEscape- SUCCESS for damage.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_HINDERING_ESCAPE );
				m_timeSinceBlocking[victim->entindex()].Invalidate();
			}
		}
	}
	else if( FStrEq(eventName, "map_transition") )
	{
		// Reset timers for next checkpoint since time restarts
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -HinderingEscape- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		for( int playerIndex = 0; playerIndex < MAX_PLAYERS; playerIndex++ )
		{
			m_timeSinceBlocking[playerIndex].Invalidate();
		}
	}
	else if( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner == player )
		{
			// Reset timers for next checkpoint since time restarts
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -HinderingEscape- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			for( int playerIndex = 0; playerIndex < MAX_PLAYERS; playerIndex++ )
			{
				m_timeSinceBlocking[playerIndex].Invalidate();
			}
		}
	}
}


