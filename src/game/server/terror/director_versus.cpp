// Director.cpp
// Drama manager for Terror
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "namedpoints.h"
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
#include "finaletrigger.h"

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
#include "director_versus.h"
#include "director_scriptedevents.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar versus_round_restarttimer( "versus_round_restarttimer", "15", FCVAR_NONE );
ConVar versus_round_restarttimer_finale( "versus_round_restarttimer_finale", "10", FCVAR_NONE );
ConVar versus_force_start_time( "versus_force_start_time", "90", FCVAR_NONE, "Starts versus game after this amount of time, even if survivors are still inside the safe room", true, 10, false, 10000 );

ConVar versus_boss_debug( "versus_boss_debug", "0", FCVAR_CHEAT, "Enable debug output for versus tank/witch spawning logic" );
ConVar versus_tank_chance( "versus_tank_chance", "0.75", FCVAR_CHEAT, "Chance of a tank spawning within a regular versus map" );
ConVar versus_tank_chance_intro( "versus_tank_chance_intro", "0.3", FCVAR_CHEAT, "Chance of a tank spawning within the first map of a campaign" );
ConVar versus_tank_chance_finale( "versus_tank_chance_finale", "0.1", FCVAR_CHEAT, "Chance of a tank spawning within the finale map of a campaign" );
ConVar versus_witch_chance( "versus_witch_chance", "0.75", FCVAR_CHEAT, "Chance of a witch spawning within a regular versus map" );
ConVar versus_witch_chance_intro( "versus_witch_chance_intro", "0.3", FCVAR_CHEAT, "Chance of a witch spawning within the first map of a campaign" );
ConVar versus_witch_chance_finale( "versus_witch_chance_finale", "0.1", FCVAR_CHEAT, "Chance of a witch spawning within the finale map of a campaign" );

ConVar versus_boss_flow_min( "versus_boss_flow_min", "0.25", FCVAR_CHEAT, "Min fraction of map flow for tank/witch spawn location" );
ConVar versus_boss_flow_max( "versus_boss_flow_max", "0.9", FCVAR_CHEAT, "Max fraction of map flow for tank/witch spawn location" );
ConVar versus_boss_flow_min_intro( "versus_boss_flow_min_intro", "0.5", FCVAR_CHEAT, "Min fraction of map flow for tank/witch spawn location within the first map of a campaign" );
ConVar versus_boss_flow_max_intro( "versus_boss_flow_max_intro", "0.75", FCVAR_CHEAT, "Max fraction of map flow for tank/witch spawn location within the first map of a campaign" );
ConVar versus_boss_flow_min_finale( "versus_boss_flow_min_finale", "0.25", FCVAR_CHEAT, "Min fraction of map flow for tank/witch spawn location within the finale map of a campaign" );
ConVar versus_boss_flow_max_finale( "versus_boss_flow_max_finale", "0.6", FCVAR_CHEAT, "Max fraction of map flow for tank/witch spawn location within the finale map of a campaign" );
ConVar versus_boss_padding_min( "versus_boss_padding_min", "0.1", FCVAR_CHEAT, "How far apart the tank/witch have to be along the flow" );
ConVar versus_boss_padding_max( "versus_boss_padding_max", "0.3", FCVAR_CHEAT, "How far apart the tank/witch have to be along the flow" );
ConVar versus_boss_buffer( "versus_boss_buffer", "2200", FCVAR_CHEAT );

ConVar versus_special_respawn_interval( "versus_special_respawn_interval", "20", FCVAR_CHEAT );
ConVar versus_wandering_zombie_density( "versus_wandering_zombie_density", "0.027", FCVAR_CHEAT | FCVAR_HIDDEN );

ConVar versus_tank_flow_team_variation( "versus_tank_flow_team_variation", "0.1", FCVAR_CHEAT, "Window of flow distance that the tank can spawn in for the second team in versus" );
ConVar versus_witch_flow_team_variation( "versus_witch_flow_team_variation", "0.0", FCVAR_CHEAT, "Window of flow distance that the witch can spawn in for the second team in versus" );

ConVar versus_winning_team_goes_last( "versus_winning_team_goes_last", "1", FCVAR_CHEAT, "In versus mode, the team that is losing plays as survivors first" );

ConVar DirectorVSConvertPills( "director_vs_convert_pills", "0.5", FCVAR_NONE, "What fraction of pain pills should be converted to health kits in vs mode" );
ConVar versus_marker_num( "versus_marker_num", "3", FCVAR_DEVELOPMENTONLY, "Number of travel markers we expose to survivors in Versus mode." );
ConVar versus_level_restart_delay( "versus_level_restart_delay", "4", FCVAR_CHEAT, "After a successful vote, restart the map after this many seconds." );

extern ConVar DirectorThreatClearRadius;

//--------------------------------------------------------------------------------------------------------

CDirectorVersusMode::CDirectorVersusMode()
{
	SetVersusActive( false );
	m_bAreVersusTeamsFlipped = false;
	m_bVersusShuttingDown = false;
	m_bVoteRestarted = false;
}


bool CDirectorVersusMode::IsVersusMode() const
{ 
	return CTerrorGameRules::IsVersusMode(); 
}


void CDirectorVersusMode::ResetNonVirtual( void )
{
	m_versusForceStartTimer.Invalidate();
}

int CDirectorVersusMode::GetFinaleTankLimit()
{
	// Only one tank in versus games
	if ( IsVersusMode() )
		return 1;
	return -1;
}

bool CDirectorVersusMode::GetSpecialRespawnInterval( float *pResult )
{
	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		*pResult = versus_special_respawn_interval.GetFloat();
		return true;
	}
	return false;
}

bool CDirectorVersusMode::GetWanderingZombieDensityModifier( float *pResult ) const
{
	if ( CTerrorGameRules::IsVersusMode() )
	{
		*pResult = versus_wandering_zombie_density.GetFloat();
		return true;
	}
	return false;
}

bool CDirectorVersusMode::AreBossesProhibited( bool *pResult ) const
{
	if ( CTerrorGameRules::IsVersusMode() )
	{
		// Allow bosses in versus
		*pResult = false;
		return true;
	}
	return false;
}

DirectorHealthkitConversionMode_t CDirectorVersusMode::GetHealthkitConversionMode( float *pPercentageIfFixed )
{
	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		*pPercentageIfFixed = DirectorVSConvertPills.GetFloat();
		return DHCM_FIXED_CONVERSION;
	}
	return DHCM_DEFAULT;
}

void CDirectorVersusMode::FullRestart()
{
	// The Restart will act as though the mid-map versus flip has occurred. Reset the bools that control that state.
	m_bAreVersusTeamsFlipped = false;
	m_bVoteRestarted = false;
}

// CAB 8-10-10: Added "Restart Round" vote option to versus mode.
void CDirectorVersusMode::VoteRestartVersusLevel()
{
	m_bVoteRestarted = true;

	// Restore the campaign scores 
	for ( int i = 0; i < 2; i++ )
	{
		m_iVersusCampaignScore[i] = m_iVersusCampaignScoreRoundStart[i];
	}

	// Stuff it back into the gamerules to be networked
	TerrorGameRules()->SetCampaignScores( m_iVersusCampaignScore[0], m_iVersusCampaignScore[1] );
	
	// We're using a new scenario restart reason to prevent any existing logic from executing when we
	// get around to restarting the map.
	TheDirector->m_scenarioRestartReason = SCENARIO_VERSUS_LEVEL_RESTART;
	EndScenarioGameEventInfo_t eventInfo( SCENARIO_VERSUS_LEVEL_RESTART );
	TheDirector->OnEndScenario( &eventInfo );
}

void CDirectorVersusMode::RestartVersusLevelOnVote()
{
	m_bVoteRestarted = false;
	
	// If we're in the second half of the round, we need to manually swap the teams
	// so that they are back on the original starting teams
	if ( TerrorGameRules()->InSecondHalfOfRound() )
	{
		TheDirector->SwapTeams();
	}

	// Need to clear the transition landmarks so the game doesn't try to match them up
	ClearTransitionedLandmarkName();

	const char* pszMapName = STRING( gpGlobals->mapname );
	// Go back to the beginning.
	TheDirector->OnBeginTransition( false );
	g_pGameRules->OnBeginChangeLevel( pszMapName );
	GetOuter()->DirectorChangelevel( pszMapName, NULL );
}

bool CDirectorVersusMode::GameModeHasRoundsNonVirtual()
{
	if ( IsVersusMode() )
	{
		return true;
	}
	return false;
}

void CDirectorVersusMode::RestartVsMode( void )
{
	if ( m_bVersusShuttingDown )
	{
		MissionWon won;
		ForEachTerrorPlayer( won );
		GetOuter()->FinishScenarioExit();
		return;
	}

	if ( GetOuter()->GetScenarioRestartReason() == SCENARIO_VERSUS_SHUTDOWN_SERVER )
	{
		KeyValues *pScores = new KeyValues( "scores" );
		if ( pScores )
		{
			pScores->SetInt( "t1", m_iVersusCampaignScore[0] );
			pScores->SetInt( "t2", m_iVersusCampaignScore[1] );
		}

		// Show scores and shutdown shortly afterwards
		CShowViewportPanel showPanel( TEAM_ANY, PANEL_FULLSCREEN_VS_SCORES, true, pScores );
		ForEachTerrorPlayer( showPanel );

		// Hide the info panel, since it draws behind the VS scores
		CShowViewportPanel hideInfoPanel( TEAM_ANY, PANEL_INFO_WINDOW, false );
		ForEachTerrorPlayer( hideInfoPanel );


		if ( pScores )
		{
			pScores->deleteThis();
		}

		GetOuter()->StartScenarioRestartTimer( 12.0 );
		m_bVersusShuttingDown = true;
		return;
	}

	// If we've already flipped teams, prepare to change level. Freeze all the players and bring up the stats.
	if ( GetOuter()->InSecondHalfOfRound() )
	{
		GetOuter()->EndScenario( SCENARIO_VERSUS_CHANGELEVEL );

		// copy the current campaign scores in case we vote to restart the next map
		for ( int i = 0; i < 2; i++ )
		{
			m_iVersusCampaignScoreRoundStart[i] = m_iVersusCampaignScore[i];
		}
		return;
	}

	GetOuter()->EndScenario( SCENARIO_RESTART );
}

bool CDirectorVersusMode::ExitScenarioNonVirtual()
{
	GetOuter()->ClearScenarioRestartTimer();

	if ( IsVersusMode() )
	{
		EndVersusModeRound( true );
		return false;
	}
	return true;
}

void CDirectorVersusMode::ClearTeamScoresNonVirtual( bool bCampaign )
{
	if ( bCampaign )
	{
		for ( int i = 0; i < 2; i++ )
		{
			m_iVersusCampaignScore[i] = 0;
			m_iVersusCampaignScoreRoundStart[i] = 0;
		}
	}
}

void CDirectorVersusMode::OnForcedRestartNonVirtual()
{
	m_bAreVersusTeamsFlipped = false;
}


void CDirectorVersusMode::OnVersusRoundStarted( void )
{
	if ( TerrorGameRules() )
	{
		TerrorGameRules()->SetRoundStartTime( gpGlobals->curtime );
	}
	IGameEvent * event = gameeventmanager->CreateEvent( "versus_round_start" );
	if ( event )
	{
		gameeventmanager->FireEvent( event );
	}
}

void CDirectorVersusMode::VersusUpdateScenarioState( void )
{
	// check for forcing a start of the game to prevent survivors staying in the safe room forever
	if ( IsVersusMode() )
	{
		if ( !m_versusForceStartTimer.HasStarted() )
		{
			m_versusForceStartTimer.Start( versus_force_start_time.GetFloat() );
		}
		else if ( m_versusForceStartTimer.IsElapsed() && !GetOuter()->HasAnySurvivorLeftSafeArea() )
		{
			// force open the starting checkpoint door and allow PZs to spawn
			ForceVersusStart();
		}
	}
}

bool CDirectorVersusMode::InitiateEndScenarioNonVirtual()
{
	if ( IsVersusMode() )
	{
		// All the survivors are dead in versus, grats PZs
		EndVersusModeRound( false );
		return true;
	}
	return false;
}

void CDirectorVersusMode::SwapTeams()
{
	// flip this before we change player teams so they get the new, flipped team number
	m_bAreVersusTeamsFlipped = !m_bAreVersusTeamsFlipped;
}

bool CDirectorVersusMode::ShouldReselectCustomFinale()
{
	return ( !IsVersusMode() || !GetOuter()->InSecondHalfOfRound() ); // Is the versus test redundant (i.e., the round test is sufficient?)
}

bool CDirectorVersusMode::ShouldShowCreditsNonVirtual()
{
	// No credits to wait for in versus mode - start the exit process now
	if ( IsVersusMode() )
	{
		return false;
	}
	return true;
}


void CDirectorVersusMode::OnRoundStartNonVirtual( void )
{
	// reset PZ scores
	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		for ( int i = 1; i <= gpGlobals->maxClients; ++i )
		{
			CTerrorPlayer *pPlayer = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
			if ( pPlayer )
			{
				pPlayer->ResetSurvivorDamage();
			}
		}

		if ( IsVersusMode() )
		{
			SetVersusActive( true );
		}

		// push the scores back into gamerules
		TerrorGameRules()->SetCampaignScores( m_iVersusCampaignScore[0], m_iVersusCampaignScore[1] );

		m_iMarkerReached = 0;
		m_iNumMarkers = versus_marker_num.GetInt();
		if ( m_iNumMarkers > 0 )
		{
			m_MarkerUpdateTimer.Start( 1.0 );
		}
	}
}

void CDirectorVersusMode::OnFinaleTriggerSpawned( void )
{
	GetFinaleData();
}

void CDirectorVersusMode::GetFinaleData( void )
{
	// bug? Only finds the first trigger_finale

	CFinaleTrigger *pTriggerFinale = dynamic_cast< CFinaleTrigger * >( gEntList.FindEntityByClassname( NULL, "trigger_finale" ) );
	m_bInFinaleMap = ( pTriggerFinale != NULL );
	if ( pTriggerFinale )
	{
		m_finaleType = pTriggerFinale->GetFinaleType();
		m_flFinaleTravelCompletion = pTriggerFinale->GetVersusTravelCompletion();
	}
	else
	{
		m_finaleType = FT_STANDARD;
		m_flFinaleTravelCompletion = 0.0f;
	}
}

void CDirectorVersusMode::OnMapLoadedNonVirtual( void )
{
	// find % through the map for a tank spawn in versus mode
	InitVersusBossSpawning();

	// Reset on the first map, or if we loaded this map fresh
	if ( GetOuter()->IsFirstMapInScenario() || !GetOuter()->IsTransitioned() )
	{
		m_bAreVersusTeamsFlipped = false;
	}
	m_bVersusShuttingDown = false;

	GetFinaleData();
}

void CDirectorVersusMode::FireGameEventNonVirtual( IGameEvent *gameEvent )
{
	if ( IsVersusMode() )
	{
		if ( FStrEq( gameEvent->GetName(), "map_transition" ) )
		{
			EndVersusModeRound( true );
		}
	}
}

bool CDirectorVersusMode::IsOverridingThreats()
{
	// Using alternative tank/witch spawning logic doesn't use threat areas, don't bother with the shuffle logic
	if ( IsVersusMode() )
	{
		return true;
	}
	return false;
}


bool CDirectorVersusMode::ShouldDiscardOrphanInfectedInFinale()
{
	// in versus mode, still cull human player zombies during the finale
	return IsVersusMode();
}

bool CDirectorVersusMode::ShouldLockTempoNonVirtual()
{
	return IsVersusMode();
}

bool CDirectorVersusMode::SurvivorsCanLevelChange( void )
{
	if ( IsVersusMode() )
	{
		return false;
	}
	// Non versus mode always allows level changes
	return true;
}

__declspec( noinline )
void CDirectorVersusMode::EndVersusModeRound( bool bSurvivorsWon )
{
	return Named::CDirectorVersusMode_EndVersusModeRound.Invoke( [&]() -> void
	{
	if ( !IsVersusMode() || !IsVersusActive() )
		return;

	TerrorGameRules()->CalculateSurvivalMultiplier( bSurvivorsWon );

	TerrorGameRules()->SetRoundEndTime( gpGlobals->curtime );

	// Recalc the versus score one last time
	TerrorGameRules()->RecomputeTeamScores( true );

	bool bShowTieBreaker = false;

	if ( TerrorGameRules()->InSecondHalfOfRound() )
	{
		int iSurvivalBonusA = TerrorGameRules()->GetVersusSurvivalMultiplier( TEAM_SURVIVOR );
		int iSurvivalBonusB = TerrorGameRules()->GetVersusSurvivalMultiplier( TEAM_ZOMBIE );
		int iDefibsUsedA = TerrorGameRules()->GetVersusDefibsUsed( TEAM_SURVIVOR );
		int iDefibsUsedB = TerrorGameRules()->GetVersusDefibsUsed( TEAM_ZOMBIE );

		// if both teams made it out and used the same number of defibs, we have to run the tiebreaker
		if ( iSurvivalBonusA == 4 && iSurvivalBonusB == 4 && iDefibsUsedA == iDefibsUsedB )
		{
			TerrorGameRules()->RunVersusTieBreaker();
			bShowTieBreaker = true;
		}
	}

	// Send the previous value of the campaign scores to be displayed and added to in the UI
	KeyValues *pScores = new KeyValues( "scores" );
	if ( pScores )
	{
		pScores->SetInt( "t1", m_iVersusCampaignScore[0] );
		pScores->SetInt( "t2", m_iVersusCampaignScore[1] );

		pScores->SetInt( "c1", TerrorGameRules()->GetChapterScore( 1 ) );
		pScores->SetInt( "c2", TerrorGameRules()->GetChapterScore( 2 ) );

		pScores->SetBool( "tiebreak", bShowTieBreaker );
	}

	// Show the scoreboard before we transition
	CShowViewportPanel showPanel( TEAM_ANY, PANEL_FULLSCREEN_VS_SCORES, true, pScores );
	ForEachTerrorPlayer( showPanel );

	// Hide the info panel, since it draws behind the VS scores
	CShowViewportPanel hideInfoPanel( TEAM_ANY, PANEL_INFO_WINDOW, false );
	ForEachTerrorPlayer( hideInfoPanel );


	if ( pScores )
	{
		pScores->deleteThis();
	}

	// Do this after sending the campaign scores to the result panel - it needs the score before we add the current chapter
	UpdateCampaignScores();

	GetOuter()->EndScenario( SCENARIO_VERSUS_FLIP );	

	SetVersusActive( false );

	// Is this the end of the game? Send a message for the winners to get achievements
	if ( GetOuter()->InSecondHalfOfRound() && CTerrorGameRules::IsMissionFinalMap() )
	{
		IGameEvent *newEvent = gameeventmanager->CreateEvent( "versus_match_finished", true );
		if( newEvent )
		{
			int iWinners = 0;
			if ( m_iVersusCampaignScore[0] > m_iVersusCampaignScore[1] )
			{
				iWinners = 1;
			}
			else if ( m_iVersusCampaignScore[1] > m_iVersusCampaignScore[0] )
			{
				iWinners = 2;
			}
			newEvent->SetInt( "winners", iWinners );

			gameeventmanager->FireEvent( newEvent );
		}
	}
	}, this, bSurvivorsWon );
}

void CDirectorVersusMode::ForceVersusStart()
{
	CTerrorPlayer *survivor = GetTacticalServices()->GetRandomSurvivor();
	if ( !survivor )
		return;

	// force open the exit checkpoint door	
	CBaseEntity *entity = NULL;
	variant_t emptyVariant;
	bool bRetry = false;
	while( (entity = gEntList.FindEntityByClassname( entity, "prop_door_rotating_checkpoint" )) != NULL )
	{
		CBasePropDoor *pDoor = dynamic_cast< CBasePropDoor * >(entity);
		if ( pDoor->IsCheckpointExitDoor() && pDoor->IsDoorClosed() && !pDoor->HasSpawnFlags( SF_DOOR_IGNORE_USE ) )
		{
			MDLCACHE_CRITICAL_SECTION();
			if ( pDoor->IsDoorLocked() )
			{
				pDoor->OnCheckpointDoorUnlocked( survivor );
				bRetry = true;
			}
			else
			{
				pDoor->AcceptInput( "PlayerOpen", survivor, survivor, emptyVariant, FCAP_IMPULSE_USE );
				if ( pDoor->IsDoorClosed() )
				{
					bRetry = true;
				}
			}
		}
	}

	// if we found a locked door, need to try again in a short while once the door has had time to unlock
	if ( bRetry )
	{
		m_versusForceStartTimer.Start( 0.8f );
		return;
	}

	GetOuter()->OnFirstSurvivorLeftSafeArea( survivor );
}

void CMD_ForceVersusStart( const CCommand &args )
{
	TheDirector->GetVersusMode()->ForceVersusStart();
}
ConCommand director_force_versus_start( "director_force_versus_start", CMD_ForceVersusStart, "Force start the versus game, so PZs can spawn even if survivors are still in the safe room", FCVAR_CHEAT );

void CDirectorVersusMode::UpdateCampaignScores( void )
{
	if ( TerrorGameRules() )
	{
		// Update the campaign scores
		for ( int i = 0; i < 2; i++ )
		{
			m_iVersusCampaignScore[i] += TerrorGameRules()->GetTeamScore( i+1, false );
		}

		TerrorGameRules()->UpdateChapterScores();

		// Stuff it back into the gamerules to be networked
		TerrorGameRules()->SetCampaignScores( m_iVersusCampaignScore[0], m_iVersusCampaignScore[1] );
	}
}

void CDirectorVersusMode::InitVersusBossSpawning()
{
	m_bSpawnVersusTank[0] = false;
	m_bSpawnVersusTank[1] = false;
	m_bSpawnVersusWitch[0] = false;
	m_bSpawnVersusWitch[1] = false;

	// decide flow bounds and spawn chances
	float flMinFlow = versus_boss_flow_min.GetFloat();
	float flMaxFlow = versus_boss_flow_max.GetFloat();
	float flTankChance = versus_tank_chance.GetFloat();
	float flWitchChance = versus_witch_chance.GetFloat();

	if ( GetOuter()->GetMapArcValue() == 0 )			// first map
	{
		flMinFlow = versus_boss_flow_min_intro.GetFloat();
		flMaxFlow = versus_boss_flow_max_intro.GetFloat();
		flTankChance = versus_tank_chance_intro.GetFloat();
		flWitchChance = versus_witch_chance_intro.GetFloat();
	}
	else if ( GetOuter()->GetMapArcValue() == 4 )		// finale map
	{
		flMinFlow = versus_boss_flow_min_finale.GetFloat();
		flMaxFlow = versus_boss_flow_max_finale.GetFloat();
		flTankChance = versus_tank_chance_finale.GetFloat();
		flWitchChance = versus_witch_chance_finale.GetFloat();
	}

	// See if the mission file overrides any of the defaults. 
	GetMissionVersusBossSpawning( flMinFlow, flMaxFlow, flTankChance, flWitchChance );

	// should we spawn a tank?
	if ( RandomFloat() < flTankChance )
	{
		m_flTankSpawningFlow[0] = RandomFloat( flMinFlow, flMaxFlow );

		// second team will spawn a tank at a flow distance close to the first team, window size specified by versus_tank_flow_team_variation
		float flRange = versus_tank_flow_team_variation.GetFloat() / 2;
		m_flTankSpawningFlow[1] = clamp( RandomFloat( m_flTankSpawningFlow[0] - flRange, m_flTankSpawningFlow[0] + flRange ), flMinFlow, flMaxFlow );

		m_bSpawnVersusTank[0] = true;
		m_bSpawnVersusTank[1] = true;
	}

	// should we spawn a witch?
	if ( RandomFloat() < flWitchChance )
	{
		m_flWitchSpawningFlow[0] = RandomFloat( flMinFlow, flMaxFlow );

		// second team will spawn a witch at a flow distance close to the first team, window size specified by versus_witch_flow_team_variation
		// if this happens to be too close to the tank, it's possible that it will get pushed outside the window.
		float flRange = versus_witch_flow_team_variation.GetFloat() / 2;
		m_flWitchSpawningFlow[1] = clamp( RandomFloat( m_flWitchSpawningFlow[0] - flRange, m_flWitchSpawningFlow[0] + flRange ), flMinFlow, flMaxFlow );

		m_bSpawnVersusWitch[0] = true;
		m_bSpawnVersusWitch[1] = true;

		// In the first/last map we don't want both a tank and a witch to spawn.  Witch has priority.
		if ( GetOuter()->GetMapArcValue() == 0 || GetOuter()->GetMapArcValue() == 4 )
		{
			m_bSpawnVersusTank[0] = false;
			m_bSpawnVersusTank[1] = false;
		}
		else
		{
			// make sure the tank and witch aren't too near
			float flPadding = RandomFloat( versus_boss_padding_min.GetFloat(), versus_boss_padding_max.GetFloat() );

			// If we try to spawn a witch within the tank padding, just cull.
			// We used to move her around, but there was a bug that resulted in her being culled if they ever overlapped,
			// so just duplicating that behavior and moving on.
			for ( int i=0; i<2; i++ )
			{
				if ( m_flTankSpawningFlow[i] != 0 && fabs( m_flWitchSpawningFlow[i] - m_flTankSpawningFlow[i] ) < flPadding )
				{
					m_bSpawnVersusWitch[0] = false;
					m_bSpawnVersusWitch[1] = false;
					break;
				}
			}
		}
	}

	if ( versus_boss_debug.GetBool() )
	{
		Msg( "Versus Boss: MinFlow %.2f MaxFlow %.2f - Team 0: Tank %.2f Witch %.2f - Team 1: Tank %.2f Witch %.2f\n", 
			flMinFlow, flMaxFlow,
			m_bSpawnVersusTank[0] ? m_flTankSpawningFlow[0] : -1,
			m_bSpawnVersusWitch[0] ? m_flWitchSpawningFlow[0] : -1,
			m_bSpawnVersusTank[1] ? m_flTankSpawningFlow[1] : -1,
			m_bSpawnVersusWitch[1] ? m_flWitchSpawningFlow[1] : -1 );
	}
}

// versus mode spawns tanks according to flow distance
void CDirectorVersusMode::UpdateVersusBossSpawning()
{
	if ( GetOuter()->AreBossesProhibited() )
		return;

	int iVersusTeam = TerrorGameRules()->GetVersusTeamFor( TEAM_SURVIVOR );
	if ( iVersusTeam < 1 || iVersusTeam > 2 )
		return;

	iVersusTeam--;

	ZombieClassType disallowedThreat = (ZombieClassType)GetOuter()->GetScriptValue( "DisallowThreatType", NUM_ZOMBIE_CLASSES );
	if ( disallowedThreat == ZOMBIE_TANK )
	{
		m_bSpawnVersusTank[iVersusTeam] = false;
	}
	if ( disallowedThreat == ZOMBIE_WITCH )
	{
		m_bSpawnVersusWitch[iVersusTeam] = false;
	}

	if ( ( !m_bSpawnVersusTank[iVersusTeam] && !m_bSpawnVersusWitch[iVersusTeam]  )
		|| !GetOuter()->HasAnySurvivorLeftSafeArea() || TheTerrorNavMesh()->GetMaxFlowDistance() <= 0 || GetScriptedEventManager()->IsFinale()
		|| GetOuter()->IsInTransition() || GetOuter()->IsMissionOver() || GetSessionManager()->IsTeamFrozen() || GetOuter()->IsTankInPlay() )
		return;

	// find average distance for the survivors
	HighestFlowDistance highestFlow( TEAM_SURVIVOR, HighestFlowDistance::IGNORE_NONE, TerrorNavArea::INCREASING_TOWARD_GOAL );
	ForEachTerrorPlayer( highestFlow );

	float flPercentageTravelled = highestFlow.m_flow / TheTerrorNavMesh()->GetMaxFlowDistance();
	if ( versus_boss_debug.GetBool() )
	{
		Msg(" Highest survivor flow distance = %f  Tank at = %f witch at %f\n", flPercentageTravelled,
			m_bSpawnVersusTank[iVersusTeam] ? m_flTankSpawningFlow[iVersusTeam] : -1,
			m_bSpawnVersusWitch[iVersusTeam] ? m_flWitchSpawningFlow[iVersusTeam] : -1 );
	}

	// if past the desired distance, spawn a tank
	if ( m_bSpawnVersusTank[iVersusTeam]
	&& ( ( highestFlow.m_flow + versus_boss_buffer.GetFloat() ) >= ( m_flTankSpawningFlow[iVersusTeam] * TheTerrorNavMesh()->GetMaxFlowDistance() ) )
		&& TheEscapeRoute() )
	{
		// place the tank some distance ahead of the lead survivor	
		float flSpawnFlow = highestFlow.m_flow + versus_boss_buffer.GetFloat();

		Vector position = vec3_origin;
		TheEscapeRoute()->GetPositionOnPath( flSpawnFlow / TheTerrorNavMesh()->GetMaxFlowDistance(), &position );

		// don't spawn yet if the tank would appear behind a zombie border
		if ( CZombieBorder::IsBehindZombieBorder( position ) )
			return;

		TerrorNavArea *pChosenNavArea = NULL;
		TerrorNavArea *pNavArea = dynamic_cast<TerrorNavArea *>( TheTerrorNavMesh()->GetNavArea( position ) );

		CNavArea::MakeNewMarker();

		while ( pNavArea && !pNavArea->IsMarked() )
		{
			if ( pNavArea->IsValidForWanderingPopulation() &&
				!pNavArea->IsUnderwater() &&
				TheZombieManager->IsSpaceForZombieHere( pNavArea->GetCenter() + Vector( 0.0f, 0.0f, 10.0f) ) &&
				!pNavArea->IsPotentiallyVisibleToSurvivorTeam() )
			{
				pChosenNavArea = pNavArea;
				break;
			}

			pNavArea->Mark();

			pNavArea = pNavArea->GetNextEscapeStep();
		}		

		// place the tank
		if ( pChosenNavArea )
		{
			CTerrorPlayer *pTank = TheZombieManager->SpawnTank( pChosenNavArea, QAngle( 0.0f, RandomFloat( 0.0f, 360.0f ), 0.0f ) );
			if ( pTank )
			{
				// clear out wanderers around tank
				RemoveWanderersScan clear;
				SearchSurroundingAreas( pChosenNavArea, pChosenNavArea->GetCenter(), clear, DirectorThreatClearRadius.GetFloat() );

				GetOuter()->TryOfferingTankBot( pTank );
				m_bSpawnVersusTank[iVersusTeam] = false;
			}
		}

		// if we failed to spawn a tank, try again a little further along
		if ( m_bSpawnVersusTank[iVersusTeam] )
		{
			m_flTankSpawningFlow[iVersusTeam] = MIN( flPercentageTravelled + 0.1, 0.99 );
		}
		else
		{
			return;
		}
	}

	// if past the desired distance, spawn a witch
	if ( m_bSpawnVersusWitch[iVersusTeam]
	&& ( ( highestFlow.m_flow + versus_boss_buffer.GetFloat() ) >= ( m_flWitchSpawningFlow[iVersusTeam] * TheTerrorNavMesh()->GetMaxFlowDistance() ) )
		&& TheEscapeRoute() )
	{
		// place the witch some distance ahead of the lead survivor	
		float flSpawnFlow = highestFlow.m_flow + versus_boss_buffer.GetFloat();

		Vector position = vec3_origin;
		TheEscapeRoute()->GetPositionOnPath( flSpawnFlow / TheTerrorNavMesh()->GetMaxFlowDistance(), &position );

		TerrorNavArea *pChosenNavArea = NULL;
		TerrorNavArea *pNavArea = dynamic_cast<TerrorNavArea *>( TheTerrorNavMesh()->GetNavArea( position ) );

		CNavArea::MakeNewMarker();

		while ( pNavArea && !pNavArea->IsMarked() )
		{
			if ( pNavArea->IsValidForWanderingPopulation() &&
				!pNavArea->IsUnderwater() &&
				TheZombieManager->IsSpaceForZombieHere( pNavArea->GetCenter() + Vector( 0.0f, 0.0f, 10.0f) ) &&
				!pNavArea->IsPotentiallyVisibleToSurvivorTeam() )
			{
				pChosenNavArea = pNavArea;
				break;
			}

			pNavArea->Mark();

			pNavArea = pNavArea->GetNextEscapeStep();
		}	

		// place the witch
		if ( pChosenNavArea && TheZombieManager->SpawnWitch( pChosenNavArea, QAngle( 0.0f, RandomFloat( 0.0f, 360.0f ), 0.0f ) ) )
		{
			// clear out wanderers around witch
			RemoveWanderersScan clear;
			SearchSurroundingAreas( pChosenNavArea, pChosenNavArea->GetCenter(), clear, DirectorThreatClearRadius.GetFloat() );

			m_bSpawnVersusWitch[iVersusTeam] = false;
		}

		// if we failed to spawn a witch, try again a little further along
		if ( m_bSpawnVersusWitch[iVersusTeam] )
		{
			m_flWitchSpawningFlow[iVersusTeam] = MIN( flPercentageTravelled + 0.1, 0.99 );
		}
	}
}

void CDirectorVersusMode::TestVersusBossSpawning()
{
	// do tank/witch flow placement x times
	for ( int i = 0 ; i < 50 ; i++ )
	{
		InitVersusBossSpawning();
	}
}

void CMD_versus_boss_flow_test( const CCommand &args )
{
	versus_boss_debug.SetValue( 1 );
	TheDirector->GetVersusMode()->TestVersusBossSpawning();
}
ConCommand versus_boss_flow_test( "versus_boss_flow_test", CMD_versus_boss_flow_test, "Force start the versus game, so PZs can spawn even if survivors are still in the safe room", FCVAR_CHEAT );

void CDirectorVersusMode::UpdateNonVirtual()
{
	if ( IsVersusMode() )
	{
		UpdateVersusBossSpawning();

		if ( m_MarkerUpdateTimer.IsElapsed() )
		{
			UpdateMarkersReached();
		}
	}
}

void CDirectorVersusMode::HideScoreboardNonVirtual()
{
	if ( IsVersusMode() )
	{
		// Hide the fullscreen score panel
		CShowViewportPanel hideScores( TEAM_ANY, PANEL_FULLSCREEN_VS_SCORES, false );
		ForEachTerrorPlayer( hideScores );

		CShowViewportPanel hideResults( TEAM_ANY, PANEL_FULLSCREEN_VS_RESULTS, false );
		ForEachTerrorPlayer( hideResults );
	}
}

bool CDirectorVersusMode::InFinaleMap( void ) const
{
	return m_bInFinaleMap;
}

// What percentage of the completion score can be attained through travel ( as opposed to finale completion )
float CDirectorVersusMode::GetFinaleTravelCompletionValue( void ) const
{
	return m_flFinaleTravelCompletion;
}

void CDirectorVersusMode::UpdateMarkersReached( void )
{
	if ( m_iMarkerReached < m_iNumMarkers && m_iNumMarkers > 0 )
	{
		int iMaxCompletion = -1;
		int iUserID = -1;

		for ( int i = 0; i < 4; i++ )
		{
			int iCompletion = TerrorGameRules()->GetVersusCompletionPerCharacter( SurvivorCharacterType(i) );

			if ( iCompletion > iMaxCompletion )
			{
				iMaxCompletion = iCompletion;

				// we need the userid on the other side
				CTerrorPlayer *pPlayer = CTerrorPlayer::GetPlayerByCharacter( SurvivorCharacterType(i) );
				if ( pPlayer )
				{
					iUserID = pPlayer->GetUserID();
				}
			}
		}

		float flCompletion = (float)iMaxCompletion / (float)( TerrorGameRules()->GetVersusMaxCompletionScore() >> 2 ) * 100;
		float flMarkerStep = 100.0f / (float)(m_iNumMarkers+1);
		float flNextMarker = (flMarkerStep * (m_iMarkerReached+1));
		if ( flCompletion >= flNextMarker )	
		{
			m_iMarkerReached++;

			if ( iUserID > 0 && flCompletion < 80.0f )	// hax - sometimes we see 150% completion. Don't send that.
			{
				IGameEvent *event = gameeventmanager->CreateEvent( "versus_marker_reached" );
				if ( event )
				{
					event->SetInt( "userid", iUserID );
					event->SetInt( "marker", flNextMarker );
					gameeventmanager->FireEvent( event );
				}
			}			
		}

		m_MarkerUpdateTimer.Reset();
	}
}

//--------------------------------------------------------------------------------------------------------
// Brock H. - TR - 07/26/09
// Retrieves versus boss spawning tuning values from the mission file. 
// If there are no values for the current mission + map number, this will return false. 
// If there are some values, this will return true. 
// Any values not specified will remain unchanged. 
__declspec( noinline )
bool CDirectorVersusMode::GetMissionVersusBossSpawning(float &flMinFlow, float &flMaxFlow, float &flTankChance, float &flWitchChance)
{
	return Named::CDirectorVersusMode_GetMissionVersusBossSpawning.Invoke( [&]() -> bool
	{
	KeyValues *chapter = CTerrorGameRules::GetMissionCurrentMap();
	if ( !chapter )
		return false;

	KeyValues *versusBossKey = chapter->FindKey( "versus_boss_spawning", false );
	if ( !versusBossKey )
		return false;

	flMinFlow		= versusBossKey->GetFloat(	"spawn_pos_min",	flMinFlow );
	flMaxFlow		= versusBossKey->GetFloat(	"spawn_pos_max",	flMaxFlow );
	flTankChance	= versusBossKey->GetFloat(	"tank_chance",		flTankChance );
	flWitchChance	= versusBossKey->GetFloat(	"witch_chance",		flWitchChance );

	//DevMsg( "Chapter_VersusBossSpawning %f %f %f %f\n", flMinFlow, flMaxFlow, flTankChance, flWitchChance );

	return true;
	}, this, flMinFlow, flMaxFlow, flTankChance, flWitchChance );
}
