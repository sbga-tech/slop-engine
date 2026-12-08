// TerrorVoteIssues.h
// Terror-specific things to vote on
// Copyright (c) 2006 Turtle Rock Studios, Inc.

#ifndef TERRORVOTEISSUES_H
#define TERRORVOTEISSUES_H

#ifdef _WIN32
#pragma once
#endif

#include "vote_controller.h"

class CTerrorPlayer;
class CTransitioningPlayer;

// -------------------------------------------------------------------------------------
class CBaseTerrorIssue : public CBaseIssue
{
	// Overrides to BaseIssue standard to this mod.
public:
	CBaseTerrorIssue(const char *typeString) : CBaseIssue(typeString)
	{
	}
	virtual bool IsAllyRestrictedVote(){ return true; }
	virtual bool IsStartSpawnOnlyVote(){ return false; }
	virtual bool CanTeamCallVote( int team ) const;		// Can someone on the given team call this vote?
	virtual bool CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING]);

	virtual int CountPotentialVoters( void );
};

// -------------------------------------------------------------------------------------
class CChangeDifficultyIssue : public CBaseTerrorIssue
{
public:
	CChangeDifficultyIssue() : CBaseTerrorIssue("ChangeDifficulty")
	{
	}
	virtual void ExecuteCommand();
	virtual bool CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING]);
	virtual const char *GetDisplayString();
	virtual void ListIssueDetails( CBasePlayer *forWhom );

	virtual const char *GetDetailsString();

	virtual const char *GetVotePassedString();
};

// -------------------------------------------------------------------------------------
class CRestartGameIssue : public CBaseTerrorIssue
{
public:
	CRestartGameIssue() : CBaseTerrorIssue("RestartGame")
	{
	}
	virtual void ExecuteCommand();
	virtual bool CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING]);
	virtual const char *GetDisplayString();
	virtual void ListIssueDetails( CBasePlayer *forWhom );
	virtual bool IsAllyRestrictedVote(){ return false; }

	virtual const char *GetVotePassedString();
};

// -------------------------------------------------------------------------------------
class CReturnToLobbyIssue : public CBaseTerrorIssue
{
public:
	CReturnToLobbyIssue() : CBaseTerrorIssue("ReturnToLobby")
	{
	}
	virtual void ExecuteCommand();
	virtual bool CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING]);
	virtual const char *GetDisplayString();
	virtual void ListIssueDetails( CBasePlayer *forWhom );
	virtual bool IsAllyRestrictedVote(){ return false; }

	virtual const char *GetVotePassedString();
};

// -------------------------------------------------------------------------------------
class CKickIssue : public CBaseTerrorIssue
{
public:
	CKickIssue() : CBaseTerrorIssue("Kick"), m_bPlayerCrashed( false )
	{
		m_szNetworkID[0] = 0;
	}

	virtual void ExecuteCommand();
	virtual bool CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING]);
	virtual const char *GetDisplayString();
	virtual void ListIssueDetails( CBasePlayer *forWhom );

	virtual const char *GetVotePassedString();
	virtual bool IsAllyRestrictedVote() { return true; }

	virtual void OnVoteStarted( void );

	virtual const char *GetDetailsString();

private:
	void FindPlayerFromDetails(const char *details, CTerrorPlayer **subject /*, CTransitioningPlayer **transitioningSubject*/ );

	bool m_bPlayerCrashed;
	char m_szNetworkID[128];
};

// -------------------------------------------------------------------------------------
class CChangeMissionIssue : public CBaseTerrorIssue
{
public:
	CChangeMissionIssue() : CBaseTerrorIssue("ChangeMission")
	{
	}
	virtual void ExecuteCommand();
	virtual bool IsAllyRestrictedVote(){ return false; }
	virtual bool CanTeamCallVote( int team ) const;		// Can someone on the given team call this vote?
	virtual bool CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING]);
	virtual const char *GetDisplayString();
	virtual void ListIssueDetails( CBasePlayer *forWhom );

	virtual const char *GetVotePassedString();
	virtual const char *GetDetailsString();
};

// -------------------------------------------------------------------------------------
class CChangeChapterIssue : public CBaseTerrorIssue
{
public:
	CChangeChapterIssue() : CBaseTerrorIssue("ChangeChapter")
	{
	}
	virtual void ExecuteCommand();
	virtual bool IsAllyRestrictedVote(){ return false; }
	virtual bool CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING]);

	virtual const char *GetDisplayString();
	virtual void ListIssueDetails( CBasePlayer *forWhom );
	virtual const char *GetVotePassedString();
	virtual const char *GetDetailsString();
};

// -------------------------------------------------------------------------------------
class CChangeAllTalkIssue : public CBaseTerrorIssue
{
public:
	CChangeAllTalkIssue() : CBaseTerrorIssue("ChangeAllTalk")
	{
	}
	virtual void ExecuteCommand();
	virtual bool IsAllyRestrictedVote(){ return false; }
	virtual bool CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING]);
	virtual const char *GetDisplayString();
	virtual void ListIssueDetails( CBasePlayer *forWhom );

	virtual const char *GetDetailsString();

	virtual const char *GetVotePassedString();
};

#endif // TERRORVOTEISSUES_H