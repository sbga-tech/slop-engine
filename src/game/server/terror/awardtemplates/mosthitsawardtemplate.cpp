// MostHitsAwardTemplate.cpp
// An award given to the zombie that inflicted (directly or through assists) the most damage to survivors.
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "mosthitsawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
class MostHitsConsideration
{
public:
	MostHitsConsideration( CTerrorPlayer *player )
	{
		m_tieBreakerPlayer = player;
		m_bestPlayer = NULL;
		m_bestScore = 1;
	}

	bool operator() (CTerrorPlayer *player)
	{
		if( player->GetTeamNumber() == TEAM_SURVIVOR )
			return true;

		int theirScore = player->GetCheckpointSurvivorDamage();
		if( theirScore == m_bestScore  &&  player == m_tieBreakerPlayer )
		{
			m_bestPlayer = player;
		}
		else if( theirScore > m_bestScore )
		{
			m_bestScore = theirScore;
			m_bestPlayer = player;
		}

		return true;
	}

	CTerrorPlayer *m_tieBreakerPlayer;
	CTerrorPlayer *m_bestPlayer;
	int m_bestScore;
};

//-----------------------------------------------------------------------------------------------------------
CMostHitsAwardTemplate::CMostHitsAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CMostHitsAwardTemplate::~CMostHitsAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CMostHitsAwardTemplate::OnCreate()
{
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "award_earned" );
}

//-----------------------------------------------------------------------------------------------------------
void CMostHitsAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_ZOMBIE) )
		return;

	// While we could listen for player_hurt to reliably track damage, that won't get the damage caused by people with our assist-type help.
	// So all the work is done in the players themselves, and we just look to see if we have the high score.
	if( FStrEq(eventName, "map_transition") )
	{
		MostHitsConsideration counter( owner );
		ForEachTerrorPlayer( counter );

		if( counter.m_bestPlayer == owner )
		{
			// This award is earned by causing the most damage for the checkpoint.  We send ourselves as the tie winner, so the other
			// guy's template will do the same and we'll both trigger the award.
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -MostHits- SUCCESS with %d.\n", owner->GetPlayerName(), owner->GetUserID(), counter.m_bestScore ) );
			OnConditionsMet( AWARD_MOST_HITS );
		}
		else
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -MostHits- Failure with %d.\n", owner->GetPlayerName(), owner->GetUserID(), owner->GetCheckpointSurvivorDamage() ) );
		}
	}
}



