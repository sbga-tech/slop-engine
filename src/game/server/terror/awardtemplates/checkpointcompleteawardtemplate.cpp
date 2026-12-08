// CheckpointCompleteAwardTemplate.cpp
// An award given each checkpoint for how well we did.
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "checkpointcompleteawardtemplate.h"

#include "team.h"
#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define MIN_KILLS 30
#define BASE_ACCURACY 0.25f
#define EXPERT_ACCURACY 0.50f

//-----------------------------------------------------------------------------------------------------------
CCheckpointCompleteAwardTemplate::CCheckpointCompleteAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_selfDamagedByEnemy = false;
	m_selfIncapacitated = false;
	m_selfDied = false;

	m_teammateDamagedByEnemy = false;
	m_teammateIncapacitated = false;
	m_teammateDied = false;

	m_seenCheckpointWithoutGreatAward = false;
	m_seenCheckpointWithoutGoodAward = false;
	m_seenCheckpointWithoutAward = false;

	m_seenCheckpointWithoutTeamGreatAward = false;
	m_seenCheckpointWithoutTeamGoodAward = false;
	m_seenCheckpointWithoutTeamAward = false;

	m_playedWholeMission = false;
}

//-----------------------------------------------------------------------------------------------------------
CCheckpointCompleteAwardTemplate::~CCheckpointCompleteAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CCheckpointCompleteAwardTemplate::OnCreate()
{
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "player_first_spawn" );
	ListenForGameEvent( "finale_win" );
	ListenForGameEvent( "player_death" );
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "player_ledge_grab" );
}

//-----------------------------------------------------------------------------------------------------------
void CCheckpointCompleteAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "map_transition") )
	{
		// On map transition, we are eligible for our own performance, and our team's as well.
		CheckAndAwardCheckpointAwards();

		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -CheckpointComplete- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		m_selfDamagedByEnemy = false;
		m_selfIncapacitated = false;
		m_selfDied = false;

		m_teammateDamagedByEnemy = false;
		m_teammateIncapacitated = false;
		m_teammateDied = false;
	}
	else if( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner == player )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -CheckpointCompleteSelf- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_selfDamagedByEnemy = false;
			m_selfIncapacitated = false;
			m_selfDied = false;

			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -CheckpointCompleteTeam- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_teammateDamagedByEnemy = false;
			m_teammateIncapacitated = false;
			m_teammateDied = false;

			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -MissionComplete- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_seenCheckpointWithoutGreatAward = false;
			m_seenCheckpointWithoutGoodAward = false;
			m_seenCheckpointWithoutAward = false;

			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -TeamMissionComplete- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_seenCheckpointWithoutTeamGreatAward = false;
			m_seenCheckpointWithoutTeamGoodAward = false;
			m_seenCheckpointWithoutTeamAward = false;

			if( owner->GetSpawnArea() && owner->GetSpawnArea()->HasSpawnAttributes(TerrorNavArea::SPAWN_PLAYER_START) )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -MissionComplete- First spawn in player start.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_playedWholeMission = true;
			}
			else
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -MissionComplete- First spawn not in player start.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_playedWholeMission = false;
			}
		}
	}
	else if( FStrEq(eventName, "finale_win") )
	{
		// Winning is a final checkpoint, so we can get those awards here.
		CheckAndAwardCheckpointAwards();

		// Now for the two mission-long awards
		if( !m_playedWholeMission )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -MissionComplete- Failed: Didn't play whole mission.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( m_seenCheckpointWithoutAward )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -MissionComplete- Failed: Missed an award.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( m_seenCheckpointWithoutGoodAward )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -MissionComplete- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_ESCAPED_ALIVE );
		}
		else if( m_seenCheckpointWithoutGreatAward )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -MissionComplete- SUCCESS GOOD.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_ESCAPED_SURVIVOR );
		}
		else
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -MissionComplete- SUCCESS GREAT.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_ESCAPED_UNTOUCHABLE );
		}

		if( GetGlobalTeam(TEAM_SURVIVOR) && GetGlobalTeam(TEAM_SURVIVOR)->GetNumPlayers() == 1 )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -TeamMissionComplete- Failure.  Only one survivor playing.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( !m_playedWholeMission )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TeamMissionComplete- Failed: Didn't play whole mission.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( m_seenCheckpointWithoutTeamAward )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TeamMissionComplete- Failed: Missed an award.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( m_seenCheckpointWithoutTeamGoodAward )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TeamMissionComplete- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_TEAM_ESCAPED_ALIVE );
		}
		else if( m_seenCheckpointWithoutTeamGreatAward )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -TeamMissionComplete- SUCCESS GOOD.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_TEAM_ESCAPED_SURVIVOR );
		}
		else
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -TeamMissionComplete- SUCCESS GREAT.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_TEAM_ESCAPED_UNTOUCHABLE );
		}
	}
	else if( FStrEq(eventName, "player_death") )
	{
		CBaseEntity *victim = NULL;
		if( event->GetInt( "userid" ) )
			victim = UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		else
			return;

		if( victim && victim == owner )
		{
			if( !m_selfDied )
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -CheckpointComplete- I died.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_selfDied = true;		
			m_teammateDied = true;	
		}
		else if ( victim && victim->GetTeamNumber() == owner->GetTeamNumber() )
		{
			m_teammateDied = true;
		}
	}
	else if( FStrEq(eventName, "player_incapacitated") )
	{		
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( victim && (victim == owner) )
		{
			if( !m_selfIncapacitated )
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -CheckpointComplete- I was incapp'd.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_selfIncapacitated = true;
			m_teammateIncapacitated = true;
		}
		else if( victim && (victim->GetTeamNumber() == owner->GetTeamNumber()) )
		{
			m_teammateIncapacitated = true;
		}
	}
	else if( FStrEq(eventName, "player_hurt") )
	{		
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CBaseEntity *pAttacker = NULL;
		if( event->GetInt( "attacker" ) != 0 )
			pAttacker = UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		else
			pAttacker = UTIL_EntityByIndex( event->GetInt( "attackerentid" ) );

		if( pAttacker == NULL || victim == NULL )
			return;

		if( victim && (victim == owner) && (pAttacker->GetTeamNumber() != owner->GetTeamNumber()) )
		{
			if( !m_selfDamagedByEnemy )
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -CheckpointComplete- I was hit by enemy.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_selfDamagedByEnemy = true;
			m_teammateDamagedByEnemy = true;
		}
		else if( victim && (victim->GetTeamNumber() == owner->GetTeamNumber()) && (pAttacker->GetTeamNumber() != owner->GetTeamNumber()) )
		{
			m_teammateDamagedByEnemy = true;
		}
	}
	else if( FStrEq(eventName, "player_ledge_grab") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "causer" ) );

		if( attacker == NULL || victim == NULL )
			return;

		if( victim && (victim == owner) && (attacker->GetTeamNumber() != owner->GetTeamNumber()) )
		{
			if( !m_selfDamagedByEnemy )
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -CheckpointComplete- An enemy made me ledge hang.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_selfDamagedByEnemy = true;
			m_teammateDamagedByEnemy = true;
		}
		else if( victim && (victim->GetTeamNumber() == owner->GetTeamNumber()) && (attacker->GetTeamNumber() != owner->GetTeamNumber()) )
		{
			m_teammateDamagedByEnemy = true;
		}
	}
}

//-----------------------------------------------------------------------------------------------------------
void CCheckpointCompleteAwardTemplate::CheckAndAwardCheckpointAwards( void )
{
	CTerrorPlayer *owner = GetOwner();

	if( !owner->IsAlive() )
	{
		//Either we never spawned, or we actually died, either way, there is nothing here for us.
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -CheckpointComplete- Failure.  Nothing for us, we are dead.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		m_seenCheckpointWithoutGreatAward = true;
		m_seenCheckpointWithoutGoodAward = true;
		m_seenCheckpointWithoutAward = true;
	}
	else if( !owner->WasSpawnedAtCheckpoint() )
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -CheckpointComplete- Failure.  Nothing for us, we didn't play the whole checkpoint.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		m_seenCheckpointWithoutGreatAward = true;
		m_seenCheckpointWithoutGoodAward = true;
		m_seenCheckpointWithoutAward = true;
	}
	else if( m_selfDied )
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -CheckpointCompleteSelf- Failure.  Nothing for self, we died.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		m_seenCheckpointWithoutGreatAward = true;
		m_seenCheckpointWithoutGoodAward = true;
		m_seenCheckpointWithoutAward = true;
	}
	else if( m_selfIncapacitated )
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -CheckpointCompleteSelf- SUCCESS.  Wasn't killed.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		OnConditionsMet( AWARD_ALIVE );
		m_seenCheckpointWithoutGreatAward = true;
		m_seenCheckpointWithoutGoodAward = true;
	}
	else if( m_selfDamagedByEnemy )
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -CheckpointCompleteSelf- SUCCESS GOOD.  Wasn't incapped.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		OnConditionsMet( AWARD_SURVIVOR );
		m_seenCheckpointWithoutGreatAward = true;
	}
	else 
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -CheckpointCompleteSelf- SUCCESS GREAT.  Wasn't hit.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		OnConditionsMet( AWARD_UNTOUCHABLE );
	}

	if( GetGlobalTeam(TEAM_SURVIVOR) && GetGlobalTeam(TEAM_SURVIVOR)->GetNumPlayers() == 1 )
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -CheckpointCompleteTeam- Failure.  Only one survivor playing.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		return;
	}

	if( m_teammateDied )
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -CheckpointCompleteTeam- Failure.  Nothing for team, someone died.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		m_seenCheckpointWithoutTeamGreatAward = true;
		m_seenCheckpointWithoutTeamGoodAward = true;
		m_seenCheckpointWithoutTeamAward = true;
	}
	else if( m_teammateIncapacitated )
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -CheckpointCompleteTeam- SUCCESS.  Nobody killed.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		OnConditionsMet( AWARD_TEAM_ALIVE );
		m_seenCheckpointWithoutTeamGreatAward = true;
		m_seenCheckpointWithoutTeamGoodAward = true;
	}
	else if( m_teammateDamagedByEnemy )
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -CheckpointCompleteTeam- SUCCESS GOOD.  Nobody incapped.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		OnConditionsMet( AWARD_TEAM_SURVIVAL );
		m_seenCheckpointWithoutTeamGreatAward = true;
	}
	else 
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -CheckpointCompleteTeam- SUCCESS GREAT.  Nobody hit.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		OnConditionsMet( AWARD_TEAM_UNTOUCHABLE );
	}
}