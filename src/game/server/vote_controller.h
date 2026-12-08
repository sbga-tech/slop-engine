//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: CS's custom CVoteController
//
// $NoKeywords: $
//=============================================================================//

#ifndef VOTE_CONTROLLER_H
#define VOTE_CONTROLLER_H

#ifdef _WIN32
#pragma once
#endif

#include "shareddefs.h"

#define MAX_COMMAND_LENGTH 64
#define MAX_CREATE_ERROR_STRING 96

class CBaseIssue	// Abstract base class for all things-that-can-be-voted-on.  
{
public:
	CBaseIssue(const char *typeString);
	virtual ~CBaseIssue();
	const char *GetTypeString();						// Connection between console command and specific type of issue
	virtual const char *GetDetailsString();
	virtual void SetIssueDetails(const char *details);	// We need to know the details part of the con command for later

	virtual void OnVotePassed();					// The moment the vote passes, there is time before execution for feedback
	virtual void OnVoteFailed();					// The moment the vote fails, also has some time for feedback before the window goes away
	virtual void OnVoteStarted() {}					// Called as soon as the vote starts

	virtual bool CanTeamCallVote( int team ) const;		// Can someone on the given team call this vote?
	virtual bool CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING]); // Can this guy hold a vote on this issue?

	virtual bool IsAllyRestrictedVote();				// Can only members of the same team vote on this?

	virtual const char *GetDisplayString() = 0;			// The string that will be passed to the client for display
	virtual void ExecuteCommand() = 0;					// Where the magic happens.  Do your thing.

	virtual void ListIssueDetails( CBasePlayer *forWhom ) = 0; ///< Someone would like to know all your valid details

	virtual const char *GetVotePassedString(); // Get the string an issue would like to display when it passes.

	virtual int CountPotentialVoters( void );

protected:
	static void ListStandardNoArgCommand( CBasePlayer *forWhom, const char *issueString );		// List a Yes vote command
	static void ListStandardOnCommand( CBasePlayer *forWhom, const char *issueString );		// List a Yes vote command
	static void ListStandardOffCommand( CBasePlayer *forWhom, const char *issueString );		// List a No vote command
	static void ListStandardPlayerNameCommand( CBasePlayer *forWhom, const char *issueString );// List all the players' names
	static void ListStandardMapNameCommand( CBasePlayer *forWhom, const char *issueString );	// List all the valid map names
	static void ListStandardIntCommand( CBasePlayer *forWhom, const char *issueString, int start, int stop ); // List a bunch of consecutive number commands

	// Brock H. - TRS 11/01/2010
	// Commented this out, so as to not be confused with new vote limiting system 
	// It was already being ignored in CBaseIssue::CanCallVote, so this doesn't change functionality. 
//	struct FailedVote
//	{
//		char m_failureDetails[MAX_VOTE_DETAILS_LENGTH];	// When a vote fails, a new one with the same details can't be called for a while.
//		float m_surpressVotesUntilTime;					
//	};
//	CUtlVector<FailedVote *> m_failedVoteDetails;

	char m_typeString[MAX_COMMAND_LENGTH];
	char m_detailsString[MAX_VOTE_DETAILS_LENGTH];
};


class CVoteController : public CBaseEntity
{
	DECLARE_CLASS( CVoteController, CBaseEntity );
	
public:
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	virtual ~CVoteController();

	enum TryCastVoteResult
	{
		CAST_OK,
		CAST_FAIL_SERVER_DISABLE,
		CAST_FAIL_NO_ACTIVE_ISSUE,
		CAST_FAIL_TEAM_RESTRICTED,
		CAST_FAIL_NO_CHANGES,
		CAST_FAIL_DUPLICATE,
		CAST_FAIL_VOTE_CLOSED,
		CAST_FAIL_SYSTEM_ERROR
	};

	virtual void Spawn( void );
	virtual int  UpdateTransmitState(void);

	bool TryCreateVote(int entIndex, const char *typeString, const char *detailString);
	TryCastVoteResult TryCastVote(int entIndex, const char *voteString);

	void RegisterIssue(CBaseIssue *newIssue);
	void ListIssues(CBasePlayer *forWhom);
	bool IsValidVoter( CBasePlayer *whom );

	bool CanTeamCastVote( int team ) const;

	void SendVoteFailedMessage( CBasePlayer *pVoteCaller, vote_create_failed_t reason );

	void CancelCurrentVote();

	void IncrementVoteBlock();
	void DecrementVoteBlock();

protected:
	void ResetData( void );
	void VoteControllerThink( void );
	void CheckForEarlyVoteClose( void ); // If everyone has voted (and changing votes is not allowed) then end early
	void NotifyVoteFailed( void );

	CNetworkVar( int, m_activeIssueIndex );  // Type of thing being voted on
	CNetworkVar( int, m_onlyTeamToVote ); // If an Ally restricted vote, the team number that is allowed to vote

	CNetworkVar( int, m_votesYes );		// Number of yes votes
	CNetworkVar( int, m_votesNo );		// Number of no votes

	CNetworkVar( int, m_potentialVotes );		// How many votes could come in, so we can close ballot early

	CountdownTimer m_acceptingVotesTimer;		// How long from vote start until we count the ballots
	CountdownTimer m_executeCommandTimer;		// How long after end of vote time until we execute a passed vote
	char m_commandToExecute[MAX_COMMAND_LENGTH];	// The recorded action that we will take

	CountdownTimer m_resetVoteTimer;			// when the current vote will end 

	enum CastVote
	{
		VOTE_YES,
		VOTE_NO,
		VOTE_UNCAST
	};

	CastVote m_votesCast[MAX_PLAYERS];
	int m_entityHoldingVote;
	

	CUtlVector< CBaseIssue * > m_potentialIssues;

	int m_voteBlockCounter;

	
	int m_voteCallerSteamAccount;	// steam account # of user that called the current voteee
	void RecordVoteCallerHistory(const bool voteResult);
	bool SteamUserCanCallVote(const int voteCallerSteamAccount);

	struct CallerRecord
	{
		int m_voteCallerSteamAccount;
		float m_lastCallTime;		// gpGlobals->realtime
		int m_passedThisMap;
		int m_failedThisMap;
		int m_lastIssueIndex;
		bool m_lastVoteResult;
	};

	CUtlVector<CallerRecord>	m_callerRecords;
};

extern CVoteController *g_voteController;

#endif // CS_VOTE_CONTROLLER_H
