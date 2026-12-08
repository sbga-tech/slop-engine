// HulkRockAwardTemplate.cpp
// An award given for hitting a survivor with a hulk-thrown rock
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "hulkrockawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CHulkRockAwardTemplate::CHulkRockAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CHulkRockAwardTemplate::~CHulkRockAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CHulkRockAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "player_death" );
}

//-----------------------------------------------------------------------------------------------------------
void CHulkRockAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_ZOMBIE) )
		return;

	if( FStrEq(eventName, "player_hurt") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && attacker == owner && ( victim->GetTeamNumber() != owner->GetTeamNumber() ) )
		{
			if( owner->IsA( ZOMBIE_TANK ) )
			{
				const char *weaponName = event->GetString("weapon");
				if( FStrEq(weaponName, "tank_rock") )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TankRock- SUCCESS for hit.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_HULK_ROCK );
				}
			}
		}
	}
	else if( FStrEq(eventName, "player_incapacitated")  ||  FStrEq(eventName, "player_death") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && attacker == owner && ( victim->GetTeamNumber() != owner->GetTeamNumber() ) )
		{
			if( owner->IsA( ZOMBIE_TANK ) )
			{
				const char *weaponName = event->GetString("weapon");
				if( FStrEq(weaponName, "tank_rock") )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TankRock- SUCCESS FULL for incap or death.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_HULK_ROCK_FULL );
				}
			}
		}
	}
}



