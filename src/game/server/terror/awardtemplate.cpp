// AwardTemplate.cpp
// The baseclass for the factories for making Awards for players
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "awardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CAwardTemplate::CAwardTemplate( int userid )
{
	m_userid = userid;
}

//-----------------------------------------------------------------------------------------------------------
CTerrorPlayer *CAwardTemplate::GetOwner( void ) const
{
	return ToTerrorPlayer( UTIL_PlayerByUserId( m_userid ) );
}

//-----------------------------------------------------------------------------------------------------------
void CAwardTemplate::OnConditionsMet( AwardType type, CBaseEntity *subject )
{
	if( GetOwner() )
	{
		// Can't get any awards if you haven't actually spawned this mission.  Across the board veto.
		if( GetOwner()->WasSpawnedThisMission() )
			GetOwner()->OnAwardEarned( type, subject );
		else
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Spawn- Vetoing award because haven't spawned this mission.\n", GetOwner()->GetPlayerName(), GetOwner()->GetUserID() ) );
	}
}

