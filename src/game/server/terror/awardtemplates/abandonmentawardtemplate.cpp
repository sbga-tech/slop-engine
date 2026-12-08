// AbandonmentAwardTemplate.cpp
// An award given for leaving an incap'd friend to die
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "abandonmentawardtemplate.h"

extern class CNavMesh *TheNavMesh;
#include "nav_pathfind.h"
#include "terrornav.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CAbandonmentAwardTemplate::CAbandonmentAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CAbandonmentAwardTemplate::~CAbandonmentAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CAbandonmentAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "player_ledge_grab" );
	ListenForGameEvent( "revive_success" );
	ListenForGameEvent( "player_death" );
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "player_first_spawn" );
}

//-----------------------------------------------------------------------------------------------------------
void CAbandonmentAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "player_incapacitated") || FStrEq(eventName, "player_ledge_grab") )
	{
		// When a friend is incap'd, we'll decide right now if we will regret their death.
		// If we are able, and they are pathable-toable, then we are obligated to help them.
		CTerrorPlayer *victim = NULL;
		if( event->GetInt( "userid" ) )
			victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		else
			return;

		if( (victim == NULL) || (victim == owner) || (victim->GetTeamNumber() != owner->GetTeamNumber()) )
			return;

		// Use nearest instead of LastKnown because we are checking for off the map.
		TerrorNavArea *victimArea = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( victim->GetAbsOrigin() );
		TerrorNavArea *myArea = (TerrorNavArea *)owner->GetLastKnownArea();

		if( victimArea == NULL || myArea == NULL || victimArea->GetFlowDistance() == -1 || myArea->GetFlowDistance() == -1 )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Abandonment- We don't regret this incap because one of us is off the map.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			return;
		}

		ShortestPathCost cost;
		if( !NavAreaBuildPath( myArea, victimArea, NULL, NULL, cost ) )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Abandonment- We don't regret this incap because we can't path to them.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			return;
		}

		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Abandonment- We regret this incap.\n", owner->GetPlayerName(), owner->GetUserID() ) );

		RegretStruct newRegret;
		newRegret.m_regretUserID = victim->GetUserID();
		newRegret.m_timeIncapacitated = gpGlobals->curtime;
		m_incapsWeRegret.AddToTail( newRegret );
	}
	else if( FStrEq(eventName, "revive_success") )
	{
		// When someone gets revived, we don't need to care about their incap anymore.
		CTerrorPlayer *victim = NULL;
		if( event->GetInt( "subject" ) )
			victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "subject" ) );
		else
			return;

		if( (victim == NULL)  ||  (victim == owner)  ||  (victim->GetTeamNumber() != owner->GetTeamNumber()) )
			return;

		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Abandonment- Removing %s(%d)'s incap from regret list.\n", owner->GetPlayerName(), owner->GetUserID(), victim->GetPlayerName(), victim->GetUserID() ) );

		FOR_EACH_LL(m_incapsWeRegret, it)
		{
			const RegretStruct &thisRegret = m_incapsWeRegret[it];
			if( thisRegret.m_regretUserID == victim->GetUserID() )
			{
				m_incapsWeRegret.Remove( it );
				return;
			}
		}
	}
	else if( FStrEq(eventName, "player_death") )
	{
		// When a friend dies, we look back to the regret that we decided on when they incap'd.
		// If we do feel regret, then we get the award if we are still far away from them.
		CTerrorPlayer *victim = NULL;
		if( event->GetInt( "userid" ) )
			victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		else
			return;

		if( (victim == NULL) || (victim == owner) || (victim->GetTeamNumber() != owner->GetTeamNumber()) || (victim->GetTeamNumber() != TEAM_SURVIVOR) )
		{
			return;
		}

		RegretStruct victimsRegretStruct;
		victimsRegretStruct.m_regretUserID = 0;
		victimsRegretStruct.m_timeIncapacitated = 0;
		bool foundRegret = false;
		FOR_EACH_LL(m_incapsWeRegret, it)
		{
			victimsRegretStruct = m_incapsWeRegret[it];
			if( victimsRegretStruct.m_regretUserID == victim->GetUserID() )
			{
				foundRegret = true;
				m_incapsWeRegret.Remove( it );// We copied it, and whether or not we end up giving the award, we want to forget about this incap
				break;
			}
		}

		if( owner->IsIncapacitated() || !owner->IsAlive() )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Abandonment- Failure. We are in no shape to save them anyway.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			return;
		}

		float timeSinceIncap = foundRegret ? gpGlobals->curtime - victimsRegretStruct.m_timeIncapacitated : 0.0f;
		if( !foundRegret )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Abandonment- Failure. We don't regret this death.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( timeSinceIncap < 5.0f )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Abandonment- Failure. There just wasn't enough time between incap and death.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else
		{
			TerrorNavArea *victimArea = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( victim->GetAbsOrigin() );
			TerrorNavArea *myArea = (TerrorNavArea *)owner->GetLastKnownArea();
			float flowDistance = (myArea && victimArea) ? fabs( victimArea->GetFlowDistance() - myArea->GetFlowDistance() ) : 0.0f;
			float expectedDistanceIfHelpful = 1000.0f; // Not a function of time, since we don't want close-ER. If you had time to save, you need to be near him.
			ShortestPathCost cost;

			if( victimArea == NULL || myArea == NULL || !NavAreaBuildPath( myArea, victimArea, NULL, NULL, cost ) )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Abandonment- SUCCESS since we can't path to them any more, but we could when they went down.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_ABANDONMENT );
			}
			else if( flowDistance <= expectedDistanceIfHelpful && !myArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
			{
				// The checkpoint check is to catch someone right outside the door, but we stay inside our invulnerable fortress.
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Abandonment- Failure. We were close (%.0f <= %.0f) when they died.\n", owner->GetPlayerName(), owner->GetUserID(), flowDistance, expectedDistanceIfHelpful ) );
			}
			else
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Abandonment- SUCCESS since we had time, but stayed away (%.0f > %.0f) when they died.\n", owner->GetPlayerName(), owner->GetUserID(), flowDistance, expectedDistanceIfHelpful ) );
				OnConditionsMet( AWARD_ABANDONMENT );
			}
		}
	}	
	else if( FStrEq(eventName, "map_transition") )
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Abandonment- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		m_incapsWeRegret.RemoveAll();
	}
	else if( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner == player )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Abandonment- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_incapsWeRegret.RemoveAll();
		}
	}
}




