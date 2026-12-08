// ExplosionAwardTemplate.cpp
// An award given for hitting a survivor when exploding
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "explosionawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CExplosionAwardTemplate::CExplosionAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_diedAsBoomerTime = 0.0f;
}

//-----------------------------------------------------------------------------------------------------------
CExplosionAwardTemplate::~CExplosionAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CExplosionAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "player_death" );
}

//-----------------------------------------------------------------------------------------------------------
void CExplosionAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_ZOMBIE)  ||  !owner->IsA( ZOMBIE_BOOMER ) )
		return;

	// Explosion attacks are weird because the boomer is not the attacker.  I am the weapon, and the person that shot me is the attacker.
	// I am already dead when the explosion happens, and IsA(Boomer) is true for anyone who was a boomer and hasn't spawned yet.
	// So I keep track of when I last died as a boomer, and boomer-weapon damage that happens at the same time can only be me since
	// there can't be two boomers alive at the same time.
	
	if( FStrEq(eventName, "player_hurt") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && (m_diedAsBoomerTime == gpGlobals->curtime) && ( victim->GetTeamNumber() != owner->GetTeamNumber() ) )
		{
			const char *weaponName = event->GetString("weapon");
			if( FStrEq(weaponName, "boomer") )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Explosion- SUCCESS for hit.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_EXPLOSION );
			}
		}
	}
	else if( FStrEq(eventName, "player_incapacitated") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && (m_diedAsBoomerTime == gpGlobals->curtime) && ( victim->GetTeamNumber() != owner->GetTeamNumber() ) )
		{
			const char *weaponName = event->GetString("weapon");
			if( FStrEq(weaponName, "boomer") )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Explosion- SUCCESS for incap.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_EXPLOSION_FULL );
			}
		}
	}
	else if( FStrEq(eventName, "player_death") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && (m_diedAsBoomerTime == gpGlobals->curtime) && ( victim->GetTeamNumber() != owner->GetTeamNumber() ) )
		{
			const char *weaponName = event->GetString("weapon");
			if( FStrEq(weaponName, "boomer") )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Explosion- SUCCESS for kill.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_EXPLOSION_FULL );
			}
		}
		else if( victim == owner  &&  owner->IsA( ZOMBIE_BOOMER ) )
		{
			m_diedAsBoomerTime = gpGlobals->curtime;
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Explosion- I died as a boomer at %.4f.\n", owner->GetPlayerName(), owner->GetUserID(), m_diedAsBoomerTime ) );
		}
	}
}



