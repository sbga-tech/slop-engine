// TongueChokeAwardTemplate.cpp
// An award given for choking a survivor with your tongue
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "tonguechokeawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CTongueChokeAwardTemplate::CTongueChokeAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_hasDoneChokeDamage = false;
	m_chokeCount = 0;
}

//-----------------------------------------------------------------------------------------------------------
CTongueChokeAwardTemplate::~CTongueChokeAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CTongueChokeAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "player_death" );
	ListenForGameEvent( "tongue_grab" );
}

//-----------------------------------------------------------------------------------------------------------
void CTongueChokeAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_ZOMBIE)  || !owner->IsA( ZOMBIE_SMOKER ) )
		return;

	// If we hurt someone who is our tongue victim with the right damage type, we get a green.  Once that happens, 
	// if they go incap or die as our tongue victim, we get a gold.  Grabbing someone with our tongue resets all this.
	if( FStrEq(eventName, "player_hurt") )
	{
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( (attacker == owner)  &&  victim  &&  (victim->GetTongueOwner() == owner)  &&  (event->GetInt( "type" ) == DMG_CHOKE) && !m_hasDoneChokeDamage )
		{
			m_hasDoneChokeDamage = true;
			m_chokeCount++;

			if( m_chokeCount == 1 )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TongueChoke- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_TONGUE_CHOKE );
			}
			else if( m_chokeCount == 2 )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TongueChoke- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_TONGUE_CHOKE_LVL_2 );
			}
			else if( m_chokeCount == 3 )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TongueChoke- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_TONGUE_CHOKE_LVL_3 );
			}
			else if( m_chokeCount == 4 )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TongueChoke- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_TONGUE_CHOKE_LVL_4 );
			}
			else if( m_chokeCount == 5 )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TongueChoke- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_TONGUE_CHOKE_LVL_5 );
			}
		}
	}
	else if( FStrEq(eventName, "player_incapacitated") )
	{
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( (attacker == owner)  &&  victim  &&  (victim->GetTongueOwner() == owner) )
		{
			m_hasDoneChokeDamage = false;
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TongueChoke- SUCCESS FULL for incap.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_TONGUE_CHOKE_FULL );
		}
	}
	else if( FStrEq(eventName, "player_death") )
	{
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( (attacker == owner)  &&  (victim != owner)  &&  victim  &&  (event->GetInt( "type" ) == DMG_CHOKE)  &&  m_hasDoneChokeDamage )
		{
			m_hasDoneChokeDamage = false;
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TongueChoke- SUCCESS FULL for kill.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_TONGUE_CHOKE_FULL );
		}
		else if( victim == owner )
		{
			m_hasDoneChokeDamage = false;
			m_chokeCount = 0;
		}
	}
	else if( FStrEq(eventName, "tongue_grab") )
	{
		CTerrorPlayer *grabber = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( grabber == owner )
		{
			m_hasDoneChokeDamage = false;
		}
	}
}

//-----------------------------------------------------------------------------------------------------------
void CTongueChokeAwardTemplate::OnConditionsMet( AwardType type, CBaseEntity *subject )
{
	CTerrorPlayer *owner = GetOwner();
	if( owner == NULL )
		return;

	// If we earn an award from 2-5, we need to remove the award that came before
	CAwardTemplate::OnConditionsMet( type, subject );

	switch( type )
	{
	case AWARD_TONGUE_CHOKE_LVL_2:
		owner->OnAwardLost( AWARD_TONGUE_CHOKE );
		break;
	case AWARD_TONGUE_CHOKE_LVL_3:
		owner->OnAwardLost( AWARD_TONGUE_CHOKE_LVL_2 );
		break;
	case AWARD_TONGUE_CHOKE_LVL_4:
		owner->OnAwardLost( AWARD_TONGUE_CHOKE_LVL_3 );
		break;
	case AWARD_TONGUE_CHOKE_LVL_5:
		owner->OnAwardLost( AWARD_TONGUE_CHOKE_LVL_4 );
		break;
	}
}



