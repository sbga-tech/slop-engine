// ToughGuyAwardTemplate.cpp
// An award given for winning the game without using a health item
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "toughguyawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CToughGuyAwardTemplate::CToughGuyAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_usedHealthItem = false;

	m_everDied = false;
	m_playedWholeMission = false;
}

//-----------------------------------------------------------------------------------------------------------
CToughGuyAwardTemplate::~CToughGuyAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CToughGuyAwardTemplate::OnCreate()
{
	ListenForGameEvent( "heal_success" );
	ListenForGameEvent( "pills_used" );
	ListenForGameEvent( "finale_win" );
	ListenForGameEvent( "player_first_spawn" );
	ListenForGameEvent( "player_death" );
}

//-----------------------------------------------------------------------------------------------------------
void CToughGuyAwardTemplate::FireGameEvent( IGameEvent *event )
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
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -ToughGuy- Failed: Died.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( !m_playedWholeMission )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -ToughGuy- Failed: Didn't play whole mission.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( m_usedHealthItem )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -ToughGuy- Failed: Used health item.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else
		{
			// This award is triggered if we are alive at the end of the game and we never used a health item.
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -ToughGuy- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_TOUGH_GUY );
		}
	}
	else if( FStrEq(eventName, "heal_success") )
	{
		CTerrorPlayer *healed = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "subject" ) );
		if( healed == owner )
		{
			m_usedHealthItem = true;
		}
	}
	else if( FStrEq(eventName, "pills_used") )
	{
		CTerrorPlayer *healed = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "subject" ) );
		if( healed == owner )
		{
			m_usedHealthItem = true;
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
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -ToughGuy- I died.\n", owner->GetPlayerName(), owner->GetUserID() ) );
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
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -ToughGuy- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_usedHealthItem = false;
			m_everDied = false;

			if( owner->GetSpawnArea() && owner->GetSpawnArea()->HasSpawnAttributes(TerrorNavArea::SPAWN_PLAYER_START) )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -WitchHunter- First spawn in player start.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_playedWholeMission = true;
			}
			else
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -WitchHunter- First spawn not in player start.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_playedWholeMission = false;
			}
		}
	}
}



