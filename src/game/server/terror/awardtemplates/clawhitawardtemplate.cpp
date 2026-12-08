// ClawHitAwardTemplate.cpp
// An award given for hitting a survivor with a regular claw
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "clawhitawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CClawHitAwardTemplate::CClawHitAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CClawHitAwardTemplate::~CClawHitAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CClawHitAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "player_incapacitated" );
}

//-----------------------------------------------------------------------------------------------------------
void CClawHitAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_ZOMBIE) )
		return;

	if( FStrEq(eventName, "player_hurt") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && attacker == owner && ( victim->GetTeamNumber() != owner->GetTeamNumber() ) && !owner->IsA(ZOMBIE_TANK) )// Bot hulks have knives
		{
			const char *weaponName = event->GetString("weapon");
			bool weaponValid = false;
			if( FStrEq(weaponName, "hunter_claw") || FStrEq(weaponName, "smoker_claw") || FStrEq(weaponName, "boomer_claw") || FStrEq(weaponName, "knife") )
			{
				// Check weapon to be sure this is a claw hit.
				weaponValid = true;
			}
			if( event->GetInt( "type" ) == DMG_FALL )
			{
				weaponValid = false;
			}

			if( weaponValid && !victim->IsPounceVictim() && !victim->IsHangingFromTongue() )
			{
				// No awards for clawing people other people are getting awards on
				if( owner->IsA( ZOMBIE_BOOMER ) )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -ClawHit- SUCCESS for hit as boomer.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_BOOMER_CLAW_HIT );
				}
				else if( owner->IsA( ZOMBIE_HUNTER ) )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -ClawHit- SUCCESS for hit as hunter.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_HUNTER_CLAW_HIT );
				}
				else if( owner->IsA( ZOMBIE_SMOKER ) )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -ClawHit- SUCCESS for hit as smoker.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_SMOKER_CLAW_HIT );
				}
			}
		}
	}
	else if( FStrEq(eventName, "player_incapacitated") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && attacker == owner && ( victim->GetTeamNumber() != owner->GetTeamNumber() ) && !owner->IsA(ZOMBIE_TANK) )// Bot hulks have knives
		{
			const char *weaponName = event->GetString("weapon");
			bool weaponValid = false;
			if( FStrEq(weaponName, "hunter_claw") || FStrEq(weaponName, "smoker_claw") || FStrEq(weaponName, "boomer_claw") || FStrEq(weaponName, "knife") )
			{
				// Check weapon to be sure this is a claw hit.
				weaponValid = true;
			}

			if( weaponValid && !victim->IsPounceVictim() && !victim->IsHangingFromTongue() )
			{
				// No awards for clawing people other people are getting awards on
				if( owner->IsA( ZOMBIE_BOOMER ) )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -ClawHit- SUCCESS FULL for incap as boomer.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_BOOMER_CLAW_HIT_FULL );
				}
				else if( owner->IsA( ZOMBIE_HUNTER ) )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -ClawHit- SUCCESS FULL for incap as hunter.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_HUNTER_CLAW_HIT_FULL );
				}
				else if( owner->IsA( ZOMBIE_SMOKER ) )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -ClawHit- SUCCESS FULL for incap as smoker.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_SMOKER_CLAW_HIT_FULL );
				}
			}
		}
	}
}



