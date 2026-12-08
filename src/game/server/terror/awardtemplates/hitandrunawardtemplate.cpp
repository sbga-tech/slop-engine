// HitAndRunAwardTemplate.cpp
// An award given for hitting and escaping to heal multiple times
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "hitandrunawardtemplate.h"

#include "bot_util.h"
#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define ESCAPE_RANGE 500

//-----------------------------------------------------------------------------------------------------------
CHitAndRunAwardTemplate::CHitAndRunAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_eventWaitingOn = WAITING_FOR_HIT;
	m_fullCycleCount = 0;
}

//-----------------------------------------------------------------------------------------------------------
CHitAndRunAwardTemplate::~CHitAndRunAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CHitAndRunAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "player_shoved" );
	ListenForGameEvent( "player_death" );
}

//-----------------------------------------------------------------------------------------------------------
void CHitAndRunAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_ZOMBIE) ||  !owner->IsA( ZOMBIE_HUNTER ) )
		return;

	// This award alternates listening to two events.  Hitting a survivor, and healing to full.
	// Each time we heal to full, we have a chance for an award.  Dying resets the count.
	if( FStrEq(eventName, "player_hurt")  &&  (m_eventWaitingOn == WAITING_FOR_HIT) )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && attacker == owner && ( victim->GetTeamNumber() != attacker->GetTeamNumber() ) )
		{
			// We hit somebody, now we want to heal
			m_eventWaitingOn = WAITING_FOR_HEAL;
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -HitAndRun- Hit someone.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( victim && attacker && victim == owner && ( victim->GetTeamNumber() != attacker->GetTeamNumber() ) )
		{
			if( (attacker->GetAbsOrigin() - owner->GetAbsOrigin()).Length() < ESCAPE_RANGE )
			{
				// We got hit close to the survivors, we are still cool if we run now
				m_eventWaitingOn = WAITING_FOR_HEAL;
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -HitAndRun- Got hit close to survivor.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
		}
	}
	else if( FStrEq(eventName, "player_shoved")  &&  (m_eventWaitingOn == WAITING_FOR_HIT) )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && victim == owner && ( victim->GetTeamNumber() != attacker->GetTeamNumber() ) )
		{
			// We got punched in the face, hope we manage to run away now
			m_eventWaitingOn = WAITING_FOR_HEAL;
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -HitAndRun- Got shoved.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
	}
	/* TODO: regeneration is cut!
	else if( FStrEq(eventName, "regeneration_complete")  &&  (m_eventWaitingOn == WAITING_FOR_HEAL) )
	{
		CTerrorPlayer *healedPlayer = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( healedPlayer == owner )
		{
			// Even if we are full stregth now, we need to be some distance away from the survivors.  The "run" part of hit and run.
			float closestSurviorRange = 0.0f;
			UTIL_GetClosestPlayer( owner->GetAbsOrigin(), TEAM_SURVIVOR, &closestSurviorRange );
			if( closestSurviorRange < ESCAPE_RANGE )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -HitAndRun- Enemies too close for heal to count yet.\n", owner->GetPlayerName(), owner->GetUserID(), m_fullCycleCount ) );
				return;
			}

			// Okay, we escaped.  Count it, and go back to waiting to be hurt or hurt someone.
			m_fullCycleCount++;
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -HitAndRun- Now has %d cycles.\n", owner->GetPlayerName(), owner->GetUserID(), m_fullCycleCount ) );
			m_eventWaitingOn = WAITING_FOR_HIT;

			if( m_fullCycleCount == 1 )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -HitAndRun- SUCCESS with %d cycles.\n", owner->GetPlayerName(), owner->GetUserID(), m_fullCycleCount ) );
				OnConditionsMet( AWARD_HIT_AND_RUN );
			}
			else if( m_fullCycleCount == 2 )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -HitAndRun- SUCCESS with %d cycles.\n", owner->GetPlayerName(), owner->GetUserID(), m_fullCycleCount ) );
				OnConditionsMet( AWARD_HIT_AND_RUN_LVL_2 );
			}
			else if( m_fullCycleCount == 3 )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -HitAndRun- SUCCESS with %d cycles.\n", owner->GetPlayerName(), owner->GetUserID(), m_fullCycleCount ) );
				OnConditionsMet( AWARD_HIT_AND_RUN_LVL_3 );
			}
			else if( m_fullCycleCount == 4 )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -HitAndRun- SUCCESS with %d cycles.\n", owner->GetPlayerName(), owner->GetUserID(), m_fullCycleCount ) );
				OnConditionsMet( AWARD_HIT_AND_RUN_LVL_4 );
			}
			else if( m_fullCycleCount == 5 )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -HitAndRun- SUCCESS with %d cycles.\n", owner->GetPlayerName(), owner->GetUserID(), m_fullCycleCount ) );
				OnConditionsMet( AWARD_HIT_AND_RUN_LVL_5 );
			}
		}
	}
	*/
	else if( FStrEq(eventName, "player_death") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( victim == owner )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -HitAndRun- Resetting on death.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_eventWaitingOn = WAITING_FOR_HIT;
			m_fullCycleCount = 0;
		}
	}
}

//-----------------------------------------------------------------------------------------------------------
void CHitAndRunAwardTemplate::OnConditionsMet( AwardType type, CBaseEntity *subject )
{
	CTerrorPlayer *owner = GetOwner();
	if( owner == NULL )
		return;

	// If we earn an award from 2-5, we need to remove the award that came before
	CAwardTemplate::OnConditionsMet( type, subject );

	switch( type )
	{
	case AWARD_HIT_AND_RUN_LVL_2:
		owner->OnAwardLost( AWARD_HIT_AND_RUN );
		break;
	case AWARD_HIT_AND_RUN_LVL_3:
		owner->OnAwardLost( AWARD_HIT_AND_RUN_LVL_2 );
		break;
	case AWARD_HIT_AND_RUN_LVL_4:
		owner->OnAwardLost( AWARD_HIT_AND_RUN_LVL_3 );
		break;
	case AWARD_HIT_AND_RUN_LVL_5:
		owner->OnAwardLost( AWARD_HIT_AND_RUN_LVL_4 );
		break;
	}
}



