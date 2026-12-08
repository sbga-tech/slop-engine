// HeroAwardTemplate.cpp
// An award given for being the only one standing, and then getting everyone to the checkpoint alive
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "heroawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
class HeroConsideration
{
public:
	HeroConsideration()
	{
		m_survivorsFine = 0;
		m_survivorsIncapped = 0;
		m_survivorsDead = 0;
	}

	bool operator() (CTerrorPlayer *player)
	{
		if( player->IsIncapacitated() )
			m_survivorsIncapped += 1;
		else if( !player->IsAlive() )
			m_survivorsDead += 1;
		else
			m_survivorsFine += 1;

		return true;
	}

	int m_survivorsFine;
	int m_survivorsIncapped;
	int m_survivorsDead;
};

//-----------------------------------------------------------------------------------------------------------
CHeroAwardTemplate::CHeroAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_isAwardPossible = false;
}

//-----------------------------------------------------------------------------------------------------------
CHeroAwardTemplate::~CHeroAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CHeroAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "player_death" );
	ListenForGameEvent( "map_transition" );
}

//-----------------------------------------------------------------------------------------------------------
void CHeroAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	// This award is awarded at the checkpoint if...
	// When somebody incaps, I realize I am the only survivor still up and nobody is dead.  And from that point on, 
	// I don't get incapped myself.
	// Nobody dies.
	// We (me and at least one other) make the transition, and nobody transitions incapped.

	if( FStrEq(eventName, "player_incapacitated") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );

		if( victim && attacker && (victim != owner) && (attacker != owner)&& (victim->GetTeamNumber() == owner->GetTeamNumber()) )
		{
			// An incap on our team that isn't us and that we didn't cause.  Are we the last one standing?
			HeroConsideration counter;
			ForEachSurvivor( counter );

			if( !owner->IsIncapacitated() && owner->IsAlive() && counter.m_survivorsFine == 1 && counter.m_survivorsDead == 0 && counter.m_survivorsIncapped >= 1 )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Hero- Now eligible as the only one still up.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_isAwardPossible = true;
			}
		}
		else if( victim == owner )
		{
			// If we go incap ourselves, we can't get the award without starting over.
			if( m_isAwardPossible )
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Hero- No longer eligible since we incapped.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_isAwardPossible = false;
		}
	}
	else if( FStrEq(eventName, "player_death") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( victim && victim->GetTeamNumber() == owner->GetTeamNumber() )
		{
			// If any teammate dies, that's bad too
			if( m_isAwardPossible )
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Hero- No longer eligible since someone died.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_isAwardPossible = false;
		}
	}
	else if( FStrEq(eventName, "map_transition") )
	{
		if( m_isAwardPossible )
		{
			HeroConsideration counter;
			ForEachSurvivor( counter );

			if( !owner->IsIncapacitated() && owner->IsAlive() && counter.m_survivorsFine > 1 && counter.m_survivorsDead == 0 && counter.m_survivorsIncapped == 0 )
			{
				// Well done.  It was a hopeless situation, and everyone made it because of you.
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Hero- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_HERO );
			}
		}

		m_isAwardPossible = false;
	}
}



