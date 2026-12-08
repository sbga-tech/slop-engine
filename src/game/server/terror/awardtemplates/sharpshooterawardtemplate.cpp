// SharpshooterAwardTemplate.cpp
// An award given for having a very high accuracy for a checkpoint
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "sharpshooterawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define MIN_SHOTS 50
#define BASE_ACCURACY 0.75f
#define EXPERT_ACCURACY 0.90f

//-----------------------------------------------------------------------------------------------------------
CSharpshooterAwardTemplate::CSharpshooterAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_shots = 0;
	m_hits = 0;
	m_timeOfLastHit = -1.0f;

	m_everDied = false;
	m_seenCheckpointWithoutAward = false;
	m_seenCheckpointWithoutExpertAward = false;
}

//-----------------------------------------------------------------------------------------------------------
CSharpshooterAwardTemplate::~CSharpshooterAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CSharpshooterAwardTemplate::OnCreate()
{
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "weapon_fire" );
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "infected_hurt" );
	ListenForGameEvent( "player_first_spawn" );
	ListenForGameEvent( "finale_win" );
	ListenForGameEvent( "player_death" );
}

//-----------------------------------------------------------------------------------------------------------
void CSharpshooterAwardTemplate::FireGameEvent( IGameEvent *event )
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
		CheckAndAwardSharpshooter();
	}
	else if( FStrEq(eventName, "finale_win") )
	{
		CheckAndAwardSharpshooter();

		if( m_everDied )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -MissionSharpshooter- Failed: Died.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( !m_playedWholeMission )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -MissionSharpshooter- Failed: Didn't play whole mission.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( m_seenCheckpointWithoutAward )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -MissionSharpshooter- Failed: Missed a Sharpshooter award.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( m_seenCheckpointWithoutExpertAward )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -MissionSharpshooter- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_MISSION_SHARPSHOOTER );
		}
		else
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -MissionSharpshooter- SUCCESS FULL.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_MISSION_EXPERT_SHARPSHOOTER );
		}
	}
	else if( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner == player )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Sharpshooter- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_shots = 0;
			m_hits = 0;
			m_timeOfLastHit = -1.0f;

			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -MissionSharpshooter- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_seenCheckpointWithoutAward = false;
			m_seenCheckpointWithoutExpertAward = false;
			m_everDied = false;

			if( owner->GetSpawnArea() && owner->GetSpawnArea()->HasSpawnAttributes(TerrorNavArea::SPAWN_PLAYER_START) )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Sharpshooter- First spawn in player start.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_playedWholeMission = true;
			}
			else
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Sharpshooter- First spawn not in player start.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_playedWholeMission = false;
			}
		}
	}
	else if( FStrEq(eventName, "weapon_fire") )
	{
		if( event->GetInt( "userid" ) == GetOwnerUserID() )
		{
			const char *weaponName = event->GetString("weapon");
			if( !FStrEq( weaponName, "molotov" )  &&  !FStrEq( weaponName, "pipe_bomb" ) )
			{
				// We track trigger pulls that hurt somebody now, so a shotgun no longer counts as many shots fired
				++m_shots;
				AWARD_LOG( 3, UTIL_VarArgs("%s(%d) -Sharpshooter- Shots:%d.\n", owner->GetPlayerName(), owner->GetUserID(), m_shots ) );
			}
		}
	}
	else if( FStrEq(eventName, "player_hurt") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );

		int damageType = event->GetInt( "type" );
		bool validDamage = true;
		if( !(damageType & DMG_BULLET) )// Only tracking bullets.  Not falls or flames or grenades
			validDamage = false;

		if( validDamage && (attacker == owner) && attacker && victim && (attacker->GetTeamNumber() != victim->GetTeamNumber()) )
		{
			if( m_timeOfLastHit != gpGlobals->curtime )
			{
				// Needs to be a unique hit event
				++m_hits;
				m_timeOfLastHit = gpGlobals->curtime;
				AWARD_LOG( 3, UTIL_VarArgs("%s(%d) -Sharpshooter- Hits:%d.\n", owner->GetPlayerName(), owner->GetUserID(), m_hits ) );
			}
			else
			{
				AWARD_LOG( 3, UTIL_VarArgs("%s(%d) -Sharpshooter- Ignoring extra hit from same trigger pull.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
		}
	}
	else if( FStrEq(eventName, "infected_hurt") )
	{
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );

		int damageType = event->GetInt( "type" );
		bool validDamage = true;
		if( !(damageType & DMG_BULLET) )// Only tracking bullets.  Not falls or flames or grenades
			validDamage = false;

		if( validDamage && (attacker == owner) )
		{
			if( m_timeOfLastHit != gpGlobals->curtime )
			{
				++m_hits;
				m_timeOfLastHit = gpGlobals->curtime;
				AWARD_LOG( 3, UTIL_VarArgs("%s(%d) -Sharpshooter- Hits:%d.\n", owner->GetPlayerName(), owner->GetUserID(), m_hits ) );
			}
			else
			{
				AWARD_LOG( 3, UTIL_VarArgs("%s(%d) -Sharpshooter- Ignoring extra hit from same trigger pull.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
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
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Assassin- I died.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_everDied = true;
		}
	}
}

//-----------------------------------------------------------------------------------------------------------
void CSharpshooterAwardTemplate::CheckAndAwardSharpshooter()
{
	CTerrorPlayer *owner = GetOwner();
	NOTE_UNUSED(owner);

	float accuracy = ((float)m_hits / (float)m_shots);
	if( m_shots < MIN_SHOTS )
	{
		AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Sharpshooter- Failed:%d is too few shots.\n", owner->GetPlayerName(), owner->GetUserID(), m_shots ) );
		m_seenCheckpointWithoutAward = true;
		m_seenCheckpointWithoutExpertAward = true;
	}
	else if ( accuracy < BASE_ACCURACY )
	{
		AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Sharpshooter- Failed:%.2f < %.2f.\n", owner->GetPlayerName(), owner->GetUserID(), accuracy, BASE_ACCURACY ) );
		m_seenCheckpointWithoutAward = true;
		m_seenCheckpointWithoutExpertAward = true;
	}
	else if ( accuracy < EXPERT_ACCURACY )
	{
		AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Sharpshooter- SUCCESS. (%d hits in %d shots)\n", owner->GetPlayerName(), owner->GetUserID(), m_hits, m_shots ) );
		OnConditionsMet( AWARD_SHARPSHOOTER );
		m_seenCheckpointWithoutExpertAward = true;
	}
	else
	{
		AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Sharpshooter- SUCCESS FULL. (%d hits in %d shots)\n", owner->GetPlayerName(), owner->GetUserID(), m_hits, m_shots ) );
		OnConditionsMet( AWARD_EXPERT_SHARPSHOOTER );
	}

	AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Sharpshooter- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
	m_shots = 0;
	m_hits = 0;
	m_timeOfLastHit = -1.0f;
}

