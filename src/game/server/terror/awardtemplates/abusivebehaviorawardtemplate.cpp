// AbusiveBehaviorAwardTemplate.cpp
// An award given for pushing a friend, who then gets hurt
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "abusivebehaviorawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define TIME_WE_REMAIN_GUILTY (3.0f)

//-----------------------------------------------------------------------------------------------------------
CAbusiveBehaviorAwardTemplate::CAbusiveBehaviorAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CAbusiveBehaviorAwardTemplate::~CAbusiveBehaviorAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CAbusiveBehaviorAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_shoved" );
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "player_ledge_grab" );
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "player_first_spawn" );
}

//-----------------------------------------------------------------------------------------------------------
void CAbusiveBehaviorAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "player_incapacitated") || FStrEq(eventName, "player_ledge_grab")  )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( victim && (victim != owner)&& (victim->GetTeamNumber() == owner->GetTeamNumber()) )
		{
			if( m_timeSinceShoving[victim->entindex()].HasStarted() && m_timeSinceShoving[victim->entindex()].GetElapsedTime() < TIME_WE_REMAIN_GUILTY )
			{
				// This award is triggered by someone being hurt or incapped soon after we pushed them
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -AbusiveBehavior- SUCCESS for still to blame for incap.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_ABUSIVE_BEHAVIOR );
				m_timeSinceShoving[victim->entindex()].Invalidate();
			}
		}
	}
	else if( FStrEq(eventName, "player_hurt") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( victim && (victim != owner)&& (victim->GetTeamNumber() == owner->GetTeamNumber()) )
		{
			if( event->GetInt( "type" ) & DMG_FALL )
			{
				// Only fall damage counts for simple pain.
				if( m_timeSinceShoving[victim->entindex()].HasStarted() && m_timeSinceShoving[victim->entindex()].GetElapsedTime() < TIME_WE_REMAIN_GUILTY )
				{
					// This award is triggered by someone being hurt or incapped soon after we pushed them
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -AbusiveBehavior- SUCCESS for still to blame for damage.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_ABUSIVE_BEHAVIOR );
					m_timeSinceShoving[victim->entindex()].Invalidate();
				}
			}
		}
	}
	else if( FStrEq(eventName, "player_shoved") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && (victim != owner) && (attacker == owner) && (victim->GetTeamNumber() == attacker->GetTeamNumber()) )
		{
			// If we shove a friend, then keep track of it so we can blame ourselves if he goes down soon or gets hurt
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -AbusiveBehavior- Shoved %s(%d).\n", owner->GetPlayerName(), owner->GetUserID(), victim->GetPlayerName(), victim->GetUserID() ) );
			m_timeSinceShoving[victim->entindex()].Start();
		}
	}
	else if( FStrEq(eventName, "map_transition") )
	{
		// Reset timers for next checkpoint since time restarts
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -AbusiveBehavior- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		for( int playerIndex = 0; playerIndex < MAX_PLAYERS; playerIndex++ )
		{
			m_timeSinceShoving[playerIndex].Invalidate();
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
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -AbusiveBehavior- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			for( int playerIndex = 0; playerIndex < MAX_PLAYERS; playerIndex++ )
			{
				m_timeSinceShoving[playerIndex].Invalidate();
			}
		}
	}
}


