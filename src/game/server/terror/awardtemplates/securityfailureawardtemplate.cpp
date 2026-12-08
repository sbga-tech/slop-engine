// SecurityFailureAwardTemplate.cpp
// An award given for letting a zombie in to the checkpoint
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "securityfailureawardtemplate.h"

#include "eventlog.h"
#include "terrorplayer.h"
#include "checkpoint.h"
#include "terrornav.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CSecurityFailureAwardTemplate::CSecurityFailureAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_doorIsMine = false;
}

//-----------------------------------------------------------------------------------------------------------
CSecurityFailureAwardTemplate::~CSecurityFailureAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CSecurityFailureAwardTemplate::OnCreate()
{
	ListenForGameEvent( "door_open" );
	ListenForGameEvent( "door_unlocked" );
	ListenForGameEvent( "player_entered_checkpoint" );
	ListenForGameEvent( "player_left_checkpoint" );
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "player_first_spawn" );
}

//-----------------------------------------------------------------------------------------------------------
void CSecurityFailureAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if ( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if ( FStrEq(eventName, "door_open") )
	{
		// Opening a checkpoint door makes you responsible for baddies getting in
		if ( !event->GetBool( "checkpoint" ) )
			return;

		CTerrorPlayer *opener = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if ( opener == NULL )
			return;

		// If the door wasn't closed to begin with, we're not responsible
		if ( !event->GetBool( "closed" ) )
		{
			return;
		}

		if ( opener == owner )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -SecurityFailure- I am responsible for checkpoint for opening door.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_doorIsMine = true;
		}
		else if ( opener->GetTeamNumber() == TEAM_SURVIVOR )
		{
			if ( m_doorIsMine )
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -SecurityFailure- I am no longer responsible for checkpoint for someone opening door.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_doorIsMine = false;
		}
	}
	if ( FStrEq(eventName, "door_unlocked") )
	{
		// Opening a checkpoint door makes you responsible for baddies getting in
		if ( !event->GetBool( "checkpoint" ) )
			return;

		CTerrorPlayer *opener = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if ( opener == NULL )
			return;

		if ( opener == owner )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -SecurityFailure- I am responsible for checkpoint for unlocking door.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_doorIsMine = true;
		}
		else if ( opener->GetTeamNumber() == TEAM_SURVIVOR )
		{
			if ( m_doorIsMine )
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -SecurityFailure- I am no longer responsible for checkpoint for someone unlocking door.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_doorIsMine = false;
		}
	}
	else if ( FStrEq(eventName, "player_left_checkpoint") )
	{
		// Forget about infected who leave the checkpoint
		CBaseEntity *exitingCharacter = NULL;
		if ( event->GetInt( "userid" ) )
			exitingCharacter = UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		else if ( event->GetInt( "entityid" ) )
			exitingCharacter = UTIL_EntityByIndex( event->GetInt( "entityid" ) );

		if ( !exitingCharacter )
			return;

		CTerrorPlayer *exitingPlayer = ToTerrorPlayer( exitingCharacter );
		if ( exitingPlayer && exitingPlayer->IsIncapacitated() )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -SecurityFailure- %s is not responsible for being dragged out.\n", owner->GetPlayerName(), owner->GetUserID(), exitingPlayer->GetPlayerName() ) );
			return;	// survivors being dragged into the checkpoint aren't responsible for security failures.
		}

		if ( exitingCharacter == owner && exitingCharacter->IsAlive() )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -SecurityFailure- I am responsible for checkpoint for leaving.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_doorIsMine = true;
		}
		else if ( exitingCharacter->GetTeamNumber() == TEAM_SURVIVOR && exitingCharacter->IsAlive() )
		{
			if ( m_doorIsMine )
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -SecurityFailure- I am no longer responsible for checkpoint for someone leaving.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_doorIsMine = false;
		}
	}
	else if ( FStrEq(eventName, "player_entered_checkpoint") )
	{
		// Being the last one in shifts responsibility to you, since you should close it
		CBaseEntity *enteringEntity;
		if ( event->GetInt( "userid" ) )
			enteringEntity = UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		else if ( event->GetInt( "entityid" ) )
			enteringEntity = UTIL_EntityByIndex( event->GetInt( "entityid" ) );
		else
			return;

		CBaseCombatCharacter *enteringCharacter = enteringEntity->MyCombatCharacterPointer();
		if ( !enteringCharacter )
			return;

		const Checkpoint *eventCheckpoint = TheTerrorNavMesh()->GetCheckpoint( enteringEntity->GetAbsOrigin() );
		const Checkpoint *ownerCheckpoint = TheTerrorNavMesh()->GetCheckpoint( owner->GetAbsOrigin() );
		if ( eventCheckpoint != ownerCheckpoint )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -SecurityFailure- ignoring player_entered_checkpoint for different checkpoint.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			return;
		}

		if ( !eventCheckpoint )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -SecurityFailure- ignoring player_entered_checkpoint for non-existent checkpoint.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			return;
		}

		if ( !eventCheckpoint->IsOutwardFacing() )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -SecurityFailure- ignoring player_entered_checkpoint for initial checkpoint.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			return;
		}

		CheckpointSurvivorCount survivorsInCheckpoint( eventCheckpoint );
		ForEachSurvivor( survivorsInCheckpoint );
		if ( survivorsInCheckpoint.m_count == 0 )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -SecurityFailure- ignoring player_entered_checkpoint for empty checkpoint.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			return;
		}

		CTerrorPlayer *enteringPlayer = ToTerrorPlayer( enteringCharacter );
		if ( enteringPlayer && enteringPlayer->IsIncapacitated() )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -SecurityFailure- %s is not responsible for being dragged in.\n", owner->GetPlayerName(), owner->GetUserID(), enteringPlayer->GetPlayerName() ) );
			return;	// survivors being dragged into the checkpoint aren't responsible for security failures.
		}

		if ( enteringCharacter == owner && enteringCharacter->IsAlive() )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -SecurityFailure- I am responsible for checkpoint for being last one in.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_doorIsMine = true;
		}
		else if ( enteringCharacter->GetTeamNumber() == TEAM_SURVIVOR && enteringCharacter->IsAlive() )
		{
			if ( m_doorIsMine )
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -SecurityFailure- I am no longer responsible for checkpoint for someone being last one in.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_doorIsMine = false;
		}
		else if ( enteringCharacter->GetTeamNumber() == TEAM_ZOMBIE && enteringCharacter->IsAlive() && !enteringCharacter->IsGhost() )
		{
			char characterDetails[CEventLog::PLAYER_LOGINFO_SIZE] = "";
			TheLog()->FormatPlayer( enteringCharacter, characterDetails, sizeof( characterDetails ) );
			if ( m_doorIsMine )
			{
				// A zombie getting in is recorded on the conscience of the person responsible for the door
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -SecurityFailure- SUCCESS: I am responsible for %s getting in!\n", owner->GetPlayerName(), owner->GetUserID(), characterDetails ) );
				OnConditionsMet( AWARD_SECURITY_FAILURE );
			}
		}
	}
	else if ( FStrEq(eventName, "map_transition") )
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -SecurityFailure- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		m_doorIsMine = false;
	}
	else if ( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if ( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if ( owner == player )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -SecurityFailure- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_doorIsMine = false;
		}
	}
}



