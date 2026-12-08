// DoomsdayAwardTemplate.cpp
// An award given to a hulk PZ alive when the PZs win
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "doomsdayawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CDoomsdayAwardTemplate::CDoomsdayAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CDoomsdayAwardTemplate::~CDoomsdayAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CDoomsdayAwardTemplate::OnCreate()
{
	ListenForGameEvent( "mission_lost" );
}

//-----------------------------------------------------------------------------------------------------------
void CDoomsdayAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_ZOMBIE) )
		return;

	if( FStrEq(eventName, "mission_lost") )
	{
		if( owner->IsA( ZOMBIE_TANK ) && owner->IsAlive() && !owner->IsIncapacitated() )
		{
			// This award is earned for being a living hulk when the survivors lose.
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Doomsday- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_DOOMSDAY );
		}
	}
}



