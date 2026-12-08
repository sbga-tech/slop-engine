// KickedAwardTemplate.cpp
// An award given for getting kicked from a server for a real bad reason.
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "kickedawardtemplate.h"

#include "abilities/baseability.h"
#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CKickedAwardTemplate::CKickedAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CKickedAwardTemplate::~CKickedAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CKickedAwardTemplate::OnCreate()
{
	//ListenForGameEvent( "player_shoved" );
}

//-----------------------------------------------------------------------------------------------------------
void CKickedAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "player_shoved") )
	{
	}
}



