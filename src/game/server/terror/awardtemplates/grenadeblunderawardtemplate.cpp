// GrenadeBlunderAwardTemplate.cpp
// An award given for hurting friends with a grenade
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "grenadeblunderawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CGrenadeBlunderAwardTemplate::CGrenadeBlunderAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CGrenadeBlunderAwardTemplate::~CGrenadeBlunderAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CGrenadeBlunderAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_death" );
	ListenForGameEvent( "player_incapacitated" );
}

//-----------------------------------------------------------------------------------------------------------
void CGrenadeBlunderAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "player_death") || FStrEq(eventName, "player_incapacitated") )
	{
		int damageType = event->GetInt( "type" );
		if ( damageType == (DMG_BURN | DMG_BLAMELESS_FRIENDLY_FIRE) )
		{
			// DMG_BURN | DMG_BLAMELESS_FRIENDLY_FIRE is a special case - molotov burning too long to count as grenade demerit.
			return;
		}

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
			if( FStrEq(weaponName, "pipe_bomb") || FStrEq(weaponName, "inferno") )
			{
				// This award is triggered if we incap or kill a teammate with a grenade
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -GrenadeBlunder- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_GRENADE_BLUNDER );
			}
			else
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -GrenadeBlunder- Failed: Wrong weapon type.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
		}
	}
}



