// ItSurvivorAwardTemplate.cpp
// An award given for being killing a bunch of zombies while it, and not getting hit
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "itsurvivorawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CItSurvivorAwardTemplate::CItSurvivorAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_isOwnerIt = false;
	m_enemiesKilled = 0;
	m_ownerHurtWhileIt = false;
}

//-----------------------------------------------------------------------------------------------------------
CItSurvivorAwardTemplate::~CItSurvivorAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CItSurvivorAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_now_it" );
	ListenForGameEvent( "player_death" );
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "player_no_longer_it" );
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "player_first_spawn" );
}

//-----------------------------------------------------------------------------------------------------------
void CItSurvivorAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	// We start by waiting for the "I'm IT" event.
	if( FStrEq(eventName, "player_now_it") )
	{
		CTerrorPlayer *playerIT = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( playerIT == NULL  ||  playerIT != owner )
			return;

		m_isOwnerIt = true;
		m_enemiesKilled = 0;
		m_ownerHurtWhileIt = false;

		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -ItSurvivor- I am now it.\n", owner->GetPlayerName(), owner->GetUserID() ) );
	}
	// Then we look for kills that we are responsible for (but we only care if we are it)
	else if( FStrEq(eventName, "player_death") )
	{
		if( !m_isOwnerIt )
			return;

		CBaseEntity *victim = NULL;
		if( event->GetInt( "userid" ) )
		{
			victim = UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		}
		else if( event->GetInt( "entityid" ) )
		{
			victim = UTIL_EntityByIndex( event->GetInt( "entityid" ) );
		}
		else
		{
			return;
		}

		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && (attacker == owner) && (owner->GetTeamNumber() != victim->GetTeamNumber()) )
		{
			m_enemiesKilled++;
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -ItSurvivor- Killed %d so far.\n", owner->GetPlayerName(), owner->GetUserID(), m_enemiesKilled ) );
		}
	}
	// And we also look for us getting hurt
	else if( FStrEq(eventName, "player_hurt") )
	{
		if( !m_isOwnerIt )
			return;

		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( ( victim == owner )  &&  ( (attacker == NULL) || (owner->GetTeamNumber() != attacker->GetTeamNumber()) ) )
		{
			m_ownerHurtWhileIt = true;
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -ItSurvivor- Got hit.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
	}
	// When the "I'm no longer IT" event comes, if we aren't dead or incapped, haven't gotten hurt, and killed nn baddies, we get the award.
	else if( FStrEq(eventName, "player_no_longer_it") )
	{
		if( !m_isOwnerIt )
			return;

		const int KILLS_REQUIRED = 10;
		if( m_ownerHurtWhileIt )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -ItSurvivor- Failure, I got hit.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( m_enemiesKilled < KILLS_REQUIRED )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -ItSurvivor- Failure, I didn't kill enough while IT.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -ItSurvivor- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_IT_SURVIVOR );
		}

		m_isOwnerIt = false;
		m_enemiesKilled = 0;
		m_ownerHurtWhileIt = false;
	}
	else if( FStrEq(eventName, "map_transition") )
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -ItSurvivor- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		m_isOwnerIt = false;
		m_enemiesKilled = 0;
		m_ownerHurtWhileIt = false;
	}
	else if( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner == player )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -ItSurvivor- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_isOwnerIt = false;
			m_enemiesKilled = 0;
			m_ownerHurtWhileIt = false;
		}
	}

}



