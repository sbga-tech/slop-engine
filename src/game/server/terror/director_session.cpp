// Director.cpp
// Drama manager for Terror
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "fmtstr.h"
#include "team.h"
#include "physobj.h"
#include "tier0/vprof.h"

#include "vscript_server.h"
#include "engine/ienginetrace.h"
#include "terror.h"
#include "playerspawn.h"
#include "terrornav.h"
#include "director.h"
#include "terrorgamerules.h"
#include "zombiemanager.h"
#include "terrorfunctorutils.h"
#include "changelevel.h"
#include "checkpoint.h"
#include "game.h"
#include "utlbuffer.h"
#include "nextbotmanager.h"
#include "nextbot.h"
#include "zombiebot/infected/infected.h"
#include "nextbotmanager.h"
#include "eventlog.h"
#include "itemweaponspawn.h"
#include "survivorposition.h"
#include "playerreport.h"
#include "weapons/firstaidkit.h"
#include "datacache/imdlcache.h"
#include "music.h"
#include "zombiebot/witch/witch.h"
#include "zombieplayerbot/tank/tank.h"
#include "terrorpanels.h"
#include "bot_util.h"
#include "shared_util.h"
#include "itemweaponspawn.h"
#include "mapinfo.h"
#include "world.h"
#include "tier0/icommandline.h"
#include "itemweaponspawn.h"

#include "survivorbot/survivorbot.h"
#include "ai_speechqueue.h"
#include "playercollector.h"
#include "l4d_gamestats.h"
#include "inforemarkable.h"
#include "basepropdoor.h"
#include "doors.h"
#include "escaperoute.h"

#include "director_tuning_base_script_nut.h"

#include "matchmaking/imatchframework.h"
#include "matchmaking/left4dead/imatchext_l4d.h"

#include "eventqueue.h" // for director journal 

#include "director_tactical.h"
#include "director_itemmanager.h"
#include "director_music.h"
#include "director_session.h"
#include "director_scavenge.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar DirectorMinStartPlayers;
extern ConVar DirectorReadyDuration;
extern ConVar director_test_loop;

ConVar DirectorUnfreezeTime( "director_unfreeze_time", "55", FCVAR_CHEAT, "Duration (in seconds) to wait to unfreeze a team after the first player has connected" );

extern void AddDebugTextLine( float x, float y, int line, const char *text, int r, int g, int b, int a, float deltaT );

//--------------------------------------------------------------------------------------------------------
CDirectorSessionManager::CDirectorSessionManager()
{
	m_bAllowBotTakeover = true;
	m_createdTransitioningPlayers = true;
	m_bRecentPlayerDisconnect = false;
	m_isLowViolenceClientConnected = false;
}

void CDirectorSessionManager::Reset( void )
{
	SetAllowBotTakeover( true );

	m_teamReadyCountdown.Invalidate();

	// Freeze the team when starting campaigns so the intro doesn't start until everyone connects
	m_isTeamFrozen = ( DirectorMinStartPlayers.GetInt() > 0 ) && !GetOuter()->IsBackgroundMap() && ( GetOuter()->IsMissionStartMap() || !GetOuter()->IsTransitioned() || CTerrorGameRules::IsScavengeMode() ) && m_fullyConnectedUserIDs.Count() == 0;
	DevMsg( "[INTROS] Team %s\n", m_isTeamFrozen ? "is frozen" : "is NOT frozen" );
	if ( !m_isTeamFrozen )
	{
		if ( DirectorMinStartPlayers.GetInt() <= 0 )
		{
			DevMsg( "[INTROS] Min start players is %d\n", DirectorMinStartPlayers.GetInt() );
		}
		if ( m_fullyConnectedUserIDs.Count() != 0 )
		{
			DevMsg( "[INTROS] Players already connected, we're restarting on the same map\n" );
		}
		if ( GetOuter()->IsBackgroundMap() )
		{
			DevMsg( "[INTROS] It's the background map\n" );
		}
		if ( GetOuter()->IsTransitioned() && !GetOuter()->IsMissionStartMap() )
		{
			DevMsg( "[INTROS] We've transitioned and this isn't the mission start map\n" );
		}
	}
	m_flTeamUnfreezeTime = 0;
	m_flForceUnfreezeTime = 0;

	m_isTeamReady = ( DirectorReadyDuration.GetFloat() <= 0.0f && !m_isTeamFrozen );
}

void CDirectorSessionManager::UpdateTeamReadiness( void )
{
	if ( GetOuter()->IsPlayingIntro() )
		return;

	if ( !GetOuter()->GetScavengeMode()->ShouldUpdateTeamReadiness() )
		return;

	if ( m_isTeamReady )
		return;

	if ( m_teamReadyCountdown.HasStarted() && !m_isTeamFrozen )
	{
		// All survivors are present - give them time to equip
		if ( m_teamReadyCountdown.IsElapsed() ||
			nav_edit.GetBool() ||
			!DirectorReadyDuration.GetBool() ||
			TheDirector->IsMissionStartMap() )
		{
			m_isTeamReady = true;
			((CDirector *)GetOuter())->OnTeamsReady();
			return;
		}
		else
		{
			// Check if all players are present yet
			int totalPlayers;
			int transitionedPlayers;
			TransitionedPlayerCount( &totalPlayers, &transitionedPlayers, TEAM_SURVIVOR );
			if ( totalPlayers >= transitionedPlayers )
			{
				// In Versus mode, we wait for the zombies too
				bool bReady = true;
				if ( CTerrorGameRules::HasPlayerControlledZombies() )
				{
					TransitionedPlayerCount( &totalPlayers, &transitionedPlayers, TEAM_ZOMBIE );
					bReady = ( totalPlayers > 0 && totalPlayers >= transitionedPlayers );
				}

				if ( bReady )
				{
					// Everybody's in - let's go!
					m_teamReadyCountdown.Start( 0.f );
				}
			}
		}
	}
	else if ( TheDirector->IsAllBotGame() )
	{
		m_teamReadyCountdown.Start( 0.f );
	}
	else
	{
		// Countdown starts when a human is present
		if ( UTIL_HumansOnTeam( TEAM_SURVIVOR ) == 0 && UTIL_HumansOnTeam( TEAM_ZOMBIE ) == 0 )
			return;

		// Game can start when the survivor team is full
		if( GetOuter()->GetActivePlayerCount( TEAM_SURVIVOR, CDirector::ALL_PLAYERS ) == NUM_SURVIVOR_CHARACTERS )
		{
			m_teamReadyCountdown.Start( 0.f );
		}
		else
		{
			m_teamReadyCountdown.Start( DirectorReadyDuration.GetFloat() );

// 			CShowViewportPanel showPanel( TEAM_ANY, PANEL_READY_COUNTDOWN, true );
// 			ForEachTerrorPlayer( showPanel );		
		}
	}
}


bool CDirectorSessionManager::IsWaitingForTeamReady( void ) const
{
	return !m_isTeamReady;
}


//--------------------------------------------------------------------------------------------------------
int CDirectorSessionManager::GetTimeUntilTeamReady( void ) const
{
	if ( m_isTeamReady )
	{
		return 0;
	}

	return m_teamReadyCountdown.GetRemainingTime();
}

void CDirectorSessionManager::BeginTeamReadyCountdown( float countdown )
{
	if ( !m_isTeamReady )
	{
		m_teamReadyCountdown.Start( 0.f );
	}
}


//--------------------------------------------------------------------------------------------------------
void CDirectorSessionManager::UnfreezeTeam()
{
	PlayerCollector players( TEAM_ANY, PlayerCollector::ALIVE | PlayerCollector::DEAD | PlayerCollector::GHOST );
	ForEachPlayer( players );

	// unlock players and unfreeze the team
	for ( int i=0; i< players.m_playerVector.Count(); ++i )
	{
		CTerrorPlayer *player = players.m_playerVector[i];
		player->UnlockPlayer();
		player->ShowViewPortPanel( PANEL_LOBBY, false );

		if ( !CTerrorGameRules::HasPlayerControlledZombies() )
		{
			m_teamReadyCountdown.Start( 0.f );
		}
	}			

	// Tell the intro to start playing
	OnGameplayStart();

	CReliableBroadcastRecipientFilter filter;
	UserMessageBegin( filter, "AllPlayersConnectedGameStarting" );
	MessageEnd();
}


//--------------------------------------------------------------------------------------------------------
bool CDirectorSessionManager::MapAllowsPlayers( void ) const
{
	if( IsX360() )
	{
		return ! engine->IsLevelMainMenuBackground();
	}
	return true;
}


void CDirectorSessionManager::FillRemainingSurvivorTeamSlotsWithBots()
{
	CTeam *survivors = GetGlobalTeam( TEAM_SURVIVOR );
	if ( survivors && survivors->GetNumPlayers() < NUM_SURVIVOR_CHARACTERS )
	{
		// add extra bots
		int botsToAdd = NUM_SURVIVOR_CHARACTERS - survivors->GetNumPlayers();
		for ( int i=0; i<botsToAdd; ++i )
		{
			GetOuter()->AddSurvivorBot( INVALID_SURVIVOR_CHARACTER );
		}
	}
}


void CDirectorSessionManager::UpdateNewPlayers( void )
{
	if ( m_isTeamFrozen )
		return;

	// If we're running the test loop on a dedicated server, then we should let it
	// run even if no human players have connected yet.
	if ( director_test_loop.GetInt() > 0 && engine->IsDedicatedServer() )
		FillRemainingSurvivorTeamSlotsWithBots();

	// Don't start restoring players until at least one human has connected
	if ( m_newPlayers.Count() == 0 )
		return;

	if ( !m_createdTransitioningPlayers && gpGlobals->curtime > 1.0f )
	{
		m_createdTransitioningPlayers = true;
		CreateInfoTransitioningPlayers();
	}

	for ( ; m_newPlayers.Count(); m_newPlayers.Remove(0) )
	{
		DirectorNewPlayerType_t &data = m_newPlayers[0];
		if ( !data.player.Get() || data.player->GetTeamNumber() > TEAM_UNASSIGNED )
			continue;

		GetOuter()->JoinNewPlayer( data );

		// This cannot happen until at least one player has been spawned. In the listen server case,
		// the first player to spawn must be the listen server host or many things will break.
		if ( !TheDirector->NoSurvivorBots() )
		{
			FillRemainingSurvivorTeamSlotsWithBots();
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CDirectorSessionManager::UpdateDisconnectedPlayers( void )
{
	// do we have the flag set that someone recently disconnected?
	if ( m_bRecentPlayerDisconnect && !GetOuter()->m_isTransitionPause )
	{
		m_bRecentPlayerDisconnect = false;
		if ( !TheDirector->IsAllBotGame() )
		{
			// if there are no humans left, kick all the bots so we have an empty server
			PlayerCollector collector( TEAM_ANY, PlayerCollector::DEAD | PlayerCollector::ALIVE | PlayerCollector::GHOST, NUM_ZOMBIE_CLASSES, PlayerCollector::HUMAN );
			ForEachTerrorPlayer( collector );
			if ( collector.m_playerVector.Count() == 0 )
			{
				// delete all bots on all teams
				NextBotDestroyer destroyer( TEAM_ANY );
				TheNextBots().ForEachBot( destroyer );

				if ( engine->IsDedicatedServer() )
				{
					GetOuter()->FullRestart();
				}
			}
		}
	}
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorSessionManager::UpdatePlaytestSetup( void )
{
	if ( m_isTeamFrozen )
	{
		if ( m_flTeamUnfreezeTime == 0 )
		{
			// see if we have enough players to start
			int requiredPlayers = DirectorMinStartPlayers.GetInt();

			// enumerate all connected players (they may still be receiving server updates and not ready to play, though)
			PlayerCollector players( TEAM_ANY, PlayerCollector::ALIVE | PlayerCollector::DEAD | PlayerCollector::GHOST );
			ForEachPlayer( players );

			// see how many of those players are fully connected and able to be in-engine.  Look through our list
			// of players for whom we've received the "fully connected" event.
			int fullyConnectedPlayers = 0;
			for ( int i = 0; i < players.m_playerVector.Count(); i++ )
			{
				if ( m_fullyConnectedUserIDs.Find( players.m_playerVector[i]->GetUserID() ) != m_fullyConnectedUserIDs.InvalidIndex() )
				{
					fullyConnectedPlayers++;
				}
			}

			float flUnfreezeTime = DirectorUnfreezeTime.GetFloat();
			if ( fullyConnectedPlayers > 0 && m_flForceUnfreezeTime == 0 )
			{
				// Someone connected, start the failsafe timer
				m_flForceUnfreezeTime = gpGlobals->curtime + flUnfreezeTime;

				// If we are in press demo, slam min_start to 4 since we expect all four players to connect
				if ( IsPressDemoMode() && engine->IsDedicatedServerForXbox() )
				{
					requiredPlayers = 4;
					DirectorMinStartPlayers.SetValue( 4 );
				}
			}

			// Even if some players haven't connected yet, unfreeze the time after a timeout period
			bool bForceUnfreeze = ( m_flForceUnfreezeTime != 0 ) && ( m_flForceUnfreezeTime < gpGlobals->curtime );
			if ( fullyConnectedPlayers >= requiredPlayers || bForceUnfreeze )
			{
				if ( bForceUnfreeze )
				{
					DevMsg( "[INTROS] Time is up, unfreezing players\n" );
				}
				else
				{
					DevMsg( "[INTROS] %d fully connected players matches %d exptected players. Unfreezing team.\n", fullyConnectedPlayers, requiredPlayers );
				}
				// We have enough players, OK to unfreeze the team and start the game.
				// The most recent player is connected as far as the server is concerned, but the client
				// is likely still busy getting into the engine.  Introduce a short delay before team
				// unfreeze to make sure the last client is in engine and able to see the intro along with everybody.
				DirectorMinStartPlayers.SetValue( fullyConnectedPlayers );
				m_flTeamUnfreezeTime = gpGlobals->curtime + 3.f;
				m_flForceUnfreezeTime = 0;
			}
		}
		else if ( gpGlobals->curtime >= m_flTeamUnfreezeTime )
		{
			// It's time to unfreeze the team and start the game
			m_isTeamFrozen = false;
			m_flTeamUnfreezeTime = 0;
			return true;
		}
	}
	return false;
}


#define L4D_CONSIDER_IDLE_TIME	300.0f

class IsAllIdleSpectatingPlayer
{
public:
	IsAllIdleSpectatingPlayer() : m_bAllAreSpectating( true ) {}

	bool operator()( CTerrorPlayer *player )
	{
		if ( player->IsBot() )
			return true;

		// Splitscreen players are managed by their owners
		if ( player->IsSplitScreenPlayer() )
			return true;

		// If only 1 survivor, check the last movement time and if it is greater than five minutes - he
		// is considered to be "idle."
		int nSurvivorCount = UTIL_HumansOnTeam( TEAM_SURVIVOR, false );
		int nZombieCount = UTIL_HumansOnTeam( TEAM_ZOMBIE, false );
		if ( nSurvivorCount == 1 && nZombieCount == 0 && player->GetTeamNumber() == TEAM_SURVIVOR )
		{
			// If here player is the player - check the time.
			if ( L4D_CONSIDER_IDLE_TIME >= ( gpGlobals->curtime - player->m_flLastMovement  ) )
			{
				m_bAllAreSpectating = false;
			}
			return true;
		}

		bool bIsSpectating = ( player->GetTeamNumber() == TEAM_SPECTATOR );
		if ( !bIsSpectating )
		{
			player->MarkAsNotSpectating();
		}

		float flSpectationKickTime = player->GetSpectatingKickTime();
		CUtlVector< CHandle< CBasePlayer > > &list = player->GetSplitScreenPlayers();
		for ( int i = 0; i < list.Count(); ++i )
		{
			CTerrorPlayer *pSplitPlayer = ToTerrorPlayer( list[i].Get() );
			if ( !pSplitPlayer )
				continue;

			bIsSpectating = ( pSplitPlayer->GetTeamNumber() == TEAM_SPECTATOR );
			if ( !bIsSpectating )
			{
				pSplitPlayer->MarkAsNotSpectating();
			}
			flSpectationKickTime = MAX( flSpectationKickTime, pSplitPlayer->GetSpectatingKickTime() );
		}

		if ( gpGlobals->curtime >= flSpectationKickTime )
			return true;

		m_bAllAreSpectating = false;
		return true;
	}

public:
	bool m_bAllAreSpectating;
};

class KickAllPlayers
{
public:
	bool operator()( CTerrorPlayer *player )
	{
		if ( player->IsBot() )
			return true;

		// Splitscreen players are managed by their owners
		if ( player->IsSplitScreenPlayer() )
			return true;

		engine->ServerCommand( UTIL_VarArgs( "kickid %d All players idle\n", player->GetUserID() ) );
		return true;
	};
};

void CDirectorSessionManager::KickIdleSpectators()
{
	if ( TheDirector->IsAllBotGame() )
		return;

	if ( GetOuter()->m_isTransitioning )
		return;

	IsAllIdleSpectatingPlayer test;
	ForEachTerrorPlayer( test );
	if ( test.m_bAllAreSpectating )
	{
		// We decided that we should kick everybody.
		// This should only happen on dedicated servers or on LIVE public games
		// (so that people didn't matchmake into an overnight idle game)
		// Private, Friends-Only, System-Link and Offline listen servers can be
		// idle for any duration
		if ( !engine->IsDedicatedServer() )
		{
			// Listen server - check matchmaking settings
			bool bShouldKickAllPlayers = false;
			if ( g_pMatchFramework )
			{
				if ( IMatchSession *pMatchSession = g_pMatchFramework->GetMatchSession() )
				{
					KeyValues *pSettings = pMatchSession->GetSessionSettings();
					char const *szNetwork = pSettings->GetString( "System/network" );
					char const *szAccess = pSettings->GetString( "System/access" );
					if ( !Q_stricmp( szNetwork, "LIVE" ) && !Q_stricmp( szAccess, "public" ) )
						bShouldKickAllPlayers = true;
				}
			}
			if ( !bShouldKickAllPlayers )
				return;
		}

		KickAllPlayers kick;
		ForEachTerrorPlayer( kick );
	}
}

void CDirectorSessionManager::OnBeginChangeLevel( void )
{
	SetAllowBotTakeover( false );
	m_fullyConnectedUserIDs.RemoveAll();
}

int CDirectorSessionManager::DrawDebug( int iLine )
{
	CFmtStr msg;
	AddDebugTextLine( 0.01f, 0.0f, iLine++, "SESSION STATS", 255, 255, 255, 255, NDEBUG_PERSIST_TILL_NEXT_SERVER );

	if ( !m_isTeamReady )
	{
		if ( !m_teamReadyCountdown.HasStarted() )
		{
			msg.sprintf( "  Waiting for survivors" );
		}
		else
		{
			msg.sprintf( "  Survivor ready time: %0.0f seconds", m_teamReadyCountdown.GetRemainingTime() );
		}
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, NDEBUG_PERSIST_TILL_NEXT_SERVER );
	}
	return iLine;
}

void CDirectorSessionManager::OnMapLoaded( void )
{
	m_createdTransitioningPlayers = false;
}

void CDirectorSessionManager::OnPlayerFullyConnected( CTerrorPlayer *player )
{
	if ( !player->IsBot() )
	{
		// moved to when the player is fully connected
		DirectorNewPlayerType_t data = { player, gpGlobals->curtime };
		m_newPlayers.AddToTail( data );

		if ( m_isTeamFrozen && !engine->IsLevelMainMenuBackground() )
		{
			player->LockPlayerInPlace();
		}		
	}
}


void CDirectorSessionManager::OnPlayerDisconnected( CTerrorPlayer *gone )
{
	if ( !gone->IsBot() )
	{
		m_fullyConnectedUserIDs.FindAndRemove( gone->GetUserID() );

		// we want to do special handling when the last human is disconnected, but they're just in the process
		// of disconnecting while we're in this method, so set a flag to do some processing later
		m_bRecentPlayerDisconnect = true;
	}
}


void CDirectorSessionManager::OnServerShutdown( void )
{
	m_fullyConnectedUserIDs.RemoveAll();
}


void CDirectorSessionManager::FireGameEvent( IGameEvent *gameEvent )
{
	if ( FStrEq( gameEvent->GetName(), "player_connect_full" ) )
	{
		// keep track of which players are fully connected -- have received server update and are ready to be in-engine on the client side
		int userid = gameEvent->GetInt( "userid" );
		CBasePlayer *player = UTIL_PlayerByUserId( userid );
		if ( player && !player->IsBot() )
		{
			if ( m_fullyConnectedUserIDs.Find( userid ) == m_fullyConnectedUserIDs.InvalidIndex() )
			{
				m_fullyConnectedUserIDs.AddToTail( userid );
				DevMsg( "[INTROS] Adding %s to fully connected userid's. New count: %d\n", player->GetPlayerName(), m_fullyConnectedUserIDs.Count() );
			}

			OnPlayerFullyConnected( ToTerrorPlayer( player ) );
		}
	}
}

void CDirectorSessionManager::OnFirstSurvivorLeftSafeArea( CTerrorPlayer *player )
{
	m_isTeamReady = true;
}

void CDirectorSessionManager::OnGameplayStart( void )
{
	GetOuter()->OnGameplayStart();
	if ( GetOuter()->IsPlayingIntro() )
	{
		m_teamReadyCountdown.Invalidate();
	}


}

bool CDirectorSessionManager::UpdateSession()
{
	bool bUnfreezeTeam = UpdatePlaytestSetup();

	// Need to do this before unfreezing the team, or the players won't have spawned yet!
	if( MapAllowsPlayers() )
	{
		UpdateNewPlayers();
		UpdateDisconnectedPlayers();
	}

	if ( bUnfreezeTeam )
	{
		UnfreezeTeam();
	}

	// Do nothing more while we're generating nav mesh
	if ( TheNavMesh->IsGenerating() )
		return false;

	// Do nothing more while we're switching maps
	if ( GetOuter()->m_isTransitioning )
		return false;

	bool wasLowViolenceClientConnected = m_isLowViolenceClientConnected;
	m_isLowViolenceClientConnected = engine->IsAnyClientLowViolence();
	if ( wasLowViolenceClientConnected != m_isLowViolenceClientConnected )
	{
		if ( m_isLowViolenceClientConnected )
		{
			DevMsg( "Low Violence client connected\n" );
			MakeLowViolenceServer();
		}
		else
		{
			DevMsg( "Low Violence client(s) disconnected\n" );
		}
	}

	KickIdleSpectators();
	UpdateTeamReadiness();

	return true;
}

void CDirectorSessionManager::MakeLowViolenceServer()
{
	CommonInfectedCollector collector(CICT_ALL_COMMON_INFECTED);
	TheNextBots().ForEachBot( collector );

	if ( collector.m_commonInfectedVector.Count() < 1 )
		return;

	for ( int i = 0; i < collector.m_commonInfectedVector.Count(); ++i )
	{
		collector.m_commonInfectedVector[i]->MakeLowViolence();
	}
}

