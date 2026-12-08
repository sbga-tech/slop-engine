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
#include "director_survival.h"
//#include "director_scriptedevents.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//
// Survival Mode
//
ConVar SurvivalRoundRestartDelay( "survival_round_restart_delay", "15", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "After a loss, restart the round after this many seconds." );

// Survival stage intervals, gradually decay after each stage
ConVar SurvivalHordeStageInterval( "survival_horde_stage_interval", "60", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Seconds between horde attacks" );
ConVar SurvivalHordeStageIntervalDecay( "survival_horde_stage_interval_decay", "2", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "After each horde attack, reduce the interval by this many seconds" );
ConVar SurvivalTankStageInterval( "survival_tank_stage_interval", "80", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Seconds between tank attacks" );
ConVar SurvivalTankStageIntervalDecay( "survival_tank_stage_interval_decay", "20", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "After some number of waves, reduce the interval by this many seconds" );
ConVar SurvivalSpecialSpawnInterval( "survival_special_spawn_interval", "20", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Seconds between special spawn waves" );
ConVar SurvivalSpecialSpawnIntervalDecay( "survival_special_spawn_interval_decay", "1", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "After each special wave, reduce the spawn interval by this many seconds" );
ConVar survival_tank_multiple_spawn_delay( "survival_tank_multiple_spawn_delay", "10", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Delay between the two tanks during double spawns." );
ConVar survival_lull_time( "survival_lull_time", "15", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Lull duration between survival waves." );
ConVar survival_lull_time_increment( "survival_lull_time_increment", "15", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Increment for the lull time per wave." );
ConVar survival_lull_time_max( "survival_lull_time_max", "60", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Max lull duration." );

// Survival specials increase in number after each stage
ConVar SurvivalSpecialStageInterval( "survival_special_stage_interval", "60", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "After this many seconds, increase special zombie limits" );
ConVar SurvivalHunterLimitIncrease( "survival_hunter_limit_increase", "1", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "After each special wave, increase max hunters by this amount." );
ConVar SurvivalSmokerLimitIncrease( "survival_smoker_limit_increase", "1", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "After each special wave, increase max smokers by this amount." );
ConVar SurvivalBoomerLimitIncrease( "survival_boomer_limit_increase", "0", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "After each special wave, increase max boomers by this amount." );
ConVar SurvivalChargerLimitIncrease( "survival_charger_limit_increase", "0", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "After each special wave, increase max chargers by this amount." );
ConVar SurvivalSpitterLimitIncrease( "survival_spitter_limit_increase", "1", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "After each special wave, increase max spitters by this amount." );
ConVar SurvivalJockeyLimitIncrease( "survival_jockey_limit_increase", "1", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "After each special wave, increase max jockeys by this amount." );
ConVar SurvivalSpecialLimitIncrease( "survival_special_limit_increase", "1", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "After each special wave, increase max specials by this amount." );
ConVar SurvivalMaxHunters( "survival_max_hunters", "3", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Max hunters alive at one time." );
ConVar SurvivalMaxSmokers( "survival_max_smokers", "4", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Max smokers alive at one time." );
ConVar SurvivalMaxBoomers( "survival_max_boomers", "2", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Max boomers alive at one time." );
ConVar SurvivalMaxChargers( "survival_max_chargers", "2", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Max chargers alive at one time." );
ConVar SurvivalMaxSpitters( "survival_max_spitters", "3", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Max spitters alive at one time." );
ConVar SurvivalMaxJockeys( "survival_max_jockeys", "2", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Max jockeys alive at one time." );
ConVar SurvivalMaxSpecials( "survival_max_specials", "8", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Max number of special zombies alive at one time." );

ConVar DirectorPrivate_DirectorSurvivalSetupTime( "director_survival_setup_time", "0", FCVAR_NONE, "Time limit to set up before the round auto-starts." );

extern void AddDebugTextLine( float x, float y, int line, const char *text, int r, int g, int b, int a, float deltaT );

#define SETUP_WARN_INTERVAL 10

//--------------------------------------------------------------------------------------------------------
class UpdateBestSurvivalTime
{
public:
	bool operator() ( CTerrorPlayer *player )
	{
		if ( player->WasPresentAtSurvivalStart() )
		{
			player->UpdateSurvivalRecordTime( TerrorGameRules()->GetRoundDuration( TEAM_SURVIVOR ) );
		}
		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
class SurvivalStart
{
public:
	bool operator() ( CTerrorPlayer *player )
	{
		player->OnSurvivalStart();
		return true;
	}
};



//--------------------------------------------------------------------------------------------------------

CDirectorSurvivalMode::CDirectorSurvivalMode()
{
	m_bSurvivalActive = false;
	m_bSurvivalShuttingDown = false;
}

void CDirectorSurvivalMode::ResetNonVirtual( void )
{
	m_bSurvivalActive = false;
	m_survivalDurationTimer.Invalidate();
}

//--------------------------------------------------------------------------------------------------------
void CDirectorSurvivalMode::OnGameplayStart( void )
{
	m_survivalSetupTimer.Invalidate();
	m_bRoundTimerStarted = false;

	const float flSetupTime = GetOuter()->GetSurvivalSetupTime();
	if ( flSetupTime > 0.f )
	{
		m_survivalSetupTimer.Start( flSetupTime );
		m_nNextSetupTimeWarning = Floor2Int( flSetupTime );
		m_nNextSetupTimeWarning -= m_nNextSetupTimeWarning % SETUP_WARN_INTERVAL;
	}
}

//--------------------------------------------------------------------------------------------------------
ThreeState_t CDirectorSurvivalMode::ShouldAllowSpecialSpawnsNonVirtual( void )
{
	if ( CTerrorGameRules::IsSurvivalMode() )
	{
		// Always allow spawning during the survival round
		return ( IsSurvivalRoundActive() ) ? TRS_TRUE : TRS_FALSE;
	}
	return TRS_NONE;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorSurvivalMode::StartSurvivalPanicEvent( void )
{
	// Create the game event
	IGameEvent * event = gameeventmanager->CreateEvent( "create_panic_event" );
	if ( event )
	{
		event->SetInt( "userid", 0 );
		gameeventmanager->FireEvent( event );
	}

	// delay is over, go to first attack
	DevMsg( 2, "[SURVIVAL]: STAGE_MEGA_MOB\n" );

	// emit the warning howl
	PlayerCollector listeners( TEAM_ANY, PlayerCollector::ALIVE | PlayerCollector::DEAD | PlayerCollector::GHOST );
	ForEachPlayer( listeners );

	FOR_EACH_VEC( listeners.m_playerVector, it )
	{
		CTerrorPlayer *player = listeners.m_playerVector[ it ];
		player->EmitSound( "MegaMobIncoming" );

		if ( player->IsAlive() && player->GetTeamNumber() == TEAM_SURVIVOR )
		{
			player->SpeakIfAllowed( "PlayerWarnMegaMob", SPEECH_PRIORITY_NORMAL );
		}
	}

	// alert all wanderers
	AttackClosestSurvivor attack;
	TheNextBots().ForEachBot( attack );

	if ( GetOuter()->GetMegaMobSize() > 1 )
	{
		TheZombieManager->SpawnMegaMob();
	}
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorSurvivalMode::GetSpecialRespawnInterval( float *pResult )
{
	if ( CTerrorGameRules::IsSurvivalMode() )
	{
		*pResult = m_flSurvivalSpecialSpawnInterval;
		return true;
	}
	return false;
}

static const int g_nTanksPerStage[] = { 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 2, };
//--------------------------------------------------------------------------------------------------------
bool CDirectorSurvivalMode::UpdateSurvival( void )
{
	if ( !CTerrorGameRules::IsSurvivalMode() )
		return false;

	if ( !m_bSurvivalActive && m_survivalSetupTimer.HasStarted() )
	{
		if ( m_survivalSetupTimer.IsElapsed() )
		{
			// Start the round but not the timer
			OnSurvivalRoundStarted( SURVIVAL_TRIGGER_BATTLEFIELD, false );
			return true;
		}
		else
		{
			if ( m_nNextSetupTimeWarning > 0 && m_survivalSetupTimer.GetRemainingTime() <= m_nNextSetupTimeWarning )
			{
				char szSeconds[8];
				Q_snprintf( szSeconds, sizeof( szSeconds ), "%d", m_nNextSetupTimeWarning );
				UTIL_ClientPrintAll( HUD_PRINTTALK_BOLD, "#Survival_Spawn_Start_Warning", szSeconds );

				m_nNextSetupTimeWarning -= SETUP_WARN_INTERVAL;
			}
		}
	}

	const int maxTankSpawnPosRetry = 10;
	Vector tankSpawnPos;

	if ( m_bSurvivalActive )
	{
		bool bForceMob = false;

		// LULZ!!!
		if ( m_survivalLullTimer.HasStarted() )
		{
			if ( !m_survivalLullTimer.IsElapsed() )
				return true;

			DevMsg( 2, "[SURVIVAL]: Lull ended." );
			m_survivalLullTimer.Invalidate();

			// Restart the tank stage timer
			m_survivalTankStageTimer.Start( m_flSurvivalTankStageInterval );
			bForceMob = true;
		}

		// HORDE!!!
		if ( m_survivalHordeStageTimer.IsElapsed() || bForceMob )
		{
			// times up - send in the next horde
			StartSurvivalPanicEvent();
			DevMsg( 2, "[SURVIVAL]: HORDE ATTACK!\n" );

			// wait a bit between attacks
			m_survivalHordeStageTimer.Start( m_flSurvivalHordeStageInterval );

			// reduce the time between horde stages
			m_flSurvivalHordeStageInterval -= SurvivalHordeStageIntervalDecay.GetFloat();
			m_flSurvivalHordeStageInterval = MAX( m_flSurvivalHordeStageInterval, 10.f );
			DevMsg( 2, "[SURVIVAL]: Horde Stage interval: %f\n", m_flSurvivalHordeStageInterval );
		}

		// SPECIALS!!!
		if ( m_survivalSpecialStageTimer.IsElapsed() )
		{
			static ConVar *limitIncreaseConvars[] =
			{
				&SurvivalSmokerLimitIncrease,
				&SurvivalBoomerLimitIncrease,
				&SurvivalHunterLimitIncrease,
				&SurvivalChargerLimitIncrease,
				&SurvivalSpitterLimitIncrease,
				&SurvivalJockeyLimitIncrease,
				&SurvivalSpecialLimitIncrease,
			};

			static ConVar *limitMaxConvars[] =
			{
				&SurvivalMaxSmokers,
				&SurvivalMaxBoomers,
				&SurvivalMaxHunters,
				&SurvivalMaxChargers,
				&SurvivalMaxSpitters,
				&SurvivalMaxJockeys,
				&SurvivalMaxSpecials,
			};

			COMPILE_TIME_ASSERT( ARRAYSIZE( limitIncreaseConvars ) == (NUM_SPECIAL_ZOMBIES + 1) && ARRAYSIZE(limitMaxConvars)  == (NUM_SPECIAL_ZOMBIES + 1) );

			// Special spawning is handled elsewhere. Here we'll just update the limits and spawn delay.
			// Size of the array is one more than the number of special zombies
			for ( int i = 0; i <= NUM_SPECIAL_ZOMBIES; i++ )
			{
				if ( limitIncreaseConvars[i] )
				{
					m_nSurvivalSpecialLimits[i] += limitIncreaseConvars[i]->GetInt();
					if ( m_nSurvivalSpecialLimits[i] > limitMaxConvars[i]->GetInt() )
					{
						m_nSurvivalSpecialLimits[i] = limitMaxConvars[i]->GetInt();
					}
				}
			}
			
			// wait a bit between special boosts
			m_survivalSpecialStageTimer.Reset();

			// reduce the time between special spawns. 
			m_flSurvivalSpecialSpawnInterval -= SurvivalSpecialSpawnIntervalDecay.GetFloat();
			m_flSurvivalSpecialSpawnInterval = MAX( m_flSurvivalSpecialSpawnInterval, 1.f );
			DevMsg( 2, "[SURVIVAL]: Special Spawn Interval: %f\n", m_flSurvivalSpecialSpawnInterval );
		}

		// TANK!!! 
		if ( m_survivalTankStageTimer.IsElapsed() )
		{
			CTerrorPlayer *pTank = NULL;
			if ( TheZombieManager->GetRandomPZSpawnPosition( ZOMBIE_TANK, maxTankSpawnPosRetry, NULL, &tankSpawnPos ) )
			{
				pTank = TheZombieManager->SpawnTank( tankSpawnPos, QAngle( 0.0f, RandomFloat( 0.0f, 360.0f ), 0.0f ) );
			}
			if ( pTank )
			{
				if ( CTerrorGameRules::HasPlayerControlledZombies() )
				{
					GetOuter()->TryOfferingTankBot( pTank );
				}

				// Check how many tanks we should spawn this stage
				if ( m_iCurrentTankStage < ARRAYSIZE( g_nTanksPerStage ) )
				{
					m_nTanksDesiredThisStage = g_nTanksPerStage[m_iCurrentTankStage];
				}
				else
				{
					// Once we've exhausted the defined stages, always spawn two tanks.
					m_nTanksDesiredThisStage = 2;
				}

				DevMsg( 2, "[SURVIVAL]: TANK ATTACK! Tanks this stage: %d (Stage %d)\n", m_nTanksDesiredThisStage, m_iCurrentTankStage );

				++m_nTanksSpawnedThisStage;
				if ( m_nTanksSpawnedThisStage < m_nTanksDesiredThisStage )
				{
					// Set a short timer to spawn additional tanks in this stage
					m_survivalTankStageTimer.Start( survival_tank_multiple_spawn_delay.GetFloat() );
				}
				else
				{
					// A tank wave is made up of some number of stages followed by a lull.
					++m_nTankStagesCompletedThisWave;
					if ( m_nTankStagesCompletedThisWave >= m_nTankStagesDesiredThisWave )
					{
						++m_nCurrentWave;
						m_nTankStagesCompletedThisWave = 0;

						// finished a wave, start the lull
						m_survivalLullTimer.Start( m_flSurvivalLullTime );
						DevMsg( 2, "[SURVIVAL]: Starting a lull. Next wave: %d\n", m_nCurrentWave );

						// Up to ten minutes, increase the lull duration. After that, start
						// decreasing the duration again because we want them to die quickly
						if ( m_survivalDurationTimer.GetElapsedTime() < ( 10 * 60 ) )
						{
							m_flSurvivalLullTime += survival_lull_time_increment.GetFloat();
							m_flSurvivalLullTime = MIN( m_flSurvivalLullTime, survival_lull_time_max.GetFloat() );
						}
						else
						{
							m_flSurvivalLullTime -= survival_lull_time_increment.GetFloat();
							m_flSurvivalLullTime = MAX( m_flSurvivalLullTime, survival_lull_time.GetFloat() );
						}

						// every other wave we reduce the time between tank stages and increase the number of stages per wave
						if ( ( m_nCurrentWave % 2 ) == 0 ) 
						{
							m_nTankStagesDesiredThisWave = MIN( (m_nTankStagesDesiredThisWave + 1), m_nMaxTankStagesPerWave );

							m_flSurvivalTankStageInterval -= SurvivalTankStageIntervalDecay.GetFloat();
							m_flSurvivalTankStageInterval = MAX( m_flSurvivalTankStageInterval, 20.f );
							DevMsg( 2, "[SURVIVAL]: Tank Stage interval: %f\n", m_flSurvivalTankStageInterval );
						}
					}

					// Reset spawn count for next wave
					m_nTanksSpawnedThisStage = 0;
					++m_iCurrentTankStage;
					m_survivalTankStageTimer.Start( m_flSurvivalTankStageInterval );
				}
			}
		}
	}

	return true;
}


void CDirectorSurvivalMode::VoteRestartSurvivalRound( void )
{
	GetOuter()->EndScenario( SCENARIO_SURVIVAL_RESTART );	
	GetOuter()->StartScenarioRestartTimer( 1.f );
}


void CDirectorSurvivalMode::RestartSurvivalRound( void )
{
	if ( m_bSurvivalShuttingDown )
	{
		GetOuter()->FinishScenarioExit();
		return;
	}

	if ( GetOuter()->GetScenarioRestartReason() == SCENARIO_SURVIVAL_SHUTDOWN_SERVER ||
		 GetOuter()->GetScenarioRestartReason() == SCENARIO_SURVIVAL_SHUTDOWN_VERSUS_MATCH )
	{
		GetOuter()->StartScenarioRestartTimer( 5.f );
		m_bSurvivalShuttingDown = true;
		return;
	}

	GetOuter()->EndScenario( SCENARIO_RESTART );
}

bool CDirectorSurvivalMode::OnEndScenarioNonVirtual( EndScenarioGameEventInfo_t *pEventInfo )
{
	switch ( pEventInfo->reason )
	{
	case SCENARIO_SURVIVAL_RESTART:
		{
			if ( m_bRoundTimerStarted && m_survivalDurationTimer.HasStarted() && TerrorGameRules() )
			{
				TerrorGameRules()->SetRoundEndTime( gpGlobals->curtime );

				UpdateBestSurvivalTime update;
				ForEachTerrorPlayer( update, true );

				// On 360 each stat write stomps the previous one, so always send the best time rather than the current time
				if ( IsX360() )
				{
					pEventInfo->flTime = TerrorGameRules()->GetTeamBestRoundTime();
				}
				else
				{
					pEventInfo->flTime = TerrorGameRules()->GetRoundDuration( TEAM_SURVIVOR );
				}
			}

			GetOuter()->StartScenarioRestartTimer( SurvivalRoundRestartDelay.GetFloat() );
			m_bSurvivalActive = false;
			pEventInfo->message = "#L4D_Scenario_Restart";
			return true;
		}
	case SCENARIO_SURVIVAL_SHUTDOWN_SERVER:
		{
			if ( m_bRoundTimerStarted && m_survivalDurationTimer.HasStarted() && TerrorGameRules() )
			{
				TerrorGameRules()->SetRoundEndTime( gpGlobals->curtime );

				UpdateBestSurvivalTime update;
				ForEachTerrorPlayer( update, true );

				// On 360 each stat write stomps the previous one, so always send the best time rather than the current time
				if ( IsX360() )
				{
					pEventInfo->flTime = TerrorGameRules()->GetTeamBestRoundTime();
				}
				else
				{
					pEventInfo->flTime = TerrorGameRules()->GetRoundDuration( TEAM_SURVIVOR );
				}
			}

			GetOuter()->StartScenarioRestartTimer( 3.f );
			m_bSurvivalActive = false;

			PlayerCollector survivors( TEAM_ANY );
			ForEachPlayer( survivors );
			for ( int i=0; i<survivors.m_playerVector.Count(); ++i )
			{
				survivors.m_playerVector[i]->AddFlag( FL_FROZEN );
			}

			CShowViewportPanel showPanel( TEAM_ANY, PANEL_SURVIVAL_SHUTTING_DOWN, true );
			ForEachTerrorPlayer( showPanel );
			return true;
		}
	case SCENARIO_SURVIVAL_SHUTDOWN_VERSUS_MATCH:
		{
			if ( m_bRoundTimerStarted && m_survivalDurationTimer.HasStarted() && TerrorGameRules() )
			{
				TerrorGameRules()->SetRoundEndTime( gpGlobals->curtime );
			}

			GetOuter()->StartScenarioRestartTimer( 3.f );
			m_bSurvivalActive = false;

			PlayerCollector survivors( TEAM_ANY );
			ForEachPlayer( survivors );
			for ( int i=0; i<survivors.m_playerVector.Count(); ++i )
			{
				survivors.m_playerVector[i]->AddFlag( FL_FROZEN );
			}

			return true;
		}
	}
	return false;
}

bool CDirectorSurvivalMode::InitiateEndScenarioNonVirtual()
{
	if ( CTerrorGameRules::IsSurvivalMode() )
	{
		EndSurvivalRound();
		return true;
	}
	return false;
}

int CDirectorSurvivalMode::DrawDebugNonVirtual( int iLine )
{
	CFmtStr msg;
	const float deltaT = NDEBUG_PERSIST_TILL_NEXT_SERVER;

	if ( IsSurvivalRoundActive() )
	{
		ZombieCounter counter;
		ForEachTerrorPlayer( counter );

		AddDebugTextLine( 0.01f, 0.0f, iLine++, "SURVIVAL MODE", 255, 255, 255, 255, deltaT );

		for ( int i = 0; i < NUM_SPECIAL_ZOMBIES; i++ )
		{
			msg.sprintf( "  %d %sS (%d max)", counter.m_specialsCounts[i], ZombieClassName( IndexToSpecialType( i ) ),  m_nSurvivalSpecialLimits[i] );
			AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
		}
		int nMax;
		if ( GetMaxPlayerZombies( &nMax ) )
		{
			msg.sprintf( "  %d Specials on Team (%d max)", GetOuter()->GetPlayerCount( TEAM_ZOMBIE, CDirector::ALL_PLAYERS_PLUS_TANK ) - counter.m_tankCount, nMax );
			AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
		}

		msg.sprintf( "  %d Tanks (%d max)", counter.m_tankCount, m_nSurvivalTankLimit );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );

		int timeRemaining = MAX( 0, (int)ceilf( m_survivalHordeStageTimer.GetRemainingTime() ) );
		msg.sprintf( "  [%02ds] %s (Interval: %f)", timeRemaining, "Horde Wave", m_flSurvivalHordeStageInterval );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );

		timeRemaining = MAX( 0, (int)ceilf( m_survivalTankStageTimer.GetRemainingTime() ) );
		msg.sprintf( "  [%02ds] %s (Interval: %f)", timeRemaining, "Tank Wave", m_flSurvivalTankStageInterval );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );

		timeRemaining = MAX( 0, (int)ceilf( m_survivalSpecialStageTimer.GetRemainingTime() ) );
		msg.sprintf( "  [%02ds] %s (Interval: %f)", timeRemaining, "Special Wave", m_flSurvivalSpecialSpawnInterval );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );

		timeRemaining = MAX( 0, (int)ceilf( m_survivalLullTimer.GetRemainingTime() ) );
		msg.sprintf( "  [%02ds] %s (Interval: %f)", timeRemaining, "Lull", m_flSurvivalLullTime );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
	}
	return iLine;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorSurvivalMode::OnSurvivalRoundStarted( SurvivalTriggerType eType, bool bStartTimer )
{
	if ( bStartTimer && !m_bRoundTimerStarted )
	{
		if ( TerrorGameRules() )
		{
			TerrorGameRules()->SetRoundStartTime( gpGlobals->curtime );
		}
		m_bRoundTimerStarted = true;
	}

	if ( m_bSurvivalActive )
		return;

	DevMsg( "%3.2f: Director::OnSurvivalRoundStarted: Survival started.\n", gpGlobals->curtime );

	m_survivalSetupTimer.Invalidate();

	char pszSurvivalScriptName[256];
	Q_snprintf( pszSurvivalScriptName, 256, "%s_survival", STRING( gpGlobals->mapname ) );
	GetOuter()->RunScript( pszSurvivalScriptName, CDirector::MAP_SCRIPT );

	// start the initial horde
	m_survivalTriggerType = eType;
	m_bSurvivalActive = true;

	m_nTanksDesiredThisStage = 1;
	m_nTanksSpawnedThisStage = 0;
	m_iCurrentTankStage = 0;

	for ( int i = 0; i < NUM_SPECIAL_ZOMBIES; i++ )
	{
		m_nSurvivalSpecialLimits[i] = 1;
	}

	// Last element is the total special limit
	m_nSurvivalSpecialLimits[NUM_SPECIAL_ZOMBIES] = 3;

	m_nSurvivalTankLimit = 2;
	m_nMaxTankStagesPerWave = 3;

	m_nCurrentWave = 1;
	m_nTankStagesDesiredThisWave = 1;
	m_nTankStagesCompletedThisWave = 0;

	m_flSurvivalHordeStageInterval = SurvivalHordeStageInterval.GetFloat();
	m_flSurvivalTankStageInterval = SurvivalTankStageInterval.GetFloat();
	m_flSurvivalSpecialSpawnInterval = SurvivalSpecialSpawnInterval.GetFloat();
	m_flSurvivalLullTime = survival_lull_time.GetFloat();

	// Stagger the stage start times
	m_survivalHordeStageTimer.Start( 0 );
	m_survivalTankStageTimer.Start( SurvivalTankStageInterval.GetFloat() / 2 );
	m_survivalSpecialStageTimer.Start( SurvivalSpecialStageInterval.GetFloat() );
	m_survivalDurationTimer.Start( 0 );
	m_survivalLullTimer.Invalidate();

	TheZombieManager->OnFinaleStart();

	SurvivalStart start;
	ForEachTerrorPlayer( start );

	IGameEvent * event = gameeventmanager->CreateEvent( "survival_round_start" );
	if ( event )
	{
		gameeventmanager->FireEvent( event );
	}
}

CON_COMMAND_F( survival_start, "Force the survival round to start", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY )
{
	TheDirector->GetSurvivalMode()->OnSurvivalRoundStarted( CDirectorSurvivalMode::SURVIVAL_TRIGGER_BATTLEFIELD );
}

bool CDirectorSurvivalMode::GetMaxPlayerZombies( int *pResult ) const
{
	if ( IsSurvivalRoundActive() )
	{
		// Last element is the total number of specials allowed
		*pResult = m_nSurvivalSpecialLimits[NUM_SPECIAL_ZOMBIES];
		return true;
	}
	return false;
}

//----------------------------------------------------------------------------------------------------------
bool CDirectorSurvivalMode::GetBaseSpecialLimit( ZombieClassType zombieClass, int *pResult ) const
{
	if ( IsSurvivalRoundActive() )
	{
		*pResult = m_nSurvivalSpecialLimits[SpecialTypeToIndex( zombieClass )];
		return true;
	}
	return false;
}

bool CDirectorSurvivalMode::GetTankLimit( int *pResult ) const
{
	if ( IsSurvivalRoundActive() )
	{
		*pResult = m_nSurvivalTankLimit;
		return true;
	}
	return false;
}

void CDirectorSurvivalMode::OnMapLoadedNonVirtual( void )
{
	m_bSurvivalShuttingDown = false;
}

ThreeState_t CDirectorSurvivalMode::OnMapInvokedPanicEventNonVirtual( CBasePlayer *pPlayerActivator, panic_event_reason_t reason )
{
	if ( CTerrorGameRules::IsSurvivalMode() )
	{
		// Panic event starts the survival round
		OnSurvivalRoundStarted( SURVIVAL_TRIGGER_BATTLEFIELD );
		return TRS_TRUE;
	}
	return TRS_NONE;
}

void CDirectorSurvivalMode::EndSurvivalRound( void )
{
	GetOuter()->SetShowRoundEndScoreboard();
	if ( CTerrorGameRules::HasPlayerControlledZombies() && TerrorGameRules()->GetRoundDuration( TEAM_SURVIVOR ) < TerrorGameRules()->GetTeamBestRoundTime() )
	{
		// Didn't beat the previous team's best time
		GetOuter()->EndScenario( SCENARIO_SURVIVAL_SHUTDOWN_VERSUS_MATCH );	
	}
	else
	{
		GetOuter()->EndScenario( SCENARIO_SURVIVAL_RESTART );
	}
}



