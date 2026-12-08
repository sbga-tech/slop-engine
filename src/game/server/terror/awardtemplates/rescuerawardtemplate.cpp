// RescuerAwardTemplate.cpp
// An award given for rescuing someone from a closet
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "rescuerawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CRescuerAwardTemplate::CRescuerAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CRescuerAwardTemplate::~CRescuerAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CRescuerAwardTemplate::OnCreate()
{
	ListenForGameEvent( "survivor_rescued" );
}

//-----------------------------------------------------------------------------------------------------------
void CRescuerAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "survivor_rescued") )
	{
		CTerrorPlayer *rescuer = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "rescuer" ) );
		if( rescuer && rescuer == owner )
		{
			// This award is earned by rescuing someone from a Closet of Doom
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Rescuer- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );

			CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "victim" ) );
			OnConditionsMet( AWARD_RESCUER, victim );
		}
	}
}



