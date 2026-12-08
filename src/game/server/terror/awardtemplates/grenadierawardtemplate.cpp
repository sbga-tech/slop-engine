// GrenadierAwardTemplate.cpp
// An award given for killing a bunch of enemies in one big blast
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "grenadierawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define TRIGGER_KILL_COUNT 10

//-----------------------------------------------------------------------------------------------------------
CGrenadierAwardTemplate::CGrenadierAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_grenadeKillCount = 0;
}

//-----------------------------------------------------------------------------------------------------------
CGrenadierAwardTemplate::~CGrenadierAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CGrenadierAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "player_death" );
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "weapon_fire" );
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "player_first_spawn" );
}

//-----------------------------------------------------------------------------------------------------------
void CGrenadierAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if ( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if ( FStrEq(eventName, "player_death") )
	{
		CBaseEntity *victim = NULL;
		CTerrorPlayer *victimAsPlayer = NULL;
		if ( event->GetInt( "userid" ) )
		{
			victimAsPlayer = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
			victim = victimAsPlayer;
		}
		else if ( event->GetInt( "entityid" ) )
			victim = UTIL_EntityByIndex( event->GetInt( "entityid" ) );
		else
			return;

		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if ( victim && attacker && (attacker == owner) && (owner->GetTeamNumber() != victim->GetTeamNumber()) )
		{
			const char *weaponName = event->GetString("weapon");
			if ( FStrEq(weaponName, "pipe_bomb") || FStrEq(weaponName, "molotov") || FStrEq(weaponName, "inferno") )
			{
				// This award is triggered if we kill a pile of commons with a grenade-type weapon

				// We count all kills, and reset on a new grenade throw so we can handle the molotoving over time
				m_grenadeKillCount++;
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Grenadier- Kill count %d.\n", owner->GetPlayerName(), owner->GetUserID(), m_grenadeKillCount ) );

				if ( m_grenadeKillCount >= TRIGGER_KILL_COUNT )
				{
					OnConditionsMet( AWARD_GRENADIER );
					m_grenadeKillCount = 0;
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Grenadier- SUCCESS for kill count.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					return;
				}

				// This award is also triggered if we kill a witch
				if ( victim->ClassMatches( "witch" ) )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Grenadier- SUCCESS for killing witch.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_GRENADIER );
					m_grenadeKillCount = 0;
					return;
				}
			}
		}
	}
	else if ( FStrEq(eventName, "player_incapacitated") )
	{
		CBaseEntity *victim = NULL;
		CTerrorPlayer *victimAsPlayer = NULL;
		if ( event->GetInt( "userid" ) )
		{
			victimAsPlayer = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
			victim = victimAsPlayer;
		}
		else if ( event->GetInt( "entityid" ) )
			victim = UTIL_EntityByIndex( event->GetInt( "entityid" ) );
		else
			return;

		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if ( victim && attacker && (attacker == owner) )
		{
			const char *weaponName = event->GetString("weapon");
			if ( FStrEq(weaponName, "pipe_bomb") || FStrEq(weaponName, "molotov") || FStrEq(weaponName, "inferno") )
			{
				// This award is also triggered if we incap a Hulk
				if ( victimAsPlayer && victimAsPlayer->IsA( ZOMBIE_TANK ) )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Grenadier- SUCCESS for Tank.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_GRENADIER );
					m_grenadeKillCount = 0;
					return;
				}
			}
		}
	}
	else if ( FStrEq(eventName, "player_hurt" ) )
	{
		CBaseEntity *victim = NULL;
		CTerrorPlayer *victimAsPlayer = NULL;
		if ( event->GetInt( "userid" ) )
		{
			victimAsPlayer = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
			victim = victimAsPlayer;
		}
		else if ( event->GetInt( "entityid" ) )
			victim = UTIL_EntityByIndex( event->GetInt( "entityid" ) );
		else
			return;

		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if ( victim && attacker && (attacker == owner) )
		{
			const char *weaponName = event->GetString("weapon");
			if ( FStrEq(weaponName, "pipe_bomb") )
			{
				// This award is also triggered if we hurt a Hulk
				if ( victimAsPlayer && victimAsPlayer->IsA( ZOMBIE_TANK ) )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Grenadier- SUCCESS for Tank.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_GRENADIER );
					m_grenadeKillCount = 0;
					return;
				}
			}
		}
	}
	else if ( FStrEq(eventName, "weapon_fire") )
	{
		CBaseEntity *player = NULL;
		if ( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if ( owner == player )
		{
			const char *weaponName = event->GetString("weapon");
			if ( FStrEq(weaponName, "pipe_bomb") || FStrEq(weaponName, "molotov") || FStrEq(weaponName, "inferno") )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Grenadier- New throw.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_grenadeKillCount = 0;
			}
		}
	}
	else if ( FStrEq(eventName, "map_transition") )
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Grenadier- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		m_grenadeKillCount = 0;
	}
	else if ( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if ( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if ( owner == player )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Grenadier- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_grenadeKillCount = 0;
		}
	}
}



