// BoomerBlunderAwardTemplate.cpp
// An award given for Shooting a boomer that hurts someone
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "boomerblunderawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define BOOMER_BLUNDER_DAMAGE 20.0f

//-----------------------------------------------------------------------------------------------------------
CBoomerBlunderAwardTemplate::CBoomerBlunderAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CBoomerBlunderAwardTemplate::~CBoomerBlunderAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CBoomerBlunderAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_death" );
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "player_hurt" );
}

//-----------------------------------------------------------------------------------------------------------
void CBoomerBlunderAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "player_death") || FStrEq(eventName, "player_incapacitated") )
	{
		CBaseEntity *victim = NULL;
		if( event->GetInt( "userid" ) )
			victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		else if( event->GetInt( "entityid" ) )
			victim = UTIL_EntityByIndex( event->GetInt( "entityid" ) );
		else
			return;

		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && (attacker == owner) && (victim->GetTeamNumber() == attacker->GetTeamNumber()))
		{
			const char *weaponName = event->GetString("weapon");
			if( FStrEq(weaponName, "boomer") )
			{
				// This award is triggered if we incap or kill a teammate with a boomer
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -BoomerBlunder- SUCCESS on Kill or Incap.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_BOOMER_BLUNDER );
			}
			else
			{
				AWARD_LOG( 3, UTIL_VarArgs("%s(%d) -BoomerBlunder- Failed on Kill or Incap: Boomer not the weapon.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
		}
	}
	else if( FStrEq(eventName, "player_hurt") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && (attacker == owner) && (victim->GetTeamNumber() == attacker->GetTeamNumber()) )
		{
			const char *weaponName = event->GetString("weapon");
			if( !FStrEq(weaponName, "boomer") )
			{
				AWARD_LOG( 3, UTIL_VarArgs("%s(%d) -BoomerBlunder- Failed on damage: Boomer not the weapon.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else if( !victim->IsAlive() )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -BoomerBlunder- Failed on damage: Victim is dead.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else if( victim->IsIncapacitated() )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -BoomerBlunder- Failed on damage: Victim is incapped.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else if( event->GetInt("dmg_health") < BOOMER_BLUNDER_DAMAGE )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -BoomerBlunder- Failed on damage: Victim didn't take enough damage.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else 
			{
				// This award is also triggered if we do a significant amout of damage to a teammate (even ourselves), without incapping or killing
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -BoomerBlunder- SUCCESS on damage.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_BOOMER_BLUNDER );
			}
		}
	}
}



