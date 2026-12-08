// HelpingHandAwardTemplate.cpp
// An award given for helping someone off a ledge
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "helpinghandawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CHelpingHandAwardTemplate::CHelpingHandAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CHelpingHandAwardTemplate::~CHelpingHandAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CHelpingHandAwardTemplate::OnCreate()
{
	ListenForGameEvent( "revive_success" );
}

//-----------------------------------------------------------------------------------------------------------
void CHelpingHandAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "revive_success") )
	{
		// This award is triggered if we save someone hanging from ledge
		CTerrorPlayer *healer = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *patient = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "subject" ) );
		if( healer && (healer == owner) && patient->IsHangingFromLedge() )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -HelpingHand- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_HELPING_HAND, patient );
		}
	}
}



