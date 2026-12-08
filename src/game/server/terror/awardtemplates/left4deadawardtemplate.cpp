// Left4DeadAwardTemplate.cpp
// An award given to all survivors for the survivors losing the game
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "left4deadawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CLeft4DeadAwardTemplate::CLeft4DeadAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CLeft4DeadAwardTemplate::~CLeft4DeadAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CLeft4DeadAwardTemplate::OnCreate()
{
	ListenForGameEvent( "mission_lost" );
}

//-----------------------------------------------------------------------------------------------------------
void CLeft4DeadAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "mission_lost") )
	{
		// The mission lost message is enough for a survivor player to get the award
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Left4Dead- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		OnConditionsMet( AWARD_LEFT_FOR_DEAD );
	}
}



