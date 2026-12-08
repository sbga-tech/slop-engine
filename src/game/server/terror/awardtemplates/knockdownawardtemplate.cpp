// KnockdownAwardTemplate.cpp
// An award given for incapacitating a friend
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "knockdownawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define TIME_WE_REMAIN_GUILTY (0.5f)
//-----------------------------------------------------------------------------------------------------------
CKnockdownAwardTemplate::CKnockdownAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	for( int playerIndex = 0; playerIndex < MAX_PLAYERS; playerIndex++ )
	{
		m_timeSinceHurting[playerIndex].Invalidate();
	}
}

//-----------------------------------------------------------------------------------------------------------
CKnockdownAwardTemplate::~CKnockdownAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CKnockdownAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "player_first_spawn" );
}

//-----------------------------------------------------------------------------------------------------------
void CKnockdownAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "player_incapacitated") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );

		if( victim && attacker && (victim != owner) && (victim->GetTeamNumber() == owner->GetTeamNumber()) )
		{
			int damageType = event->GetInt( "type" );

			bool victimMovingOnOwn = true;
			if( victim->GetOtherResponsibleForMovement() != NULL )
				victimMovingOnOwn = false;

			if( damageType == (DMG_BURN | DMG_BLAMELESS_FRIENDLY_FIRE) )
			{
				// DMG_BURN | DMG_BLAMELESS_FRIENDLY_FIRE is a special case - molotov burning too long to count as knockdown demerit.
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Knockdown- Failure for an old molotov doing the knockdown.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else if( !victimMovingOnOwn )
			{
				// Not our fault, they were forced in to our fire
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Knockdown- Failure for them not being under own control.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else if( attacker == owner ) 
			{
				// This award is triggered if we incapacitate someone on our own team
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Knockdown- SUCCESS for direct knockdown.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_KNOCKDOWN );
			}
			else if( m_timeSinceHurting[victim->entindex()].HasStarted() && m_timeSinceHurting[victim->entindex()].GetElapsedTime() < TIME_WE_REMAIN_GUILTY )
			{
				// It is also triggered if we hurt this person "recently".  We are still to blame for a while.
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Knockdown- SUCCESS for still to blame.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_KNOCKDOWN );
			}
		}
	}
	else if( FStrEq(eventName, "player_hurt") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && (victim != owner) && (attacker == owner) && (victim->GetTeamNumber() == attacker->GetTeamNumber()) )
		{
			// If we hurt a friend, then keep track of it so we can blame ourselves if he goes down soon
			m_timeSinceHurting[victim->entindex()].Start();
		}
	}
	else if( FStrEq(eventName, "map_transition") )
	{
		// Reset timers for next checkpoint since time restarts
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Knockdown- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		for( int playerIndex = 0; playerIndex < MAX_PLAYERS; playerIndex++ )
		{
			m_timeSinceHurting[playerIndex].Invalidate();
		}
	}
	else if( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner == player )
		{
			// Reset timers for next checkpoint since time restarts
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Knockdown- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			for( int playerIndex = 0; playerIndex < MAX_PLAYERS; playerIndex++ )
			{
				m_timeSinceHurting[playerIndex].Invalidate();
			}
		}
	}
}



