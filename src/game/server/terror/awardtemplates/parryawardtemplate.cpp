// ParryAwardTemplate.cpp
// An award given for meleeing a hunter out of a lunge or pounce
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "parryawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CParryAwardTemplate::CParryAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_awardSupressedTimer.Invalidate();
}

//-----------------------------------------------------------------------------------------------------------
CParryAwardTemplate::~CParryAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CParryAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_shoved" );
	ListenForGameEvent( "lunge_shove" );
}

//-----------------------------------------------------------------------------------------------------------
void CParryAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "player_shoved") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker == owner && victim->IsA( ZOMBIE_HUNTER ) && victim->IsLunging() )
		{
			if( !m_awardSupressedTimer.IsElapsed() )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Parry- Failure.  We hit them after they successfully pushed us.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else
			{
				// This award is earned for getting a shove on a hunter in the middle of a lunge or pounce
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Parry- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_PARRY );
			}
		}
	}
	else if( FStrEq(eventName, "lunge_shove") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "victim" ) );
		if( victim == owner )
		{
			// However, if we get shoved, it supresses the award.  To Parry means to prevent any amount of shoving.  Not to get half shoved.
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Parry- We got shoved.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_awardSupressedTimer.Start( 1.0f );
		}
	}
	else if( FStrEq(eventName, "map_transition") )
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Parry- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		// Reset timers for next checkpoint since time restarts
		m_awardSupressedTimer.Invalidate();
	}
	else if( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner == player )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Parry- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			// Reset timers for next checkpoint since time restarts
			m_awardSupressedTimer.Invalidate();
		}
	}
}



