// FallCauserAwardTemplate.cpp
// An award given for tonguing or pushing a survivor and causing him to fall
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "fallcauserawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CFallCauserAwardTemplate::CFallCauserAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CFallCauserAwardTemplate::~CFallCauserAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CFallCauserAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_ledge_grab" );
	ListenForGameEvent( "player_falldamage" );
}

//-----------------------------------------------------------------------------------------------------------
void CFallCauserAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_ZOMBIE) )
		return;

	if( FStrEq(eventName, "player_ledge_grab") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "causer" ) );

		// We get the Green version for causing an enemy to grab a ledge.
		if( victim  &&  (attacker == owner)  &&  (victim->GetTeamNumber() != attacker->GetTeamNumber()) )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -FallCauser- SUCCESS for ledge hang.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_FALL_CAUSER );
		}
	}
	else if( FStrEq(eventName, "player_falldamage") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "causer" ) );
		int damageAmount = event->GetInt( "damage" );

		// We also get this award if we cause someone to take falling damage, and if it kills or incaps, we get the Yellow version.
		if( victim  &&  (attacker == owner)  &&  (victim->GetTeamNumber() != attacker->GetTeamNumber()) )
		{
			// Check the damage against the current health, since the event comes before applying damage.
			if( damageAmount > ( victim->GetHealth() + victim->GetHealthBuffer() ) )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -FallCauser- SUCCESS FULL for fatal or incapping damage of %d.\n", owner->GetPlayerName(), owner->GetUserID(), damageAmount ) );
				OnConditionsMet( AWARD_FALL_CAUSER_FULL );
			}
			else
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -FallCauser- SUCCESS for damage of %d.\n", owner->GetPlayerName(), owner->GetUserID(), damageAmount ) );
				OnConditionsMet( AWARD_FALL_CAUSER );
			}
		}
	}
}



