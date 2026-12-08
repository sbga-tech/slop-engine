// LeftBehindAwardTemplate.cpp
// An award given for running so far past an active rescue spot that it gives up
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "leftbehindawardtemplate.h"
#include "terrorplayer.h"
#include "zombiebot/witch/witch.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CLeftBehindAwardTemplate::CLeftBehindAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CLeftBehindAwardTemplate::~CLeftBehindAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CLeftBehindAwardTemplate::OnCreate()
{
	ListenForGameEvent( "survivor_rescue_abandoned" );
}

//-----------------------------------------------------------------------------------------------------------
void CLeftBehindAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "survivor_rescue_abandoned") )
	{
		// This "award" is triggered for all survivors, if a rescue spot announces that the team has made a active rescue give up
		if( owner->IsAlive() && !owner->IsIncapacitated() )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -LeftBehind- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_LEFT_BEHIND );
		}
	}
}



