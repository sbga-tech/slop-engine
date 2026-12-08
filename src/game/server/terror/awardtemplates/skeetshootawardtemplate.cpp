// SkeetShootAwardTemplate.cpp
// An award given for killing an airborne hunter that hasn't been hurt in a second or two
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "skeetshootawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CSkeetShootAwardTemplate::CSkeetShootAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CSkeetShootAwardTemplate::~CSkeetShootAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CSkeetShootAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_death" );
}

//-----------------------------------------------------------------------------------------------------------
void CSkeetShootAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "player_death") )
	{
		// This award is earned for killing a hunter in the air who hasn't been hurt in a few seconds
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );

		if( victim && attacker == owner && victim->IsA( ZOMBIE_HUNTER ) )
		{
			trace_t trace;
			UTIL_TraceHull( victim->GetAbsOrigin(), victim->GetAbsOrigin() + Vector( 0, 0, -30 ), VEC_HULL_MIN, VEC_HULL_MAX, MASK_SOLID, victim, COLLISION_GROUP_NONE, &trace );

			if( trace.fraction < 1.0f )
			{
				// Have to do own trace because both GroundEntity and IsLunging are cleared by the time this message goes out.
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -SkeetShoot- Failure.  Hunter not in air.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else if( victim->GetTimeSinceInjured() < 2.0f )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -SkeetShoot- Failure.  Hunter hurt only %.1f seconds before death.\n", owner->GetPlayerName(), owner->GetUserID(), victim->GetTimeSinceInjured() ) );
			}
			else if( (victim->GetAbsOrigin() - owner->GetAbsOrigin()).Length() < 300.0f )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -SkeetShoot- Failure.  Hunter killed only %.0f away from shooter.\n", owner->GetPlayerName(), owner->GetUserID(), (victim->GetAbsOrigin() - owner->GetAbsOrigin()).Length() ) );
			}
			else
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -SkeetShoot- Success.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_SKEET_SHOOT );
			}
		}
	}
}



