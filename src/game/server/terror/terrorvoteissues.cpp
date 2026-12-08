// TerrorVoteIssues.cpp
// Terror-specific things to vote on
// Copyright (c) 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "terrorvoteissues.h"
#include "terrorplayer.h"

#include "vote_controller.h"
#include "cs_gamerules.h"
#include "director.h"
#include "terror.h"
#include "transitioningplayer.h"
#include "fmtstr.h"
#include "eiface.h"
#include "terrorgamerules.h"
#include "terror/survivorbot/survivorbot.h"
#include "director_survival.h"
#include "director_versus.h"

#ifdef TERROR
#include "matchmaking/left4dead/imatchext_l4d.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieSurvivorLimit;
extern ConVar flashlight;
extern ConVar sv_alltalk;
//-----------------------------------------------------------------------------
int CBaseTerrorIssue::CountPotentialVoters( void )
{
	// We need to add the count of survivors that haven't finished being loaded to the number
	// of valid voters so the first person to load can't pass a vote by himself.

	int totalPlayers = CBaseIssue::CountPotentialVoters();	// this would be BaseClass:: but CBaseIssue is abstract

	if ( g_voteController->CanTeamCastVote( TEAM_SURVIVOR ) )
	{
		int survivorsTransitioning = 0, survivorsTransitioned = 0;
		TransitionedPlayerCount(&survivorsTransitioning, &survivorsTransitioned, TEAM_SURVIVOR);
		totalPlayers += survivorsTransitioning - survivorsTransitioned;
	}

	// this block is untested - but assume we should count the transitioning players on the other team as well.
	if ( g_voteController->CanTeamCastVote( TEAM_ZOMBIE ) )
	{
		int infectedTransitioning = 0, infectedTransitioned = 0;
		TransitionedPlayerCount(&infectedTransitioning, &infectedTransitioned, TEAM_ZOMBIE);
		totalPlayers += infectedTransitioning - infectedTransitioned;
	}

	return totalPlayers;
}

bool CBaseTerrorIssue::CanTeamCallVote( int team ) const
{
	return true;
}

int CountTransitioningPlayers( void )
{
	int survivorsTransitioning = 0, survivorsTransitioned = 0;
	TransitionedPlayerCount(&survivorsTransitioning, &survivorsTransitioned, TEAM_SURVIVOR);

	int infectedTransitioning = 0, infectedTransitioned = 0;
	TransitionedPlayerCount(&infectedTransitioning, &infectedTransitioned, TEAM_ZOMBIE);

	return ( survivorsTransitioning + infectedTransitioning );
}

bool CBaseTerrorIssue::CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING])
{
	if ( !CBaseIssue::CanCallVote(entIndex, details, errorString) )
	{
		return false;
	}

	// are there transitioning players?
	if ( CountTransitioningPlayers() > 0 )
	{
		CBasePlayer *pPlayer = UTIL_PlayerByIndex( entIndex );
		if ( pPlayer )
		{
			g_voteController->SendVoteFailedMessage( pPlayer, VOTE_FAILED_TRANSITIONING_PLAYERS );
		}
		return false;
	}

	if( IsStartSpawnOnlyVote() && (TheDirector->HasAnySurvivorLeftSafeArea() || !TheDirector->IsMissionStartMap()) )
	{
		Q_strncpy(errorString, "You can only vote on that before people leave the starting spawn area.", MAX_CREATE_ERROR_STRING);
		return false;
	}

	if ( TheDirector->IsFinaleEscapeInProgress() || TheDirector->IsFinaleWon() )
	{
		return false;
	}

	return true;
}

//-----------------------------------------------------------------------------
ConVar sv_vote_issue_change_difficulty_allowed("sv_vote_issue_change_difficulty_allowed","1",0,"Can people hold votes to change the difficulty?");
void CChangeDifficultyIssue::ExecuteCommand()
{
	static ConVarRef ZombieDifficulty( "z_difficulty" );
	ZombieDifficulty.SetValue( m_detailsString );
}

bool CChangeDifficultyIssue::CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING])
{
	if( !CBaseTerrorIssue::CanCallVote(entIndex, details, errorString) )
		return false;

	if ( !CTerrorGameRules::HasConfigurableDifficultySetting() )
	{
		return false;
	}

	if( !sv_vote_issue_change_difficulty_allowed.GetBool() )
	{
		Q_strncpy(errorString, "Server has disabled that Issue.", MAX_CREATE_ERROR_STRING);
		return false;
	}

	if ( !FStrEq( "Impossible", details ) && !FStrEq( "Normal", details ) && !FStrEq( "Hard", details ) && !FStrEq( "Easy", details ) )
	{
		Q_strncpy(errorString, "Needs arg of Easy, Normal, Hard, or Impossible.", MAX_CREATE_ERROR_STRING);
		return false;
	}

	if( FStrEq( details, GetDifficultyString( GetDifficulty() ) ) )
	{
		Q_snprintf(errorString, MAX_CREATE_ERROR_STRING, "Difficulty is already %s.", details);
		return false;
	}

	return true;
}

const char *CChangeDifficultyIssue::GetDetailsString()
{
	if ( !Q_strcmp( m_detailsString, "Easy" ) )
	{
		return "#L4D_DifficultyEasy";
	}
	else if ( !Q_strcmp( m_detailsString, "Normal" ) )
	{
		return "#L4D_DifficultyNormal";
	}
	else if ( !Q_strcmp( m_detailsString, "Hard" ) )
	{
		return "#L4D_DifficultyHard";
	}
	else if ( !Q_strcmp( m_detailsString, "Impossible" ) )
	{
		return "#L4D_DifficultyImpossible";
	}
	return "";
}

const char *CChangeDifficultyIssue::GetDisplayString()
{
	return "#L4D_vote_change_difficulty";
}

const char *CChangeDifficultyIssue::GetVotePassedString()
{
	return "#L4D_vote_passed_change_difficulty";
}

void CChangeDifficultyIssue::ListIssueDetails( CBasePlayer *forWhom )
{
	if( !sv_vote_issue_change_difficulty_allowed.GetBool() )
		return;

	char buffer[MAX_COMMAND_LENGTH];
	Q_snprintf(buffer, MAX_COMMAND_LENGTH, "callvote %s Impossible\n", GetTypeString() );
	ClientPrint(forWhom, HUD_PRINTCONSOLE, buffer );

	Q_snprintf(buffer, MAX_COMMAND_LENGTH, "callvote %s Expert\n", GetTypeString() );
	ClientPrint(forWhom, HUD_PRINTCONSOLE, buffer );

	Q_snprintf(buffer, MAX_COMMAND_LENGTH, "callvote %s Hard\n", GetTypeString() );
	ClientPrint(forWhom, HUD_PRINTCONSOLE, buffer );

	Q_snprintf(buffer, MAX_COMMAND_LENGTH, "callvote %s Normal\n", GetTypeString() );
	ClientPrint(forWhom, HUD_PRINTCONSOLE, buffer );
}

//-----------------------------------------------------------------------------
ConVar sv_vote_issue_restart_game_allowed("sv_vote_issue_restart_game_allowed","1",0,"Can people hold votes to restart the game?");
void CRestartGameIssue::ExecuteCommand()
{
	if ( CTerrorGameRules::IsSurvivalMode() )
	{
		// restart the level
		TheDirector->GetSurvivalMode()->VoteRestartSurvivalRound();
		return;
	}

	if ( CTerrorGameRules::IsVersusMode() )
	{
		// restart the round
		TheDirector->GetVersusMode()->VoteRestartVersusLevel();
		return;
	}

	// Try to load the first map in the campaign,
	// regardless of where we started when we left the lobby
	const char *levelName = STRING(gpGlobals->mapname);

	if ( !CTerrorGameRules::IsSingleChapterMode() )
	{
		if ( KeyValues *pFirstMap = CTerrorGameRules::GetMissionFirstMap() )
		{
			levelName = pFirstMap->GetString( "map", levelName );
		}
	}
	
	TheDirector->RestartScenarioFromVote( levelName );
}

bool CRestartGameIssue::CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING])
{
	if( !CBaseTerrorIssue::CanCallVote(entIndex, details, errorString) )
		return false;

	if( !sv_vote_issue_restart_game_allowed.GetBool() )
	{
		Q_strncpy(errorString, "Server has disabled that Issue.", MAX_CREATE_ERROR_STRING);
		return false;
	}

	if ( CTerrorGameRules::IsScavengeMode() )
		return false;

	return true;
}

const char *CRestartGameIssue::GetDisplayString()
{
	if ( CTerrorGameRules::IsVersusMode() )
	{
		return "#L4D_vote_versus_level_restart";
	}	
	else if ( CTerrorGameRules::IsSurvivalMode() )
	{
		return "#L4D_vote_restart_chapter";
	}

	return "#L4D_vote_restart_game";
}

const char *CRestartGameIssue::GetVotePassedString()
{
	if ( CTerrorGameRules::IsVersusMode() )
	{
		return "#L4D_vote_passed_versus_level_restart";
	}	
	else if ( CTerrorGameRules::IsSurvivalMode() )
	{
		return "#L4D_vote_passed_restart_chapter";
	}

	return "#L4D_vote_passed_restart_game";
}

void CRestartGameIssue::ListIssueDetails( CBasePlayer *forWhom )
{
	if( !sv_vote_issue_restart_game_allowed.GetBool() )
		return;

	ListStandardNoArgCommand(forWhom, GetTypeString());
}


//-----------------------------------------------------------------------------
void CReturnToLobbyIssue::ExecuteCommand()
{
	if ( CTerrorGameRules::IsCoopMode() )
	{
		TheDirector->StartScenarioExit();
	}
	else
	{
		// exit right away to avoid our scenario exit timer getting stomped by a round restart
		TheDirector->FinishScenarioExit();	
	}
}

bool CReturnToLobbyIssue::CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING])
{
	if( !CBaseTerrorIssue::CanCallVote(entIndex, details, errorString) )
		return false;

	return true;
}

const char *CReturnToLobbyIssue::GetDisplayString()
{
	return "#L4D_vote_return_to_lobby";
}

const char *CReturnToLobbyIssue::GetVotePassedString()
{
	return "#L4D_vote_passed_return_to_lobby";
}

void CReturnToLobbyIssue::ListIssueDetails( CBasePlayer *forWhom )
{
	ListStandardNoArgCommand(forWhom, GetTypeString());
}

//-----------------------------------------------------------------------------
ConVar sv_vote_issue_kick_allowed("sv_vote_issue_kick_allowed","1",0,"Can people hold votes to kick players from the server?");

ConVar sv_vote_kick_ban_duration("sv_vote_kick_ban_duration", "5", 0, "How long should a kick vote ban someone from the server? (in minutes)");

void CKickIssue::ExecuteCommand()
{
	CTerrorPlayer *subject = NULL;	
	FindPlayerFromDetails(m_detailsString, &subject);

	if( subject )
	{
		// Check the cached value of player crashed state
		if ( ( sv_vote_kick_ban_duration.GetInt() > 0 ) && !m_bPlayerCrashed )
		{
			// don't roll the kick command into this, it will fail on a lan, where kickid will go through
			engine->ServerCommand( CFmtStr( "banid %d %d;", sv_vote_kick_ban_duration.GetInt(), subject->GetUserID() ) );
		}

		engine->ServerCommand( CFmtStr( "kickid %d You have been voted off;", subject->GetUserID() ) );
	}	
	else if ( m_szNetworkID[0] != 0 )	// if they disconnected during the vote process, ban them with the network ID
	{
		if ( ( sv_vote_kick_ban_duration.GetInt() > 0 ) && !m_bPlayerCrashed )
		{
			engine->ServerCommand( CFmtStr( "banid %d %s;", sv_vote_kick_ban_duration.GetInt(), m_szNetworkID ) );
		}
	}
	
}

bool CKickIssue::CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING])
{
	if( !CBaseIssue::CanCallVote(entIndex, details, errorString) )
		return false;

	if( !sv_vote_issue_kick_allowed.GetBool() )
	{
		Q_strncpy(errorString, "Server has disabled that Issue.", MAX_CREATE_ERROR_STRING);
		return false;
	}

	CTerrorPlayer *subject = NULL;
	FindPlayerFromDetails(details, &subject);

	CBaseEntity *voteCaller = UTIL_EntityByIndex(entIndex);

	if ( !subject )
	{
		Q_strncpy(errorString, "Requires valid player.", MAX_CREATE_ERROR_STRING);
		return false;
	}

	if ( voteCaller )
	{
		int subjectTeam = TEAM_UNASSIGNED;
		if ( subject )
		{
			subjectTeam = subject->GetTeamNumber();
		}

		// TEAM_SPECTATOR players cannot kick TEAM_ZOMBIE players
		// TEAM_ZOMBIE players cannot kick TEAM_SPECTATOR or TEAM_SURVIVOR
		bool bCanKickVote = true;

		if ( voteCaller->GetTeamNumber() == TEAM_ZOMBIE )
		{
			bCanKickVote = ( subjectTeam == TEAM_ZOMBIE );
		}
		else
		{
			// player is idle or spectator, they can kick survivors only
			bCanKickVote = ( subjectTeam == TEAM_SURVIVOR || subjectTeam == TEAM_SPECTATOR );
		}
		
		if ( subject )
		{
			// not allowed to kick our splitscreen partner
			if ( subject->IsSplitScreenPartner( ToBasePlayer(voteCaller) ) )
				return false;

			// not allowed to kick the listen server host
			if ( !engine->IsDedicatedServer() )
			{
				if ( subject->entindex() == 1 )
					return false;
				CBasePlayer *pSplitScreenOwner = subject->GetSplitScreenPlayerOwner();
				if ( pSplitScreenOwner && ( pSplitScreenOwner->entindex() == 1 ) )
					return false;
			}
		}

		if ( !bCanKickVote )
		{
			// Can't initiate a vote to kick a player on the other team
			return false;
		}
	}


	return true;
}

 void CKickIssue::OnVoteStarted( void )
 {
	 CTerrorPlayer *subject = NULL;
	 FindPlayerFromDetails(	m_detailsString, &subject );
	 

	 // Auto vote 'No' for the person being kicked unless they are idle
	 // NOTE: Subtle. There's a problem with IsAwayFromKeyboard where if a player
	 // has idled and is taken over by a bot, IsAwayFromKeyboard will return false
	 // because the camera controller that takes over when idling will spoof 
	 // input messages, making it impossible to know if the player is moving his
	 // joystick or not. Being on TEAM_SPECTATOR, however, means you're idling,
	 // so we don't want to autovote NO if they are on team spectator
	 if ( subject && !subject->IsAwayFromKeyboard() && ( subject->GetTeamNumber() != TEAM_SPECTATOR ) )
	 {
		 g_voteController->TryCastVote( subject->entindex(), "No" );
	 }

	 // Also when the vote starts, figure out if the player should not be banned
	 // if the player is crashed/hung. Need to perform the check here instead of
	 // inside Execute to prevent cheaters quitting before the vote finishes and
	 // not getting banned.
	 m_bPlayerCrashed = false;
	 m_szNetworkID[0] = 0;
	 if ( subject )
	 {
		 INetChannelInfo *pNetChanInfo = engine->GetPlayerNetInfo( subject->entindex() );
		 if ( !pNetChanInfo || pNetChanInfo->IsTimingOut() )
		 {
			 // don't ban the player
			 DevMsg( "Will not ban kicked player: net channel was idle for %.2f sec.\n", pNetChanInfo ? pNetChanInfo->GetTimeSinceLastReceived() : 0.0f );
			 m_bPlayerCrashed = true;
		 }
		 else
		 {
			 // save the ID so they we can ban them even if they disconnect during the vote process
			 V_strncpy( m_szNetworkID, subject->GetNetworkIDString(), sizeof(m_szNetworkID) );
		 }
	 }
	 
 }

const char *CKickIssue::GetDisplayString()
{
	return "#L4D_vote_kick_player";
}

const char *CKickIssue::GetVotePassedString()
{
	return "#L4D_vote_passed_kick_player";
}

const char *CKickIssue::GetDetailsString()
{
	int iUserID = atoi( m_detailsString );

	CBasePlayer *pPlayer = UTIL_PlayerByUserId( iUserID );
	if ( pPlayer )
	{
		return pPlayer->GetPlayerName();
	}
	else
	{
		return "unnamed";
	}
}

void CKickIssue::FindPlayerFromDetails(const char *details, CTerrorPlayer **subject/*, CTransitioningPlayer **transitioningSubject*/ )
{
	int userID = atoi( details );

	if ( userID >= 0 )
	{
		if( subject )
		{
			*subject = ToTerrorPlayer(UTIL_PlayerByUserId(userID));
		}
	}
}

void CKickIssue::ListIssueDetails( CBasePlayer *forWhom )
{
	char buffer[MAX_COMMAND_LENGTH];
	Q_snprintf(buffer, MAX_COMMAND_LENGTH, "callvote %s <userID>\n", GetTypeString() );
	ClientPrint(forWhom, HUD_PRINTCONSOLE, buffer );
}

//-----------------------------------------------------------------------------
ConVar sv_vote_issue_change_mission_allowed("sv_vote_issue_change_mission_allowed","1",0,"Can people hold votes to change missions?");
void CChangeMissionIssue::ExecuteCommand()
{
	TheDirector->OnChangeMissionVote( m_detailsString );
}

bool CChangeMissionIssue::CanTeamCallVote( int team ) const
{
	return true;
}

bool CChangeMissionIssue::CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING])
{
	if( !CBaseTerrorIssue::CanCallVote(entIndex, details, errorString) )
		return false;

	if ( CTerrorGameRules::IsSurvivalMode() || CTerrorGameRules::IsScavengeMode() )
	{
		return false;
	}

	if( !sv_vote_issue_change_mission_allowed.GetBool() )
	{
		Q_strncpy(errorString, "Server has disabled that Issue.", MAX_CREATE_ERROR_STRING);
		return false;
	}	

	if( !CBaseTerrorIssue::CanCallVote(entIndex, details, errorString) )
		return false;

	KeyValues *pGameDetails = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( NULL );
	KeyValues::AutoDelete autodelete_pGameDetails( pGameDetails );

	if ( !pGameDetails )
		return false;

	pGameDetails->SetString( "Game/campaign", details );
	pGameDetails->SetInt( "Game/chapter", 1 );

	KeyValues *pChapterInfo = g_pMatchExtL4D->GetMapInfo( pGameDetails );
	if ( !pChapterInfo )
	{
		Q_strncpy(errorString, "Not a valid mission.", MAX_CREATE_ERROR_STRING);
		return false;
	}

	return true;
}

const char *CChangeMissionIssue::GetDisplayString()
{
	return "#L4D_vote_mission_change";
}

const char *CChangeMissionIssue::GetVotePassedString()
{
	return "#L4D_vote_passed_mission_change";
}

const char *CChangeMissionIssue::GetDetailsString()
{
	KeyValues *pGameDetails = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( NULL );
	KeyValues::AutoDelete autodelete_pGameDetails( pGameDetails );

	if ( !pGameDetails )
		return m_detailsString;

	pGameDetails->SetString( "Game/campaign", m_detailsString );
	pGameDetails->SetInt( "Game/chapter", 1 );

	KeyValues *pMissionInfo = NULL;
	KeyValues *pChapterInfo = g_pMatchExtL4D->GetMapInfo( pGameDetails, &pMissionInfo );
	if ( !pChapterInfo )
		return m_detailsString;

	return pMissionInfo->GetString( "DisplayTitle" );
}

void CChangeMissionIssue::ListIssueDetails( CBasePlayer *forWhom )
{
	if( !sv_vote_issue_change_mission_allowed.GetBool() )
		return;

	ListStandardNoArgCommand(forWhom, GetTypeString());
}

//-----------------------------------------------------------------------------
void CChangeChapterIssue::ExecuteCommand()
{
	TheDirector->OnChangeChapterVote( m_detailsString );
}

bool CChangeChapterIssue::CanCallVote( int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING] )
{
	if( !CBaseTerrorIssue::CanCallVote( entIndex, details, errorString ) )
		return false;

	if ( !CTerrorGameRules::IsSurvivalMode() && !CTerrorGameRules::IsScavengeMode() )
	{
		return false;
	}

	if( !CBaseTerrorIssue::CanCallVote(entIndex, details, errorString) )
		return false;

	KeyValues *pGameSettings = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( NULL );
	KeyValues::AutoDelete autodelete_pGameSettings( pGameSettings );

	if ( g_pMatchExtL4D->GetMapInfoByBspName( pGameSettings, details ) )
		return true;

	Q_strncpy( errorString, "Not a valid chapter context.", MAX_CREATE_ERROR_STRING );
	return false;
}

const char *CChangeChapterIssue::GetDisplayString( void )
{
	return "#L4D_vote_chapter_change";
}

const char *CChangeChapterIssue::GetVotePassedString( void )
{
	return "#L4D_vote_passed_chapter_change";
}

const char *CChangeChapterIssue::GetDetailsString( void )
{
	KeyValues *pGameSettings = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( NULL );
	KeyValues::AutoDelete autodelete_pGameSettings( pGameSettings );

	if ( KeyValues *pMapInfo = g_pMatchExtL4D->GetMapInfoByBspName( pGameSettings, m_detailsString ) )
	{
		return pMapInfo->GetString( "DisplayName" );
	}

	return m_detailsString;
}

void CChangeChapterIssue::ListIssueDetails( CBasePlayer *forWhom )
{
	ListStandardNoArgCommand( forWhom, GetTypeString() );
}

//-----------------------------------------------------------------------------
void CChangeAllTalkIssue::ExecuteCommand()
{
	sv_alltalk.SetValue( !sv_alltalk.GetBool() );
}

bool CChangeAllTalkIssue::CanCallVote(int entIndex, const char *details, char errorString[MAX_CREATE_ERROR_STRING])
{
	if( !CBaseTerrorIssue::CanCallVote(entIndex, details, errorString) )
		return false;

	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		return true;
	}

	return false;
}

const char *CChangeAllTalkIssue::GetDetailsString()
{
	return sv_alltalk.GetBool() ? "#L4D_vote_alltalk_disable": "#L4D_vote_alltalk_enable";
}

const char *CChangeAllTalkIssue::GetDisplayString( void )
{
	return "#L4D_vote_alltalk_change";
}

const char *CChangeAllTalkIssue::GetVotePassedString( void )
{
	return "#L4D_vote_passed_alltalk_change";
}

void CChangeAllTalkIssue::ListIssueDetails( CBasePlayer *forWhom )
{
	char buffer[MAX_COMMAND_LENGTH];
	Q_snprintf(buffer, MAX_COMMAND_LENGTH, "callvote %s\n", GetTypeString() );
	ClientPrint(forWhom, HUD_PRINTCONSOLE, buffer );
}