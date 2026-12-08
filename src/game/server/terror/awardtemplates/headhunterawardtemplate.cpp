// HeadhunterAwardTemplate.cpp
// An award given for having a very high percentage of headshot kills
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "headhunterawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define MIN_KILLS 30
#define BASE_ACCURACY 0.25f
#define EXPERT_ACCURACY 0.50f

//-----------------------------------------------------------------------------------------------------------
CHeadhunterAwardTemplate::CHeadhunterAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_kills = 0;
	m_headshotKills = 0;
	m_seenCheckpointWithoutAward = false;
	m_seenCheckpointWithoutExpertAward = false;
	m_everDied = false;
	m_playedWholeMission = false;
}

//-----------------------------------------------------------------------------------------------------------
CHeadhunterAwardTemplate::~CHeadhunterAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CHeadhunterAwardTemplate::OnCreate()
{
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "player_first_spawn" );
	ListenForGameEvent( "finale_win" );
	ListenForGameEvent( "player_death" );
}

//-----------------------------------------------------------------------------------------------------------
void CHeadhunterAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "map_transition") )
	{
		// This award is triggered if we have a high enough accuracy percentage
		CheckAndAwardHeadhunter();
	}
	else if( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner == player )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Headhunter- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_kills = 0;
			m_headshotKills = 0;

			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -MissionHeadhunter- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_seenCheckpointWithoutAward = false;
			m_seenCheckpointWithoutExpertAward = false;
			m_everDied = false;

			if( owner->GetSpawnArea() && owner->GetSpawnArea()->HasSpawnAttributes(TerrorNavArea::SPAWN_PLAYER_START) )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Headhunter- First spawn in player start.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_playedWholeMission = true;
			}
			else
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Headhunter- First spawn not in player start.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_playedWholeMission = false;
			}
		}
	}
	else if( FStrEq(eventName, "finale_win") )
	{
		CheckAndAwardHeadhunter();

		if( m_everDied )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -MissionHeadhunter- Failed: Died.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( !m_playedWholeMission )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -MissionHeadhunter- Failed: Didn't play whole mission.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( m_seenCheckpointWithoutAward )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -MissionHeadhunter- Failed: Missed a Headhunter award.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( m_seenCheckpointWithoutExpertAward )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -MissionHeadhunter- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_MISSION_HEADHUNTER );
		}
		else
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -MissionHeadhunter- SUCCESS FULL.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_MISSION_EXPERT_HEADHUNTER );
		}
	}
	else if( FStrEq(eventName, "player_death") )
	{
		CBaseEntity *victim = NULL;
		if( event->GetInt( "userid" ) )
		{
			victim = UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		}
		else if( event->GetInt( "entityid" ) )
			victim = UTIL_EntityByIndex( event->GetInt( "entityid" ) );
		else
			return;

		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && (attacker == owner) && (owner->GetTeamNumber() != victim->GetTeamNumber()) )
		{
			m_kills++;

			if( event->GetBool( "headshot" ) )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Headhunter- Headshot kill.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_headshotKills++;
			}
		}
		else if( victim && (victim == owner) )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Headhunter- I died.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_everDied = true;
		}

	}
}

//-----------------------------------------------------------------------------------------------------------
void CHeadhunterAwardTemplate::CheckAndAwardHeadhunter()
{
	CTerrorPlayer *owner = GetOwner();
	NOTE_UNUSED(owner);

	float headhunterPercent = ((float)m_headshotKills / (float)m_kills);
	if( m_kills < MIN_KILLS )
	{
		AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Headhunter- Failed:%d is too few kills.\n", owner->GetPlayerName(), owner->GetUserID(), m_kills ) );
		m_seenCheckpointWithoutAward = true;
		m_seenCheckpointWithoutExpertAward = true;
	}
	else if ( headhunterPercent < BASE_ACCURACY )
	{
		AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Headhunter- Failed:%.2f < %.2f.\n", owner->GetPlayerName(), owner->GetUserID(), headhunterPercent, BASE_ACCURACY ) );
		m_seenCheckpointWithoutAward = true;
		m_seenCheckpointWithoutExpertAward = true;
	}
	else if ( headhunterPercent < EXPERT_ACCURACY )
	{
		AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Headhunter- SUCCESS. (%d head kills in %d kills)\n", owner->GetPlayerName(), owner->GetUserID(), m_headshotKills, m_kills ) );
		OnConditionsMet( AWARD_HEADHUNTER );
		m_seenCheckpointWithoutExpertAward = true;
	}
	else
	{
		AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Headhunter- SUCCESS FULL. (%d head kills in %d kills)\n", owner->GetPlayerName(), owner->GetUserID(), m_headshotKills, m_kills ) );
		OnConditionsMet( AWARD_EXPERT_HEADHUNTER );
	}

	AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Headhunter- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
	m_kills = 0;
	m_headshotKills = 0;
}
