// SaviorAwardTemplate.cpp
// An award given for freeing someone from choke or pounce.  It's like Super-Protector.
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "saviorawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CSaviorAwardTemplate::CSaviorAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CSaviorAwardTemplate::~CSaviorAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CSaviorAwardTemplate::OnCreate()
{
	ListenForGameEvent( "choke_stopped" );
	ListenForGameEvent( "pounce_stopped" );
}

//-----------------------------------------------------------------------------------------------------------
void CSaviorAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	// Hokay.  Shooting or meleeing a hunter with a pounce victim.  Shooting a smoker with a hanging victim.  Meleeing or using a choking victim.
	// Causes so different that I might just have to make an event and send it right from where it happens.  "choke_stopped" "pounce_stopped"

	// This award is earned for stopping a choke or a pounce.  Because there are so many ways to do so, where the save happens makes a 
	// dedicated event, and we just respond to it.
	if( FStrEq(eventName, "choke_stopped") )
	{
		CTerrorPlayer *savior = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( savior && savior == owner )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Savior- SUCCESS for stopping a choke.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "victim" ) );
			OnConditionsMet( AWARD_SAVIOR, victim );
		}
	}
	else if( FStrEq(eventName, "pounce_stopped") )
	{
		CTerrorPlayer *savior = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( savior && savior == owner )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Savior- SUCCESS for stopping a pounce.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "victim" ) );
			OnConditionsMet( AWARD_SAVIOR, victim );
		}
	}
}



