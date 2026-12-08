// WitchSlayerAwardTemplate.cpp
// An award given for pretty much single handedly killing a witch
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "witchslayerawardtemplate.h"

#include "terrorplayer.h"
#include "zombiebot/witch/witch.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CWitchSlayerAwardTemplate::CWitchSlayerAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_damageDoneToWitch = 0;
	m_timeFirstDamageDone = 0.0f;

	m_witchAlive = false;
	m_witchHunterValid = true;
	m_gotSlayer = false;

	m_everDied = false;
	m_playedWholeMission = false;
}

//-----------------------------------------------------------------------------------------------------------
CWitchSlayerAwardTemplate::~CWitchSlayerAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CWitchSlayerAwardTemplate::OnCreate()
{
	ListenForGameEvent( "infected_hurt" );
	ListenForGameEvent( "player_death" );
	ListenForGameEvent( "witch_spawn" );
	ListenForGameEvent( "player_first_spawn" );
	ListenForGameEvent( "finale_win" );
}

//-----------------------------------------------------------------------------------------------------------
void CWitchSlayerAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "infected_hurt") )
	{
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		CBaseEntity *infected = UTIL_EntityByIndex( event->GetInt( "entityid" ) );
		if( infected && attacker == owner && infected->MyCombatCharacterPointer() && infected->MyCombatCharacterPointer()->GetClass() == ZOMBIE_WITCH )
		{
			// We have hurt a witch.  Track the damage so when it dies, we can see if we deserve an award.
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -WitchSlayer- doing %d damage to witch.  Was %d.\n", owner->GetPlayerName(), owner->GetUserID(), event->GetInt( "amount" ), m_damageDoneToWitch ) );
			m_damageDoneToWitch += event->GetInt( "amount" );
			if( m_timeFirstDamageDone == 0 )
				m_timeFirstDamageDone = gpGlobals->curtime;
		}
	}
	else if( FStrEq(eventName, "player_death") )
	{
		CBaseEntity *victim = NULL;
		if( event->GetInt( "userid" ) )
			victim = UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		else if( event->GetInt( "entityid" ) )
			victim = UTIL_EntityByIndex( event->GetInt( "entityid" ) );
		else
			return;

		if( victim && victim->MyCombatCharacterPointer() && victim->MyCombatCharacterPointer()->GetClass() == ZOMBIE_WITCH )
		{
			int witchMaxHealth = victim->GetMaxHealth();
			const float REQUIRED_PERCENT = 0.80f;
			float percentInflicted = m_damageDoneToWitch / (float)witchMaxHealth;
			if( percentInflicted >= .99f && gpGlobals->curtime == m_timeFirstDamageDone )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -WitchSlayer- SUCCESS FULL for witch.  Did %d of %d health ourselves, in one shot.\n", owner->GetPlayerName(), owner->GetUserID(), m_damageDoneToWitch, witchMaxHealth ) );
				OnConditionsMet( AWARD_WITCH_EXECUTIONER );
				m_gotSlayer = true;
			}
			else if( percentInflicted >= REQUIRED_PERCENT )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -WitchSlayer- SUCCESS for witch.  Did %d of %d health ourselves.\n", owner->GetPlayerName(), owner->GetUserID(), m_damageDoneToWitch, witchMaxHealth ) );
				OnConditionsMet( AWARD_WITCH_SLAYER );
				m_gotSlayer = true;
			}
			else
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -WitchSlayer- Failure.  Only did %d of %d health ourselves.\n", owner->GetPlayerName(), owner->GetUserID(), m_damageDoneToWitch, witchMaxHealth ) );
			}

			m_damageDoneToWitch = 0;
			m_timeFirstDamageDone = 0.0f;
			m_witchAlive = false;
		}
		else if( victim && (victim == owner) )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -WitchHunter- I died.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_everDied = true;
		}
	}
	else if( FStrEq(eventName, "witch_spawn") )
	{
		if( m_witchAlive )
		{
			// Doesn't actually matter if they are technically alive, what's important is that we didn't see them die, so culled or deleted are okay with failing.
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -WitchHunter- Witch was never killed.  Hunter impossible.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_witchHunterValid = false;
		}

		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -WitchHunter- Witch %d spawning.\n", owner->GetPlayerName(), owner->GetUserID(), event->GetInt( "witchid" ) ) );
		m_damageDoneToWitch = 0;
		m_timeFirstDamageDone = 0.0f;
		m_witchAlive = true;
	}
	else if( FStrEq(eventName, "finale_win") )
	{
		if( m_everDied )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -WitchHunter- Failed: Died.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( !m_playedWholeMission )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -WitchHunter- Failed: Didn't play whole mission.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( !m_witchHunterValid )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -WitchHunter- Failed: A witch survived.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( m_witchAlive )
		{
			// Doesn't actually matter if they are technically alive, what's important is that we didn't see them die, so culled or deleted are okay with failing.
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -WitchHunter- Failed: The last witch survived.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( !m_gotSlayer )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -WitchHunter- Failed: We didn't slay or execute any witches.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -WitchHunter- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_WITCH_HUNTER );
		}

		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -WitchSlayer- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		m_damageDoneToWitch = 0;
		m_timeFirstDamageDone = 0.0f;
		m_witchAlive = false;

		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -WitchHunter- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		m_witchHunterValid = true;
		m_gotSlayer = false;

		m_everDied = false;
		m_playedWholeMission = false;
	}
	else if( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner == player )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -WitchSlayer- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_damageDoneToWitch = 0;
			m_timeFirstDamageDone = 0.0f;
			m_witchAlive = false;

			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -WitchHunter- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_witchHunterValid = true;
			m_gotSlayer = false;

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



