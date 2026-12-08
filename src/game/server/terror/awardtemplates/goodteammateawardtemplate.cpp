// GoodTeammateAwardTemplate.cpp
// An award given for making it to a checkpoint without going down
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "goodteammateawardtemplate.h"

#include "team.h"
#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CGoodTeammateAwardTemplate::CGoodTeammateAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_gotFaultThisCheckpoint = false;
	m_gotFaultAnyCheckpoint = false;
	m_anybodyGotFaultAnyCheckpoint = false;
}

//-----------------------------------------------------------------------------------------------------------
CGoodTeammateAwardTemplate::~CGoodTeammateAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CGoodTeammateAwardTemplate::OnCreate()
{
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "player_first_spawn" );
	ListenForGameEvent( "award_earned" );
	ListenForGameEvent( "finale_win" );
}

//-----------------------------------------------------------------------------------------------------------
void CGoodTeammateAwardTemplate::FireGameEvent( IGameEvent *event )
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
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -GoodTeammate- Failed: Didn't play whole map.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( m_gotFaultThisCheckpoint )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -GoodTeammate- Failed: Got fault this checkpoint.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -GoodTeammate- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_GOOD_TEAMMATE );
		}

		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -GoodTeammate- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		m_gotFaultThisCheckpoint = false;
	}
	else if( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner == player )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -GoodTeammate- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_gotFaultThisCheckpoint = false;
			m_gotFaultAnyCheckpoint = false;
			m_anybodyGotFaultAnyCheckpoint = false;
		}
	}
	else if( FStrEq(eventName, "award_earned") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		AwardType typeEarned = (AwardType)event->GetInt( "award" );

		if( owner == player )
		{
			// If there are ever checkpoint-triggered faults, then this won't work
			if( TerrorAward::GetCategoryFromType( typeEarned ) == AWARD_CATEGORY_FAULT )
			{
				if( !m_gotFaultThisCheckpoint )
					AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -GoodTeammate- Got fault.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_gotFaultThisCheckpoint = true;
				m_gotFaultAnyCheckpoint = true;
			}
		}
		else if( owner->GetTeamNumber() == player->GetTeamNumber() )
		{
			if( TerrorAward::GetCategoryFromType( typeEarned ) == AWARD_CATEGORY_FAULT )
				m_anybodyGotFaultAnyCheckpoint = true;
		}
	}
	else if( FStrEq(eventName, "finale_win") )
	{
		if( !owner->IsAlive() )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -FaultlessMission- Failed: Dead at end.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( m_gotFaultAnyCheckpoint )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -FaultlessMission- Failed: Got a fault.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else
		{
			// This award is triggered if we are alive at the end of the game and we never got a fault
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -FaultlessMission- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_FAULTLESS_MISSION );

			// And if we never got a fault, check to see if nobody ever got a fault.
			if( m_anybodyGotFaultAnyCheckpoint )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TeamFaultlessMission- Failed: Someone got a fault.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else if( GetGlobalTeam(TEAM_SURVIVOR) && GetGlobalTeam(TEAM_SURVIVOR)->GetNumPlayers() == 1 )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TeamFaultlessMission- Failed: Only one survivor playing.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TeamFaultlessMission- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_TEAM_FAULTLESS_MISSION );
			}
		}
	}
}



