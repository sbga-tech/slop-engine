//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Base VoteController.  Handles holding and voting on issues.
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "serverhooks.h"
#include "vote_controller.h"
#include "eventlog.h"

#include "shareddefs.h"
#include "eiface.h"

#include "team.h"
#include "terrorgamerules.h"
#include "l4d_gamestats.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// Datatable
IMPLEMENT_SERVERCLASS_ST(CVoteController, DT_VoteController)
	SendPropInt( SENDINFO( m_activeIssueIndex ) ),
	SendPropInt( SENDINFO( m_onlyTeamToVote ) ),

	SendPropInt( SENDINFO( m_votesYes ) ),
	SendPropInt( SENDINFO( m_votesNo ) ),
	SendPropInt( SENDINFO( m_potentialVotes ) )
END_SEND_TABLE()


BEGIN_DATADESC( CVoteController )
	DEFINE_THINKFUNC( VoteControllerThink ),
END_DATADESC()

LINK_ENTITY_TO_CLASS( vote_controller, CVoteController );

CVoteController *g_voteController = NULL;

ConVar sv_vote_timer_duration("sv_vote_timer_duration", "15", FCVAR_DEVELOPMENTONLY, "How long to allow voting on an issue");
ConVar sv_vote_command_delay("sv_vote_command_delay", "2", FCVAR_DEVELOPMENTONLY, "How long after a vote passes until the action happens", false, 0, true, 4.5);
ConVar sv_allow_votes("sv_allow_votes", "1", 0, "Allow voting? (Requires mod's support first.)");
ConVar sv_vote_failure_timer("sv_vote_failure_timer", "0", FCVAR_DEVELOPMENTONLY, "A vote that fails cannot be re-submitted for this long");
ConVar sv_vote_creation_timer("sv_vote_creation_timer", "180", FCVAR_REPLICATED | FCVAR_CHEAT, "How often someone can individually call a vote.");
ConVar sv_vote_show_caller("sv_vote_show_caller", "1", FCVAR_REPLICATED | FCVAR_CHEAT, "Show the name of the person that called the vote? (1: Yes, 0: No)");
ConVar sv_vote_plr_map_limit("sv_vote_plr_map_limit", "3", FCVAR_REPLICATED | FCVAR_CHEAT, "Number of failed votes a user can call per map");

extern ConVar sv_alltalk;

void CommandListIssues( void )
{
	CBasePlayer *commandIssuer = UTIL_GetCommandClient();
	g_voteController->ListIssues(commandIssuer);
}
ConCommand ListIssues("listissues", CommandListIssues, "List all the issues that can be voted on.", 0);

//-----------------------------------------------------------------------------
// This should eventually ask the player what team they are voting on
// to take into account different idle / spectator rules.

int GetVoterTeam( CBaseEntity *pEntity )
{
	if ( !pEntity )
		return TEAM_UNASSIGNED;

	int iTeam = pEntity->GetTeamNumber();

#if defined( TERROR )

	if ( iTeam == TEAM_SPECTATOR )
		iTeam = TEAM_SURVIVOR;

#endif

	return iTeam;
}

CON_COMMAND( callvote, "Start a vote on an issue." )
{
	Msg("Potential vote being called\n");
	
	if( args.ArgC() < 2 )
	{
		CommandListIssues();// Show the usage of it
		return;
	}

	CBasePlayer *commandIssuer = UTIL_GetCommandClient();

	if( commandIssuer == NULL )
		return;

	// Brock H. - TRS - 11/01/2010
	// Removed this since we're tracking it via the steam account in the vote controller,
	// so people can't drop and re-join to vote spam.
	//if( commandIssuer->GetLastHeldVoteTimer().HasStarted() && commandIssuer->GetLastHeldVoteTimer().GetElapsedTime() < sv_vote_creation_timer.GetFloat() )
	//{
	//	g_voteController->SendVoteFailedMessage( commandIssuer, VOTE_FAILED_RATE_EXCEEDED );
	//	return; // You can't just spam vote calls
	//}


	char emptyDetails[MAX_VOTE_DETAILS_LENGTH];
	emptyDetails[0] = '\0';

	const char *arg2 = args[1];
	const char *arg3 = args.ArgC() >= 3 ? args[2] : emptyDetails;
	bool voteCreated = g_voteController->TryCreateVote(commandIssuer->entindex(), arg2, arg3);
	if( voteCreated )
		commandIssuer->GetLastHeldVoteTimer().Start();
}

//-----------------------------------------------------------------------------
CVoteController::~CVoteController()
{
	g_voteController = NULL;

	for( int issueIndex = 0; issueIndex < m_potentialIssues.Count(); ++issueIndex )
	{
		delete m_potentialIssues[issueIndex];
	}
}

//-----------------------------------------------------------------------------
void CVoteController::ResetData()
{
	m_activeIssueIndex = INVALID_ISSUE;
	m_votesYes = 0;
	m_votesNo = 0;
	m_potentialVotes = 0;
	m_acceptingVotesTimer.Invalidate();
	m_executeCommandTimer.Invalidate();
	m_entityHoldingVote = -1;
	m_onlyTeamToVote = TEAM_INVALID;
	m_voteCallerSteamAccount = 0;

	for( int voteIndex = 0; voteIndex < MAX_PLAYERS; ++voteIndex )
		m_votesCast[voteIndex] = VOTE_UNCAST;
}

//-----------------------------------------------------------------------------
void CVoteController::Spawn( void )
{
	ResetData();

	BaseClass::Spawn();

	SetThink( &CVoteController::VoteControllerThink );
	SetNextThink( gpGlobals->curtime );

	m_voteBlockCounter = 0;

	g_voteController = this;
}

//-----------------------------------------------------------------------------
int CVoteController::UpdateTransmitState()
{
	// ALWAYS transmit to all clients.
	return SetTransmitState( FL_EDICT_ALWAYS );
}

//-----------------------------------------------------------------------------
bool CVoteController::CanTeamCastVote( int team ) const
{
	if ( m_onlyTeamToVote == TEAM_INVALID )
		return true;

	return team == m_onlyTeamToVote;
}

//-----------------------------------------------------------------------------
void CVoteController::IncrementVoteBlock()
{
	++m_voteBlockCounter;
}

//-----------------------------------------------------------------------------
void CVoteController::DecrementVoteBlock()
{
	--m_voteBlockCounter;
}

//-----------------------------------------------------------------------------
void CVoteController::CancelCurrentVote()
{
	if( m_activeIssueIndex != INVALID_ISSUE )
	{
		NotifyVoteFailed();

		m_potentialIssues[m_activeIssueIndex]->OnVoteFailed();

		m_acceptingVotesTimer.Invalidate();
		m_resetVoteTimer.Start( 5.0 );
	}
}

//-----------------------------------------------------------------------------
bool CVoteController::TryCreateVote(int entIndex, const char *typeString, const char *detailString)
{
	if( !sv_allow_votes.GetBool() )
		return false;// Server disabled

	if ( m_activeIssueIndex != INVALID_ISSUE || g_ServerGamePoints.m_BlockGameVote.Invoke( [] { return false; } ) )
		return false;// already running a vote

	CBasePlayer *voteTryer = UTIL_PlayerByIndex(entIndex);
	if( voteTryer == NULL )
		return false;// Wait, whosezwha?

	if( m_voteBlockCounter )
	{
		return false;  // voting is blocked
	}


	

	// Brock H. - TRSD - 11/01/2010
	// Limiting vote spam based on steam account ID. 
#if !defined(NO_STEAM)

	// fetch the account number of this player
	int voteCallerSteamAccount = 0;
	CTerrorPlayer *terrorPlayer = ToTerrorPlayer(voteTryer);
	if ( terrorPlayer )
	{
		CSteamID steamID;
		if ( terrorPlayer->GetSteamID(&steamID) )
		{
			voteCallerSteamAccount = steamID.GetAccountID();
		}
	}

	// see if s/he can vote
	if ( !SteamUserCanCallVote(voteCallerSteamAccount) )
	{
		// user can't vote
		SendVoteFailedMessage( voteTryer, VOTE_FAILED_RATE_EXCEEDED );
		return false;
	}

	// store it, we'll use it for tracking when the vote is completed
	m_voteCallerSteamAccount = voteCallerSteamAccount;

#endif




	// Brock H. - TRS - 01/11/2010
	// Send name person calling vote. 
	// This lets us display the caller's name in the event that the caller 
	// entity isn't available on the client. 
	char voteCallerName[64];
	if ( sv_vote_show_caller.GetBool() )
	{
		V_strncpy( voteCallerName, voteTryer->GetPlayerName(), sizeof(voteCallerName) );
	}
	else
	{
		voteCallerName[0] = 0;
	}

	
	


	for( int issueIndex = 0; issueIndex < m_potentialIssues.Count(); ++issueIndex )
	{
		CBaseIssue *currentIssue = m_potentialIssues[issueIndex];
		if( FStrEq(typeString, currentIssue->GetTypeString()) )
		{
			char errorString[MAX_CREATE_ERROR_STRING];
			errorString[0] = '\0';
			if( currentIssue->CanCallVote(entIndex, detailString, errorString) )
			{
				// Create the vote
				m_votesNo = m_votesYes = 0;
				m_activeIssueIndex = issueIndex;
				currentIssue->SetIssueDetails(detailString);
				m_entityHoldingVote = entIndex;
				if( currentIssue->IsAllyRestrictedVote() )
					m_onlyTeamToVote = GetVoterTeam( voteTryer );
				else
					m_onlyTeamToVote = TEAM_INVALID;

				m_potentialVotes = currentIssue->CountPotentialVoters();

				m_acceptingVotesTimer.Start( sv_vote_timer_duration.GetFloat() );

				CBroadcastRecipientFilter filter;
				filter.MakeReliable();

				UserMessageBegin( filter, "VoteStart" );
					WRITE_BYTE( m_onlyTeamToVote );			// move into the filter
					WRITE_BYTE( m_entityHoldingVote );
					WRITE_STRING( currentIssue->GetDisplayString() );
					WRITE_STRING( currentIssue->GetDetailsString() );
					WRITE_STRING( voteCallerName );
				MessageEnd();

				char playerDetails[CEventLog::PLAYER_LOGINFO_SIZE];
				TheLog()->FormatPlayer( voteTryer, playerDetails, sizeof( playerDetails ) );
				if ( detailString && *detailString )
				{
					UTIL_LogPrintf("%s called vote \"%s %s\"\n", playerDetails, typeString, detailString );
				}
				else
				{
					UTIL_LogPrintf("%s called vote \"%s\"\n", playerDetails, typeString );
				}

				TryCastVote(entIndex, "Yes");// Force vote holder to agree with the vote.

				currentIssue->OnVoteStarted();
				return true;
			}
			else
			{
				// Tell them why we didn't create the vote
				//ClientPrint( voteTryer, HUD_PRINTTALK, errorString );
				return false;
			}
		}
	}

	return false;
}

// for now this doesn't give a reason
void CVoteController::SendVoteFailedMessage( CBasePlayer *pVoteCaller, vote_create_failed_t reason )
{
	if ( !pVoteCaller ) 
		return;
	
	CSingleUserRecipientFilter user( pVoteCaller );
	user.MakeReliable();

	UserMessageBegin( user, "CallVoteFailed" );
		WRITE_BYTE( reason );
	MessageEnd();
}

//-----------------------------------------------------------------------------
CVoteController::TryCastVoteResult CVoteController::TryCastVote(int entIndex, const char *voteString)
{
	if( !sv_allow_votes.GetBool() )
		return CAST_FAIL_SERVER_DISABLE;

	if( entIndex > MAX_PLAYERS )
		return CAST_FAIL_SYSTEM_ERROR;

	if( m_activeIssueIndex == INVALID_ISSUE )
		return CAST_FAIL_NO_ACTIVE_ISSUE;

	if( m_executeCommandTimer.HasStarted() )
		return CAST_FAIL_VOTE_CLOSED;

	CBaseIssue *currentIssue = m_potentialIssues[m_activeIssueIndex];
	if( currentIssue->IsAllyRestrictedVote() )
	{
		CBaseEntity *voteHolder = UTIL_EntityByIndex(m_entityHoldingVote);
		CBaseEntity *voter = UTIL_EntityByIndex(entIndex);

		if( (voteHolder == NULL) || (voter == NULL) || (GetVoterTeam(voteHolder) != GetVoterTeam(voter)) )
		{
			return CAST_FAIL_TEAM_RESTRICTED;
		}
	}

	CastVote oldVote = m_votesCast[entIndex];

	if( oldVote != VOTE_UNCAST )
		return CAST_FAIL_NO_CHANGES;

	if( FStrEq( voteString, "Yes" ) )
	{
		if( oldVote == VOTE_YES )
			return CAST_FAIL_DUPLICATE;
		if( oldVote == VOTE_NO )
			m_votesNo--;

		IGameEvent *event = gameeventmanager->CreateEvent("vote_cast_yes");
		if ( event )
		{
			event->SetInt( "team", m_onlyTeamToVote );
			event->SetInt( "entityid", entIndex );
			gameeventmanager->FireEvent( event );
		}

		m_votesCast[entIndex] = VOTE_YES;
		m_votesYes++;
		CheckForEarlyVoteClose();

		CSingleUserRecipientFilter user( UTIL_PlayerByIndex(entIndex) );
		user.MakeReliable();

		UserMessageBegin( user, "VoteRegistered" );
			WRITE_BYTE( 1 );
		MessageEnd();

		return CAST_OK;
	}
	else if( FStrEq( voteString, "No" ) )
	{
		if( oldVote == VOTE_NO )
			return CAST_FAIL_DUPLICATE;
		if( oldVote == VOTE_YES )
			m_votesYes--;

		IGameEvent *event = gameeventmanager->CreateEvent("vote_cast_no");
		if ( event )
		{
			event->SetInt( "team", m_onlyTeamToVote );
			event->SetInt( "entityid", entIndex );
			gameeventmanager->FireEvent( event );
		}

		m_votesCast[entIndex] = VOTE_NO;
		m_votesNo++;
		CheckForEarlyVoteClose();

		CSingleUserRecipientFilter user( UTIL_PlayerByIndex(entIndex) );
		user.MakeReliable();

		UserMessageBegin( user, "VoteRegistered" );
			WRITE_BYTE( 0 );
		MessageEnd();

		return CAST_OK;
	}
	else
	{
		return CAST_FAIL_SYSTEM_ERROR;
	}


}

//-----------------------------------------------------------------------------
void CVoteController::VoteControllerThink()
{
	if ( !m_potentialIssues.IsValidIndex( m_activeIssueIndex ) )
	{
		SetNextThink( gpGlobals->curtime + 0.5f );
		return;
	}

	if( m_acceptingVotesTimer.HasStarted() && m_acceptingVotesTimer.IsElapsed() )
	{
		m_acceptingVotesTimer.Invalidate();
		const char *pszVoteType = m_potentialIssues[m_activeIssueIndex]->GetTypeString();
		
		bool bSpecialVotePass = false;
		bool bUseRawVoteCount = true;

		int iVoteNameLen = Q_strlen( pszVoteType );
		bool bAllTalkVote = !Q_strncmp( pszVoteType, "ChangeAllTalk", iVoteNameLen );
		bool bVersusLevelRestartVote = (TerrorGameRules()->IsVersusMode() && !Q_strncmp( pszVoteType, "RestartGame", iVoteNameLen ) );
		
		// Special vote handling for "ChangeAllTalk" since it has different voting criteria than other vote types and is also
		// different if we're enabling/disabling the vote.
		if ( bAllTalkVote || bVersusLevelRestartVote )
		{
			bUseRawVoteCount = false;
			// Determine the total number of possible votes per team and the number of yes votes per team.
			// Uncast votes are considered "yes" to be consistent with other voting behaviour.

			float survivorMaxVotes = 0, survivorVoteYes = 0, infectedMaxVotes = 0, infectedVoteYes = 0;
			int maxVotes = ARRAYSIZE(m_votesCast);
			for ( int hh = 0 ; hh < maxVotes ; ++hh )
			{
				CTerrorPlayer *player = static_cast<CTerrorPlayer *>( UTIL_PlayerByIndex( hh ) );

				// Filter out any invalid non-human connected players
				if ( !player || FNullEnt( player->edict() ) || !player->IsPlayer() || !player->IsConnected() || player->IsBot() )
					continue;
				
				// Update the active player cnt and vote cnt for the respective teams
				if ( player->GetTeamNumber() == TEAM_SURVIVOR )
				{
					++survivorMaxVotes;
					if ( m_votesCast[hh] != VOTE_NO )
					{
						++survivorVoteYes;
					}
				}
				else if ( player->GetTeamNumber() == TEAM_ZOMBIE )
				{
					++infectedMaxVotes;
					if ( m_votesCast[hh] != VOTE_NO )
					{
						++infectedVoteYes;
					}
				}
			}

			// If we have a majority of votes
			bool bHasSurvivorMajorityVoteYes = ( survivorVoteYes > (survivorMaxVotes *.5f) );
			bool bHasInfectedMajorityVoteYes = ( infectedVoteYes > (infectedMaxVotes *.5f) );
			
			if ( bVersusLevelRestartVote )
			{
				bSpecialVotePass = (bHasSurvivorMajorityVoteYes && bHasInfectedMajorityVoteYes);
			}
			else if ( bAllTalkVote )
			{
				// If we are disabling sv_alltalk, then we need one team to have simple majority.
				// If we are enabling sv_alltalk, then we need both teams to independently have simple majority.
				bSpecialVotePass = sv_alltalk.GetBool() ? (bHasSurvivorMajorityVoteYes || bHasInfectedMajorityVoteYes) : (bHasSurvivorMajorityVoteYes && bHasInfectedMajorityVoteYes);
			}
		}
		if( (m_votesYes > m_votesNo && bUseRawVoteCount) || bSpecialVotePass )
		{
			RecordVoteCallerHistory( true );

			// Vote passed
			UTIL_LogPrintf("Vote succeeded \"%s %s\"\n",
				m_potentialIssues[m_activeIssueIndex]->GetTypeString(),
				m_potentialIssues[m_activeIssueIndex]->GetDetailsString() );

			m_executeCommandTimer.Start(sv_vote_command_delay.GetFloat());
			m_potentialIssues[m_activeIssueIndex]->OnVotePassed();

			CBroadcastRecipientFilter filter;
			filter.MakeReliable();

			UserMessageBegin( filter, "VotePass" );
				WRITE_BYTE( m_onlyTeamToVote );
				WRITE_STRING( m_potentialIssues[m_activeIssueIndex]->GetVotePassedString() );
				WRITE_STRING( m_potentialIssues[m_activeIssueIndex]->GetDetailsString() );
			MessageEnd();

			CBaseEntity *voteHolder = UTIL_EntityByIndex(m_entityHoldingVote);
			CBasePlayer *voteHolderPlayer = ( voteHolder && voteHolder->IsPlayer() ) ? (CBasePlayer *)(voteHolder) : NULL;
			if( voteHolderPlayer )
			{
				voteHolderPlayer->GetLastHeldVoteTimer().Invalidate();// You can go ahead and make a new vote since yours passed.
			}

			m_resetVoteTimer.Start( 5.0 );

			CL4D_GameStats.HandleVotePassed( m_potentialIssues[m_activeIssueIndex]->GetVotePassedString() );
		}
		else
		{
			RecordVoteCallerHistory( false );
			NotifyVoteFailed();

			m_potentialIssues[m_activeIssueIndex]->OnVoteFailed();

			m_resetVoteTimer.Start( 5.0 );
		}
	}

	if( m_executeCommandTimer.HasStarted() && m_executeCommandTimer.IsElapsed() )
	{
		// Vote had already passed, and now is the time to execute the command
		m_executeCommandTimer.Invalidate();
		m_potentialIssues[m_activeIssueIndex]->ExecuteCommand();
	}

	if ( m_resetVoteTimer.HasStarted() && m_resetVoteTimer.IsElapsed() )
	{
		ResetData();
		m_resetVoteTimer.Invalidate();
	}

	SetNextThink( gpGlobals->curtime + 0.5f );

}

//-----------------------------------------------------------------------------
void CVoteController::RecordVoteCallerHistory(const bool voteResult)
{
	if ( 0 == m_voteCallerSteamAccount )	// no steam ID? Nothing to do here. 
		return;

	CallerRecord *pRecord = NULL;

	for ( int i = 0; i < m_callerRecords.Count(); ++i )
	{
		if ( m_callerRecords[i].m_voteCallerSteamAccount == m_voteCallerSteamAccount )
		{
			pRecord = &m_callerRecords[i];
			break;
		}
	}

	if ( NULL == pRecord )
	{
		const int idx = m_callerRecords.AddToTail();
		pRecord = &m_callerRecords[idx];

		pRecord->m_voteCallerSteamAccount = m_voteCallerSteamAccount;
		pRecord->m_passedThisMap = 0;
		pRecord->m_failedThisMap = 0;
	}


	pRecord->m_lastCallTime = gpGlobals->realtime;
	pRecord->m_passedThisMap += (voteResult == true);
	pRecord->m_failedThisMap += (voteResult == false);
	pRecord->m_lastIssueIndex = m_activeIssueIndex;
	pRecord->m_lastVoteResult = voteResult;

}

//-----------------------------------------------------------------------------
bool CVoteController::SteamUserCanCallVote(const int voteCallerSteamAccount)
{
	if ( 0 == voteCallerSteamAccount )	// no steam info?
		return true;					// just allow for now... 

	for ( int i = 0; i < m_callerRecords.Count(); ++i )
	{
		const CallerRecord &record = m_callerRecords[i];
		
		if ( record.m_voteCallerSteamAccount != voteCallerSteamAccount )
			continue;

		const float elapsed = gpGlobals->realtime - record.m_lastCallTime;
		if ( elapsed < sv_vote_creation_timer.GetFloat() )	// too soon?
		{
			return false;
		}

		// Person has called too many failed votes?
		if ( record.m_failedThisMap >= sv_vote_plr_map_limit.GetInt() )
		{
			// put a sock in it
			return false;
		}

	}

	return true;
}

//-----------------------------------------------------------------------------
void CVoteController::NotifyVoteFailed( void )
{
	// Vote failed
	UTIL_LogPrintf("Vote failed \"%s %s\"\n",
		m_potentialIssues[m_activeIssueIndex]->GetTypeString(),
		m_potentialIssues[m_activeIssueIndex]->GetDetailsString() );

	CBroadcastRecipientFilter filter;
	filter.MakeReliable();

	UserMessageBegin( filter, "VoteFail" );
		WRITE_BYTE( m_onlyTeamToVote );			// move into the filter
	MessageEnd();
}

//-----------------------------------------------------------------------------
void CVoteController::CheckForEarlyVoteClose()
{
	// If everybody has voted, and no required voter has been held up for any reason, then end it early.
	if( ( m_votesNo + m_votesYes ) >= m_potentialVotes )
	{
		m_acceptingVotesTimer.Start(0);// Run the timer out right now
	}
}

//-----------------------------------------------------------------------------
bool CVoteController::IsValidVoter( CBasePlayer *whom )
{
	if( whom == NULL )
		return false;
	if( !whom->IsConnected() )
		return false;
	if( whom->IsBot() )
		return false;

	return true;
}

//-----------------------------------------------------------------------------
void CVoteController::RegisterIssue(CBaseIssue *newIssue)
{
	m_potentialIssues.AddToTail(newIssue);
}

void CVoteController::ListIssues(CBasePlayer *forWhom)
{
	if( !sv_allow_votes.GetBool() )
		return;

	ClientPrint(forWhom, HUD_PRINTCONSOLE, "---Vote commands---\n");

	for( int issueIndex = 0; issueIndex < m_potentialIssues.Count(); ++issueIndex )
	{
		CBaseIssue *currentIssue = m_potentialIssues[issueIndex];
		currentIssue->ListIssueDetails(forWhom);
	}
	ClientPrint(forWhom, HUD_PRINTCONSOLE, "--- End Vote commands---\n");
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
CBaseIssue::CBaseIssue(const char *typeString)
{
	Q_strcpy(m_typeString, typeString);

	ASSERT(g_voteController);
	g_voteController->RegisterIssue(this);
}

CBaseIssue::~CBaseIssue()
{
	/*
	for( int failedIndex = 0; failedIndex < m_failedVoteDetails.Count(); ++failedIndex )
	{
		FailedVote *currentFailure = m_failedVoteDetails[failedIndex];
		delete currentFailure;
	}
	*/
}

const char *CBaseIssue::GetTypeString()
{
	return m_typeString;
}

const char *CBaseIssue::GetDetailsString()
{
	return m_detailsString;
}

void CBaseIssue::SetIssueDetails(const char *details)
{
	Q_strcpy(m_detailsString, details);
}

bool CBaseIssue::IsAllyRestrictedVote()
{
	return false;
}

const char *CBaseIssue::GetVotePassedString()
{
	return "unknown vote passed.";
}

void CBaseIssue::OnVotePassed()
{
}

void CBaseIssue::OnVoteFailed()
{
	/*
	const float now = gpGlobals->curtime;
	
	for( int failedIndex = 0; failedIndex < m_failedVoteDetails.Count(); ++failedIndex )
	{
		FailedVote *currentFailure = m_failedVoteDetails[failedIndex];
		if( now > currentFailure->m_surpressVotesUntilTime )
		{
			// Reuse this one
			currentFailure->m_surpressVotesUntilTime = now + sv_vote_failure_timer.GetFloat();
			Q_strcpy(currentFailure->m_failureDetails, m_detailsString);
			return;
		}
	}

	// Need a new entry
	FailedVote *newFailure = new FailedVote;
	m_failedVoteDetails.AddToTail(newFailure);
	newFailure->m_surpressVotesUntilTime = now + sv_vote_failure_timer.GetFloat();
	Q_strcpy(newFailure->m_failureDetails, m_detailsString);
	*/
}

bool CBaseIssue::CanTeamCallVote( int team ) const
{
	return true;
}

bool CBaseIssue::CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING])
{
	if( entIndex == -1 )
		return false;

	CBaseEntity *voteCaller = UTIL_EntityByIndex(entIndex);
	if( voteCaller && !CanTeamCallVote( GetVoterTeam(voteCaller) ) )
	{
		CTeam *team = voteCaller->GetTeam();
		if ( team )
		{
			V_snprintf( errorString, MAX_CREATE_ERROR_STRING, "The %s team cannot call this vote.", team->GetName() );
		}
		else
		{
			Q_strncpy(errorString, "Your team cannot call this vote.", MAX_CREATE_ERROR_STRING);
		}
		return false;
	}

//	float now = gpGlobals->curtime;
	/*
	for( int failedIndex = 0; failedIndex < m_failedVoteDetails.Count(); ++failedIndex )
		{
			FailedVote *currentFailure = m_failedVoteDetails[failedIndex];
			if( now < currentFailure->m_surpressVotesUntilTime  &&  FStrEq(currentFailure->m_failureDetails, details) )
			{
				Q_strncpy(errorString, "That vote has failed recently.", MAX_CREATE_ERROR_STRING);
				return false;
			}
		}*/
	




	return true;
}

int CBaseIssue::CountPotentialVoters( void )
{
	int totalPlayers = 0;

	for( int playerIndex = 1; playerIndex <= MAX_PLAYERS; ++playerIndex )
	{
		CBasePlayer *currentPlayer = UTIL_PlayerByIndex( playerIndex );
		if( g_voteController->IsValidVoter(currentPlayer) )
		{
			if ( g_voteController->CanTeamCastVote( GetVoterTeam(currentPlayer) ) )
			{
				totalPlayers++;
			}
		}
	}

	return totalPlayers;
}

//---------------------------------------------------------------------------
//---------------------------------------------------------------------------

void CBaseIssue::ListStandardNoArgCommand( CBasePlayer *forWhom, const char *issueString )
{
	ClientPrint(forWhom, HUD_PRINTCONSOLE, "callvote %s1\n", issueString);
}

void CBaseIssue::ListStandardOnCommand( CBasePlayer *forWhom, const char *issueString )
{
	ClientPrint(forWhom, HUD_PRINTCONSOLE, "callvote %s1 On\n", issueString);
}

void CBaseIssue::ListStandardOffCommand( CBasePlayer *forWhom, const char *issueString )
{
	ClientPrint(forWhom, HUD_PRINTCONSOLE, "callvote %s1 Off\n", issueString);
}

void CBaseIssue::ListStandardPlayerNameCommand( CBasePlayer *forWhom, const char *issueString )
{
	int playerIndex = 1;
	CBasePlayer *currentPlayer = NULL;
	while( playerIndex <= MAX_PLAYERS )
	{
		currentPlayer = UTIL_PlayerByIndex(playerIndex);
		if( currentPlayer && !currentPlayer->IsBot() )
		{
			ClientPrint(forWhom, HUD_PRINTCONSOLE, "callvote %s1 %s2\n", issueString, currentPlayer->GetPlayerName());
		}

		playerIndex++;
	}
}

void CBaseIssue::ListStandardMapNameCommand( CBasePlayer *forWhom, const char *issueString )
{
	// I am displeased that you cannot seem to get a list of valid maps from the server.  All of the required data and
	// methods are static to engine's host_listmaps.  So I can only put the basic command in the display, 
	// and force people to type in the map name themselves.
	ClientPrint(forWhom, HUD_PRINTCONSOLE, "callvote %s1 *mapname*\n", issueString );
}

void CBaseIssue::ListStandardIntCommand( CBasePlayer *forWhom, const char *issueString, int start, int stop )
{
	for( int loopIndex = start; loopIndex <= stop; ++loopIndex )
	{
		char buffer[MAX_COMMAND_LENGTH];
		Q_snprintf(buffer, MAX_COMMAND_LENGTH, "callvote %s %d\n", issueString, loopIndex );
		ClientPrint(forWhom, HUD_PRINTCONSOLE, buffer );
	}
}

