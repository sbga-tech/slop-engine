// WhiplashAwardTemplate.cpp
// An award given for breaking a tongue attached to yourself with gun or melee
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "whiplashawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CWhiplashAwardTemplate::CWhiplashAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CWhiplashAwardTemplate::~CWhiplashAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CWhiplashAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_shoved" );
	ListenForGameEvent( "tongue_pull_stopped" );
}

//-----------------------------------------------------------------------------------------------------------
void CWhiplashAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "player_shoved") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && attacker == owner && victim->IsA( ZOMBIE_SMOKER ) )
		{
			// This award is earned by shoving a smoker with its tongue on us right now
			if( victim->GetTongueVictim() == owner )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Whiplash- SUCCESS for melee.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_WHIPLASH );
			}
			else
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Whiplash- Failure, Smoker we shoved didn't have us.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
		}
	}
	else if( FStrEq(eventName, "tongue_pull_stopped") )
	{
		CTerrorPlayer *savior = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "victim" ) );
		if( savior && savior == owner && victim == owner )
		{
			// And it also awarded if we are told that we shot a smoker tongue off ourselves.  (The death event happens after he lets go, so we can't tell from that.)
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Whiplash- SUCCESS for kill.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_WHIPLASH );
		}
	}
}



