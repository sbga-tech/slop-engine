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

#include "survivorbot/survivorbot.h"
#include "ai_speechqueue.h"
#include "playercollector.h"
#include "l4d_gamestats.h"
#include "inforemarkable.h"
#include "basepropdoor.h"
#include "doors.h"
#include "escaperoute.h"
#include "finaletrigger.h"

#include "director_tuning_base_script_nut.h"

#include "matchmaking/imatchframework.h"
#include "matchmaking/left4dead/imatchext_l4d.h"

#include "eventqueue.h" // for director journal 

#include "director_tactical.h"
#include "director_itemmanager.h"
#include "director_music.h"
#include "director_session.h"

#include "director_scriptedevents.h"
#include "director_challenge.h"
#include "director_versus.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern void StopTankMusic();

ConVar DirectorGauntletTankKiteDist( "director_gauntlet_tank_kite_distance", "3000.0", FCVAR_CHEAT, "How far you have to progress after a gauntlet tank spawn before the horde fires up again." );
ConVar DirectorCustomFinaleTankSpacing( "director_custom_finale_tank_spacing", "10.0", FCVAR_CHEAT );
ConVar DirectorFinaleStageDelay( "director_finale_stage_delay", "5", FCVAR_CHEAT );
ConVar DirectorFinalePanicWaves( "director_finale_panic_waves", "2", FCVAR_CHEAT );
ConVar DirectorPanicForever( "director_panic_forever", "0", FCVAR_CHEAT, "Panic events never end" );

ConVar DirectorPrivate_DirectorSpecialBattlefieldRespawnInterval( "director_special_battlefield_respawn_interval", "10", FCVAR_CHEAT );
ConVar DirectorPrivate_DirectorFinaleClearTimeout( "director_clear_timeout", "10.0", FCVAR_CHEAT );
ConVar DirectorPrivate_DirectorFinaleClearCount( "director_clear_count", "2.0", FCVAR_CHEAT );

extern void AddDebugTextLine( float x, float y, int line, const char *text, int r, int g, int b, int a, float deltaT );

void SetSpawnDirectionFilter( void )
{
	int spawn_count = TheDirector->GetScriptValue( "SpawnDirectionCount", 0 );             // @TODO - where do we put this?!?
	int spawn_dirmask = TheDirector->GetScriptValue( "SpawnDirectionMask", 0 );

	if ( spawn_count != 0 && (spawn_dirmask != 0 && spawn_dirmask != 0xff ) )
		Warning( "WARNING: Hey, you set a spawn count (%d) and mask (%x) in script... only set 1\n", spawn_count, spawn_dirmask );
	if ( spawn_count )
	{
		if ( spawn_count < 0 || spawn_count > 7 )
		{
			Warning( "WARNING: Ummm, i cant spawn from %d directions, fool... there are only 8\n", spawn_count );
			spawn_dirmask = 0;
		}
		else
		{
			spawn_dirmask = 0;
			for (int i = 0; i < spawn_count; i++ )
			{
				int shift, mask;
				do {
					shift = RandomInt( 0, 7 );
					mask = 1 << shift;
				} while ( ( spawn_dirmask & mask ) != 0 );
				spawn_dirmask |= mask;
			}  // yes, hyper dumb if we really need 7 of 8 bits set - should mask out not in if over 4, bleh
		}
	}
	else if ( spawn_dirmask )
		spawn_dirmask = spawn_dirmask & 0xff;  // since we want a bit for each direction

	// set this every time, since we want to set it back to 0 if script isnt using it this stage
	TheZombieManager->SetSpawnDirectionFilter( spawn_dirmask );
}


//--------------------------------------------------------------------------------------------------------
class FinaleEscapeStart
{
public:
	bool operator() ( CTerrorPlayer *player )
	{
		player->OnFinaleEscapeStart();
		player->GetMusic()->OnFinaleFinalBattle();
		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
class ClearNonFinaleAreasOfNextBots
{
public:
	bool operator() ( INextBot *bot )
	{
		CBaseCombatCharacter *botEntity = bot->GetEntity();

		if ( botEntity->IsAlive() )
		{
			if ( dynamic_cast< Witch * >( bot ) != NULL )
			{
				// do not cull Witches
				return true;
			}

			// Don't clear the l4d1 survivors!
			if ( botEntity->GetTeamNumber() == TEAM_L4D1_SURVIVOR )
				return true;

			if ( bot->GetBodyInterface()->IsArousal( IBody::INTENSE ) )
			{
				// non-idle zombie
				return true;
			}

			if ( !TheDirector->GetTacticalServices()->IsVisibleToTeam( botEntity, TEAM_SURVIVOR, VMT_NO_MODIFIERS, 0.0f, (TerrorNavArea *)botEntity->GetLastKnownArea() ) )
			{
				// wandering, non-visible zombie - destroy it
				if ( !botEntity->IsPlayer() )
				{
					UTIL_Remove( botEntity );
				}
				else
				{
					// NEVER call UTIL_Remove() on a player!!!
					engine->ServerCommand( UTIL_VarArgs( "kickid %d removing bots before the finale\n", ToBasePlayer(botEntity)->GetUserID() ) );
				}
			}
		}

		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
class FinaleStart
{
public:
	bool operator() ( CTerrorPlayer *player )
	{
		player->OnFinaleStart();
		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
CDirectorScriptedEventManager::CDirectorScriptedEventManager( void )
{
	m_CustomFinaleRandomPrefix = 0;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::ResetNonVirtual( void )
{
	ResetPanicEvent();

	m_bGauntletComplete = false;

	m_hasTankSpawned = false;
	m_isWaitingForTankToSpawn = false;
	m_fFlowOnGauntletTankSpawn = 0.0f;

	m_fFlowMovementThreshold = 0.0f;
	m_fBonusTime = 0.0f;
	m_MovementTimer.Invalidate();
	m_BonusTimer.Invalidate();

	m_hasBattlefieldBeenUsed = false;
	m_isBattlefieldPanicEventActive = false;
	m_finaleType = FT_NONE;

	m_bIsSacrificeFinaleMap = false;
	m_bSacrificeFinaleWon = false;
	m_bSacrificeFinaleLost = false;
	m_sacrificeFinaleFailureMessageTimer.Invalidate();

	m_bInHoldoutMode = false;
	m_ClearNWaitTimer.Invalidate();
	m_bClearNWaitForceFinish = false;

	m_scriptedEventStage = FINALE_CUSTOM_NONE;

	TheDirector->GetChallengeMode()->ResetNonVirtual();
}

bool CDirectorScriptedEventManager::InitScriptsNonVirtual()
{
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], FINALE_GAUNTLET_1 );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], FINALE_HORDE_ATTACK_1 );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], FINALE_HALFTIME_BOSS );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], FINALE_GAUNTLET_2 );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], FINALE_HORDE_ATTACK_2 );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], FINALE_FINAL_BOSS );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], FINALE_HORDE_ESCAPE );

	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], FINALE_CUSTOM_PANIC );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], FINALE_CUSTOM_TANK );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], FINALE_CUSTOM_SCRIPTED );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], FINALE_CUSTOM_DELAY );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], FINALE_CUSTOM_CLEAROUT );

	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], FINALE_GAUNTLET_START );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], FINALE_GAUNTLET_HORDE );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], FINALE_GAUNTLET_HORDE_BONUSTIME );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], FINALE_GAUNTLET_BOSS_INCOMING );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], FINALE_GAUNTLET_BOSS );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], FINALE_GAUNTLET_ESCAPE );

	return true;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::OnFinaleTriggerSpawned( void )
{
	GetFinaleData();
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::GetFinaleData( void )
{
	CFinaleTrigger *pTriggerFinale = dynamic_cast< CFinaleTrigger * >( gEntList.FindEntityByClassname( NULL, "trigger_finale" ) );

	if ( pTriggerFinale )
	{
		m_bIsSacrificeFinaleMap = pTriggerFinale->IsSacrificeFinale();
	}
}

//--------------------------------------------------------------------------------------------------------
int CDirectorScriptedEventManager::GetNextScriptedStage( void )
{
	GetOuter()->OnCustomPanicStageFinished();

	m_iCustomFinaleStageCount++;

	if ( m_CustomFinaleRandomPrefix != 0 )
	{
		// Make sure this is really a valid finale prefix.
		V_sprintf_safe( m_pszScriptString, "%c_CustomFinale%1d", m_CustomFinaleRandomPrefix, m_iCustomFinaleStageCount );
		if ( GetOuter()->GetScriptValue( m_pszScriptString, -1 ) == -1 )
		{
			// Not valid, need to pick a new one.
			m_CustomFinaleRandomPrefix = 0;
		}
	}

	int stageResult = CUSTOM_STAGE_NONE;

	if ( TheDirector->GetChallengeMode()->IsChallengeModeActive() && TheDirector->GetChallengeMode()->GetNextStageFunc() )
	{
		ScriptVariant_t retval;
		if ( GetOuter()->GetScriptScope( TheDirector->GetChallengeMode()->GetChallengeScriptLevel() )->Call( TheDirector->GetChallengeMode()->GetNextStageFunc(), &retval ) == SCRIPT_DONE )
		{
			m_iScriptedStageValue = GetOuter()->GetScriptValue( "ScriptedStageValue", 1 );
			stageResult = GetOuter()->GetScriptValue( "ScriptedStageType", CUSTOM_STAGE_NONE );

			// @todo: more formalized way to do per-call reads from script
			TheDirector->GetChallengeMode()->SetSpawnSetRule( (ScriptedSpawnSetRule) GetOuter()->GetScriptValue("SpawnSetRule", SCRIPTED_SPAWN_FINALE ) );
			if ( TheDirector->GetChallengeMode()->GetSpawnSetRule() == SCRIPTED_SPAWN_POSITIONAL )
			{
				Vector vCenterDefault = Vector(0,0,0);
				Vector vCenter = GetOuter()->GetScriptValue( "SpawnSetPosition", vCenterDefault );
				float  fRad = GetOuter()->GetScriptValue( "SpawnSetRadius", 1000.f );
				TheZombieManager->AddToPositionalSpawnSet( true, vCenter, fRad );
			}
		}
		else
		{
			Msg( "SCRIPTED MODE: Failed to call GetNextScriptedStage\n" );
		}
	}
	else if ( IsFinale() )
	{
		// Original scripted finale system
		m_pszScriptString[0] = 0;
		if ( m_CustomFinaleRandomPrefix == 0 )
		{
			char prefixes[] = { 'A', 'B', 'C', 'D', 'E' };

			int i;

			// shuffle the prefixes
			for( i=0; i<ARRAYSIZE(prefixes)-1; i++ )
			{
				int r = RandomInt( i, ARRAYSIZE(prefixes)-1 );

				char tmp = prefixes[i];
				prefixes[i] = prefixes[r];
				prefixes[r] = tmp;
			}

			// try the prefixes in order
			for ( i=0; i<ARRAYSIZE(prefixes); i++ )
			{
				char cPrefix = prefixes[i];

				Q_snprintf( m_pszScriptString, sizeof( m_pszScriptString ), "%c_CustomFinale1", cPrefix );
				if ( GetOuter()->GetScriptValue( m_pszScriptString, -1 ) != -1 )
				{
					UTIL_LogPrintf( "IncrementCustomFinaleStage, selecting '%c'.\n", cPrefix );

					m_CustomFinaleRandomPrefix = cPrefix;

					Q_snprintf( m_pszScriptString, sizeof( m_pszScriptString ), "%c_CustomFinale_StageCount", cPrefix );
					m_iCustomFinaleNumStages = GetOuter()->GetScriptValue(  m_pszScriptString, 0 );
					break;
				}
			}
		}

		m_CurrentStageTimer.Start();

		Q_snprintf( m_pszScriptString, sizeof( m_pszScriptString ), "%c_CustomFinale%1d", m_CustomFinaleRandomPrefix, m_iCustomFinaleStageCount );
		stageResult = GetOuter()->GetScriptValue( m_pszScriptString, -1 );

		UTIL_LogPrintf( "IncrementCustomFinaleStage, moving to %s, result %d\n", m_pszScriptString, stageResult );

		Q_snprintf( m_pszScriptString, sizeof( m_pszScriptString ), "%c_CustomFinaleValue%1d", m_CustomFinaleRandomPrefix, m_iCustomFinaleStageCount );

		char pszNameBuffer[128];
		if ( stageResult == CUSTOM_STAGE_SCRIPTED )
		{
			const char *pScriptName = GetOuter()->GetScriptValue( m_pszScriptString, NULL, pszNameBuffer, sizeof( pszNameBuffer ) );
			if ( !pScriptName )
			{
				Warning( "Couldn't find a script name for custom scripted stage %s\n", m_pszScriptString );
			}
		}
		else
		{
			m_iScriptedStageValue = GetOuter()->GetScriptValue( m_pszScriptString, -1 );
		}
	}

	return stageResult;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::IncrementCustomFinaleStage()
{
	int stageResult = GetNextScriptedStage();

	if ( TheDirector->GetChallengeMode()->IsChallengeModeActive() )
	{
		GetOuter()->RandomizeSpecialSpawnTimers();
		SetSpawnDirectionFilter();
	}

	char pszMusicScriptString[64];
	Q_snprintf( pszMusicScriptString, sizeof( pszMusicScriptString ), "%c_CustomFinaleMusic%1d", m_CustomFinaleRandomPrefix, m_iCustomFinaleStageCount );

	char pszMusicNameBuffer[128];
	const char *pMusicName = GetOuter()->GetScriptValue( pszMusicScriptString, NULL, pszMusicNameBuffer, sizeof( pszMusicNameBuffer ) );

	ChangeScriptedEventStage( stageResult, pMusicName );

	CScriptScope &localScriptScope = GetOuter()->m_Scripts[CDirector::LOCAL_SCRIPT];
	HSCRIPT hOnBeginCustomFinaleStage = localScriptScope.LookupFunction( "OnBeginCustomFinaleStage" );
	if ( hOnBeginCustomFinaleStage )
	{
		localScriptScope.Call( hOnBeginCustomFinaleStage, NULL, m_iCustomFinaleStageCount, (int)stageResult );
		g_pScriptVM->ReleaseFunction( hOnBeginCustomFinaleStage );
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::ChangeScriptedEventStage( int nextStage, const char *pMusicName )
{
	switch ( nextStage )
	{
	case CUSTOM_STAGE_NONE:
		ChangeFinaleStage( FINALE_CUSTOM_NONE, pMusicName );
		break;

	case CUSTOM_STAGE_SETUP:
		InitScriptedSetupStage( );
		ChangeFinaleStage( FINALE_CUSTOM_SETUP, pMusicName );
		break;

	case CUSTOM_STAGE_PANIC:
		ChangeFinaleStage( FINALE_CUSTOM_PANIC, pMusicName );
		break;

	case CUSTOM_STAGE_TANK:
		{
			InitScriptedTankStage();
			ChangeFinaleStage( FINALE_CUSTOM_TANK, pMusicName );

			int finaleTankLimit = GetOuter()->GetFinaleTankLimit();
			if ( finaleTankLimit >= 0)
				m_iScriptedStageValue = 1;

			break;

		}
	case CUSTOM_STAGE_SCRIPTED:
		{
			ChangeFinaleStage( FINALE_CUSTOM_SCRIPTED, pMusicName );

			char pszNameBuffer[128];
			const char *pScriptName = GetOuter()->GetScriptValue( m_pszScriptString, NULL, pszNameBuffer, sizeof( pszNameBuffer ) );
			if ( pScriptName )
			{
				GetOuter()->BeginLocalScript( pScriptName );
			}
			else
			{
				Warning( "Couldn't find a script name for custom scripted stage %s\n", m_pszScriptString );
			}

			// Start the timer for how long this stage needs to run, at a minimum.  If no value
			// is set, the minimum is 1 second.
			m_MinCustomFinaleLengthTimer.Start( GetOuter()->GetScriptValue( "MinimumStageTime", 1.0f ) );
			break;
		}
	case CUSTOM_STAGE_DELAY:
		InitScriptedDelayStage();
		ChangeFinaleStage( FINALE_CUSTOM_DELAY, pMusicName );
		break;

	case CUSTOM_STAGE_CLEAROUT:
		Msg("Going into Old ClearNWait");
		m_finaleBetweenStageTimer.Invalidate();
		TheNextBots().StartAssault(); 
		ChangeFinaleStage( FINALE_CUSTOM_CLEAROUT, pMusicName );
		break;

	case CUSTOM_STAGE_ESCAPE:
		InitScriptedEscapeStage();
		ChangeFinaleStage( FINALE_CUSTOM_ESCAPE, pMusicName );
		break;

	case CUSTOM_STAGE_RESULTS:
		InitScriptedResultsStage();
		ChangeFinaleStage( FINALE_CUSTOM_RESULTS, pMusicName );
		break;

	case -1:
	default:

		// If this is just for a panic event, simply turn off the finale
		if ( IsCustomPanicFinale() )
		{
			m_finaleType = FT_NONE;
		}
		else
		{
			InitScriptedEscapeStage();
			ChangeFinaleStage( FINALE_HORDE_ESCAPE, pMusicName );
		}

		GetOuter()->EndLocalScript();
		break;
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::EndCustomScriptedStage( void )
{
	m_nCustomFinaleStagesToSkip++;
}

//--------------------------------------------------------------------------------------------------------
class CSurvivorRecalculateActiveArea
{
public:
	bool operator() ( CTerrorPlayer *player )
	{
		player->ClearLastKnownArea();
		player->UpdateLastKnownArea();

		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::InitScriptedSetupStage( void )
{
	if ( m_iScriptedStageValue > 0 )
	{
		m_finaleBetweenStageTimer.Start( m_iScriptedStageValue );
		Msg( "Starting setup stage, will expire in %d second(s).\n", m_iScriptedStageValue );
	}
	else
	{
		m_finaleBetweenStageTimer.Invalidate();
		Msg( "Starting setup stage of unlimited duration.\n" );
	}
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorScriptedEventManager::UpdateScriptedSetupStage( void )
{
	// This just means do nothing!
	if ( !m_finaleBetweenStageTimer.HasStarted() || !m_finaleBetweenStageTimer.IsElapsed() )
		return true;

	return false;
}


//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::UpdateScriptedPanicStage( int waveCount )
{
	if ( !IsPanicEventActive() )
	{
		//Msg("Starting panic event of %d wave(s).\n", m_iScriptedStageValue );
		StartPanicEvent( waveCount );
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::InitScriptedTankStage( void )
{
	m_isWaitingForTankToSpawn = false;
	m_TankSpawnTimer.Start( 1.0f );
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorScriptedEventManager::UpdateScriptedTankStage( int &tankCount )
{
	return Named::CDirectorScriptedEventManager_UpdateScriptedTankStage.Invoke( [&]() -> bool
	{
	// If we still have tanks to spawn
	if ( tankCount > 0 )
	{
		if ( m_TankSpawnTimer.HasStarted() )
		{
			if ( m_TankSpawnTimer.IsElapsed() )
			{
				Vector tankSpawnPos;
				CTerrorPlayer *pTank = NULL;
				const int maxTankSpawnPosRetry = 10;
				if ( TheZombieManager->GetRandomPZSpawnPosition( ZOMBIE_TANK, maxTankSpawnPosRetry, NULL, &tankSpawnPos ) )
				{
					pTank = TheZombieManager->SpawnTank( tankSpawnPos, QAngle( 0.0f, RandomFloat( 0.0f, 360.0f ), 0.0f ) );
				}

				if ( pTank )
				{
					GetOuter()->TryOfferingTankBot( pTank );

					m_isWaitingForTankToSpawn = true;
				}
				else
				{
					Warning( "Failed to create tank during custom tank finale phase.\n" );
					StopTankMusic();
				}

				tankCount--;
				m_TankSpawnTimer.Invalidate();
			}
		}
		else
		{
			m_TankSpawnTimer.Start( DirectorCustomFinaleTankSpacing.GetFloat() );
		}
	}
	else if ( m_isWaitingForTankToSpawn )
	{
		if ( GetOuter()->IsTankInPlay() )
			m_isWaitingForTankToSpawn = false;
	}
	else if ( !GetOuter()->IsTankInPlay() )
	{
		// Stage is finished
		return false;
	}

	return true;
	}, this, tankCount );
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::UpdateClearNWaitStage( void )
{
	int nCommonLeft = GetTacticalServices()->GetCommonInfectedCount();
	LivePlayerCounter specialsAlive( TEAM_ZOMBIE );
	ForEachPlayer( specialsAlive );    // secretly increment the counter in the counter, if you see what i mean
	int nSpecialsLeft = specialsAlive.GetCount();

	if ( !m_clearoutTimer.HasStarted() || nCommonLeft != m_nClearoutInfected || nSpecialsLeft != m_nClearoutSpecials )
	{
		Msg("SCRIPTED_MODE: Old Clearout Stage Timer reset to %d seconds.\n", m_iScriptedStageValue );
		m_clearoutTimer.Start( m_iScriptedStageValue );     // we assume 15s w/o the infected count changing means something stuck
	}
	m_nClearoutInfected = nCommonLeft;
	m_nClearoutSpecials = nSpecialsLeft;

	// Quick hack to keep the current wave active if any witches are still alive
	int nWitches = TheDirector->GetWitchCount();
	int nTanks = TheDirector->GetTankCount();
	if ( nWitches == 0 && nTanks == 0 &&
		( ( nCommonLeft <= DirectorPrivate_DirectorFinaleClearCount.GetInt() && nSpecialsLeft == 0) ||
		( m_clearoutTimer.IsElapsed() && nCommonLeft <= 10 && nSpecialsLeft <= 1 ) ) )
	{
		IncrementCustomFinaleStage();
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::InitScriptedDelayStage( void )
{
	m_finaleBetweenStageTimer.Invalidate();
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorScriptedEventManager::UpdateScriptedDelayStage( int delayTime )
{
	if ( delayTime == -1 ) // Infinite
		return true;

	else if ( !m_finaleBetweenStageTimer.HasStarted() )
	{
		// Msg("Starting delay of %d seconds.\n", m_iScriptedStageValue );
		m_finaleBetweenStageTimer.Start( delayTime );
		TerrorGameRules()->SetHoldoutCooldownEndTime( gpGlobals->curtime + delayTime );
	}
	else if ( m_finaleBetweenStageTimer.IsElapsed() || m_bClearNWaitForceFinish )
	{
		// Msg("Ok, Delay done, moving on...");
		m_bClearNWaitForceFinish = false;
		return false;
	}
	return true;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::InitScriptedEscapeStage( void )
{
	m_isWaitingForTankToSpawn = false;
	m_TankSpawnTimer.Start( 1.0f );

	// Done with the scripted part, kick off the escape!
	SendInRescueVehicle();

	// Set our common limit for the escape phase before we end the script
	GetOuter()->SetHordeEscapeCommonLimit( GetOuter()->GetScriptValue( "HordeEscapeCommonLimit", -1 ) );
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::UpdateScriptedEscapeStage( void )
{
	// the horde just keeps coming
	if ( !IsPanicEventActive() )
	{
		StartPanicEvent( 1 );
	}

	if ( IsGauntletFinale() ) // @HACK: Putting this in coarsely, planning to replace with a better script based solution, or at least codify once proven in playtest [3/4/2009 tom]
	{
		static float timeTankDied;
		static bool bTankWasInPlay;

		if ( bTankWasInPlay && !GetOuter()->IsTankInPlay() )
		{
			timeTankDied = gpGlobals->curtime;
		}

		bTankWasInPlay = GetOuter()->IsTankInPlay();

		if ( gpGlobals->curtime - timeTankDied < 20 )
		{
			return;
		}
	}

	// tanks just keep showing up
	if ( m_finaleBetweenStageTimer.IsElapsed() && !GetOuter()->IsTankInPlay() )
	{
		if ( GetOuter()->GetScriptValue( "EscapeSpawnTanks", true ) )
		{
			Vector tankSpawnPos;
			CTerrorPlayer *pTank = NULL;
			const int maxTankSpawnPosRetry = 10;
			if ( TheZombieManager->GetRandomPZSpawnPosition( ZOMBIE_TANK, maxTankSpawnPosRetry, NULL, &tankSpawnPos ) )
			{
				pTank = TheZombieManager->SpawnTank( tankSpawnPos, QAngle( 0.0f, RandomFloat( 0.0f, 360.0f ), 0.0f ) );
			}
			if ( pTank )
			{
				GetOuter()->TryOfferingTankBot( pTank );
			}

			m_finaleBetweenStageTimer.Start( DirectorFinaleStageDelay.GetFloat() );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::InitScriptedResultsStage( void )
{
	m_finaleBetweenStageTimer.Invalidate();
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorScriptedEventManager::UpdateScriptedResultsStage( int delayTime )
{
	if ( !m_finaleBetweenStageTimer.HasStarted() )
	{
		m_finaleBetweenStageTimer.Start( delayTime );
	}
	else if ( m_finaleBetweenStageTimer.IsElapsed() )
	{
		return false;
	}
	return true;
}


//--------------------------------------------------------------------------------------------------------
/**
* Update specialized finale drama. Return true if finale is active.
*/
bool CDirectorScriptedEventManager::UpdateFinale( void )
{
	// Need to call this even before finale starts (can fail it in versus before hitting the button...)
	UpdateSacrificeFinaleFailure();

	if ( !IsFinale() )
	{
		return false;
	}

	return UpdateScriptedEventStage();
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::UpdateScriptedEvents( void )
{
	TheDirector->GetChallengeMode()->UpdateChallengeMode();
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorScriptedEventManager::UpdateScriptedEventStage( void )
{
	bool bBlockMobSpawn = true;
	const int maxTankSpawnPosRetry = 10;
	Vector tankSpawnPos;

	switch( m_scriptedEventStage )
	{
	case FINALE_GAUNTLET_START:
		{
			ChangeFinaleStage( FINALE_GAUNTLET_HORDE );
			m_hasTankSpawned = false;

			// @HACK: the bridge is fully down now, so force a recalc of the active area
			CSurvivorRecalculateActiveArea calcActiveArea;
			ForEachSurvivor( calcActiveArea );

			// Starting the finale now
			TheZombieManager->OnFinaleStart();

			// Spawn the initial mob
			TheZombieManager->SpawnMob( TheDirector->GetMobSize() );

			// And start waiting for the next one
			GetOuter()->m_mobSpawnTimer.Start( RandomFloat( GetOuter()->GetMobSpawnMinInterval(), GetOuter()->GetMobSpawnMaxInterval() ) );

			break;
		}

	case FINALE_GAUNTLET_HORDE_BONUSTIME:
		{
			// If we had some bonus time, wait for it to expire
			if ( m_BonusTimer.HasStarted() && !m_BonusTimer.IsElapsed() )
			{
				break;
			}

			m_BonusTimer.Invalidate();

			// Spawn a mob and go back to normal mode
			GetOuter()->m_mobSpawnTimer.Start( RandomFloat( GetOuter()->GetMobSpawnMinInterval(), GetOuter()->GetMobSpawnMaxInterval() ) );

			TheZombieManager->SetPendingMobCount( 0 );
			TheZombieManager->SpawnMob( TheDirector->GetMobSize() );

			ChangeFinaleStage( FINALE_GAUNTLET_HORDE );

			break;
		}

	case FINALE_GAUNTLET_HORDE:
		{
			// If we've entered this mode with an invalidly long timer, reestablish it.
			if ( GetOuter()->m_mobSpawnTimer.GetRemainingTime() > GetOuter()->GetMobSpawnMaxInterval() )
				GetOuter()->m_mobSpawnTimer.Start( RandomFloat( GetOuter()->GetMobSpawnMinInterval(), GetOuter()->GetMobSpawnMaxInterval() ) );

			// If the mob spawn timer has elapsed, go into bonus time mode
			if ( GetOuter()->m_mobSpawnTimer.IsElapsed() )
			{
				if ( m_fBonusTime > 0.0f )
				{
					m_BonusTimer.Start( m_fBonusTime );
				}

				ChangeFinaleStage( FINALE_GAUNTLET_HORDE_BONUSTIME );
			}

			break;
		}

	case FINALE_GAUNTLET_BOSS_INCOMING:
		{
			float tankKiteDist = m_fFlowOnGauntletTankSpawn + GetOuter()->GetScriptValue( "CustomTankKiteDistance", DirectorGauntletTankKiteDist.GetFloat() );
			// If we've gone too far or cleared out all the common infected, spawn the tank
			if ( GetOuter()->m_fFurthestSurvivorFlowDistance > ( tankKiteDist ) || ( GetTacticalServices()->GetCommonInfectedCount() == 0 ) )
			{
				m_fFlowOnGauntletTankSpawn = GetOuter()->m_fFurthestSurvivorFlowDistance;
				ChangeFinaleStage( FINALE_GAUNTLET_BOSS );
			}

			break;
		}

	case FINALE_GAUNTLET_BOSS:
		{
			float tankKiteDist = m_fFlowOnGauntletTankSpawn + GetOuter()->GetScriptValue( "CustomTankKiteDistance", DirectorGauntletTankKiteDist.GetFloat() );
			// If they have moved too far past where the tank spawned, start generating the horde again
			if ( GetOuter()->m_fFurthestSurvivorFlowDistance > tankKiteDist )
			{
				ChangeFinaleStage( FINALE_GAUNTLET_HORDE );
			}

			if ( m_isWaitingForTankToSpawn )
			{
				// Waiting for the tank to actually come into play after we spawned him
				if ( GetOuter()->IsTankInPlay() )
				{
					m_hasTankSpawned = true;
					m_isWaitingForTankToSpawn = false;
				}

				// If we've waited too long, bail
				if ( m_TankSpawnTimer.IsElapsed() )
				{
					m_hasTankSpawned = false;
					m_isWaitingForTankToSpawn = false;
					m_TankSpawnTimer.Invalidate();
				}

			}
			else if ( !GetOuter()->IsTankInPlay() )
			{
				if ( m_hasTankSpawned )
				{
					// We have spawned a tank but he's no longer in play (ie. those bastards killed him), so go back to the normal horde gauntlet
					ChangeFinaleStage( FINALE_GAUNTLET_HORDE );
				}
				else
				{
					// No tank and we haven't created one yet, so try to create one
					CTerrorPlayer *pTank = NULL;
					if ( TheZombieManager->GetRandomPZSpawnPosition( ZOMBIE_TANK, maxTankSpawnPosRetry, NULL, &tankSpawnPos ) )
					{
						pTank = TheZombieManager->SpawnTank( tankSpawnPos, QAngle( 0.0f, RandomFloat( 0.0f, 360.0f ), 0.0f ) );
					}

					if ( pTank )
					{
						GetOuter()->TryOfferingTankBot( pTank );
						m_isWaitingForTankToSpawn = true;
						m_hasTankSpawned = false;

						m_TankSpawnTimer.Start( 5.0f ); // give the tank 5 seconds to become active
					}
					else
					{
						DevMsg( "Failed to create tank during custom tank finale phase.\n" );
						StopTankMusic();
					}
				}
			}
			break;
		}

	case FINALE_GAUNTLET_ESCAPE:
		{
			if ( m_isWaitingForTankToSpawn )
			{
				// Waiting for the tank to actually come into play after we spawned him
				if ( GetOuter()->IsTankInPlay() )
				{
					m_hasTankSpawned = true;
					m_isWaitingForTankToSpawn = false;
					m_TankSpawnTimer.Invalidate();
				}

				// If we've waited too long, bail
				if ( m_TankSpawnTimer.IsElapsed() )
				{
					m_hasTankSpawned = false;
					m_isWaitingForTankToSpawn = false;
					m_TankSpawnTimer.Invalidate();
				}
			}

			if ( !GetOuter()->IsTankInPlay() )
			{
				if ( !m_TankSpawnTimer.HasStarted() )
				{
					m_TankSpawnTimer.Start( 20.0f ); // 20 seconds between tanks
				}

				if ( m_TankSpawnTimer.IsElapsed() )
				{
					CTerrorPlayer *pTank = NULL;
					if ( TheZombieManager->GetRandomPZSpawnPosition( ZOMBIE_TANK, maxTankSpawnPosRetry, NULL, &tankSpawnPos ) )
					{
						pTank = TheZombieManager->SpawnTank( tankSpawnPos, QAngle( 0.0f, RandomFloat( 0.0f, 360.0f ), 0.0f ) );
					}

					if ( pTank )
					{
						GetOuter()->TryOfferingTankBot( pTank );
						m_isWaitingForTankToSpawn = true;
						m_TankSpawnTimer.Start( 5.0f ); // give the tank 5 seconds to become active
					}
				}
			}

			if ( GetOuter()->m_mobSpawnTimer.IsElapsed() )
			{
				GetOuter()->m_mobSpawnTimer.Start( GetOuter()->GetMobSpawnMinInterval() );

				TheZombieManager->SetPendingMobCount( 0 );
				TheZombieManager->SpawnMob( TheDirector->GetMobSize() );
			}

			break;
		}

	case FINALE_CUSTOM_NONE:
		// Do nothing
		break;

	case FINALE_CUSTOM_SETUP:
		{
			if ( !UpdateScriptedSetupStage() )
			{
				IncrementCustomFinaleStage();
			}
			break;
		}

	case FINALE_CUSTOM_PANIC:
		{
			UpdateScriptedPanicStage( m_iScriptedStageValue );

			// We increment to the next stage in OnPanicEventFinished(), not here.
			break;
		}

	case FINALE_CUSTOM_TANK:
		{
			if ( !UpdateScriptedTankStage( m_iScriptedStageValue ) )
			{
				IncrementCustomFinaleStage();
			}

			bBlockMobSpawn = !GetOuter()->GetShouldAllowMobsWithTank();
			break;
		}

	case FINALE_CUSTOM_SCRIPTED:

		// Check if there's a pending request to skip the custom finale stage, but ensure that 
		// the minimum time for the custom stage has elapsed
		if ( ( m_nCustomFinaleStagesToSkip > 0 ) && m_MinCustomFinaleLengthTimer.HasStarted() && m_MinCustomFinaleLengthTimer.IsElapsed() )
		{
			if ( m_scriptedEventStage == FINALE_CUSTOM_SCRIPTED )
			{
				// Kill the custom script before moving on to the next stage
				TheDirector->EndLocalScript();
			}

			IncrementCustomFinaleStage();

			m_MinCustomFinaleLengthTimer.Invalidate();
			m_nCustomFinaleStagesToSkip--;

			break;
		}
		else
		{
			// We're running a custom scripted stage, so return false so the regular spawning logic runs
			return false;
		}

	case FINALE_CUSTOM_DELAY:
		{
			if ( !UpdateScriptedDelayStage( m_iScriptedStageValue ) )
			{
				IncrementCustomFinaleStage();
			}
			break;
		}

	case FINALE_CUSTOM_CLEAROUT:
		UpdateClearNWaitStage();
		break;

	case FINALE_CUSTOM_ESCAPE:
		UpdateScriptedEscapeStage();
		break;

	case FINALE_CUSTOM_RESULTS:
		if ( !UpdateScriptedResultsStage( m_iScriptedStageValue ) )
		{
			ChangeFinaleStage( FINALE_CUSTOM_NONE );
			GetOuter()->InitiateEndScenario();
		}
		break;

	case FINALE_GAUNTLET_1:
		{
			// Panic forever, waiting on input to move to next state....
			break;
		}

	case FINALE_HORDE_ATTACK_1:
		if ( GetOuter()->ForceTankSpawn() || ( !IsPanicEventActive() && !GetOuter()->IsAnySurvivorInCombat() ) )
		{
			// horde is dead 
			if ( m_finaleBetweenStageTimer.HasStarted() )
			{
				if ( m_finaleBetweenStageTimer.IsElapsed() )
				{
					// times up - send in the boss
					CTerrorPlayer *pTank = NULL;
					if ( TheZombieManager->GetRandomPZSpawnPosition( ZOMBIE_TANK, maxTankSpawnPosRetry, NULL, &tankSpawnPos ) )
					{
						pTank = TheZombieManager->SpawnTank( tankSpawnPos, QAngle( 0.0f, RandomFloat( 0.0f, 360.0f ), 0.0f ) );
					}
					if ( pTank )
					{
						GetOuter()->TryOfferingTankBot( pTank );

						if ( IsGauntletFinale() )
						{
							GetOuter()->EndLocalScript();
						}

						// avoid race condition
						m_isWaitingForTankToSpawn = true;

						ChangeFinaleStage( FINALE_HALFTIME_BOSS );
						m_finaleBetweenStageTimer.Invalidate();
						UTIL_LogPrintf( "%3.2f: Director: Finale state = FINALE_HALFTIME_BOSS\n", gpGlobals->curtime );

						GetOuter()->SetForceTankSpawn( false );
					}
				}
			}
			else
			{
				// wait a bit between attacks
				m_finaleBetweenStageTimer.Start( DirectorFinaleStageDelay.GetFloat() );
				GetOuter()->OnFinalePause();
			}
		}
		break;

	case FINALE_HALFTIME_BOSS:
		if ( m_isWaitingForTankToSpawn )
		{
			if ( GetOuter()->IsTankInPlay() )
			{
				// Tank has actually spawned in
				m_isWaitingForTankToSpawn = false;
				UTIL_LogPrintf( "%3.2f: Director: Halftime Tank has spawned.\n", gpGlobals->curtime );
			}
		}
		else if ( !GetOuter()->IsTankInPlay() && !GetOuter()->IsAnySurvivorInCombat() )
		{
			// boss is dead
			if ( m_finaleBetweenStageTimer.HasStarted() )
			{
				if ( m_finaleBetweenStageTimer.IsElapsed() )
				{
					// times up - send in the next horde
					ChangeFinaleStage( ( m_finaleType == FT_GAUNTLET )? FINALE_GAUNTLET_2 : FINALE_HORDE_ATTACK_2 );
					StartPanicEvent( ( m_finaleType == FT_GAUNTLET ) ? 1 : 2 );

					if ( IsGauntletFinale() )
					{
						GetOuter()->BeginLocalScript( "director_gauntlet" );
					}

					m_finaleBetweenStageTimer.Invalidate();
					UTIL_LogPrintf( "%3.2f: Director: Finale state = FINALE_HORDE_ATTACK_2\n", gpGlobals->curtime );

				}
			}
			else
			{
				// wait a bit between attacks
				m_finaleBetweenStageTimer.Start( DirectorFinaleStageDelay.GetFloat() );
				GetOuter()->OnFinalePause();
			}      
		}
		break;

	case FINALE_GAUNTLET_2:
		{
			if ( !m_bGauntletComplete )
			{
				// Panic forever, waiting on input to move to next state....
				break;
			}

			ChangeFinaleStage( FINALE_HORDE_ATTACK_2 );
			// Fall through...
		}

	case FINALE_HORDE_ATTACK_2:
		// --------------------------------
		// @HACK: fixup the state flow, this code only for test  [2/26/2009 tom]
		if ( IsGauntletFinale() )
		{
			//EndScript();
			ChangeFinaleStage( FINALE_HORDE_ESCAPE );
			m_finaleBetweenStageTimer.Start( RandomFloat( DirectorFinaleStageDelay.GetFloat(), DirectorFinaleStageDelay.GetFloat() * 2.0 ) );
		}
		else
			// --------------------------------
			if ( !IsPanicEventActive() && !GetOuter()->IsAnySurvivorInCombat() )
			{
				// horde is dead 
				if ( m_finaleBetweenStageTimer.HasStarted() )
				{
					if ( m_finaleBetweenStageTimer.IsElapsed() )
					{
						// times up - send in the final boss
						CTerrorPlayer *pTank = NULL;
						if ( TheZombieManager->GetRandomPZSpawnPosition( ZOMBIE_TANK, maxTankSpawnPosRetry, NULL, &tankSpawnPos ) )
						{
							pTank = TheZombieManager->SpawnTank( tankSpawnPos, QAngle( 0.0f, RandomFloat( 0.0f, 360.0f ), 0.0f ) );
						}

						if ( pTank )
						{
							if ( IsGauntletFinale() )
							{
								GetOuter()->EndLocalScript();
								ChangeFinaleStage( FINALE_HORDE_ESCAPE );
							}
							else
							{
								GetOuter()->TryOfferingTankBot( pTank );

								// avoid race condition
								m_isWaitingForTankToSpawn = true;

								ChangeFinaleStage( FINALE_FINAL_BOSS );
								m_finaleBetweenStageTimer.Invalidate();
								UTIL_LogPrintf( "%3.2f: Director: Finale state = FINALE_FINAL_BOSS\n", gpGlobals->curtime );

							}
						}
					}
				}
				else
				{
					// wait a bit between attacks
					m_finaleBetweenStageTimer.Start( DirectorFinaleStageDelay.GetFloat() );
					GetOuter()->OnFinalePause();
				}
			}
			break;

	case FINALE_FINAL_BOSS:
		if ( m_isWaitingForTankToSpawn )
		{
			if ( GetOuter()->IsTankInPlay() )
			{
				// Tank has actually spawned in
				m_isWaitingForTankToSpawn = false;
				UTIL_LogPrintf( "%3.2f: Director: Final Tank has spawned.\n", gpGlobals->curtime );
			}
		}
		else if ( !GetOuter()->IsTankInPlay() && !GetOuter()->IsAnySurvivorInCombat() )
		{
			// final boss is dead
			if ( m_finaleBetweenStageTimer.HasStarted() )
			{
				if ( m_finaleBetweenStageTimer.IsElapsed() )
				{
					// times up - send in the next horde
					StartPanicEvent( 1 );
					ChangeFinaleStage( FINALE_HORDE_ESCAPE );
					UTIL_LogPrintf( "%3.2f: Director: Finale state = FINALE_HORDE_ESCAPE\n", gpGlobals->curtime );

					// wait a moment before sending the next Tank out
					m_finaleBetweenStageTimer.Start( 2.0f * DirectorFinaleStageDelay.GetFloat() );

				}
			}
			else
			{
				// send in the rescue vehicle and start the final exodus
				SendInRescueVehicle();

				// wait a bit between attacks
				m_finaleBetweenStageTimer.Start( DirectorFinaleStageDelay.GetFloat() );
				GetOuter()->OnFinalePause();
			}
		}
		break;

	case FINALE_HORDE_ESCAPE:
		{
			UpdateScriptedEscapeStage();
		}
		break;
	}

	return bBlockMobSpawn;
}


//--------------------------------------------------------------------------------------------------------
/**
* Bring in the rescue vehicle and start the final escape to safety
*/
void CDirectorScriptedEventManager::SendInRescueVehicle( void )
{
	return Named::CDirectorScriptedEventManager_SendInRescueVehicle.Invoke( [&]() -> void
	{
	// Fire off a signal to the map that we've finished the normal finale waves
	CBaseEntity *trigger = gEntList.FindEntityByClassname( NULL, "trigger_finale" );
	if ( !trigger )
	{
		trigger = gEntList.FindEntityByClassname( NULL, "finale_trigger" );
	}

	if ( trigger )
	{
		variant_t emptyVariant;
		trigger->AcceptInput( "FinaleEscapeStarted", NULL, NULL, emptyVariant, 0 );

		IGameEvent * event = gameeventmanager->CreateEvent( "finale_escape_start" );
		if ( event )
		{
			gameeventmanager->FireEvent( event );
		}
	}

	StartRunToEscapeVehicle();
	}, this );
}


//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::OnRescueVehicleReady( void )
{
	StartRunToEscapeVehicle();
}


//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::StartRunToEscapeVehicle( void )
{
	if ( !m_bStartedRunToEscapeVehicle )
	{
		// head for the escape vehicle!
		FinaleEscapeStart start;
		ForEachTerrorPlayer( start );

		m_bStartedRunToEscapeVehicle = true;
	}
}

//--------------------------------------------------------------------------------------------------------
float CDirectorScriptedEventManager::GetHoldoutCooldownEndTime( void )
{
	return TerrorGameRules()->GetHoldoutCooldownEndTime();
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::SetHoldoutCooldownEndTime( float fTime )
{
	if (m_finaleBetweenStageTimer.HasStarted())
	{
		m_finaleBetweenStageTimer.Start( fTime - gpGlobals->curtime );
		TerrorGameRules()->SetHoldoutCooldownEndTime( fTime );
	}
	else
		Warning("WARNING: trying to set new Cooldown time, but timer isnt running\n");
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::PlayMegaMobWarningSounds()
{
	// no commons, don't bother
	if ( TheDirector->GetCommonInfectedLimit() == 0 )
		return;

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
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorScriptedEventManager::IsMobRushAllowed( void ) const
{
	ScriptedEventStage stage = GetScriptedEventStage();
	if ( !GetScriptedEventManager()->IsCustomScriptedStageActive() && !( stage == FINALE_CUSTOM_TANK && TheDirector->GetShouldAllowMobsWithTank() ) )
	{
		// if all Survivors are in a battlefield area, don't create mobs
		if ( GetScriptedEventManager()->IsPanicEventActive() || GetScriptedEventManager()->AreAllSurvivorsInBattlefield() ) 
		{
			return false;
		}
	}

	if ( stage == FINALE_CUSTOM_SETUP || stage == FINALE_CUSTOM_DELAY )
	{
		return false;
	}

	return true;
}

//--------------------------------------------------------------------------------------------------------
/**
* Check if a map-driven "panic event" has occurred, as the "reaction time" for it has passed
*/
void CDirectorScriptedEventManager::UpdatePanicEvents( void )
{
	switch( m_panicStage )
	{
	case STAGE_INITIAL_DELAY:
		if ( m_panicStageTimer.IsElapsed() )
		{
			// delay is over, go to first attack
			m_panicStage = STAGE_MEGA_MOB;
			DevMsg( "STAGE_INITIAL_DELAY -> STAGE_MEGA_MOB\n" );
			m_panicAttackCount = 0;
			
			PlayMegaMobWarningSounds();
		}
		break;

	case STAGE_MEGA_MOB:
		{
			// alert all wanderers
			AttackClosestSurvivor attack;
			TheNextBots().ForEachBot( attack );

			if ( GetOuter()->GetMegaMobSize() > 1 )
			{
				TheZombieManager->SpawnMegaMob();

			}

			// go to next stage
			++m_panicAttackCount;
			m_panicStage = STAGE_WAIT_FOR_COMBAT_TO_END;
			m_panicStageTimer.Start( 10.0f );
			DevMsg( "STAGE_MEGA_MOB -> STAGE_WAIT_FOR_COMBAT_TO_END\n" );
		}
		break;

	case STAGE_WAIT_FOR_COMBAT_TO_END:
		{
			// wait until all mobs and/or tanks are gone
			if ( TheZombieManager->GetPendingMobCount() > 0 )
			{
				// wait for a short while after last zombie is spawned before declaring combat "over" in case someone gets stuck
				m_panicStageTimer.Start( 10.0f );
				TheZombieManager->ValidatePendingMobCount();
			}

			// also check specials and totalspecials counters
			if ( TheDirector->GetChallengeMode()->IsChallengeModeActive() )
			{	
				static char *specialTotalScriptEntries[] = 
				{
					"TotalSmokers",
					"TotalBoomers",
					"TotalHunters",
					"TotalSpitters",
					"TotalJockeys",
					"TotalChargers",
				};
				int iPendingSpecials = 0;
				bool bHaveALimit = false, bVal = false;
				for (int i = 0 ; i < NUM_SPECIAL_ZOMBIES; i++ )
				{
					int iLimit = 0;
					iLimit = GetOuter()->GetScriptValue( specialTotalScriptEntries[i], iLimit);
					if (iLimit)
					{
						int iDelta = iLimit - TheZombieManager->GetSpecialsSpawnedThisWave( i );
						iPendingSpecials += iDelta < 0 ? 0 : iDelta;
						bHaveALimit = true;
					}
				}
				int iTotalSpecials = 0;
				iTotalSpecials = GetOuter()->GetScriptValue( "TotalSpecials", iTotalSpecials);
				if (iTotalSpecials)
				{
					int iDelta = iTotalSpecials - TheZombieManager->GetTotalSpecialsSpawnedThisWave();
					iPendingSpecials += iDelta < 0 ? 0 : iDelta;
					bHaveALimit = true;
				}
				if (iPendingSpecials > 0)
				{
					m_panicStageTimer.Start(10.0f);
				}
				else if ( bHaveALimit && GetOuter()->GetScriptValue("PanicSpecialsOnly", bVal) )
				{
					m_panicStageTimer.Invalidate();  // does this work for force isElapsed??? Or do i have to add a flag
					TheZombieManager->ClearPendingMobCount();
					DevMsg("Hoping to kick out of mode, finished the specials\n");
				}
			}

			if ( m_panicStageTimer.IsElapsed() )
			{
				bool bPanicForever = ShouldPanicForever();
				// if there have been enough attacks, the event is done
				if ( m_panicAttackCount >= m_panicAttackWaveCount && !bPanicForever )
				{
					// reset the mob timers
					GetOuter()->OnMobRushStart();

					m_panicStage = STAGE_DONE;
					CL4D_GameStats.Event_PanicEventOver();
					DevMsg( "STAGE_WAIT_FOR_COMBAT_TO_END -> STAGE_DONE\n" );

					// the panic event has stopped
					m_isBattlefieldPanicEventActive = false;

					OnPanicEventFinished();
				}
				else
				{
					// wait for a bit before the next attack
					m_panicStage = STAGE_PAUSE;

					m_panicStageTimer.Start( RandomFloat( GetOuter()->GetPanicWavePauseMin(), GetOuter()->GetPanicWavePauseMax() ) );

					DevMsg( "STAGE_WAIT_FOR_COMBAT_TO_END -> STAGE_PAUSE\n" );
					if ( IsFinale() && !bPanicForever )
					{
						GetOuter()->OnFinalePause();
					}
				}
			}
		}
		break;		

	case STAGE_PAUSE:
		if ( m_panicStageTimer.IsElapsed() && ( GetOuter()->GetTempoState() == CDirector::BUILD_UP || !GetOuter()->ShouldPausePanicWhenRelaxing() ) )
		{
			// delay is over, go to next attack
			m_panicStage = STAGE_MEGA_MOB;
			DevMsg( "STAGE_PAUSE -> STAGE_MEGA_MOB\n" );
		}
		break;

	case STAGE_DONE:
		// panic attacks are done
		break;
	}
}

//--------------------------------------------------------------------------------------------------------
int CDirectorScriptedEventManager::DrawDebugNonVirtual( int iLine )
{
	static const char *stageName[] =
	{
		"GAUNTLET_1",
		"HORDE_ATTACK_1",
		"HALFTIME_BOSS",
		"GAUNTLET_2",
		"HORDE_ATTACK_2",
		"FINAL_BOSS",
		"HORDE_ESCAPE",
		"CUSTOM_PANIC",
		"CUSTOM_TANK",
		"CUSTOM_SCRIPTED",
		"CUSTOM_DELAY",
		"CUSTOM_CLEARNWAIT",
		"GAUNTLET_START",
		"GAUNTLET_HORDE",
		"GAUNTLET_HORDE_BONUSTIME",
		"GAUNTLET_BOSS_INCOMING",
		"GAUNTLET_BOSS",
		"GAUNTLET_ESCAPE",
		"CUSTOM_NONE",
		"CUSTOM_SETUP",
		"CUSTOM_SPECIAL_EVENT",
		"CUSTOM_ESCAPE",
		"CUSTOM_RESULTS"
	};
	static const char *finaleStageNames[] =
	{
		"STAGE_PANIC",
		"STAGE_TANK",
		"STAGE_DELAY",
		"STAGE_SCRIPTED",
		"STAGE_CLEAROUT",
		"STAGE_SETUP",
		"STAGE_SPECIAL_EVENT",
		"STAGE_ESCAPE",
		"STAGE_RESULTS",
		"STAGE_NONE"
	};

	CFmtStr msg;
	const float deltaT = NDEBUG_PERSIST_TILL_NEXT_SERVER;

	if ( GetOuter()->GetChallengeMode()->IsChallengeModeActive() )
	{
		int sval  = GetOuter()->GetScriptValue( "ScriptedStageValue", 1 );
		int stype = GetOuter()->GetScriptValue( "ScriptedStageType", CUSTOM_STAGE_NONE );
		if ( stype != CUSTOM_STAGE_NONE )
			msg.sprintf( "Mutation: %s Stage %s val %d (script %s)", GetOuter()->GetGameMode(), stageName[m_scriptedEventStage], sval, finaleStageNames[stype] );
		else
			msg.sprintf( "Mutation: %s Stage %s", GetOuter()->GetGameMode(), stageName[m_scriptedEventStage] );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 155, 255, 155, 255, deltaT );
	}

	if ( IsGauntletFinale() )
	{
		iLine++;
		AddDebugTextLine( 0.01f, 0.0f, iLine++, "GAUNTLET FINALE", 255, 255, 255, 255, deltaT );

		msg.sprintf( "  Common Limit = %d", GetOuter()->GetCommonInfectedLimit() );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );

		msg.sprintf( "  Mob Spawn Time Range: %d to %d seconds", (int)GetOuter()->GetMobSpawnMinInterval(), (int)GetOuter()->GetMobSpawnMaxInterval() );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );

		msg.sprintf( "  Max Mob Spawn Distance: %d", (int)TheZombieManager->GetZombieSpawnRange() );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );

		msg.sprintf( "  Movement threshold: %d", (int)m_fFlowMovementThreshold );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );

		msg.sprintf( "  Movement time: %02d seconds.", (int)ceilf( m_MovementTimer.GetRemainingTime() ) );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );

		msg.sprintf( "  Current Bonus: %02d seconds.", (int)ceilf( m_fBonusTime ) );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );

		if ( m_BonusTimer.HasStarted() )
		{
			msg.sprintf( "  Bonus countdown: %2d seconds remaining.", (int)ceilf( m_BonusTimer.GetRemainingTime() ) );
			AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
		}

		iLine++;  // dont move the line unless we did something
	}

	if ( IsFinale() )
	{
		if ( IsCustomPanicFinale() )
			msg.sprintf( "PANIC EVENT - CUSTOM (%c)", m_CustomFinaleRandomPrefix );
		if ( IsCustomFinale() )
			msg.sprintf( "FINALE - CUSTOM (%c)", m_CustomFinaleRandomPrefix );
		else if ( IsGauntletFinale() )
			msg.sprintf( "FINALE - GAUNTLET" );
		else
			msg.sprintf( "FINALE - STANDARD" );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 0, 255, 0, 255, deltaT );

		switch ( m_scriptedEventStage )
		{
		case FINALE_CUSTOM_PANIC: msg.sprintf( "  stage #%d: %s (%d waves remaining, timer at %d)", m_iCustomFinaleStageCount, stageName[m_scriptedEventStage], m_panicAttackWaveCount - m_panicAttackCount, (int)ceilf( m_panicStageTimer.GetRemainingTime() ) ); break;
		case FINALE_CUSTOM_TANK:  msg.sprintf( "  stage #%d: %s (%d tanks active)", m_iCustomFinaleStageCount,  stageName[m_scriptedEventStage], GetOuter()->m_tankCount ); break;
		case FINALE_CUSTOM_SCRIPTED: msg.sprintf( "  stage #%d: %s (scripted, at least %d seconds remaining)", m_iCustomFinaleStageCount,  stageName[m_scriptedEventStage], (int)ceilf( m_MinCustomFinaleLengthTimer.GetRemainingTime() ) ); break;
		case FINALE_CUSTOM_DELAY: msg.sprintf( "  stage #%d: %s (%d seconds remaining)", m_iCustomFinaleStageCount,  stageName[m_scriptedEventStage], (int)ceilf(m_finaleBetweenStageTimer.GetRemainingTime()) ); break;
		case FINALE_CUSTOM_CLEAROUT: msg.sprintf( " stage #%d: %s (%d common/%d special, timer at %d)", m_iCustomFinaleStageCount, stageName[m_scriptedEventStage], m_clearNWaitInfectedCount, m_clearNWaitSpecialCount, (int)ceilf(m_ClearNWaitTimer.GetRemainingTime())  ); break;
		case FINALE_GAUNTLET_ESCAPE:
			{
				if ( GetOuter()->IsTankInPlay() )
					msg.sprintf( "  escape stage: %s", stageName[m_scriptedEventStage] );
				else
					msg.sprintf( "  escape stage: %s - %ds until next tank.", stageName[m_scriptedEventStage], (int)ceilf( m_TankSpawnTimer.GetRemainingTime() ) );
				break;
			}
		default: msg.sprintf( "  stage: %s", stageName[m_scriptedEventStage] ); break;
		}
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
	}

	if ( IsPanicEventActive() )
	{
		AddDebugTextLine( 0.01f, 0.0f, iLine++, "PANIC EVENT", 255, 255, 255, 255, deltaT );

		static const char *stageName[] =
		{
			"INITIAL_DELAY",
			"MEGA_MOB",
			"WAIT_FOR_COMBAT_TO_END",
			"PAUSE",
			"DONE",
		};

		msg.sprintf( "  stage: %s", stageName[m_panicStage] );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );

		msg.sprintf("  wave: %d (of %d total)", m_panicAttackCount, m_panicAttackWaveCount ) ;
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
	}

	return iLine;
}

void CDirectorScriptedEventManager::OnFinaleStarted( FinaleType_t finaleType )
{
	if ( IsFinale() )
	{
		UTIL_LogPrintf( "%3.2f: Director::OnFinaleStarted: ERROR - Finale already started.\n", gpGlobals->curtime );
		return;
	}

	UTIL_LogPrintf( "%3.2f: Director::OnFinaleStarted: Finale started.\n", gpGlobals->curtime );

	m_finaleType = finaleType;
	m_bGauntletComplete = false;
	m_bStartedRunToEscapeVehicle = false;
	GetOuter()->m_mapNumber = MAX( 1, GetOuter()->m_mapNumber );	// this lets us start a solo campaign on a finale map and still spawn mobs

	// remove all zombies outside of the finale area
	ClearNonFinaleAreasOfNextBots clearBots;
	TheNextBots().ForEachBot( clearBots );

	// clear any pending mobs to ensure a known mob size in the finale
	TheZombieManager->ClearPendingMobCount();
	TheZombieManager->OnFinaleStart();

	// start the initial horde
	bool bGauntlet = ( m_finaleType == FT_GAUNTLET );
	ChangeFinaleStage( ( bGauntlet ) ? FINALE_GAUNTLET_START : FINALE_HORDE_ATTACK_1 );
	m_finaleBetweenStageTimer.Invalidate();

	m_nCustomFinaleStagesToSkip = 0;
	m_MinCustomFinaleLengthTimer.Invalidate();

	// @TODO: redo gauntlet completely, get rid of this hackery [2/24/2009 tom]
	if ( bGauntlet )
	{
		GetOuter()->BeginLocalScript( "director_gauntlet" );
	}
	else if ( IsCustomFinale() )
	{
		char pszFinaleScriptName[256];
		Q_snprintf( pszFinaleScriptName, 256, "%s_finale", STRING( gpGlobals->mapname ) );
		GetOuter()->RunScript( pszFinaleScriptName, CDirector::MAP_SCRIPT );

		m_CurrentStageTimer.Start();
		m_iCustomFinaleStageCount = 0;
		m_iScriptedStageValue = 0;
		m_TankSpawnTimer.Invalidate();

		if ( GetOuter()->ShouldReselectCustomFinale() )
		{
			m_CustomFinaleRandomPrefix = 0; // Will this lock forever if there are multiple custom finales? [7/3/2009 tom]
			m_iCustomFinaleNumStages = 0;
		}

		// Start with the typical delay
		ChangeFinaleStage( FINALE_CUSTOM_DELAY );
		m_finaleBetweenStageTimer.Start( DirectorFinaleStageDelay.GetFloat() );

		if ( TheZombieManager->IsValidMapForJimmy() && TheZombieManager->IsValidDayForJimmy() )
		{
			TheZombieManager->StartJimmyTimer();
		}
	}
	else
	{
		StartPanicEvent( DirectorFinalePanicWaves.GetInt() );
	}


	UTIL_LogPrintf( "%3.2f: Director: Finale state = FINALE_HORDE_ATTACK_1\n", gpGlobals->curtime );


	m_isWaitingForTankToSpawn = false;

	// start the rush meter
	IGameEvent *pEvent = NULL;
	if( IsGauntletFinale() )
	{
		pEvent = gameeventmanager->CreateEvent( "gauntlet_finale_start" );

		m_fFlowMovementThreshold = GetOuter()->GetFurthestSurvivorFlow() + GetOuter()->GetGauntletMovementThreshold();
		m_MovementTimer.Start( GetOuter()->GetGauntletMovementTimerLength() );
		m_fBonusTime = 0.0f;
		m_BonusTimer.Invalidate();
	}
	else
	{
		pEvent = gameeventmanager->CreateEvent( "finale_start" );
	}

	if ( pEvent != NULL )
	{
		const char *szCampaign = "";
		if ( KeyValues *pMissionInfo = TerrorGameRules()->GetMissionInfo() )
		{
			szCampaign = pMissionInfo->GetString( "Name" );
		}

		pEvent->SetString( "campaign", szCampaign );
		gameeventmanager->FireEvent( pEvent );
	}

	// tell the players what's going on
	FinaleStart start;
	ForEachTerrorPlayer( start );
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::OnFinaleGauntletStopPanic()
{
	if ( m_finaleType == FT_GAUNTLET )
	{
		switch ( m_scriptedEventStage )
		{
		case FINALE_GAUNTLET_1:
			{
				ChangeFinaleStage( FINALE_HORDE_ATTACK_1 );
				TheZombieManager->SetPendingMobCount( RandomInt( 0, GetOuter()->GetScriptValue( "PreTankMobMax", 50 ) ) );
				break;
			}

		case FINALE_GAUNTLET_2:
			{
				ChangeFinaleStage( FINALE_HORDE_ATTACK_2 );
				TheZombieManager->SetPendingMobCount( RandomInt( 0, 20 ) );
				// fall through...
			}
		case FINALE_GAUNTLET_HORDE:
		case FINALE_GAUNTLET_HORDE_BONUSTIME:
			{
				if ( !m_hasTankSpawned )
				{
					m_isWaitingForTankToSpawn = false;
					TheZombieManager->SetPendingMobCount( 0 );
					m_fFlowOnGauntletTankSpawn = GetOuter()->GetFurthestSurvivorFlow();
					ChangeFinaleStage( FINALE_GAUNTLET_BOSS_INCOMING );
				}
				else
				{
					ChangeFinaleStage( FINALE_GAUNTLET_ESCAPE );
				}

				break;
			}

		default:
			{
				m_bGauntletComplete = true; // Protects against the level triggering before the states prior to gauntlet_2 are complete
			}
		}
	}
}

void CDirectorScriptedEventManager::OnRoundStartNonVirtual( void )
{
	m_finaleType = FT_NONE;
	GetFinaleData();
}

//--------------------------------------------------------------------------------------------------------
/**
* Are all of the Survivors in a "battlefield" area.
*/
bool CDirectorScriptedEventManager::AreAllSurvivorsInBattlefield( void ) const
{
	if ( m_hasBattlefieldBeenUsed )
	{
		// the battlefield panic event "ate" the battlefield
		return false;
	}

	SurvivorsInBattlefieldScan inBattlefield;
	return ( ForEachTerrorPlayer( inBattlefield ) && !inBattlefield.m_isTeamEmpty );
}



//--------------------------------------------------------------------------------------------------------
class NoSurvivorInBattlefieldOrFinaleScan
{
public:
	bool operator() ( CTerrorPlayer *player )
	{
		if ( player->IsAlive() && player->GetTeamNumber() == TEAM_SURVIVOR )
		{
			TerrorNavArea *area = (TerrorNavArea *)player->GetLastKnownArea();

			if ( area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_BATTLEFIELD | TerrorNavArea::SPAWN_FINALE ) )
			{
				// this survivor is in a battlefield/finale area
				return false;
			}
		}
		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
/**
* Is any Survivor in a "battlefield" area.
*/
bool CDirectorScriptedEventManager::IsAnySurvivorInBattlefieldOrFinaleArea( void ) const
{
	if ( m_hasBattlefieldBeenUsed )
	{
		// the battlefield panic event "ate" the battlefield
		return false;
	}

	NoSurvivorInBattlefieldOrFinaleScan notInBattlefield;
	return !ForEachTerrorPlayer( notInBattlefield );
}


//--------------------------------------------------------------------------------------------------------
void CMD_ForcePanicEvent( const CCommand &args )
{
	TheDirector->OnMapInvokedPanicEvent();
}
ConCommand DirectorForcePanicEvent( "director_force_panic_event", CMD_ForcePanicEvent, "Forces a 'PanicEvent' to occur", FCVAR_CHEAT );

//--------------------------------------------------------------------------------------------------------
bool CDirectorScriptedEventManager::GetSpecialRespawnInterval( float *pResult )
{
	if ( IsFinale() || IsBattlefieldPanicEventActive() )
	{
		*pResult = DirectorPrivate_DirectorSpecialBattlefieldRespawnInterval.GetFloat();
	}
	return false; // Don't block script
}

//--------------------------------------------------------------------------------------------------------
float CDirectorScriptedEventManager::GetScriptedEventStageRemainingTime( void )
{
	return m_finaleBetweenStageTimer.GetRemainingTime();
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::StartPanicEvent( int waveCount, CBasePlayer *pPlayerActivator )
{
	if ( GetOuter()->m_panicEventRestartThrottle.HasStarted() && !GetOuter()->m_panicEventRestartThrottle.IsElapsed() )
	{
		// already started
		UTIL_LogPrintf( "%3.2f: Director::StartPanicEvent( %d ): ERROR: It is too soon to restart a PanicEvent.\n", gpGlobals->curtime, waveCount );
		return;
	}

	UTIL_LogPrintf( "%3.2f: Director::StartPanicEvent( %d ): Panic event started.\n", gpGlobals->curtime, waveCount );

	GetOuter()->m_panicEventRestartThrottle.Start( 3.0f );

	// clear any pending mobs to ensure a known mob size for the panic event
	TheZombieManager->ClearPendingMobCount();

	m_panicStage = STAGE_INITIAL_DELAY;
	m_panicStageTimer.Start( RandomFloat( 1.0f, 2.0f ) );
	m_panicAttackCount = 0;
	UTIL_LogPrintf( "%3.2f: Director: Panic Stage = STAGE_INITIAL_DELAY\n", gpGlobals->curtime );

	m_panicAttackWaveCount = ( waveCount ) ? waveCount : 1;

	if ( IsACrecendoEvent() )
	{
		// someone started a crescendo event in the map
		m_hasBattlefieldBeenUsed = true;
		m_isBattlefieldPanicEventActive = true;

		if ( !waveCount )
		{
			if ( GetOuter()->GetMapArcValue() < 2 )
			{
				// ease up on the 1st crescendo
				m_panicAttackWaveCount = 1;
				UTIL_LogPrintf( "%3.2f: Director::StartPanicEvent: Staring 1 wave panic event\n", gpGlobals->curtime );
			}
			else
			{
				m_panicAttackWaveCount = 2;
				UTIL_LogPrintf( "%3.2f: Director::StartPanicEvent: Staring 2 wave panic event\n", gpGlobals->curtime );
			}
		}
	}

	TheZombieManager->ClearPerWaveSpecialsCount();

	// no commons, don't bother
	if ( GetOuter()->GetCommonInfectedLimit() == 0 )
		return;

	// Create the game event
	IGameEvent * event = gameeventmanager->CreateEvent( "create_panic_event" );
	if ( event )
	{
		event->SetInt( "userid", (pPlayerActivator) ? pPlayerActivator->GetUserID() : 0 );
		gameeventmanager->FireEvent( event );
	}
}


//--------------------------------------------------------------------------------------------------------
bool CDirectorScriptedEventManager::ShouldPanicForever()
{
	int result = DirectorPanicForever.GetInt();

	if ( IsGauntletFinale() && ( m_scriptedEventStage != FINALE_GAUNTLET_1 && m_scriptedEventStage != FINALE_GAUNTLET_2 ) ) // @HACK: punt for gauntlet until figure out correct fix for this case (i.e., only want panic forever in specific stages) [2/26/2009 tom]
	{
		return !!result;
	}

	return ( GetOuter()->GetScriptValue( "PanicForever", result ) == 1 );
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::ResetPanicEvent( void )
{
	m_panicStageTimer.Invalidate();
	GetOuter()->m_panicEventCooldownTimer.Invalidate();
	GetOuter()->m_panicEventRestartThrottle.Invalidate();
	m_panicStage = STAGE_DONE;
	m_hasBattlefieldBeenUsed = false;
	m_isBattlefieldPanicEventActive = false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorScriptedEventManager::IsACrecendoEvent( void ) const
{
	return IsAnySurvivorInBattlefieldOrFinaleArea() && TheDirector->GetChallengeMode()->AllowCrescendoEvents();
}

//--------------------------------------------------------------------------------------------------------
/**
* An entity in the map emitted a "panic" event
*/
bool CDirectorScriptedEventManager::OnMapInvokedPanicEventNonVirtual( CBasePlayer *pPlayerActivator, panic_event_reason_t reason )
{
	if ( reason == PANIC_EVENT_SCRIPTED )
	{
		m_finaleType = FT_CUSTOMPANIC;

		TheZombieManager->ClearPendingMobCount();

		ChangeFinaleStage( FINALE_CUSTOM_DELAY );
		m_finaleBetweenStageTimer.Start( 1.0f ); // start it after a second

		m_CurrentStageTimer.Invalidate();
		m_iCustomFinaleStageCount = 0;
		m_iCustomFinaleNumStages = 0;
		m_iScriptedStageValue = 0;
		m_TankSpawnTimer.Invalidate();

		if ( GetOuter()->ShouldReselectCustomFinale() )
		{
			m_CustomFinaleRandomPrefix = 0; // Will this lock forever if there are multiple custom finales? [7/3/2009 tom]
		}

		return true;
	}


	if( reason == PANIC_EVENT_REASON_CAR_ALARM || reason == PANIC_EVENT_GENERIC_ALWAYS_ALLOW )
	{
		// New behavior- successive car alarms are permitted, they'll add to the
		// existing mob count. Fallthrough is intended.
	}
	else if (GetOuter()-> m_panicEventCooldownTimer.HasStarted() && !GetOuter()->m_panicEventCooldownTimer.IsElapsed() )
	{
		// Default L4D behavior - too early for another panic event
		return false;
	}


	// don't allow another panic event for awhile
	GetOuter()->m_panicEventCooldownTimer.Start( 90.0f );

	// create the panic event
	StartPanicEvent( 0, pPlayerActivator );

#ifdef _DEMO
	if ( !strcmpi( STRING( gpGlobals->mapname ), "l4d_dem_hospital02_subway" ) )
	{
		IGameEvent * event = gameeventmanager->CreateEvent( "finale_start" );
		if ( event )
		{
			gameeventmanager->FireEvent( event );
		}
	}
#endif

	return true;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::OnPanicEventFinished( void )
{
	if ( ( IsCustomFinale() || TheDirector->GetChallengeMode()->IsChallengeModeActive() ) && ( m_scriptedEventStage == FINALE_CUSTOM_PANIC ) )
	{
		IncrementCustomFinaleStage();
	}

	IGameEvent * event = gameeventmanager->CreateEvent( "panic_event_finished" );
	if ( event )
	{
		gameeventmanager->FireEvent( event );
	}

#if TBD
	CInfoDirector *trigger = dynamic_cast<CInfoDirector *>( gEntList.FindEntityByClassname( NULL, "info_director" ) );
	if ( trigger )
	{
		trigger->OnPanicEventFinished();
	}
#endif
}

void CDirectorScriptedEventManager::OnRestartMap()
{
	// Turn off any finales that may still be running
	m_finaleType = FT_NONE;
}

void CDirectorScriptedEventManager::UpdateGauntlet()
{
	if ( IsGauntletFinale() )
	{
		if ( GetOuter()->m_fFurthestSurvivorFlowDistance > m_fFlowMovementThreshold )
		{
			// Reset bonus time and find new threshold
			m_fBonusTime = 0.0f;
			m_fFlowMovementThreshold = GetOuter()->m_fFurthestSurvivorFlowDistance + GetOuter()->GetGauntletMovementThreshold();

			// Start the timer from the start
			m_MovementTimer.Start( GetOuter()->GetGauntletMovementTimerLength() );
			m_BonusTimer.Invalidate();

			// And force a mob spawn almost immediately
			GetOuter()->m_mobSpawnTimer.Start( 1.0f );
		}

		if ( m_MovementTimer.IsElapsed() )
		{
			m_MovementTimer.Start( GetOuter()->GetGauntletMovementTimerLength() );
			m_fBonusTime += GetOuter()->GetGauntletMovementBonus();
			if ( m_fBonusTime > GetOuter()->GetGauntletMovementBonusMax() )
			{
				m_fBonusTime = GetOuter()->GetGauntletMovementBonusMax();
			}
		}
	}
}

void CDirectorScriptedEventManager::ChangeFinaleStage( ScriptedEventStage type, const char *pszMusicOverride )
{
	return Named::CDirectorScriptedEventManager_ChangeFinaleStage.Invoke( [&]() -> void
	{
	UTIL_LogPrintf( "ChangeFinaleStage: %d\n", type );
	if ( !IsFinale() || IsCustomPanicFinale() )
	{
		m_scriptedEventStage = type;
		return;
	}

	if ( !pszMusicOverride )
	{
		if ( GetOuter()->m_ScriptOptionsTable.FunctionExists( "OnChangeFinaleStage" ) )
		{
			GetOuter()->m_ScriptOptionsTable.Call( "OnChangeFinaleStage", NULL, (int)m_finaleType, (int)type );

			char pszMusicNameBuffer[128];
			const char *pMusicName = NULL;
			pMusicName = GetOuter()->GetScriptValue( "OnChangeFinaleMusic" , pMusicName, pszMusicNameBuffer, sizeof( pszMusicNameBuffer ) );
			if ( pMusicName )
			{
				PlayCustomFinaleMusic( pMusicName );
				MusicMsg("CHANGEFINALESTAGEMUSIC: %s\n", pMusicName);
			}
		}
	}
	else if ( Q_strlen( pszMusicOverride ) )
	{
		PlayCustomFinaleMusic( pszMusicOverride );
		MusicMsg("CHANGEFINALESTAGEOVERRIDE: %s\n", pszMusicOverride);
	}
	m_scriptedEventStage = type;
	}, this, type, pszMusicOverride );
}


//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::OnSacrificeFinaleFailed( void )
{
	m_bSacrificeFinaleLost = true;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::OnSacrificeFinaleSucceeded( void )
{
	m_bSacrificeFinaleWon = true;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorScriptedEventManager::UpdateSacrificeFinaleFailure( void )
{
	if ( !m_bIsSacrificeFinaleMap )
		return;

	if ( !GetOuter()->IsScenarioActive() )
		return;

	if ( GetOuter()->IsMissionOver() )
		return;
	
	// If we're in versus and the round hasn't started or has finished (we're flipping teams, etc), just bail
	if ( CTerrorGameRules::IsVersusMode() && !GetVersusMode()->IsVersusActive() )
		return;

	if ( CTerrorGameRules::IsSoloMode() )
		return;

	const bool bSacrificeFinaleOver = m_bSacrificeFinaleWon || m_bSacrificeFinaleLost;

	if ( GetVersusMode()->InFinaleMap() && GetOuter()->HaveAllSurvivorsLeftSafeArea() && !bSacrificeFinaleOver )
	{
		if ( GetOuter()->GetRescueableSurvivorCount() == 0 )	// << Skip this check if we're going to pop some guys out of the rescue closets.
		{
			// In co-op, we don't run this until the finale starts (since you get a rescue closet when the finale starts)
			// In versus, we run this immediately since they don't get a rescue opportunity.
			if ( IsFinale() || GetVersusMode()->IsVersusActive() )
			{
				PlayerCollector survivorBots( TEAM_SURVIVOR, PlayerCollector::ALIVE, NUM_ZOMBIE_CLASSES, PlayerCollector::BOT );
				ForEachSurvivor( survivorBots );

				PlayerCollector survivorHumans( TEAM_SURVIVOR, PlayerCollector::ALIVE, NUM_ZOMBIE_CLASSES, PlayerCollector::HUMAN );
				ForEachSurvivor( survivorHumans );

				if ( survivorHumans.m_playerVector.Count() < 1 )
				{
					DevMsg( "DLC3 Finale failed: Less than 1 player alive.\n" );
					m_bSacrificeFinaleLost =  true;
				}
				else if ( (survivorHumans.m_playerVector.Count()+survivorBots.m_playerVector.Count()) < 2 )
				{
					DevMsg( "DLC3 Finale failed: Less than 2 survivors alive.\n" );
					m_bSacrificeFinaleLost = true;
				}
				
			}
		}
	}



	if ( m_bSacrificeFinaleLost )	// << Note that this can also be set by map events via the finale_trigger 
	{
		if ( !m_sacrificeFinaleFailureMessageTimer.HasStarted() )
		{
			const float messageTime = TerrorGameRules()->IsVersusMode() ? 5.0f : 2.0f;
			m_sacrificeFinaleFailureMessageTimer.Start(messageTime);

			//<< Notify the players. 
			PlayerCollector allPlayers( TEAM_ANY, (PlayerCollector::ALIVE | PlayerCollector::DEAD | PlayerCollector::GHOST), NUM_ZOMBIE_CLASSES, PlayerCollector::HUMAN );
			ForEachPlayer( allPlayers );

			for ( int i = 0; i < allPlayers.m_playerVector.Count(); i++ )
			{
				CTerrorPlayer *player = allPlayers.m_playerVector[i];
				const char *res = GetOuter()->IsFinaleVehicleReady() ? "resource/ui/riverescapefailed.res" : "resource/ui/riverfinalefailed.res";
				KeyValues *data = new KeyValues("data");
				data->SetString( "res", res );
				player->ShowViewPortPanel( PANEL_INFO_WINDOW, true, data );
				data->deleteThis();
			}
		}
		else if ( m_sacrificeFinaleFailureMessageTimer.IsElapsed() && GetOuter()->IsScenarioActive() )
		{
			GetOuter()->InitiateEndScenario();
		}
	}
}

