// WitchHarassmentAwardTemplate.cpp
// An award given for shooting a witch who wakes up and gets someone
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "witchharassmentawardtemplate.h"
#include "terrorplayer.h"
#include "zombiebot/witch/witch.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CWitchHarassmentAwardTemplate::CWitchHarassmentAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CWitchHarassmentAwardTemplate::~CWitchHarassmentAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CWitchHarassmentAwardTemplate::OnCreate()
{
	ListenForGameEvent( "witch_harasser_set" );
}

//-----------------------------------------------------------------------------------------------------------
void CWitchHarassmentAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "witch_harasser_set") )
	{
		// This "award" is triggered if we set off a witch.
		CTerrorPlayer *harasser = NULL;
		if( event->GetInt( "userid" ) )
			harasser = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		else
			return;

		if( !harasser || harasser->GetTeamNumber() != TEAM_SURVIVOR )
			return;// only care about survivor harassment

		if( TheDirector->IsFinale() )
			return;// Nobody's fault if we are in the finale, witches are forced to attack people.

		if( harasser == owner )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -WitchHarassment- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_WITCH_HARASSMENT );
		}
		else
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -WitchHarassment- Failure.  Incap or death not the result of our harassment.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}

	}
}



