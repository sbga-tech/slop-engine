// RedecoratorAwardTemplate.cpp
// An award given to a hulk PZ that breaks up some terrain
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "redecoratorawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CRedecoratorAwardTemplate::CRedecoratorAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CRedecoratorAwardTemplate::~CRedecoratorAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CRedecoratorAwardTemplate::OnCreate()
{
	ListenForGameEvent( "break_breakable" );
}

//-----------------------------------------------------------------------------------------------------------
void CRedecoratorAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if ( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_ZOMBIE)  ||  !owner->IsA( ZOMBIE_TANK ) )
		return;

	if ( FStrEq(eventName, "break_breakable") )
	{
		// This award is earned for breaking something that only a hulk can break.
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if ( attacker && attacker == owner )
		{
			if ( event->GetBool( "hulkonly" ) == true )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Redecorator- SUCCESS for hit.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_REDECORATOR );
			}
		}
	}
}



