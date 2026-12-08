// TeamNarrowEscapeAwardTemplate.cpp
// An award given for the whole team making a checkpoint alive and with no real health between them.
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "teamnarrowescapeawardtemplate.h"

#include "team.h"
#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CTeamNarrowEscapeAwardTemplate::CTeamNarrowEscapeAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CTeamNarrowEscapeAwardTemplate::~CTeamNarrowEscapeAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CTeamNarrowEscapeAwardTemplate::OnCreate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CTeamNarrowEscapeAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

}



