// PounceAwardTemplate.cpp
// An award given for hitting a survivor with a pounce
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "pounceawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CPounceAwardTemplate::CPounceAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CPounceAwardTemplate::~CPounceAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CPounceAwardTemplate::OnCreate()
{
	ListenForGameEvent( "lunge_pounce" );
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "player_death" );
}

//-----------------------------------------------------------------------------------------------------------
void CPounceAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_ZOMBIE) )
		return;

	if( FStrEq(eventName, "lunge_pounce") )
	{
		CBaseEntity *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CBaseEntity *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "victim" ) );
		if( attacker && victim && (attacker == owner) )
		{
			if( owner->IsA(ZOMBIE_HUNTER) )
			{
				float distance = event->GetFloat( "distance" );

				if( distance >= HUNTER_POUNCE_DAMAGE_RANGE_MIN )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Pounce- SUCCESS - Long distance.  %.0f >= %.0f\n", owner->GetPlayerName(), owner->GetUserID(), distance, HUNTER_POUNCE_DAMAGE_RANGE_MIN ) );
					OnConditionsMet( AWARD_POUNCE_LONG_DISTANCE );
				}
				else
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Pounce- SUCCESS.  %.0f < %.0f\n", owner->GetPlayerName(), owner->GetUserID(), distance, HUNTER_POUNCE_DAMAGE_RANGE_MIN ) );
					OnConditionsMet( AWARD_POUNCE );
				}
			}
		}
	}
	else if( FStrEq(eventName, "player_incapacitated")  ||  FStrEq(eventName, "player_death") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && attacker == owner )
		{
			if( owner->IsA( ZOMBIE_HUNTER ) )
			{
				if( victim->IsPounceVictim() )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Pounce- SUCCESS FULL for incap or death.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_POUNCE_FULL );
				}
			}
		}
	}
}



