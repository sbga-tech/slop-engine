// BoomerComboAwardTemplate.cpp
// An award given for shooting a boomer that takes other enemies with it
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "boomercomboawardtemplate.h"

#include "terrorplayer.h"
#include "zombiebot/witch/witch.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define TRIGGER_KILL_COUNT 5

//-----------------------------------------------------------------------------------------------------------
CBoomerComboAwardTemplate::CBoomerComboAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_boomerKillCount = 0;
	m_boomerKillTimestamp = 0;
	m_boomerSuccessTimestamp = 0;
}

//-----------------------------------------------------------------------------------------------------------
CBoomerComboAwardTemplate::~CBoomerComboAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CBoomerComboAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_death" );
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "player_first_spawn" );
}

//-----------------------------------------------------------------------------------------------------------
void CBoomerComboAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "player_death") )
	{
		CBaseEntity *victim = NULL;
		CTerrorPlayer *victimAsPlayer = NULL;
		if( event->GetInt( "userid" ) )
		{
			victimAsPlayer = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
			victim = victimAsPlayer;
		}
		else if( event->GetInt( "entityid" ) )
			victim = UTIL_EntityByIndex( event->GetInt( "entityid" ) );
		else
			return;

		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && (attacker == owner) && (owner->GetTeamNumber() != victim->GetTeamNumber()) )
		{
			const char *weaponName = event->GetString("weapon");
			if( FStrEq(weaponName, "boomer") )
			{
				if( m_boomerSuccessTimestamp == gpGlobals->curtime )
				{
					AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -BoomerCombo- Ignoring kill.  Already saw success for this Boomer.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					return;
				}

				// This award is triggered if we kill a witch, or pile of others with a boomer
				if( dynamic_cast<Witch *>(victim) )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -BoomerCombo- SUCCESS for Witch.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_BOOMER_COMBO );
					m_boomerKillCount = 0;
					m_boomerKillTimestamp = 0;
					m_boomerSuccessTimestamp = gpGlobals->curtime;
					return;
				}
				else if( gpGlobals->curtime == m_boomerKillTimestamp )
				{
					m_boomerKillCount++;
					AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -BoomerCombo- Kill count %d.\n", owner->GetPlayerName(), owner->GetUserID(), m_boomerKillCount ) );
				}
				else
				{
					m_boomerKillCount = 1;
					m_boomerKillTimestamp = gpGlobals->curtime;
					AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -BoomerCombo- Kill count reset to 1.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				}

				if( m_boomerKillCount >= TRIGGER_KILL_COUNT )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -BoomerCombo- SUCCESS for kill count.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_BOOMER_COMBO );
					m_boomerKillCount = 0;
					m_boomerKillTimestamp = gpGlobals->curtime;
					m_boomerSuccessTimestamp = m_boomerKillTimestamp;
				}
			}
		}
	}
	else if( FStrEq(eventName, "player_incapacitated") )
	{
		CBaseEntity *victim = NULL;
		CTerrorPlayer *victimAsPlayer = NULL;
		if( event->GetInt( "userid" ) )
		{
			victimAsPlayer = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
			victim = victimAsPlayer;
		}
		else if( event->GetInt( "entityid" ) )
			victim = UTIL_EntityByIndex( event->GetInt( "entityid" ) );
		else
			return;

		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && (attacker == owner) )
		{
			const char *weaponName = event->GetString("weapon");
			if( FStrEq(weaponName, "boomer") )
			{
				if( m_boomerSuccessTimestamp == gpGlobals->curtime )
				{
					AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -BoomerCombo- Ignoring kill.  Already saw success for this Boomer.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					return;
				}

				// This award is also triggered if we incap a Hulk
				if( victimAsPlayer && victimAsPlayer->IsA( ZOMBIE_TANK ) )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -BoomerCombo- SUCCESS for Tank.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_BOOMER_COMBO );
					m_boomerKillCount = 0;
					m_boomerKillTimestamp = 0;
					m_boomerSuccessTimestamp = gpGlobals->curtime;
					return;
				}
			}
		}
	}
	else if( FStrEq(eventName, "map_transition") )
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -BoomerCombo- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		m_boomerKillCount = 0;
		m_boomerKillTimestamp = 0;
		m_boomerSuccessTimestamp = 0;
	}
	else if( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner == player )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -BoomerCombo- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_boomerKillCount = 0;
			m_boomerKillTimestamp = 0;
			m_boomerSuccessTimestamp = 0;
		}
	}
}



