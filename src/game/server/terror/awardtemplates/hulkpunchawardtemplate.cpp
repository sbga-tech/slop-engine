// HulkPunchAwardTemplate.cpp
// An award given for hitting a survivor as a hulk
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "hulkpunchawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CHulkPunchAwardTemplate::CHulkPunchAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	for( int playerIndex = 0; playerIndex < MAX_PLAYERS; playerIndex++ )
	{
		m_isPlayerIncapacitated[playerIndex] = false;
	}
}

//-----------------------------------------------------------------------------------------------------------
CHulkPunchAwardTemplate::~CHulkPunchAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CHulkPunchAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "revive_success" );
	ListenForGameEvent( "player_spawn" );
	ListenForGameEvent( "player_death" );
}

//-----------------------------------------------------------------------------------------------------------
void CHulkPunchAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_ZOMBIE)  ||  !owner->IsA( ZOMBIE_TANK ) )
		return;

	if( FStrEq(eventName, "player_hurt") )
	{
		// If we hurt an enemy, we get Punch or Smash based on if they were incap'd 
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && attacker == owner && ( victim->GetTeamNumber() != owner->GetTeamNumber() ) )
		{
			const char *weaponName = event->GetString("weapon");
			if( FStrEq(weaponName, "tank_claw") || FStrEq(weaponName, "knife") )
			{
				if( m_isPlayerIncapacitated[victim->entindex()] )// The punch that kills an incap will clear incap before the hurt event.  That's why we track.
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TankSmash- SUCCESS for hit.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_HULK_SMASH );
				}
				else
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TankPunch- SUCCESS for hit.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_HULK_PUNCH );
				}
			}
		}
	}
	else if( FStrEq(eventName, "player_incapacitated") )
	{
		// Incapping directly gets us a Punch, and we record that they are incap
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && attacker == owner && ( victim->GetTeamNumber() != owner->GetTeamNumber() ) )
		{
			const char *weaponName = event->GetString("weapon");
			if( FStrEq(weaponName, "tank_claw") || FStrEq(weaponName, "knife") )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TankPunch- SUCCESS FULL for incap.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_HULK_PUNCH_FULL );
			}
		}

		if( victim )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -TankSmash- %s(%d) is now incap.\n", owner->GetPlayerName(), owner->GetUserID(), victim->GetPlayerName(), victim->GetUserID() ) );
			m_isPlayerIncapacitated[victim->entindex()] = true;
		}
	}
	else if( FStrEq(eventName, "player_death") )
	{
		// Direct death will give us Punch or Smash based on if they were incapped.  And then they aren't incap afterwards.
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && attacker == owner && ( victim->GetTeamNumber() != owner->GetTeamNumber() ) )
		{
			const char *weaponName = event->GetString("weapon");
			if( FStrEq(weaponName, "tank_claw") || FStrEq(weaponName, "knife") )
			{
				if( m_isPlayerIncapacitated[victim->entindex()] )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TankSmash- SUCCESS FULL for death.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_HULK_SMASH_FULL );
				}
				else
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TankPunch- SUCCESS FULL for death.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_HULK_PUNCH_FULL );
				}
			}
		}

		if( victim )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -TankSmash- %s(%d) is no longer incap.\n", owner->GetPlayerName(), owner->GetUserID(), victim->GetPlayerName(), victim->GetUserID() ) );
			m_isPlayerIncapacitated[victim->entindex()] = false;
		}
	}
	else if( FStrEq(eventName, "revive_success") )
	{
		// Someone who gets revived is no longer incapped.
		CTerrorPlayer *patient = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "subject" ) );
		if( patient )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -TankSmash- %s(%d) is no longer incap.\n", owner->GetPlayerName(), owner->GetUserID(), patient->GetPlayerName(), patient->GetUserID() ) );
			m_isPlayerIncapacitated[patient->entindex()] = false;
		}
	}
	else if( FStrEq(eventName, "player_spawn") )
	{
		// When we spawn as a hulk, we init the incap tracker with everyone's current state, so we don't have to worry about previous missed events.
		CTerrorPlayer *spawner = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( spawner  &&  spawner == owner )
		{
			for( int playerIndex = 0; playerIndex < MAX_PLAYERS; playerIndex++ )
			{
				m_isPlayerIncapacitated[playerIndex] = false;

				CTerrorPlayer *thisPlayer = ToTerrorPlayer( UTIL_PlayerByIndex(playerIndex) );
				if( thisPlayer == NULL  ||  thisPlayer->GetTeamNumber() != TEAM_SURVIVOR )
					continue;

				if( thisPlayer->IsIncapacitated() )
				{
					AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -TankSmash- %s(%d) is starting incap.\n", owner->GetPlayerName(), owner->GetUserID(), thisPlayer->GetPlayerName(), thisPlayer->GetUserID() ) );
					m_isPlayerIncapacitated[playerIndex] = true;
				}
				else
				{
					AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -TankSmash- %s(%d) is starting not incap.\n", owner->GetPlayerName(), owner->GetUserID(), thisPlayer->GetPlayerName(), thisPlayer->GetUserID() ) );
					m_isPlayerIncapacitated[playerIndex] = false;
				}
			}
		}
	}
}



