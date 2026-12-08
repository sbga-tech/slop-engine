// ScenarioWinAwardTemplate.cpp
// An award given for winning the game that tracks which one and how hard
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "scenariowinawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CScenarioWinAwardTemplate::CScenarioWinAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CScenarioWinAwardTemplate::~CScenarioWinAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CScenarioWinAwardTemplate::OnCreate()
{
	ListenForGameEvent( "finale_win" );
}

//-----------------------------------------------------------------------------------------------------------
void CScenarioWinAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	// Unused
}



