//====== Copyright © 1996-2006, Valve Corporation, All rights reserved. =======//
//
// Purpose: This is for the SteamWorks gamestats system and will eventually replace "gamestats".
//
//=============================================================================//
#ifndef STEAMWORKS_GAMESTATS_H
#define STEAMWORKS_GAMESTATS_H
#ifdef _WIN32
#pragma once
#endif

#include "igamesystem.h"
#include "gameeventlistener.h"

#include "steam/steam_api.h"
#ifndef	_X360
// This is for the new steamworks gamestats interface
#include "steam/isteamgamestats.h"
#ifdef CLIENT_DLL
#include "matchmaking/imatchframework.h"
#endif
#endif

#include "utlvector.h"


//-----------------------------------------------------------------------------
// Purpose: Describes the exit condition for the session
//-----------------------------------------------------------------------------
enum EGameStatsExitType
{
	k_EGameStatsExitDefaultValue		= 0,		// default value. Any map transition that occurs with m_ExitCode set to any value other than this will trigger submission of stats
	k_EGameStatsExitUnknown				= 1,		// unknown exit code
	k_EGameStatsExitFinishedMission		= 2,		// user has finished the campaign
	k_EGameStatsExitVoteChangeMission	= 3,		// user has voted to change the campaign
	k_EGameStatsExitVoteReturnToLobby	= 4,		// user has voted to return to lobby
	k_EGameStatsExitVoteKicked			= 5,		// user has kicked
	k_EGameStatsExitReturnToMainMenu	= 6,		// user choose to return to main menu
	k_EGameStatsExitNoHumanPlayers		= 7,		// Not enough human players in game
};

//-----------------------------------------------------------------------------
// Purpose: Describes the reason for being killed
//-----------------------------------------------------------------------------
enum EGameDeathReasons
{
	k_EGameDeathUnkown					= 0,		// default value. Any map transition that occurs with m_ExitCode set to any value other than this will trigger submission of stats
	k_EGameDeathKilledByInfected		= 1,		// default value. Any map transition that occurs with m_ExitCode set to any value other than this will trigger submission of stats
	k_EGameDeathKilledBySurvivor		= 2,		// default value. Any map transition that occurs with m_ExitCode set to any value other than this will trigger submission of stats
	k_EGameDeathKilledByWorld			= 3,		// default value. Any map transition that occurs with m_ExitCode set to any value other than this will trigger submission of stats
};

typedef CUtlVector< KeyValues* > KeyValueStatList;


#if defined(CLIENT_DLL) && !defined(_X360)
//-------------------------------------------------------------------------------------------------
/**
*	Purpose:	Encapsulates all the match making data. 
*/
struct C_MakingMakingStats
{
	void	Clear( void )
	{
		m_bTeamGame = m_bPrivateGame = m_bGroupServer = m_bWasInvited = m_bIsLobbyLeader = false;
		m_LobbyEnterTime = m_LobbyExitTime = 0;
		m_ulInvitedIDLobby = m_ulMyXuid = 0;
		m_iFriendCnt = m_iSkill = 0;
		m_szSearchType[0] = 0;
		m_szServerType[0] = 0;	
		m_szServerName[0] = 0;
	}
	
	// We can't clear the invites in the traditional clear (which gets called when match making starts) because
	// invites can occur before the match making starts
	void	ClearInvites( void )
	{
		m_InvitedLobbyID.Purge();
	}

	bool	m_bTeamGame;
	bool	m_bPrivateGame;
	bool	m_bGroupServer;
	bool	m_bWasInvited;
	bool	m_bIsLobbyLeader;
	time_t	m_LobbyEnterTime;
	time_t	m_LobbyExitTime;
	char	m_szSearchType[32];
	char	m_szServerType[32];
	char	m_szServerName[128];
	uint64	m_ulInvitedIDLobby;
	int		m_iFriendCnt;
	int		m_iSkill;
	uint64	m_ulMyXuid;
	CUtlVector< uint64 > m_InvitedLobbyID;
};
#endif

//used to drive most of the game stat event handlers as well as track basic stats under the hood of CBaseGameStats
class CSteamWorksGameStatsUploader : public CAutoGameSystem, public CGameEventListener
#if defined(CLIENT_DLL) && !defined(_X360)
	, public IMatchEventsSink
#endif
{
public:
#ifdef	CLIENT_DLL
#ifndef	_X360
#ifndef	NO_STEAM
	STEAM_CALLBACK_MANUAL( CSteamWorksGameStatsUploader, Steam_OnSteamGameStatsIssued_Client, GameStatsSessionIssued_t, m_CallbackSteamSessionInfoIssued_Client );
	STEAM_CALLBACK_MANUAL( CSteamWorksGameStatsUploader, Steam_OnSteamGameStatsClosed_Client, GameStatsSessionClosed_t, m_CallbackSteamSessionInfoClosed_Client );	
	STEAM_CALLBACK_MANUAL( CSteamWorksGameStatsUploader, Steam_OnJoinLobby, LobbyEnter_t, m_CallbackSteamOnJoinLobby );
	STEAM_CALLBACK_MANUAL( CSteamWorksGameStatsUploader, Steam_OnInvitedLobby, GameLobbyJoinRequested_t, m_CallbackSteamOnInvitedLobby );
#endif
#endif
	// Called before rendering
	virtual void PreRender() {}

	// Gets called each frame
	virtual void Update( float frametime ) {}

	// Called after rendering
	virtual void PostRender() {}

	virtual void FireGameEventClient( IGameEvent *event );
	void		AddClientPerfData( KeyValues *pKV );
	int			GetFriendCountInGame();
	void		SetServerSessionID( uint64 serverID );
#endif

#ifdef	GAME_DLL
#ifndef	_X360
#ifndef	NO_STEAM
	STEAM_GAMESERVER_CALLBACK( CSteamWorksGameStatsUploader, Steam_OnSteamGameStatsIssued_Server, GameStatsSessionIssued_t, m_CallbackSteamSessionInfoIssued_Server );
	STEAM_GAMESERVER_CALLBACK( CSteamWorksGameStatsUploader, Steam_OnSteamGameStatsClosed_Server, GameStatsSessionClosed_t, m_CallbackSteamSessionInfoClosed_Server );	
#endif
#endif
	// Called each frame before entities think
	virtual void FrameUpdatePreEntityThink() {}
	// called after entities think
	virtual void FrameUpdatePostEntityThink() {}
	virtual void PreClientUpdate() {}
	virtual void FireGameEventServer( IGameEvent *event );
#endif

	// This will end the games "session"
	void SendSessionStats();

	void SetExitStatus( EGameStatsExitType status );
	
	bool IsCollectingDetails() { return m_bCollectingDetails; }
	bool IsCollectingAnyData() { return m_bCollectingAny; }

	CSteamWorksGameStatsUploader();

	// Init, shutdown
	// return true on success. false to abort DLL init!
	virtual bool Init();
	virtual void PostInit() {}
	virtual void Shutdown();

	// Level init, shutdown
	virtual void LevelInitPreEntity() {}
	virtual void LevelInitPostEntity();
	virtual void LevelShutdownPreEntity() {}
	virtual void LevelShutdownPostEntity() {}

	virtual void OnSave() {}
	virtual void OnRestore() {}
	virtual void SafeRemoveIfDesired() {}

	virtual bool IsPerFrame() { return true; }

	virtual void FireGameEvent( IGameEvent *event );
	EResult		AddStatsForUpload( KeyValues *pKV );
	time_t		GetTimeSinceEpoch();

private:

	void		Reset();
	bool		VerifyInterface();
	int			GetHumanCountInGame();
#ifndef	_X360
	EResult		InitializeSystem();
	bool		AccessToSteamAPI();
	EResult		WriteIntToTable( const int value, uint64 iTableID, const char *pzRow );
	EResult		WriteInt64ToTable( const uint64 value, uint64 iTableID, const char *pzRow );
	EResult		WriteFloatToTable( const float value, uint64 iTableID, const char *pzRow );
	EResult		WriteStringToTable( const char *pzValue, uint64 iTableID, const char *pzRow );
	ISteamGameStats* GetInterface( void );	
	EResult		ParseKeyValuesAndSendStats( KeyValues *pKV );

	ISteamGameStats*	m_SteamWorksInterface;
#endif
	

	EGameStatsExitType	m_ExitCode;

	uint64				m_UserID;
	uint32				m_iAppID;
	char				m_pzServerIP[MAX_PATH];
	char				m_pzMapStart[MAX_PATH];
	char				m_pzHostName[MAX_PATH];
	uint64				m_SessionID;
	bool				m_bCollectingAny;
	bool				m_bCollectingDetails;
	RTime32				m_StartTime;
	RTime32				m_EndTime;
	int					m_HumanCntInGame;
	int					m_FriendCntInGame;

	bool				m_RequestingInterface;
	bool				m_UploadedStats;

	KeyValueStatList	m_StatsToSend;

#ifdef CLIENT_DLL
	uint64				m_ServerSessionID;
#endif

#if defined(CLIENT_DLL) && !defined(_X360)
	C_MakingMakingStats	m_MatchMakingStats;
	void UpdateIsLobbyLeader( void );
	void AddMatchMakingStats( void );
public:
	virtual void OnEvent( KeyValues *pEvent );
#endif
};

CSteamWorksGameStatsUploader& GetSteamWorksSGameStatsUploader();

#endif // STEAMWORKS_GAMESTATS_H
