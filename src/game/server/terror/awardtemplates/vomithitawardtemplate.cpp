// VomitHitAwardTemplate.cpp
// An award given for vomitting on a survivor
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "vomithitawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CVomitHitAwardTemplate::CVomitHitAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_hitCount = 0;
}

//-----------------------------------------------------------------------------------------------------------
CVomitHitAwardTemplate::~CVomitHitAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CVomitHitAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_now_it" );
	ListenForGameEvent( "player_death" );
	ListenForGameEvent( "fatal_vomit" );
}

//-----------------------------------------------------------------------------------------------------------
void CVomitHitAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_ZOMBIE) )
		return;

	if( FStrEq(eventName, "player_now_it") )
	{
		CBaseEntity *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );

		if( event->GetBool( "by_boomer" ) && victim && attacker && (attacker == owner) )
		{
			if( m_awardSupressedTimer.GetElapsedTime() < 0 )// New map wraparound
				m_awardSupressedTimer.Invalidate();

			if( !m_awardSupressedTimer.IsElapsed() )
				return;

			// This award is earned for a successful puke.  It is a tiered award that gives better versions for each success in a life.
			m_hitCount++;
			m_awardSupressedTimer.Start( 5.0f );
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -VomitHit- Hit count now %d.\n", owner->GetPlayerName(), owner->GetUserID(), m_hitCount ) );

			if( m_hitCount == 1 )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -VomitHit- SUCCESS for 1 it hit.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_VOMIT_HIT );
			}
			else if( m_hitCount == 2 )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -VomitHit- SUCCESS for 2 it hits.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_VOMIT_HIT_LVL_2 );
			}
			else if( m_hitCount == 3 )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -VomitHit- SUCCESS for 3 it hits.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_VOMIT_HIT_LVL_3 );
			}
			else if( m_hitCount == 4 )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -VomitHit- SUCCESS for 4 it hits.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_VOMIT_HIT_LVL_4 );
			}
			else if( m_hitCount == 5 )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -VomitHit- SUCCESS for 5 it hits.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_VOMIT_HIT_LVL_5 );
			}
		}
	}
	else if( FStrEq(eventName, "player_death") )
	{
		CBaseEntity *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( victim && (victim == owner) )
		{
			if( owner->IsA(ZOMBIE_BOOMER) )
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -VomitHit- Resetting on death.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_hitCount = 0;
		}
	}
	else if( FStrEq(eventName, "fatal_vomit") )
	{
		// The gold version of this award is triggered if someone gets incapp'd or killed while IT because of us.
		// The death event comes after all trace of ITness has been reset, so we have to listen for a dedicated message.
		CBaseEntity *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( attacker && (attacker == owner) )
		{
			if( owner->IsA(ZOMBIE_BOOMER) )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -VomitHit- SUCCESS FULL for a fatal vomit.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_VOMIT_HIT_FULL );
			}
		}
	}
}

//-----------------------------------------------------------------------------------------------------------
void CVomitHitAwardTemplate::OnConditionsMet( AwardType type, CBaseEntity *subject )
{
	CTerrorPlayer *owner = GetOwner();
	if( owner == NULL )
		return;

	// If we earn an award from 2-5, we need to remove the award that came before
	CAwardTemplate::OnConditionsMet( type, subject );

	switch( type )
	{
		case AWARD_VOMIT_HIT_LVL_2:
			owner->OnAwardLost( AWARD_VOMIT_HIT );
			break;
		case AWARD_VOMIT_HIT_LVL_3:
			owner->OnAwardLost( AWARD_VOMIT_HIT_LVL_2 );
			break;
		case AWARD_VOMIT_HIT_LVL_4:
			owner->OnAwardLost( AWARD_VOMIT_HIT_LVL_3 );
			break;
		case AWARD_VOMIT_HIT_LVL_5:
			owner->OnAwardLost( AWARD_VOMIT_HIT_LVL_4 );
			break;
	}
}

