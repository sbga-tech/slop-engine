// SharingAwardTemplate.cpp
// An award given for giving items to a teammate
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "sharingawardtemplate.h"

#include "terrorplayer.h"
#include "weapon_csbase.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define MEDIC_COUNT 3

//-----------------------------------------------------------------------------------------------------------
CSharingAwardTemplate::CSharingAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CSharingAwardTemplate::~CSharingAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CSharingAwardTemplate::OnCreate()
{
	ListenForGameEvent( "weapon_given" );
	ListenForGameEvent( "heal_success" );
}

//-----------------------------------------------------------------------------------------------------------
void CSharingAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "weapon_given") )
	{
		// This award is triggered if we give a health item to someone with less health.  // ?? But only once per checkpoint.
		CTerrorPlayer *receiver = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *giver = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "giver" ) );
		if( receiver && (giver == owner) )
		{
			CSWeaponID weaponID = (CSWeaponID)event->GetInt( "weapon" );
			CCSWeaponInfo *pInfo = GetWeaponInfo( weaponID );
			if ( pInfo && pInfo->GetWeaponType() != WEAPONTYPE_HEALING )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Sharing- Failure, not a health item given.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else if ( weaponID == WEAPON_ADRENALINE )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Sharing Adrenaline- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_SHARING_ADRENALINE, receiver );
			}
			else if ( weaponID == WEAPON_PAIN_PILLS )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Sharing- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_SHARING, receiver );
			}
		}
	}
	else if ( FStrEq( eventName, "heal_success" ) )
	{
		CTerrorPlayer *healer = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *patient = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "subject" ) );

		if ( ( owner == healer ) && ( patient != healer ) )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Medic- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_MEDIC, patient );
		}
	}
}