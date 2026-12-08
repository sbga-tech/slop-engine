// HulkShutOutAwardTemplate.h
// An award given for the whole team when killing a hulk without getting hit by it
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "hulkshutoutawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CHulkShutOutAwardTemplate::CHulkShutOutAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_hasHulkHurtAnyone = false;
	m_hulkAbortTime = -1.0f;
}

//-----------------------------------------------------------------------------------------------------------
CHulkShutOutAwardTemplate::~CHulkShutOutAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CHulkShutOutAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_spawn" );
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "player_death" );
}

//-----------------------------------------------------------------------------------------------------------
void CHulkShutOutAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	// All survivors get this award if a hulk dies, there are no past hit messages 
	// with hulk as attacker.  And frustration doesn't count.  
	if( FStrEq(eventName, "player_hurt") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );

		if( victim && attacker && victim->GetTeamNumber() == owner->GetTeamNumber() && attacker->IsA( ZOMBIE_TANK ) )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -TankShutOut- Tank hit someone.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_hasHulkHurtAnyone = true;
		}
	}
	else if( FStrEq(eventName, "player_death") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( victim && victim->IsA( ZOMBIE_TANK ) && !TheDirector->IsFinale() )
		{
			if( event->GetBool("abort") )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -TankShutOut- Tank abort at %.1f.\n", owner->GetPlayerName(), owner->GetUserID(), gpGlobals->curtime ) );
				m_hulkAbortTime = gpGlobals->curtime;
			}
			else if( !m_hasHulkHurtAnyone )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TankShutOut- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );

				CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
				OnConditionsMet( AWARD_HULK_SHUT_OUT, attacker );
			}
			else
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TankShutOut- Failure. Tank hit someone.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_hasHulkHurtAnyone = false;
			}
		}
	}
	else if( FStrEq(eventName, "player_spawn") )
	{
		CTerrorPlayer *spawner = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( spawner && spawner->IsA( ZOMBIE_TANK ) )
		{
			if( gpGlobals->curtime == m_hulkAbortTime )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -TankShutOut- Tank spawning as abort replacement.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -TankShutOut- New Tank spawning.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_hasHulkHurtAnyone = false;
			}
		}
	}
}



