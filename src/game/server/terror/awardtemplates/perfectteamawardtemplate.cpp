// PerfectTeamAwardTemplate.cpp
// An award given for nobody on the team getting a fault
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "perfectteamawardtemplate.h"

#include "team.h"
#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CPerfectTeamAwardTemplate::CPerfectTeamAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_gotFault = false;
}

//-----------------------------------------------------------------------------------------------------------
CPerfectTeamAwardTemplate::~CPerfectTeamAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CPerfectTeamAwardTemplate::OnCreate()
{
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "player_first_spawn" );
	ListenForGameEvent( "award_earned" );
}

//-----------------------------------------------------------------------------------------------------------
void CPerfectTeamAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "map_transition") )
	{
		// This award is received for playing a whole checkpoint with no faults.  If there are ever checkpoint-triggered faults, this will work erratically.
		if( !owner->WasSpawnedAtCheckpoint() )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -PerfectTeam- Failed: Didn't play whole map.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( GetGlobalTeam(TEAM_SURVIVOR) && GetGlobalTeam(TEAM_SURVIVOR)->GetNumPlayers() == 1 )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -PerfectTeam- Failed: Only one survivor playing.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( m_gotFault )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -PerfectTeam- Failed: Saw fault this checkpoint.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -PerfectTeam- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_PERFECT_TEAM );
		}

		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -PerfectTeam- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		m_gotFault = false;
	}
	else if( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner == player )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -PerfectTeam- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_gotFault = false;
		}
	}
	else if( FStrEq(eventName, "award_earned") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner->GetTeamNumber() == player->GetTeamNumber() )
		{
			// If there are ever checkpoint-triggered faults, then this won't work
			AwardType typeEarned = (AwardType)event->GetInt( "award" );
			if( !m_gotFault && TerrorAward::GetCategoryFromType( typeEarned ) == AWARD_CATEGORY_FAULT )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -PerfectTeam- Saw fault.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_gotFault = true;
			}
		}
	}
}



