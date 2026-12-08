// NoSurvivorsAwardTemplate.cpp
// An award given to all PZs for the survivors losing the game
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "nosurvivorsawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CNoSurvivorsAwardTemplate::CNoSurvivorsAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CNoSurvivorsAwardTemplate::~CNoSurvivorsAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CNoSurvivorsAwardTemplate::OnCreate()
{
	ListenForGameEvent( "mission_lost" );
}

//-----------------------------------------------------------------------------------------------------------
void CNoSurvivorsAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_ZOMBIE) )
		return;

	if( FStrEq(eventName, "mission_lost") )
	{
		// The mission lost message is enough for a zombie player to get the award
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -NoSurvivors- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		OnConditionsMet( AWARD_NO_SURVIVORS );
	}
}



