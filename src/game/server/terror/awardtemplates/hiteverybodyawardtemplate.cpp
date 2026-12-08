// HitEverybodyAwardTemplate.cpp
// An award given for hitting every living survivor once in the same life
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "hiteverybodyawardtemplate.h"

#include "team.h"
#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CHitEverybodyAwardTemplate::CHitEverybodyAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	for( int playerIndex = 0; playerIndex < MAX_PLAYERS; playerIndex++ )
	{
		m_playersHit[playerIndex] = false;
	}

	m_hitCount = 0;
}

//-----------------------------------------------------------------------------------------------------------
CHitEverybodyAwardTemplate::~CHitEverybodyAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CHitEverybodyAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "player_death" );
}

//-----------------------------------------------------------------------------------------------------------
void CHitEverybodyAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_ZOMBIE) )
		return;

	if( FStrEq(eventName, "player_hurt") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && attacker == owner && ( victim->GetTeamNumber() != owner->GetTeamNumber() ) )
		{
            // Player hurt from any source will be recorded, and if we get everybody, we'll score the award
			if( !m_playersHit[victim->entindex()] )
			{
				m_playersHit[victim->entindex()] = true;
				m_hitCount++;

				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -HitEverybody- New hit on user %d.\n", owner->GetPlayerName(), owner->GetUserID(), victim->GetUserID() ) );

				if( GetGlobalTeam(TEAM_SURVIVOR)  &&  GetGlobalTeam(TEAM_SURVIVOR)->GetNumPlayers() == m_hitCount  &&  GetGlobalTeam(TEAM_SURVIVOR)->GetNumPlayers() > 1 )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -HitEverybody- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_HIT_EVERYBODY );
				}
			}
		}
	}
	else if( FStrEq(eventName, "player_death") )
	{
		// We only reset when we die.
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( victim == owner )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -HitEverybody- Resetting on death.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			for( int playerIndex = 0; playerIndex < MAX_PLAYERS; playerIndex++ )
			{
				m_playersHit[playerIndex] = false;
			}

			m_hitCount = 0;
		}
	}
}



