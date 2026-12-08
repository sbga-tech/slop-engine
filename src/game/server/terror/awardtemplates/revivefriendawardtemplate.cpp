// ReviveFriendAwardTemplate.cpp
// An award given for reviving an incapacitated player
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "revivefriendawardtemplate.h"
#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CReviveFriendAwardTemplate::CReviveFriendAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CReviveFriendAwardTemplate::~CReviveFriendAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CReviveFriendAwardTemplate::OnCreate()
{
	ListenForGameEvent( "revive_success" );
}

//-----------------------------------------------------------------------------------------------------------
void CReviveFriendAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "revive_success") )
	{
		// This award is triggered if we revive someone else.
		CTerrorPlayer *healer = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *patient = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "subject" ) );
		if( healer && (healer == owner) && !patient->IsHangingFromLedge() && healer != patient )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -ReviveFriend- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_REVIVE_FRIEND, patient );
		}
	}
}



