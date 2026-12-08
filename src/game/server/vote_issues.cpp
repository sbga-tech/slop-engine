//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: CS specific things to vote on
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "vote_issues.h"

#include "vote_controller.h"

#include "eiface.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------
ConVar sv_vote_issue_change_map_now_allowed("sv_vote_issue_change_map_now_allowed","1",0,"Can people hold votes to immediately change the map?");
void CChangeMapNowIssue::ExecuteCommand()
{
	char command[MAX_COMMAND_LENGTH];
	Q_snprintf(command, MAX_COMMAND_LENGTH, "changelevel %s;", m_detailsString);
	engine->ServerCommand(command);
}

bool CChangeMapNowIssue::CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING])
{
	if( !CBaseIssue::CanCallVote(entIndex, details, errorString) )
		return false;

	if( !sv_vote_issue_change_map_now_allowed.GetBool() )
	{
		Q_strncpy(errorString, "Server has disabled that Issue.", MAX_CREATE_ERROR_STRING);
		return false;
	}

	if( FStrEq(details, "") )
	{
		Q_strncpy(errorString, "Needs map name arg.", MAX_CREATE_ERROR_STRING);
		return false;
	}

	if( !engine->IsMapValid( details ) )
	{
		Q_strncpy(errorString, "No such map.", MAX_CREATE_ERROR_STRING);
		return false;// no such map
	}

	if( FStrEq(details, STRING(gpGlobals->mapname)) )
	{
		Q_strncpy(errorString, "Already on that map.", MAX_CREATE_ERROR_STRING);
		return false;// current map
	}

	return true;
}

const char *CChangeMapNowIssue::GetDisplayString()
{
	return "#L4D_vote_mission_change";
}

const char *CChangeMapNowIssue::GetVotePassedString()
{
	return "#L4D_vote_passed_mission_change";
}

void CChangeMapNowIssue::ListIssueDetails( CBasePlayer *forWhom )
{
	if( !sv_vote_issue_change_map_now_allowed.GetBool() )
		return;

	ListStandardMapNameCommand(forWhom, GetTypeString());
}

//-----------------------------------------------------------------------------
ConVar sv_vote_issue_change_map_later_allowed("sv_vote_issue_change_map_later_allowed","1",0,"Can people hold votes to change the map after this round?");
void CChangeMapLaterIssue::ExecuteCommand()
{
	char command[MAX_COMMAND_LENGTH];
	Q_snprintf(command, MAX_COMMAND_LENGTH, "nextlevel %s;", m_detailsString);
	engine->ServerCommand(command);
}

bool CChangeMapLaterIssue::CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING])
{
	if( !CBaseIssue::CanCallVote(entIndex, details, errorString) )
		return false;

	if( !sv_vote_issue_change_map_later_allowed.GetBool() )
	{
		Q_strncpy(errorString, "Server has disabled that Issue.", MAX_CREATE_ERROR_STRING);
		return false;
	}

	if( FStrEq(details, "") )
	{
		Q_strncpy(errorString, "Needs map name arg.", MAX_CREATE_ERROR_STRING);
		return false;
	}

	if( !engine->IsMapValid( details ) )
	{
		Q_strncpy(errorString, "No such map.", MAX_CREATE_ERROR_STRING);
		return false;// no such map
	}

	if( FStrEq(details, STRING(gpGlobals->mapname)) )
	{
		Q_strncpy(errorString, "Already on that map.", MAX_CREATE_ERROR_STRING);
		return false;// current map
	}

	return true;
}

const char *CChangeMapLaterIssue::GetDisplayString()
{
	static char displayString[MAX_COMMAND_LENGTH];
	Q_snprintf(displayString, MAX_COMMAND_LENGTH, "Make next map %s?", m_detailsString);
	return displayString;
}

const char *CChangeMapLaterIssue::GetVotePassedString()
{
	static char myString[MAX_COMMAND_LENGTH];

	Q_snprintf(myString, MAX_COMMAND_LENGTH, "Vote: Changing map to %s next.", m_detailsString);

	return myString;
}

void CChangeMapLaterIssue::ListIssueDetails( CBasePlayer *forWhom )
{
	if( !sv_vote_issue_change_map_later_allowed.GetBool() )
		return;

	ListStandardMapNameCommand(forWhom, GetTypeString());
}

/*

ConVar sv_vote_kick_duration("sv_vote_kick_duration","15",0,"How long should a kick vote ban someone from the server?  (in minutes)");

// commenting out over confusion with CKickIssue
//-----------------------------------------------------------------------------
ConVar sv_vote_issue_kick_player_allowed("sv_vote_issue_kick_player_allowed","1",0,"Can people hold votes to kick a player out of the game?");
void CKickPlayerIssue::ExecuteCommand()
{
	char command[MAX_COMMAND_LENGTH];
	Q_snprintf(command, MAX_COMMAND_LENGTH, "banid %d %s kick;", sv_vote_kick_duration.GetInt(), m_detailsString);
	engine->ServerCommand(command);
}

bool CKickPlayerIssue::CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING])
{
	if( !CBaseIssue::CanCallVote(entIndex, details, errorString) )
		return false;

	if( !sv_vote_issue_kick_player_allowed.GetBool() )
	{
		Q_strncpy(errorString, "Server has disabled that Issue.", MAX_CREATE_ERROR_STRING);
		return false;
	}

	if( FStrEq(details, "") )
	{
		Q_strncpy(errorString, "Needs player name arg.", MAX_CREATE_ERROR_STRING);
		return false;
	}

	CBaseEntity *voteHolder = UTIL_EntityByIndex(entIndex);
	if( voteHolder == NULL )
		return false;

	for( int playerIndex = 0; playerIndex < MAX_PLAYERS; ++playerIndex )
	{
		CBasePlayer *currentPlayer = UTIL_PlayerByIndex( playerIndex );
		if( currentPlayer && currentPlayer->IsConnected() && !currentPlayer->IsBot() )
		{
			if( FStrEq(currentPlayer->GetPlayerName(), details) )
			{
				if( currentPlayer->GetTeamNumber() != voteHolder->GetTeamNumber() )
				{
					Q_strncpy(errorString, "Can only vote to kick teammates.", MAX_CREATE_ERROR_STRING);
					return false;// Can only try to kick guys on own team
				}

				if( currentPlayer == UTIL_GetListenServerHost() )
				{
					Q_strncpy(errorString, "You can't kick the server host.", MAX_CREATE_ERROR_STRING);
					return false;// But can't kick server host
				}
				else
				{
					return true;// Otherwise, go ahead
				}
			}
		}
	}

	Q_strncpy(errorString, "No such player.", MAX_CREATE_ERROR_STRING);
	return false;// Not a player's name
}

const char *CKickPlayerIssue::GetDisplayString()
{
	return "#L4D_vote_kick_player";
}

void CKickPlayerIssue::ListIssueDetails( CBasePlayer *forWhom )
{
	if( !sv_vote_issue_kick_player_allowed.GetBool() )
		return;

	ListStandardPlayerNameCommand(forWhom, GetTypeString());
}

void CKickPlayerIssue::SetIssueDetails(const char *details)
{
	// Override, not extend.
	for( int playerIndex = 0; playerIndex < MAX_PLAYERS; ++playerIndex )
	{
		CBasePlayer *currentPlayer = UTIL_PlayerByIndex( playerIndex );
		if( currentPlayer && currentPlayer->IsConnected() && !currentPlayer->IsBot() )
		{
			if( FStrEq(currentPlayer->GetPlayerName(), details) )
			{
				Q_snprintf(m_originalNameString, sizeof(m_originalNameString), "%s", details );
				Q_snprintf(m_detailsString, sizeof(m_detailsString), "%d", currentPlayer->GetUserID() );
				return;
			}
		}
	}
}

bool CKickPlayerIssue::IsAllyRestrictedVote()
{
	return true;
}

const char *CKickPlayerIssue::GetVotePassedString()
{
	return "#L4D_vote_passed_kick_player";
}*/
