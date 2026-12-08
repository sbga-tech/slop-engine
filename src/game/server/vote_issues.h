//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: CS specific things to vote on
//
// $NoKeywords: $
//=============================================================================//

#ifndef VOTE_ISSUES_H
#define VOTE_ISSUES_H

#ifdef _WIN32
#pragma once
#endif

#include "vote_controller.h"

class CChangeMapNowIssue : public CBaseIssue
{
public:
	CChangeMapNowIssue() : CBaseIssue("ChangeMapNow")
	{
	}
	virtual void ExecuteCommand();
	virtual bool CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING]);
	virtual const char *GetDisplayString();
	virtual void ListIssueDetails( CBasePlayer *forWhom );

	virtual const char *GetVotePassedString();
};

class CChangeMapLaterIssue : public CBaseIssue
{
public:
	CChangeMapLaterIssue() : CBaseIssue("ChangeMapLater")
	{
	}
	virtual void ExecuteCommand();
	virtual bool CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING]);
	virtual const char *GetDisplayString();
	virtual void ListIssueDetails( CBasePlayer *forWhom );

	virtual const char *GetVotePassedString();
};

/*

// commenting this out over possible confusion with CKickIssue
class CKickPlayerIssue : public CBaseIssue
{
public:
	CKickPlayerIssue() : CBaseIssue("KickPlayer")
	{
	}
	virtual void ExecuteCommand();
	virtual bool CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING]);
	virtual const char *GetDisplayString();
	virtual void ListIssueDetails( CBasePlayer *forWhom );

	virtual void SetIssueDetails(const char *details);// Need to override this to change player name to userid
	virtual bool IsAllyRestrictedVote();	// Needed so you don't try to kick off the other team's best guy

	virtual const char *GetVotePassedString();

	char m_originalNameString[MAX_VOTE_DETAILS_LENGTH];

};*/



#endif