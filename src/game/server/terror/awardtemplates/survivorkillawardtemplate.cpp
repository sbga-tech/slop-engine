// SurvivorKillAwardTemplate.cpp
// An award given for actually killing a survivor
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "survivorkillawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CSurvivorKillAwardTemplate::CSurvivorKillAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CSurvivorKillAwardTemplate::~CSurvivorKillAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CSurvivorKillAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_death" );
}

//-----------------------------------------------------------------------------------------------------------
void CSurvivorKillAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_ZOMBIE) )
		return;

	if( FStrEq(eventName, "player_death") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && attacker == owner && victim->GetTeamNumber() == TEAM_SURVIVOR )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -SurvivorKill- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_SURVIVOR_KILL );
		}
	}

}



