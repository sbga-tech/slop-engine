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
#include "director_challenge.h"

#include "rumble_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// Scavenge mode
ConVar scavenge_round_restart_delay( "scavenge_round_restart_delay", "10", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "After a round, restart the round after this many seconds." );
ConVar scavenge_round_restart_delay_tied( "scavenge_round_restart_delay_tied", "15", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "After a tie, restart the round after this many seconds." );
ConVar scavenge_match_finished_delay( "scavenge_match_finished_delay", "5", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "After a match ends, move on to post-round state after this many seconds." );
ConVar scavenge_round_setup_time( "scavenge_round_setup_time", "45", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Setup time before the round starts" );
ConVar scavenge_round_initial_time( "scavenge_round_initial_time", "90", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Initial time on the clock when a scavenge round starts" );
ConVar scavenge_score_bonus_time( "scavenge_score_bonus_time", "20", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Time added to the clock every time a team scores" );
ConVar scavenge_cluster_bonus_time( "scavenge_cluster_bonus_time", "15", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Time added to the clock every time a cluster is cleared (in linear scavenge)" );
ConVar scavenge_overtime_grace_time( "scavenge_overtime_grace_time", "1", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "How long survivors can go without a scavenge item before overtime will end." );
ConVar scavenge_cluster_range_squared( "scavenge_cluster_range_squared", "100000", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Cans closer than this range will be combined into a single cluster." );

#define SCAVENGE_END_ROUND_BITS ( HIDEHUD_MISCSTATUS | HIDEHUD_HEALTH | HIDEHUD_CROSSHAIR | HIDEHUD_WEAPONSELECTION )

//--------------------------------------------------------------------------------------------------------
// Scavenge Mode
//--------------------------------------------------------------------------------------------------------
class ScavengeRoundStart
{
public:
	bool operator() ( CTerrorPlayer *player )
	{
		player->GetMusic()->OnScavengeRoundStart();
		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
class ScavengeRoundHalftime
{
public:
	bool operator()( CTerrorPlayer *player )
	{
		player->GetMusic()->OnScavengeRoundHalftime();
		player->AddFlag( FL_GODMODE | FL_FROZEN | FL_NEXTBOT_FROZEN );
		player->m_Local.m_iHideHUD |= SCAVENGE_END_ROUND_BITS;
		player->ShowBlurFade();
		player->RumbleEffect( RUMBLE_STOP_ALL, 0, RUMBLE_FLAGS_NONE );
		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
class ScavengeRoundEnd
{
public:
	bool operator()( CTerrorPlayer *player )
	{
		player->GetMusic()->OnScavengeRoundEnd();
		player->AddFlag( FL_GODMODE | FL_FROZEN | FL_NEXTBOT_FROZEN  );
		player->m_Local.m_iHideHUD |= SCAVENGE_END_ROUND_BITS;
		player->ShowBlurFade();
		player->RumbleEffect( RUMBLE_STOP_ALL, 0, RUMBLE_FLAGS_NONE );
		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
class ScavengeMatchEnd
{
public:
	bool operator()( CTerrorPlayer *player )
	{
		player->OnMissionWon();
		player->AddFlag( FL_GODMODE | FL_FROZEN | FL_NEXTBOT_FROZEN  );
		player->m_Local.m_iHideHUD |= SCAVENGE_END_ROUND_BITS;
		player->ShowBlurFade();
		player->RumbleEffect( RUMBLE_STOP_ALL, 0, RUMBLE_FLAGS_NONE );
		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
class ScavengeApproachingRoundWin
{
public:
	bool operator() ( CTerrorPlayer *player )
	{
		player->GetMusic()->OnApproachingScavengeRoundWin();
		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
class ScavengeOvertimeStart
{
public:
	bool operator() ( CTerrorPlayer *player )
	{
		player->GetMusic()->OnScavengeOvertimeStart();
		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
class ScavengeOvertimeTimeAdded
{
public:
	bool operator() ( CTerrorPlayer *player )
	{
		player->GetMusic()->OnScavengeOvertimeTimeAdded();
		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
class ScavengeIntensityLevelChange
{
public:
	ScavengeIntensityLevelChange( int iLevel )
	{
		m_iLevel = iLevel;
	}
	bool operator() ( CTerrorPlayer *player )
	{
		player->GetMusic()->OnScavengeLevelChange( m_iLevel );
		return true;
	}
	int m_iLevel;
};

//--------------------------------------------------------------------------------------------------------
class ScavengeClusterSpawned
{
public:
	bool operator() ( CTerrorPlayer *player )
	{
		player->EmitSound( "Scavenge.ClusterSpawned", gpGlobals->curtime + 1.f );
		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
CDirectorScavengeMode::CDirectorScavengeMode()
{
	m_bScavengeRoundActive = false;
	m_bAreScavengeTeamsFlipped = false;
	m_bApproachingScavengeRoundWin = false;
	m_bInOvertime = false;
	m_bScavengeShuttingDown = false;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::ResetNonVirtual( void )
{
	m_bScavengeRoundActive = false;
	m_bApproachingScavengeRoundWin = false;
	m_bInOvertime = false;

	if ( TerrorGameRules() )
	{
		TerrorGameRules()->ClearAccumulatedTime();
		TerrorGameRules()->AccumulateTime( GetScavengeRoundInitialTime() );
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::OnForcedRestartNonVirtual()
{
	m_bAreScavengeTeamsFlipped = false;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::FullRestart()
{
	m_bAreScavengeTeamsFlipped = false;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::OnMapLoadedNonVirtual( void )
{
	m_bAreScavengeTeamsFlipped = false;
	m_bScavengeShuttingDown = false;
	m_vScavengePourPosition = Vector( 0, 0, 0 );
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::SwapTeams()
{
	// flip this before we change player teams so they get the new, flipped team number
	m_bAreScavengeTeamsFlipped = !m_bAreScavengeTeamsFlipped;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorScavengeMode::ShouldUpdateTeamReadiness( void )
{
	if ( CTerrorGameRules::IsScavengeMode() && m_roundSetupTimer.HasStarted() && m_roundSetupTimer.IsElapsed() )
	{
		m_roundSetupTimer.Invalidate();

		// Time is up, we're done waiting for the rest of the players
		GetSessionManager()->BeginTeamReadyCountdown();

		if ( !GetOuter()->HasAnySurvivorLeftSafeArea() )
		{
			GetOuter()->OnFirstSurvivorLeftSafeArea( NULL );
		}

		OnEndRoundSetupTime();
		OnScavengeRoundStarted();
		return false;
	}
	return true;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::OnTeamsReadyNonVirtual( void )
{
	if ( CTerrorGameRules::IsScavengeMode() )
	{
		OnBeginRoundSetupTime();
	}
}

//--------------------------------------------------------------------------------------------------------
int CDirectorScavengeMode::GetRoundSetupTimeRemaining( void ) const
{
	if ( m_roundSetupTimer.HasStarted() && !m_roundSetupTimer.IsElapsed() )
	{
		return m_roundSetupTimer.GetRemainingTime();
	}

	return 0;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorScavengeMode::GameModeHasRoundsNonVirtual()
{
	if ( CTerrorGameRules::IsScavengeMode() )
	{
		return true;
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::RestartScavengeRound( void )
{
	if ( m_bScavengeShuttingDown )
	{
		GetOuter()->FinishScenarioExit();
		return;
	}

	if ( GetOuter()->GetScenarioRestartReason() == SCENARIO_SCAVENGE_SHUTDOWN_SERVER )
	{
		GetOuter()->StartScenarioRestartTimer( 10.f );
		m_bScavengeShuttingDown = true;
		return;
	}

	GetOuter()->EndScenario( SCENARIO_RESTART );
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorScavengeMode::OnFirstSurvivorLeftSafeAreaNonVirtual( CTerrorPlayer *pPlayer )
{
	if ( CTerrorGameRules::IsScavengeMode() )
	{
		if ( GetSessionManager()->IsWaitingForTeamReady() )
		{
			return true;
		}
		else if ( GetRoundSetupTimeRemaining() > 0 )
		{
			// Start the round now
			m_roundSetupTimer.Start( 0.f );
		}
	}

	return false;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::ScavengeUpdateScenarioState( void )
{
	if ( !CTerrorGameRules::IsScavengeMode() )
		return;

	if ( !m_bScavengeRoundActive )
		return;

	UpdateMusicIntensity();

	bool bEndRound = false;

	if ( m_bInOvertime )
	{
		bEndRound = UpdateOvertimeState();
	}
	else if ( TerrorGameRules()->GetRemainingAccumulatedTime() <= 0.f )
	{
		bEndRound = OnRoundTimeExpired();
	}
	
	int iSurvivorScore = TerrorGameRules()->GetScavengeTeamScore( TEAM_SURVIVOR );
	int iZombieScore = TerrorGameRules()->GetScavengeTeamScore( TEAM_ZOMBIE );

	// Check if there are any scavenge items left in the world
	if ( GetOuter()->m_nScavengeItemsRemaining <= 0 )
	{
		// Dev-time check to prevent the round from ending if scavenge items fail to spawn for some reason
		if ( iSurvivorScore != 0 || iZombieScore != 0 )
		{
			bEndRound = true;
		}
	}

	if ( !bEndRound )
	{
		if ( GetOuter()->InSecondHalfOfRound() )
		{
			// Check our win conditions
			if ( iSurvivorScore > iZombieScore )
			{
				bEndRound = true;
			}
			else if ( iSurvivorScore == iZombieScore && iZombieScore != 0 )
			{
				if ( !m_bApproachingScavengeRoundWin )
				{
					m_bApproachingScavengeRoundWin = true;
					ScavengeApproachingRoundWin music;
 					ForEachTerrorPlayer( music );
				}
			}
			else
			{
				m_bApproachingScavengeRoundWin = false;
			}
		}
	}

	if ( bEndRound )
	{
		GetOuter()->InitiateEndScenario();
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::UpdateMusicIntensity( void )
{
	static int s_iMusicIntensityCheckpoints[] = 
	{
		0,
		5,
		10,
		15,
		20,
		25,
		30,
		45,
		60,
		90,
		600,
	};

	int nRemainingTime = ceil( TerrorGameRules()->GetRemainingAccumulatedTime() );

	if ( m_iPreviousMusicIntensity == 0 )
	{
		m_iPreviousMusicIntensity = ARRAYSIZE( s_iMusicIntensityCheckpoints );
	}

	for ( int idx = m_iPreviousMusicIntensity - 1; idx > 0; --idx )
	{
		if ( nRemainingTime <= s_iMusicIntensityCheckpoints[idx] && nRemainingTime > s_iMusicIntensityCheckpoints[idx - 1] )
		{
			m_iPreviousMusicIntensity = idx;
			ScavengeIntensityLevelChange music( idx );
			ForEachTerrorPlayer( music );

			// fire an output to the map
			CInfoDirector *director = dynamic_cast<CInfoDirector *>( gEntList.FindEntityByClassname( NULL, "info_director" ) );
			if ( director )
			{
				director->OnScavengeIntensityChanged( idx );
			}
			break;
		}
	}
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorScavengeMode::UpdateScavengeMobSpawns( void )
{
	if ( !CTerrorGameRules::IsScavengeMode() )
		return false;

	GetOuter()->SpawnMobs();
	return true;
}

//--------------------------------------------------------------------------------------------------------
// Return false if no survivors are carrying gas cans
class ScavengeTimeoutScan
{
public:
	ScavengeTimeoutScan( void ) {}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( player->IsAlive() && player->GetTeamNumber() == TEAM_SURVIVOR )
		{
			CTerrorWeapon *pActiveWeapon = player->GetActiveTerrorWeapon();
			if ( pActiveWeapon && pActiveWeapon->GetWeaponID() == WEAPON_GASCAN )
			{
				// someone is holding a gas can!
				return false;
			}
		}
		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
// returns true if the round should end
//--------------------------------------------------------------------------------------------------------
bool CDirectorScavengeMode::UpdateOvertimeState( void )
{
	// Check if any player is carrying a scavenge item
	ScavengeTimeoutScan shouldRoundEnd;
	bool bEndRound = ForEachSurvivor( shouldRoundEnd );
	
	if ( bEndRound )
	{
		// No one is carrying a gas can. Start the grace timer if we haven't already.
		if ( !m_scavengeOvertimeGraceTimer.HasStarted() )
		{
			m_scavengeOvertimeGraceTimer.Start( scavenge_overtime_grace_time.GetFloat() );
		}
		
		// If it hasn't elapsed, they still have time to pick back up a scavenge item
		if ( !m_scavengeOvertimeGraceTimer.IsElapsed() )
		{
			bEndRound = false;
		}
	}
	else
	{
		// Someone is holding a scavenge item
		m_scavengeOvertimeGraceTimer.Invalidate();
	}

	// If the round ended or someone scored and put time back on the clock, we're done with overtime
	if ( bEndRound || TerrorGameRules()->GetRemainingAccumulatedTime() > 0.f )
	{
		OnEndOvertime( !bEndRound );
	}

	return bEndRound;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorScavengeMode::InitiateEndScenarioNonVirtual()
{
	if ( CTerrorGameRules::IsScavengeMode() )
	{
		EndScavengeRound();
		return true;
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorScavengeMode::ShouldStartOvertime( void )
{
	// Check if any player is carrying a scavenge item
	ScavengeTimeoutScan shouldRoundEnd;
	return !ForEachSurvivor( shouldRoundEnd );
}

//--------------------------------------------------------------------------------------------------------
// returns true if the round should end
//--------------------------------------------------------------------------------------------------------
bool CDirectorScavengeMode::OnRoundTimeExpired( void )
{
	if ( ShouldStartOvertime() )
	{
		OnStartOvertime();
		return false;
	}

	// fire an output to the map
	CInfoDirector *director = dynamic_cast<CInfoDirector *>( gEntList.FindEntityByClassname( NULL, "info_director" ) );
	if ( director )
	{
		director->OnScavengeTimerExpired();
	}

	return true;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::OnStartOvertime( void )
{
	m_bInOvertime = true;
	m_bEnteredOvertime = true;

	// Fire off an event for gameinstructor
	IGameEvent * event = gameeventmanager->CreateEvent( "begin_scavenge_overtime" );
	if ( event )
	{
		gameeventmanager->FireEvent( event );
	}

	ScavengeOvertimeStart overtimeStart;
	ForEachTerrorPlayer( overtimeStart );

	// fire an output to the map
	CInfoDirector *director = dynamic_cast<CInfoDirector *>( gEntList.FindEntityByClassname( NULL, "info_director" ) );
	if ( director )
	{
		director->OnScavengeOvertimeStart();
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::OnEndOvertime( bool bTimeAdded )
{
	m_bInOvertime = false;
	m_scavengeOvertimeGraceTimer.Invalidate();

	if ( bTimeAdded )
	{
		ScavengeOvertimeTimeAdded timeAdded;
		ForEachTerrorPlayer( timeAdded );

		// fire an output to the map
		CInfoDirector *director = dynamic_cast<CInfoDirector *>( gEntList.FindEntityByClassname( NULL, "info_director" ) );
		if ( director )
		{
			director->OnScavengeOvertimeCancel();
		}
	}
	else
	{
		// fire an output to the map
		CInfoDirector *director = dynamic_cast<CInfoDirector *>( gEntList.FindEntityByClassname( NULL, "info_director" ) );
		if ( director )
		{
			director->OnScavengeTimerExpired();
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::OnScavengeRoundStarted( void )
{
	if ( m_bScavengeRoundActive )
		return;

	DevMsg( "%3.2f: Director::OnScavengeRoundStarted: Scavenge started.\n", gpGlobals->curtime );

	char pszScavengeScriptName[256];
	Q_snprintf( pszScavengeScriptName, 256, "%s_scavenge", STRING( gpGlobals->mapname ) );
	GetOuter()->RunScript( pszScavengeScriptName, CDirector::MAP_SCRIPT );

	m_roundSetupTimer.Invalidate();
	m_bScavengeRoundActive = true;
	m_iPreviousMusicIntensity = 0;
	m_flLastScoreTime = 0.f;
	m_bEnteredOvertime = false;

	if ( TerrorGameRules() )
	{
		TerrorGameRules()->SetRoundStartTime( gpGlobals->curtime );
		TerrorGameRules()->ClearAccumulatedTime();
		TerrorGameRules()->AccumulateTime( GetScavengeRoundInitialTime() );
	}

	ScavengeRoundStart roundStart;
	ForEachTerrorPlayer( roundStart );

	// Fire off an event for gameinstructor
	IGameEvent * event = gameeventmanager->CreateEvent( "scavenge_round_start" );
	if ( event )
	{
		event->SetInt( "round", TerrorGameRules()->GetRoundNumber() );
		event->SetBool( "firsthalf", !TerrorGameRules()->InSecondHalfOfRound() );
		gameeventmanager->FireEvent( event );
	}

	// Tell the level
	CInfoDirector *trigger = dynamic_cast<CInfoDirector *>( gEntList.FindEntityByClassname( NULL, "info_director" ) );
	if ( trigger )
	{
		trigger->OnScavengeRoundStart();
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::OnBeginRoundSetupTime( void )
{
	// Now that the players are present (or the wait time expired) start the setup timer
	m_roundSetupTimer.Start( scavenge_round_setup_time.GetFloat() );

	CShowViewportPanel showPanel( TEAM_ANY, PANEL_READY_COUNTDOWN, true );
	ForEachTerrorPlayer( showPanel );		
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::OnEndRoundSetupTime( void )
{
	CShowViewportPanel showPanel( TEAM_ANY, PANEL_READY_COUNTDOWN, false );
	ForEachTerrorPlayer( showPanel );		
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::OnStartIntro( void )
{
	if ( CTerrorGameRules::IsScavengeMode() )
	{
		// Cancel the round setup
		m_roundSetupTimer.Invalidate();
		CShowViewportPanel showPanel( TEAM_ANY, PANEL_READY_COUNTDOWN, false );
		ForEachTerrorPlayer( showPanel );	
	}	
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::OnFinishIntro( void )
{
	if ( CTerrorGameRules::IsScavengeMode() )
	{
		OnBeginRoundSetupTime();
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::OnGameplayStart( void )
{
	// Only do this on the very first map load of the match
	if ( GetOuter()->GetScenarioRestartReason() != SCENARIO_REMATCH && 
		 CTerrorGameRules::IsScavengeMode() && TerrorGameRules()->GetRoundNumber() == 1 && !GetOuter()->InSecondHalfOfRound() )
	{
		CBaseEntity *pTrigger = gEntList.FindEntityByClassname( NULL, "info_gamemode" );
		while ( pTrigger )
		{
			g_EventQueue.AddEvent( pTrigger, "FireScavengeMatchStart", 0.f, NULL, NULL );
			pTrigger = gEntList.FindEntityByClassname( pTrigger, "info_gamemode" );
		}
	}
}

CON_COMMAND_F( scavenge_start, "Force the scavenge round to start", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY )
{
	TheDirector->GetScavengeMode()->OnEndRoundSetupTime();
	TheDirector->GetScavengeMode()->OnScavengeRoundStarted();
}

CON_COMMAND_F( scenario_end, "Force the current scenario to end", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY )
{
	TheDirector->InitiateEndScenario();
}

CON_COMMAND_F( scavenge_increment_score, "Increment the scavenge team score", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY )
{
	TheDirector->IncrementScavengeTeamScore( TEAM_SURVIVOR );
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorScavengeMode::ShouldLockTempoNonVirtual( void )
{
	if ( IsScavengeRoundActive() )
		return true;

	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorScavengeMode::AreWanderersAllowed( bool *pResult ) const
{
	if ( CTerrorGameRules::IsScavengeMode() )
	{
		// Don't spawn wanderers before the round starts
		if ( !IsScavengeRoundActive() )
		{
			*pResult = false;
			return true;
		}
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorScavengeMode::AreBossesProhibited( bool *pResult ) const
{
	if ( CTerrorGameRules::IsScavengeMode() )
	{
		// No tank or witch in scavenge
		*pResult = true;
		return true;
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::EndScavengeRound( void )
{
	if ( !m_bScavengeRoundActive )
		return;

	m_bScavengeRoundActive = false;
	TerrorGameRules()->SetRoundEndTime( gpGlobals->curtime );

	int iSurvivorTeam = TerrorGameRules()->GetVersusTeamFor( TEAM_SURVIVOR );
	int iZombieTeam = TerrorGameRules()->GetVersusTeamFor( TEAM_ZOMBIE );
	TerrorGameRules()->SetTeamRoundTime( iSurvivorTeam, TerrorGameRules()->GetRemainingAccumulatedTime() );

	// Store the total round time for use as a tiebreaker. Round time is defined as the total
	// time elapsed between round start and the time of the last point scored before round end.
	// If no points were scored, then just use the duration from round start to round end.
	float flRoundDuration = TerrorGameRules()->GetRoundDuration( TEAM_SURVIVOR );
	if ( m_flLastScoreTime > 0 )
	{
		flRoundDuration = m_flLastScoreTime - TerrorGameRules()->GetRoundStartTime();
		TerrorGameRules()->OverrideRoundDuration( TEAM_SURVIVOR, flRoundDuration );
	}
	else
	{
		// didn't score this round. If time ran out and we never entered overtime,
		// slam the round time to the initial round time. This fixes the round time
		// coming in at a few hundredths of a second longer than what was shown on
		// the clock due to slight variation in polling time.
		if ( TerrorGameRules()->GetRemainingAccumulatedTime() <= 0.f && !m_bEnteredOvertime )
		{
			TerrorGameRules()->OverrideRoundDuration( TEAM_SURVIVOR, GetScavengeRoundInitialTime() );
		}
	}

	ScenarioRestartReason reason = SCENARIO_SCAVENGE_FLIP;

	// Update the team scores
	if ( GetOuter()->InSecondHalfOfRound() )
	{
		int iWinningTeam = 0;
		int nTeamScoreA = TerrorGameRules()->GetScavengeRoundHalfScore( true );
		int nTeamScoreB = TerrorGameRules()->GetScavengeRoundHalfScore( false );
		if ( nTeamScoreA != nTeamScoreB )
		{
			iWinningTeam = nTeamScoreA > nTeamScoreB ? 1 : 2;
		}

		if ( iWinningTeam == 0 )
		{
			// Use the shortest total round time as the tiebreaker.
			float flSurvivorRoundTime = TerrorGameRules()->GetRoundDuration( TEAM_SURVIVOR );
			float flZombieRoundTime = TerrorGameRules()->GetRoundDuration( TEAM_ZOMBIE );
			if ( flSurvivorRoundTime != flZombieRoundTime )
			{
				// special case: if the tie is 0-0, then the winner is whomever survived the longest
				if ( nTeamScoreA == 0 )
				{
					iWinningTeam = flSurvivorRoundTime > flZombieRoundTime ? iSurvivorTeam : iZombieTeam;
				}
				else
				{
					iWinningTeam = flSurvivorRoundTime < flZombieRoundTime ? iSurvivorTeam : iZombieTeam;
				}
			}

			reason = SCENARIO_SCAVENGE_FLIP_TIED;
		}

		if ( iWinningTeam == 0 )
		{
			// Times were identical, so we're still tied. Give both teams a point.
			TerrorGameRules()->IncrementScavengeMatchScore( 1 );
			TerrorGameRules()->IncrementScavengeMatchScore( 2 );
		}
		else
		{
			TerrorGameRules()->IncrementScavengeMatchScore( iWinningTeam );
		}

		TerrorGameRules()->SetWinningTeamNumber( iWinningTeam );

		// Check to see if the match is over
		int nTeamWinsA = TerrorGameRules()->GetScavengeMatchScore( TEAM_SURVIVOR );
		int nTeamWinsB = TerrorGameRules()->GetScavengeMatchScore( TEAM_ZOMBIE );

		int iRoundLimit = TerrorGameRules()->GetRoundLimit();
		int iWinningScore = iRoundLimit / 2 + 1;
		bool bTieMatch = ( nTeamWinsA == nTeamWinsB );
		bool bRoundsRemaining = ( iRoundLimit - TerrorGameRules()->GetRoundNumber() ) > 0;

		if ( ( nTeamWinsA >= iWinningScore || nTeamWinsB >= iWinningScore ) && ( !bTieMatch || !bRoundsRemaining ) )
		{
			// Match is finished!
			reason = SCENARIO_SCAVENGE_MATCH_FINISHED;

			ScavengeMatchEnd music;
			ForEachTerrorPlayer( music );

			IGameEvent *event = gameeventmanager->CreateEvent( "scavenge_match_finished", true );
			if ( event )
			{
				int iWinners = 0;
				if ( nTeamWinsA > nTeamWinsB )
				{
					iWinners = TerrorGameRules()->GetVersusTeamFor( TEAM_SURVIVOR );
				}
				else if ( nTeamWinsB > nTeamWinsA )
				{
					iWinners = TerrorGameRules()->GetVersusTeamFor( TEAM_ZOMBIE );
				}

				event->SetInt( "winners", iWinners );
				gameeventmanager->FireEvent( event );
			}
		}
		else
		{
			// Match isn't over yet
			ScavengeRoundEnd music;
			ForEachTerrorPlayer( music );

			IGameEvent *event = gameeventmanager->CreateEvent( "scavenge_round_finished" );
			if ( event )
			{
				gameeventmanager->FireEvent( event );
			}
		}
	}
	else
	{
		ScavengeRoundHalftime music;
		ForEachTerrorPlayer( music );

		IGameEvent *event = gameeventmanager->CreateEvent( "scavenge_round_halftime" );
		if ( event )
		{
			gameeventmanager->FireEvent( event );
		}
	}
	
	TheNextBots().AddFlags( FL_FROZEN );

	GetOuter()->SetShowRoundEndScoreboard();
	GetOuter()->EndScenario( reason );	
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::OnScavengeMatchFinished( void )
{
	GetOuter()->StartRematchVote();
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::IncrementScavengeTeamScoreNonVirtual( int iTeam )
{
	if ( CTerrorGameRules::IsScavengeMode() )
	{
		--GetOuter()->m_nScavengeItemsRemaining;
		TerrorGameRules()->SetScavengeItemsRemaining( GetOuter()->m_nScavengeItemsRemaining );
		m_flLastScoreTime = gpGlobals->curtime;

		if ( TerrorGameRules() )
		{
			float flBonusTime = GetScavengeScoreBonusTime();
			if ( TerrorGameRules()->GetRemainingAccumulatedTime() > 0.f )
			{
				TerrorGameRules()->AccumulateTime( flBonusTime );
			}
			else
			{
				// In overtime the round duration continues while the clock is stopped, eating away future bonus time.
				// Therefore, just add the bonus time to the current duration and use that as total accumulated time
				TerrorGameRules()->ClearAccumulatedTime();
				TerrorGameRules()->AccumulateTime( TerrorGameRules()->GetRoundDuration( TEAM_SURVIVOR ) + flBonusTime );
			}

			// Reset the music intensity level
			m_iPreviousMusicIntensity = 0;
		}

		int nSurvivorScore = TerrorGameRules()->GetScavengeTeamScore( TEAM_SURVIVOR );
		int nZombieScore = TerrorGameRules()->GetScavengeTeamScore( TEAM_ZOMBIE );
		if ( nSurvivorScore == nZombieScore )
		{
			IGameEvent * event = gameeventmanager->CreateEvent( "scavenge_score_tied" );
			if ( event )
			{
				gameeventmanager->FireEvent( event );
			}
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::HideScoreboardNonVirtual()
{
	if ( CTerrorGameRules::IsScavengeMode() )
	{
		CShowViewportPanel showPanel( TEAM_ANY, PANEL_FULLSCREEN_SCAVENGE_SCORES, false );
		ForEachTerrorPlayer( showPanel );		
	}
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( next_scavenge_cluster, "spawn the next scavenge cluster", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY )
{
	TheDirector->GetScavengeMode()->SpawnNextScavengeCluster();
}

//--------------------------------------------------------------------------------------------------------
int ScavengeClusterDistanceSort( const EHANDLE *pEnt1, const EHANDLE *pEnt2 )
{
	const Vector vOrigin = TheDirector->GetScavengeMode()->GetScavengePourPosition();
	const float flDist1 = pEnt1->Get()->GetAbsOrigin().DistToSqr( vOrigin );
	const float flDist2 = pEnt2->Get()->GetAbsOrigin().DistToSqr( vOrigin );
	return ( flDist1 > flDist2 ) - ( flDist1 < flDist2 );
}

//--------------------------------------------------------------------------------------------------------
int CDirectorScavengeMode::SpawnAllScavengeItemsNonVirtual( void )
{
	int nItemCount = 0;
	if ( CTerrorGameRules::IsScavengeMode() && TheDirector->GetChallengeMode()->SingleScavengeCluster() )
	{
		// Initialize the position of the pour entitiy (at the generator)
		CBaseEntity *pGenerator = gEntList.FindEntityByClassname( NULL, "point_prop_use_target" );
		if ( pGenerator )
		{
			m_vScavengePourPosition = pGenerator->GetAbsOrigin();
		}

		// Find all scavenge spawn entities
		CUtlVector< EHANDLE > vecItems;
		CBaseEntity *pEnt = NULL;
		while ( ( pEnt = gEntList.FindEntityByClassname( pEnt, "weapon_scavenge_item_spawn" ) ) != NULL )
		{
			++nItemCount;
			vecItems.AddToTail( pEnt );
		}

		// Sort by distance 
		vecItems.Sort( &ScavengeClusterDistanceSort );

		float flRangeSquared = scavenge_cluster_range_squared.GetFloat();

		// Place each item into a cluster
		m_vecScavengeClusters.RemoveAll();
		FOR_EACH_VEC( vecItems, iCan )
		{
			int iClosest = m_vecScavengeClusters.InvalidIndex();
			float flClosest = flRangeSquared;

			CBaseEntity *pCan = vecItems[iCan];
			FOR_EACH_VEC( m_vecScavengeClusters, iCluster )
			{
				CBaseEntity *pClusterOrigin = m_vecScavengeClusters[iCluster][0];
				float flDistSquared = pCan->GetAbsOrigin().DistToSqr( pClusterOrigin->GetAbsOrigin() );
				if ( flDistSquared < flClosest )
				{
					iClosest = iCluster;
					flClosest = flDistSquared;
				}
			}

			if ( iClosest != m_vecScavengeClusters.InvalidIndex() )
			{
				// Didn't find a cluster to join, start a new one
				m_vecScavengeClusters[iClosest].AddToTail( pCan );
			}
			else
			{
				// Add this can to the cluster
				int iNewCluster = m_vecScavengeClusters.AddToTail();
				m_vecScavengeClusters[iNewCluster].AddToTail( pCan );
			}
		}

		m_iActiveClusterIdx = -1;

		if ( !GetOuter()->InSecondHalfOfRound() )
		{
			m_vecSavedClusterChoices.RemoveAll();
			m_iSavedClusterIdx = 0;
		}

		// Spawn the first cluster
		SpawnNextScavengeCluster();
	}

	return nItemCount;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorScavengeMode::SpawnNextScavengeCluster( void )
{
	if ( m_vecScavengeClusters.IsValidIndex( m_iActiveClusterIdx ) )
	{
		// Moving on to a new cluster, remove the previous one
		m_vecScavengeClusters.Remove( m_iActiveClusterIdx );
	}

	if ( !m_vecScavengeClusters.Count() )
		return false;

	// Choose a random cluster from the first half of the array (closer to the generator)
	int iMax = (m_vecScavengeClusters.Count() - 1) / 2;
	m_iActiveClusterIdx = RandomInt( 0, iMax );

	if ( GetOuter()->InSecondHalfOfRound() )
	{
		if ( m_iSavedClusterIdx < m_vecSavedClusterChoices.Count() )
		{
			// Use the saved cluster order that we generated in the first half of the round
			m_iActiveClusterIdx = m_vecSavedClusterChoices[m_iSavedClusterIdx];
			++m_iSavedClusterIdx;
		}
	}
	else
	{
		// Save this choice so we can repeat it in the second half of the round
		m_vecSavedClusterChoices.AddToTail( m_iActiveClusterIdx );
	}

	// Spawn all of the cans in this cluster
	FOR_EACH_VEC( m_vecScavengeClusters[m_iActiveClusterIdx], iCan )
	{
		inputdata_t dummy;
		CBaseEntity *pEnt = m_vecScavengeClusters[m_iActiveClusterIdx][iCan];
		CWeaponScavengeItemSpawn *pSpawn = assert_cast< CWeaponScavengeItemSpawn* >( pEnt );
		if ( pSpawn )
		{
			pSpawn->InputSpawnScavengeItem( dummy );
		}
	}
	return true;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScavengeMode::ClearScavengeItem( EHANDLE hSpawnerEnt )
{
	if ( !TheDirector->GetChallengeMode()->SingleScavengeCluster() )
		return;

	// Remove this item from the clusters
	FOR_EACH_VEC( m_vecScavengeClusters, iCluster )
	{
		if ( m_vecScavengeClusters[iCluster].FindAndRemove( hSpawnerEnt ) )
			break;
	}

	// If the active cluster is empty, spawn the next one
	if ( m_vecScavengeClusters.IsValidIndex( m_iActiveClusterIdx ) && !m_vecScavengeClusters[m_iActiveClusterIdx].Count() )
	{
		if ( SpawnNextScavengeCluster() )
		{
			ScavengeClusterSpawned spawnEffect;
			ForEachTerrorPlayer( spawnEffect );

			// Add some extra bonus time to the clock
			float flBonusTime = GetScavengeClusterBonusTime();
			TerrorGameRules()->AccumulateTime( flBonusTime );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
float CDirectorScavengeMode::GetScavengeRoundInitialTime( void ) const
{
	return GetOuter()->GetScriptValue( "ScavengeRoundInitialTime", scavenge_round_initial_time.GetFloat() );
}

//--------------------------------------------------------------------------------------------------------
float CDirectorScavengeMode::GetScavengeScoreBonusTime( void ) const
{
	return GetOuter()->GetScriptValue( "ScavengeScoreBonusTime", scavenge_score_bonus_time.GetFloat() );
}

//--------------------------------------------------------------------------------------------------------
float CDirectorScavengeMode::GetScavengeClusterBonusTime( void ) const
{
	return GetOuter()->GetScriptValue( "ScavengeClusterBonusTime", scavenge_cluster_bonus_time.GetFloat() );
}


