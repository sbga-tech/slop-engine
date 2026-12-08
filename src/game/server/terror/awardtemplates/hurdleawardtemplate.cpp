// HurdleAwardTemplate.cpp
// An award given for shooting a witch who wakes up and gets someone
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "hurdleawardtemplate.h"
#include "terrorplayer.h"
#include "zombiebot/witch/witch.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CHurdleAwardTemplate::CHurdleAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CHurdleAwardTemplate::~CHurdleAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CHurdleAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_jump_apex" );
	ListenForGameEvent( "player_first_spawn" );
	ListenForGameEvent( "map_transition" );
}

//-----------------------------------------------------------------------------------------------------------
void CHurdleAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "player_jump_apex") )
	{
		// This "award" is triggered if we look down a bit from our jump and see a hulk or witch.
		CTerrorPlayer *jumper = NULL;
		if( event->GetInt( "userid" ) )
			jumper = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		else
			return;// only care about player

		if( (owner == jumper) && !owner->IsIncapacitated() )
		{
			if( m_suppressTimer.HasStarted() && !m_suppressTimer.IsElapsed() )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d)-%d- -Hurdle- Failure.  Delay between hurdles.\n", owner->GetPlayerName(), owner->GetUserID(), owner->entindex() ) );
				return;
			}

			// Trace our hull down one height's worth, and if we hit a hulk or a witch, that'll do it.
			trace_t trace;
			UTIL_TraceHull( owner->GetAbsOrigin(), owner->GetAbsOrigin() + Vector(0,0,-50), VEC_HULL_MIN, VEC_HULL_MAX, owner->PlayerSolidMask(), owner, COLLISION_GROUP_NONE, &trace );

			if( trace.m_pEnt == NULL || trace.m_pEnt->MyCombatCharacterPointer() == NULL )
			{
				AWARD_LOG( 3, UTIL_VarArgs("%s(%d)-%d- -Hurdle- Failure.  Didn't jump over anything important.\n", owner->GetPlayerName(), owner->GetUserID(), owner->entindex() ) );
			}
			else if( trace.m_pEnt->MyCombatCharacterPointer()->GetClass() != ZOMBIE_TANK && trace.m_pEnt->MyCombatCharacterPointer()->GetClass() != ZOMBIE_WITCH )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d)-%d- -Hurdle- Failure.  Didn't jump over witch or Tank.\n", owner->GetPlayerName(), owner->GetUserID(), owner->entindex() ) );
			}
			else
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d)-%d- -Hurdle- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID(), owner->entindex() ) );
				OnConditionsMet( AWARD_HURDLE );
				m_suppressTimer.Start( 1.0f );
			}
		}
	}
	else if( FStrEq(eventName, "map_transition") )
	{
		// Reset timers for next checkpoint since time restarts
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Hurdle- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		m_suppressTimer.Invalidate();
	}
	else if( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner == player )
		{
			// Reset timers for next checkpoint since time restarts
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Hurdle- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_suppressTimer.Invalidate();
		}
	}
}



