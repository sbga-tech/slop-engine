// VomitStopAwardTemplate.cpp
// An award given for using melee to interrupt a boomer vomit
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "vomitstopawardtemplate.h"

#include "abilities/baseability.h"
#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
class FindAnyItSurvivor
{
public:
	FindAnyItSurvivor()
	{
		m_foundOne = false;
	}

	bool operator() (CTerrorPlayer *player)
	{
		if( player->GetTeamNumber() == TEAM_SURVIVOR && player->IsIT() )
		{
			m_foundOne = true;
			return false;
		}

		return true;
	}

	bool m_foundOne;
};

//-----------------------------------------------------------------------------------------------------------
CVomitStopAwardTemplate::CVomitStopAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CVomitStopAwardTemplate::~CVomitStopAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CVomitStopAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_shoved" );
}

//-----------------------------------------------------------------------------------------------------------
void CVomitStopAwardTemplate::FireGameEvent( IGameEvent *event )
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
		if( victim && attacker && attacker == owner && victim->IsA( ZOMBIE_BOOMER ) )
		{
			// This award is earned by shoving a boomer that is currently puking
			if( victim->GetCustomAbility() && victim->GetCustomAbility()->IsActive() )
			{
				// But if any survivor is It, then you were too late.
				FindAnyItSurvivor itFinder;
				ForEachSurvivor( itFinder );
				if( itFinder.m_foundOne )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -VomitStop- Failure, Boomer got someone.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				}
				else
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -VomitStop- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_VOMIT_STOP );
				}
			}
			else
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -VomitStop- Failure, Boomer wasn't barfing.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
		}
	}
}



