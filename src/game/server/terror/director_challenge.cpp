//========= Copyright (c) 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: Manage rule changes associated with challenge modes
//
//=============================================================================//

#include "cbase.h"
#include "director_challenge.h"
#include "director_scriptedevents.h"
#include "zombiebot/infected/infected.h"
#include "weapon_csbase.h"
#include "terrorgamerules.h"
#include "functorutils.h"
#include "zombiemanager.h"
#include "terrorpanels.h"
#include "weapons/carriedprop.h"
#include "playerspawn.h"
#include "vscript_utils.h"
#include "triggers.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::AddEnumsToScope( void )
{
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], SCRIPTED_SPAWN_FINALE );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], SCRIPTED_SPAWN_SURVIVORS );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], SCRIPTED_SPAWN_BATTLEFIELD );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], SCRIPTED_SPAWN_POSITIONAL );

	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], SCRIPT_SHUTDOWN_MANUAL );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], SCRIPT_SHUTDOWN_ROUND_RESTART );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], SCRIPT_SHUTDOWN_TEAM_SWAP );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], SCRIPT_SHUTDOWN_LEVEL_TRANSITION );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], SCRIPT_SHUTDOWN_EXIT_GAME );

	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], CDirectorScriptedEventManager::CUSTOM_STAGE_NONE, "STAGE_NONE" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], CDirectorScriptedEventManager::CUSTOM_STAGE_PANIC, "STAGE_PANIC" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], CDirectorScriptedEventManager::CUSTOM_STAGE_TANK, "STAGE_TANK" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], CDirectorScriptedEventManager::CUSTOM_STAGE_CLEAROUT, "STAGE_CLEAROUT" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], CDirectorScriptedEventManager::CUSTOM_STAGE_DELAY, "STAGE_DELAY" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], CDirectorScriptedEventManager::CUSTOM_STAGE_ESCAPE, "STAGE_ESCAPE" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], CDirectorScriptedEventManager::CUSTOM_STAGE_SETUP, "STAGE_SETUP" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], CDirectorScriptedEventManager::CUSTOM_STAGE_RESULTS, "STAGE_RESULTS" );

	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], HUD_SLOT_RIGHT_TOP, "HUD_RIGHT_TOP" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], HUD_SLOT_RIGHT_BOT, "HUD_RIGHT_BOT" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], HUD_SLOT_MID_TOP, "HUD_MID_TOP" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], HUD_SLOT_MID_BOT, "HUD_MID_BOT" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], HUD_SLOT_LEFT_TOP, "HUD_LEFT_TOP" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], HUD_SLOT_LEFT_BOT, "HUD_LEFT_BOT" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], HUD_SLOT_TICKER, "HUD_TICKER" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], HUD_SLOT_MID_BOX, "HUD_MID_BOX" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], HUD_SLOT_FAR_LEFT, "HUD_FAR_LEFT" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], HUD_SLOT_FAR_RIGHT, "HUD_FAR_RIGHT" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], HUD_SLOT_SCORE_TITLE, "HUD_SCORE_TITLE" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], HUD_SLOT_SCORE_1, "HUD_SCORE_1" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], HUD_SLOT_SCORE_2, "HUD_SCORE_2" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], HUD_SLOT_SCORE_3, "HUD_SCORE_3" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], HUD_SLOT_SCORE_4, "HUD_SCORE_4" );

	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_SPECIAL_TIMER0 );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_SPECIAL_TIMER1 );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_SPECIAL_TIMER2 );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_SPECIAL_TIMER3 );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_SPECIAL_COOLDOWN );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_SPECIAL_ROUNDTIME );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_SPECIAL_MAPNAME );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_SPECIAL_MODENAME );

	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_FLAG_PRESTR );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_FLAG_POSTSTR );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_FLAG_BEEP );          
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_FLAG_AS_TIME );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_FLAG_BLINK );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_FLAG_COUNTDOWN_WARN );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_FLAG_NOBG );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_FLAG_ALLOWNEGTIMER );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_FLAG_ALIGN_LEFT );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_FLAG_ALIGN_CENTER );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_FLAG_ALIGN_RIGHT );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_FLAG_TEAM_MASK ); 
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_FLAG_TEAM_SURVIVORS );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_FLAG_TEAM_INFECTED );
//	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_FLAG_TEAM_INDIVIDUAL );     // not yet supported
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], HUD_FLAG_NOTVISIBLE );

	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], SCRIPTED_TIMER_DISABLE, "TIMER_DISABLE" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], SCRIPTED_TIMER_COUNTUP, "TIMER_COUNTUP" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], SCRIPTED_TIMER_COUNTDOWN, "TIMER_COUNTDOWN" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], SCRIPTED_TIMER_STOP, "TIMER_STOP" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], SCRIPTED_TIMER_SET, "TIMER_SET" );

	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], SCRIPTED_SPAWN_FINALE, "SPAWN_FINALE" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], SCRIPTED_SPAWN_SURVIVORS, "SPAWN_SURVIVORS" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], SCRIPTED_SPAWN_BATTLEFIELD, "SPAWN_BATTLEFIELD" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], SCRIPTED_SPAWN_POSITIONAL, "SPAWN_POSITIONAL" );

	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], INFECTED_FLAG_CANT_SEE_SURVIVORS, "INFECTED_FLAG_CANT_SEE_SURVIVORS" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], INFECTED_FLAG_CANT_HEAR_SURVIVORS, "INFECTED_FLAG_CANT_HEAR_SURVIVORS" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], INFECTED_FLAG_CANT_FEEL_SURVIVORS, "INFECTED_FLAG_CANT_FEEL_SURVIVORS" );

	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], DMG_HEADSHOT );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], DMG_BULLET );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], DMG_BUCKSHOT );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], DMG_MELEE );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], DMG_STUMBLE );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], DMG_BLAST );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], DMG_BLAST_SURFACE );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], DMG_BURN );

	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], BOT_QUERY_NOTARGET );

	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], ZOMBIE_NORMAL );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], ZOMBIE_SMOKER );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], ZOMBIE_BOOMER );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], ZOMBIE_HUNTER );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], ZOMBIE_SPITTER );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], ZOMBIE_JOCKEY );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], ZOMBIE_CHARGER );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], ZOMBIE_WITCH );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], ZOMBIE_TANK );

	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], ZSPAWN_MOB );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], ZSPAWN_WITCHBRIDE );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], ZSPAWN_MUDMEN );

	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], 0x01, "SPAWNDIR_N" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], 0x02, "SPAWNDIR_NE" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], 0x04, "SPAWNDIR_E" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], 0x08, "SPAWNDIR_SE" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], 0x10, "SPAWNDIR_S" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], 0x20, "SPAWNDIR_SW" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], 0x40, "SPAWNDIR_W" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], 0x80, "SPAWNDIR_NW" );

	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], SCRIPT_BOT_CMD_MOVE, "BOT_CMD_MOVE" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], SCRIPT_BOT_CMD_ATTACK, "BOT_CMD_ATTACK" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], SCRIPT_BOT_CMD_RETREAT, "BOT_CMD_RETREAT" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], SCRIPT_BOT_CMD_RESET, "BOT_CMD_RESET" );

	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], MASK_ALL, "TRACE_MASK_ALL" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], MASK_L4D_VISION, "TRACE_MASK_VISION" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], MASK_DEFAULTPLAYERSOLID, "TRACE_MASK_PLAYER_SOLID" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], MASK_NPCSOLID, "TRACE_MASK_NPC_SOLID" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], MASK_SHOT, "TRACE_MASK_SHOT" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], MASK_VISIBLE_AND_NPCS, "TRACE_MASK_VISIBLE_AND_NPCS" );

	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], ALLOW_BASH_ALL );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], ALLOW_BASH_PUSHONLY );
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], ALLOW_BASH_NONE );

	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], CTerrorPlayer::CANT_SEE, "BOT_CANT_SEE" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], CTerrorPlayer::CANT_HEAR, "BOT_CANT_HEAR" );
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], CTerrorPlayer::CANT_FEEL, "BOT_CANT_FEEL" );

	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], IN_ATTACK );		
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], IN_JUMP );		
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], IN_DUCK );		
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], IN_FORWARD );		
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], IN_BACK );		
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], IN_USE );			
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], IN_CANCEL );		
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], IN_MOVELEFT, "IN_LEFT" );	
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], IN_MOVERIGHT, "IN_RIGHT" );	
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], IN_ATTACK2 );		
	VScriptAddEnumToScope( GetOuter()->m_Scripts[0], IN_RELOAD );		

	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], UPGRADE_WEAPON_INCENDIARY_AMMO, "UPGRADE_INCENDIARY_AMMO" );	
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], UPGRADE_WEAPON_EXPLOSIVE_AMMO, "UPGRADE_EXPLOSIVE_AMMO" );	
	VScriptAddEnumToScope_( GetOuter()->m_Scripts[0], UPGRADE_WEAPON_LASER_SIGHT, "UPGRADE_LASER_SIGHT" );	
}

//--------------------------------------------------------------------------------------------------------
static void SpawnVIPGnome( void )
{
	CCarriedProp *pGnome = (CCarriedProp *)CreateEntityByName( "weapon_gnome" );	

	// Based on the gamestop bat code, find an appropriate spot in the starting area to place the gnome
	if ( pGnome )
	{
		pGnome->Spawn();

		Vector vStartPosition = vec3_origin;
		GetPlayerSpawnPosition( INVALID_SURVIVOR_CHARACTER, &vStartPosition );

		if ( vStartPosition == vec3_origin )
			return;

		bool bUseClosestPoint = false;

		CBaseEntity *pSearchEntity = gEntList.FindEntityByClassnameNearest( "weapon_melee_spawn", vStartPosition, 600 );
		if ( !pSearchEntity )
		{
			pSearchEntity = gEntList.FindEntityByClassnameNearest( "weapon_ammo_spawn", vStartPosition, 600 );
			bUseClosestPoint = true;
		}

		if ( !pSearchEntity )
		{
			pSearchEntity = gEntList.FindEntityByClassnameNearest( "weapon_first_aid_kit_spawn", vStartPosition, 600 );
		}

		if ( pSearchEntity )
		{
			vStartPosition = pSearchEntity->WorldSpaceCenter();
		}

		Vector vClosest;
		if ( vStartPosition != vec3_origin )
		{
			if ( bUseClosestPoint == true )
			{
				TerrorNavArea *area = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( vStartPosition, GETNAVAREA_CHECK_GROUND | GETNAVAREA_CHECK_LOS );

				if ( area == NULL )
					return;

				NavAreaCollector collector;
				SearchSurroundingAreas( area, area->GetCenter(), collector, 1000 );

				collector.m_area.AddToHead( area );

				int i;
				for ( i = 0; i < collector.m_area.Count(); ++i )
				{
					TerrorNavArea *pNavArea = (TerrorNavArea*)collector.m_area[i];

					if( pNavArea == NULL )
						continue;

					if ( pNavArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) == false )
						continue;

					Vector vTempClosest;
					pNavArea->GetClosestPointOnArea( vStartPosition, &vTempClosest );

					trace_t trace;
					UTIL_TraceHull( vTempClosest + Vector( 0, 0, 1 ), vTempClosest + Vector( 0, 0, 1 ), -Vector( 8, 8, 0 ),  Vector( 8, 8, 72 ), MASK_SOLID, NULL, COLLISION_GROUP_NONE, &trace );

					if ( trace.fraction == 1 && trace.allsolid != 1 && (trace.startsolid != 1) && trace.m_pEnt == NULL )
					{
						vClosest = vTempClosest;
						break;
					}
				}

				if ( i == collector.m_area.Count() )
				{
					vClosest = vStartPosition;
				}
			}
			else
			{
				vClosest = vStartPosition;
			}

			vClosest = vClosest + Vector( 0, 0, 32 );
			QAngle angle = RandomAngle( -180, 180 );

			pGnome->Teleport( &vClosest, &angle, &vec3_origin );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
CTriggerMultiple *CDirectorChallengeMode::FindRescueAreaTrigger( void )
{
	// Find the escape vehicle trigger and change it from OnEntireTeamStartTouch to OnStartTouch.
	TerrorNavArea *pRescueArea = TheTerrorNavMesh()->GetRescueVehicleArea();
	if ( !pRescueArea )
		return NULL;

	CBaseEntity *pEnt = NULL;
	while ( ( pEnt = gEntList.FindEntityByClassname( pEnt, "trigger_multiple" ) ) != NULL )
	{
		CTriggerMultiple *pTrigger = assert_cast< CTriggerMultiple* >( pEnt );
		if ( !pTrigger )
			continue;

		Extent e;
		e.Init( pEnt );
		Vector area = pRescueArea->GetCenter();
		bool bContained = (	area.x >= e.lo.x && area.x <= e.hi.x &&
			area.y >= e.lo.y && area.y <= e.hi.y &&
			area.z <= pEnt->GetAbsOrigin().z );

		if ( bContained )
		{
			Msg( "Found rescue trigger \"%s\"\n", pTrigger->GetEntityNameAsCStr() );
			m_hEscapeTrigger = pTrigger;
			return pTrigger;
		}
	}

	return NULL;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::ModifyRescueAreaTrigger( void )
{
	CTriggerMultiple *pTrigger = FindRescueAreaTrigger();
	if ( pTrigger )
	{
		pTrigger->TransferOutputEvents( "OnEntireTeamStartTouch", "OnStartTouch" );
	}
}

//--------------------------------------------------------------------------------------------------------
CDirectorChallengeMode::CDirectorChallengeMode()
{
	ResetNonVirtual();
	m_kvPersists = NULL;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::InitScriptsNonVirtual()
{
	GetOuter()->InitChallengeScope();

	AddEnumsToScope();

	m_scriptHud.SetScriptLevel( GetScriptedModeLevel() );
	m_scriptJournal.SetScriptLevel( GetChallengeScriptLevel() );

	m_ScriptSpawnedEnts.RemoveAll();

	GetOuter()->RunScript( "scriptedmode", GetScriptedModeLevel() );

	m_bChallengeValid = false;
	m_scriptQueryIndex = 1;

	m_pScriptedModeScope = GetOuter()->GetScriptScope( GetScriptedModeLevel() );
	m_pActiveModeScope = GetOuter()->GetScriptScope( GetChallengeScriptLevel() );

	if ( !m_pScriptedModeScope || !m_pActiveModeScope )
		return;

	ScriptVariant_t retval;
	if ( m_pScriptedModeScope->Call( "ScriptMode_Init", &retval, GetOuter()->GetGameMode(), STRING( gpGlobals->mapname ) ) != SCRIPT_ERROR )
	{
		m_bChallengeValid = retval;

		// Free up edicts from precaching before spawning starts in Activate
		gEntList.CleanupDeleteList();
		engine->AllowImmediateEdictReuse();
	}

	GetOuter()->PostRunScript();    // rebuild the options table

}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::ActivateScriptedMode( void )
{
	if ( m_bChallengeValid )
	{
		ScriptVariant_t retval;
		if ( m_pScriptedModeScope->Call( "ScriptMode_OnActivate", &retval, GetOuter()->GetGameMode(), STRING( gpGlobals->mapname ) ) != SCRIPT_ERROR )
		{
			GetOuter()->PostRunScript();    // rebuild the options table
		}

		m_bChallengeActive = true;

	 	if ( TerrorGameRules() )
	 	{
	 		TerrorGameRules()->SetChallengeModeActive( m_bChallengeActive );
	 	}

		m_hGetNextStageFunc = m_pActiveModeScope->LookupFunction( "GetNextStage" );
		m_hUserConsoleFunc = m_pActiveModeScope->LookupFunction( "UserConsoleCommand" );
		m_hInterceptChatFunc = m_pActiveModeScope->LookupFunction( "InterceptChat" );
		m_hAllowTakeDamageFunc = m_pActiveModeScope->LookupFunction( "AllowTakeDamage" );
		m_hAllowBashFunc = m_pActiveModeScope->LookupFunction( "AllowBash" );

		if ( m_hAllowTakeDamageFunc )
		{
			ScriptVariant_t vValue;
			m_hAllowDamageTable = null;
			if ( g_pScriptVM->GetValue( *m_pScriptedModeScope, "ScriptedDamageInfo", &vValue ) )
			{
				m_hAllowDamageTable = vValue;
			}

			if ( m_hAllowDamageTable == null || !g_pScriptVM->IsTable( m_hAllowDamageTable ) )
			{
				m_hAllowTakeDamageFunc = null;
			}
		}

		m_bIsADebugMode = ( V_strnicmp( GetOuter()->GetGameMode(), "debug_", 6 ) == 0);
		if ( m_bIsADebugMode )
		{
			DevMsg( "ScriptedMode: IsADebugMode is True!\n" );
			m_hDebugTickFunc = m_pActiveModeScope->LookupFunction( "DebugTick" );
		}

		GetScriptedEventManager()->IncrementCustomFinaleStage();
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::ShutdownScriptedMode( eShutdownReason reason, const char *pNextMap )
{
	if ( m_bChallengeActive )
	{
		m_bChallengeActive = false;

		ScriptVariant_t retval;
		m_pScriptedModeScope->Call( "ScriptMode_OnShutdown", &retval, reason, pNextMap );

		// Reset the challenge mode scope
		GetOuter()->InitChallengeScope();
		GetOuter()->PostRunScript();    // rebuild the options table

		if ( TerrorGameRules() )
		{
			TerrorGameRules()->SetChallengeModeActive( m_bChallengeActive );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::OnGameplayStart( void )
{
	if ( !m_bChallengeValid )
		return;

	if ( VIPTarget() || HealingGnome() )
	{
		if ( GetOuter()->IsSessionStartMap() )
		{
			SpawnVIPGnome();
		}
		FindRescueAreaTrigger();
	}

	if ( GetOuter()->GetScriptValue( "cm_FirstManOut", false ) != 0 )
	{
		ModifyRescueAreaTrigger();
	}

	// By default, start the mode right away. This allows legacy mutations to work correctly.
	bool bStartActive = true;

	ScriptVariant_t retval;
	if ( m_pScriptedModeScope->Call( "ScriptMode_OnGameplayStart", &retval, GetOuter()->GetGameMode(), STRING( gpGlobals->mapname ) ) != SCRIPT_ERROR )
	{
		bStartActive = retval;

		// rebuild the options table
		GetOuter()->PostRunScript();
	}

	if ( !IsChallengeModeActive() && bStartActive )
	{
		ActivateScriptedMode();
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::TermScripts( void )
{
	m_pActiveModeScope = NULL;
	m_pScriptedModeScope = NULL;

	if ( GetOuter()->m_ScriptOptionsTable.IsInitialized() && GetOuter()->m_ScriptOptionsTable.FunctionExists( "Reset" ) )
	{
		GetOuter()->m_ScriptOptionsTable.Call( "Reset" );
	}

	m_scriptHud.TermScripts();

	if ( g_pScriptVM )
	{
		if ( IsValid( m_hGetNextStageFunc ) )
		{
			g_pScriptVM->ReleaseFunction( m_hGetNextStageFunc );
			m_hGetNextStageFunc = INVALID_HSCRIPT;
		}

		if ( IsValid( m_hDebugTickFunc ) )
		{
			//DevMsg("gp %x hdtf %x\n",(int)g_pScriptVM,(int)m_hDebugTickFunc);
			g_pScriptVM->ReleaseFunction( m_hDebugTickFunc );
			m_hDebugTickFunc = INVALID_HSCRIPT;
		}

		if ( IsValid( m_hAllowTakeDamageFunc ) )
		{
			g_pScriptVM->ReleaseFunction( m_hAllowTakeDamageFunc );
			m_hAllowTakeDamageFunc = INVALID_HSCRIPT;
		}

		if ( IsValid( m_hAllowBashFunc ) )
		{
			g_pScriptVM->ReleaseFunction( m_hAllowBashFunc);
			m_hAllowBashFunc = INVALID_HSCRIPT;
		}

		if ( IsValid( m_hInterceptChatFunc ) )
		{
			g_pScriptVM->ReleaseFunction( m_hInterceptChatFunc );
			m_hInterceptChatFunc = INVALID_HSCRIPT; 
		}

		if ( IsValid( m_hUserConsoleFunc ) )
		{
			g_pScriptVM->ReleaseFunction( m_hUserConsoleFunc );
			m_hUserConsoleFunc = INVALID_HSCRIPT;
		}

		if ( IsValid( m_hAllowDamageTable ) )
		{
			g_pScriptVM->ReleaseScope( m_hAllowDamageTable );
			m_hAllowDamageTable = INVALID_HSCRIPT;
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::SaveScriptTable( const char *pName, HSCRIPT hTable )
{
	if ( !g_pScriptVM->IsTable( hTable ) )
	{
		Warning( "SaveTable: \"%s\" is not a table!\n", pName );
		return;
	}

	if ( !m_kvPersists )
	{
		m_kvPersists = new KeyValues( "sm_Persist" );
	}

	KeyValues *pExisting = m_kvPersists->FindKey( pName );
	if ( pExisting )
	{
		m_kvPersists->RemoveSubKey( pExisting );
		pExisting->deleteThis();
	}

	m_kvPersists->AddSubKey( ScriptTableToKeyValues( g_pScriptVM, pName, hTable ) );
}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::RestoreScriptTable( const char *pName, HSCRIPT hTable )
{
	if ( !m_kvPersists )
		return;

	if ( !g_pScriptVM->IsTable( hTable ) )
	{
		Warning( "RestoreTable: \"%s\" is not a table!\n", pName );
		return;
	}

	KeyValues *pTableKeys = m_kvPersists->FindKey( pName );
	if ( pTableKeys )
	{
		ScriptTableFromKeyValues( g_pScriptVM, pTableKeys, hTable );
		m_kvPersists->RemoveSubKey( pTableKeys );
		pTableKeys->deleteThis();
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::ClearSavedScriptTables( void )
{
	if ( m_kvPersists )
	{
		m_kvPersists->deleteThis();
		m_kvPersists = NULL;
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::ResetNonVirtual( void )
{
	m_bChallengeValid = false;
	m_bChallengeActive = false;
	m_eScriptedModeEndReason = SCENARIO_RESTART;
	m_szScoreboardFilename[0] = 0;
	m_SpawnSetRule = SCRIPTED_SPAWN_SURVIVORS;
	m_bIsADebugMode = false;

	if ( TerrorGameRules() )   // should we move this to OnActivate? here now cause timer reset was here
	{
		TerrorGameRules()->ResetScriptedHUD();
	}

	m_scriptJournal.Reset();
	m_scriptHud.Reset();
}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::OnRoundStartNonVirtual( void )
{
	// do nothing
}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::UpdateChallengeMode( void )
{
	if ( !m_bChallengeActive )
		return;

	m_scriptHud.HUDFrameUpdate();

	m_scriptJournal.UpdateJournal();

	if ( m_bIsADebugMode && m_hDebugTickFunc )
	{
		GetOuter()->GetScriptScope( GetChallengeScriptLevel() )->Call( m_hDebugTickFunc );
	}

	GetScriptedEventManager()->UpdateScriptedEventStage();
}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::OnFinaleEscapeForceSurvivorPositions( const CUtlVector< CTerrorPlayer * > &survivors )
{
	if ( m_bChallengeActive && GetOuter()->GetScriptValue( "cm_FirstManOut", false ) != 0 )
	{
		CBaseTrigger *pTrigger = dynamic_cast< CBaseTrigger * >( m_hEscapeTrigger.Get() );
		if ( pTrigger )
		{
			const CUtlVector< EHANDLE > *pTouching = pTrigger->GetTouchingEntities();
			if ( !pTouching->Count() )
				return;

			CTerrorPlayer *pWinningPlayer = NULL;
			if ( pTouching->Count() > 1 )
			{
				// Multiple players may be inside the trigger on activation in scavenge finales
				// In that case, the winner is the last person to pour the can
				pWinningPlayer = ToTerrorPlayer( GetOuter()->GetLastPourActivator() );
			}

			if ( !pWinningPlayer )
			{
				// Just grab the first one in the array
				pWinningPlayer = ToTerrorPlayer( (*pTouching)[0].Get() );
			}

			if ( pWinningPlayer )
			{
				pWinningPlayer->SetFirstManOut( true );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::GetSpecialRespawnInterval( float *pResult ) const
{
	if ( m_bChallengeValid )
	{
		float flInterval = GetOuter()->GetScriptValue( "cm_SpecialRespawnInterval", -1.f );
		if ( flInterval >= 0.f )
		{
			*pResult = flInterval;
			return true;
		}
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::GetSpecialSlotCountdownTime( float *pResult ) const
{
	if ( m_bChallengeValid )
	{
		float flInterval = GetOuter()->GetScriptValue( "cm_SpecialSlotCountdownTime", -1.f );
		if ( flInterval >= 0.f )
		{
			*pResult = flInterval;
			return true;
		}
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::GetBaseCommonAttackDamage( float *pResult ) const
{
	if ( m_bChallengeValid )
	{
		float flDamage = GetOuter()->GetScriptValue( "cm_BaseCommonAttackDamage", -1.f );
		if ( flDamage >= 0.f )
		{
			*pResult = flDamage;
			return true;
		}
	}
	return false;
}


//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::GetMaxPlayerZombies( int *pResult ) const
{
	if ( m_bChallengeValid )
	{
		int nMaxSpecials = GetOuter()->GetScriptValue( "cm_MaxSpecials", -1 );
		if ( nMaxSpecials >= 0 )
		{
			*pResult = nMaxSpecials;
			return true;
		}
	}
	return false;
}

//----------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::GetBaseSpecialLimit( ZombieClassType zombieClass, int *pResult ) const
{
	if ( m_bChallengeValid )
	{
		int nBaseLimit = GetOuter()->GetScriptValue( "cm_BaseSpecialLimit", -1 );
		if ( nBaseLimit >= 0 )
		{
			*pResult = nBaseLimit;
			return true;
		}
	}
	return false;
}

//----------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::GetCommonInfectedLimit( int *pResult ) const
{
	if ( m_bChallengeValid )
	{
		FOR_EACH_TERROR_PLAYER( pPlayer )
		{
			// If a player is IT, preferentially use the BileMobSize over the CommonLimt
			if ( pPlayer->IsIT() && pPlayer->IsAlive() )
			{
				int iBileMobSize = GetOuter()->GetScriptValue( "BileMobSize", -1 );
				if ( iBileMobSize >= 0 )
				{
					*pResult = iBileMobSize;
					return true;
				}
			}
		}

		int nCommonLimit = GetOuter()->GetScriptValue( "cm_CommonLimit", -1 );
		if ( nCommonLimit >= 0 )
		{
			*pResult = nCommonLimit;
			return true;
		}
	}
	return false;
}

//----------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::GetWanderingZombieDensityModifier( float *pResult ) const
{
	if ( m_bChallengeValid )
	{
		float flModifier = GetOuter()->GetScriptValue( "cm_WanderingZombieDensityModifier", -1.f );
		if ( flModifier >= 0.f )
		{
			*pResult = flModifier;
			return true;
		}
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::GetWitchLimit( int *pResult ) const
{
	if ( m_bChallengeValid )
	{
		int nWitchLimit = GetOuter()->GetScriptValue( "cm_WitchLimit", -1 );
		if ( nWitchLimit >= 0 )
		{
			*pResult = nWitchLimit;
			return true;
		}
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::GetTankLimit( int *pResult ) const
{
	if ( m_bChallengeValid )
	{
		int nTankLimit = GetOuter()->GetScriptValue( "cm_TankLimit", -1 );
		if ( nTankLimit >= 0 )
		{
			*pResult = nTankLimit;
			return true;
		}
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::AreBossesProhibited( bool *pResult ) const
{
	if ( m_bChallengeValid )
	{
		int bProhibitBosses = GetOuter()->GetScriptValue( "cm_ProhibitBosses", -1 );
		if ( bProhibitBosses >= 0 )
		{
			*pResult = (bProhibitBosses == 0) ? false : true;
			return true;
		}
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
ThreeState_t CDirectorChallengeMode::ShouldAllowSpecialSpawnsNonVirtual( void )
{
	// TODO: Let the script mode approve or deny special spawning
	return TRS_NONE;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::NoSurvivorBots( bool *pResult ) const
{
	if ( m_bChallengeValid )
	{
		int bNoSurvivorBots = GetOuter()->GetScriptValue( "cm_NoSurvivorBots", 0 );
		if ( bNoSurvivorBots > 0 )
		{
			*pResult = true;
			return true;
		}
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
int CDirectorChallengeMode::GetAdditionalInfectedFlags( void ) const
{
	int flags = INFECTED_FLAGS_NONE;
	if ( m_bChallengeValid )
	{
		// New, more general solution
		flags = GetOuter()->GetScriptValue( "InfectedFlags", INFECTED_FLAGS_NONE );

		// Leave this specific check for backward compat
		if ( GetOuter()->GetScriptValue( "cm_HeadshotOnly", false ) )
		{
			flags |= INFECTED_FLAG_HEADSHOT_ONLY;
		}
	}
	return flags;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::AllowWeaponSpawn( const CSWeaponID weapon ) const
{
	if ( m_bChallengeValid )
	{
		if ( GetOuter()->m_ScriptOptionsTable.FunctionExists( "AllowWeaponSpawn" ) )
		{
			ScriptVariant_t retval;
			GetOuter()->m_ScriptOptionsTable.Call( "AllowWeaponSpawn", &retval, WeaponIDToClassname( weapon ) );
			if ( !(bool)retval )
				return false;
		}
	}
	return true;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::ConvertWeaponSpawn( const CSWeaponID weapon, char *pBuffer, const int nBufferBytes ) const
{
	if ( m_bChallengeValid )
	{
		if ( GetOuter()->m_ScriptOptionsTable.FunctionExists( "ConvertWeaponSpawn" ) )
		{
			ScriptVariant_t retval;
			GetOuter()->m_ScriptOptionsTable.Call( "ConvertWeaponSpawn", &retval, WeaponIDToClassname( weapon ) );
			if ( retval.GetType() == FIELD_CSTRING )
			{
				Q_strncpy( pBuffer, retval, nBufferBytes );
				return true;
			}
		}
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
int CDirectorChallengeMode::ConvertZombieClass( int iZombieClass ) const
{
	if ( m_bChallengeValid )
	{
		if ( GetOuter()->m_ScriptOptionsTable.FunctionExists( "ConvertZombieClass" ) )
		{
			ScriptVariant_t retval;
			GetOuter()->m_ScriptOptionsTable.Call( "ConvertZombieClass", &retval, iZombieClass );
			int iClass = retval;
			if ( iClass > ZOMBIE_NORMAL && iClass < NUM_ZOMBIE_CLASSES )
			{
				iZombieClass = iClass;
			}
		}
	}
	return iZombieClass;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::GiveDefaultItems( CTerrorPlayer *pPlayer )
{
	if ( m_bChallengeValid && pPlayer->GetTeamNumber() == TEAM_SURVIVOR )
	{
		if ( GetOuter()->m_ScriptOptionsTable.FunctionExists( "GetDefaultItem" ) )
		{
			int idx = 0;
			ScriptVariant_t retval;
			while( 1 ) 
			{
				GetOuter()->m_ScriptOptionsTable.Call( "GetDefaultItem", &retval, idx );
				if ( retval.GetType() == FIELD_CSTRING )
				{
					pPlayer->GiveNamedItem( retval );
					++idx;
				}
				else
				{
					return true;
				}
			} 
		}
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::ShouldPlayBossMusic( bool *pResult ) const
{
	if ( m_bChallengeValid )
	{
		int stage = GetScriptedEventManager()->GetCurrentCustomFinaleStage();
		*pResult = ( stage != CDirectorScriptedEventManager::FINALE_CUSTOM_ESCAPE );
		return true;
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::ShouldAvoidItem( CSWeaponID id ) const
{
	if ( m_bChallengeValid )
	{
		if ( GetOuter()->m_ScriptOptionsTable.FunctionExists( "ShouldAvoidItem" ) )
		{
			ScriptVariant_t retval;
			GetOuter()->m_ScriptOptionsTable.Call( "ShouldAvoidItem", &retval, WeaponIDToClassname( id ) );
			return retval;
		}
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::AllowSurvivorRescue( bool bDefaultValue ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "cm_AllowSurvivorRescue", bDefaultValue ) != 0 );
	}
	return bDefaultValue;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::AllowPillConversion( void ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "cm_AllowPillConversion", true ) != 0 );
	}
	return true;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::AllowTeamSwap( void ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "cm_AllowTeamSwap", true ) != 0 );
	}
	return true;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::EnforceFinaleSpawnRules( void ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "EnforceFinaleNavSpawnRules", true ) != 0 );
	}
	return true;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::IgnoreNavThreatAreas( void ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "IgnoreNavThreatAreas", false ) != 0 );
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::ShouldHurry( void ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "cm_ShouldHurry", false ) != 0 );
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::ShouldEscortHumanPlayers( void ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "cm_ShouldEscortHumanPlayers", false ) != 0 );
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::AggresiveSpecials( void ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "cm_AggressiveSpecials", false ) != 0 );
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::SpecialsShouldRetreatToCover( void ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "cm_SpecialsRetreatToCover", false ) != 0 );
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::SpecialsShouldAssault( void ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "SpecialInfectedAssault", 0 ) > 0 );
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::AllowCrescendoEvents( void ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "AllowCrescendoEvents", true ) != 0 );
	}
	return true;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::AllowWitchesInCheckpoints( void ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "AllowWitchesInCheckpoints", false ) != 0 );
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::CanPickupObject( CTerrorPlayer *pPlayer, CBaseEntity *pObject )
{
	if ( m_bChallengeValid )
	{
		CScriptScope *pScriptScope = GetOuter()->GetScriptScope( GetChallengeScriptLevel() );
		if ( pScriptScope->FunctionExists( "CanPickupObject" ) )
		{
			ScriptVariant_t retval;
			pScriptScope->Call( "CanPickupObject", &retval, ToHScript( pObject ) );
			return retval;
		}
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::OnInfectedKilled( const CBaseCombatCharacter* pInfected, const CTakeDamageInfo& info )
{
	Assert( pInfected );
	if ( !pInfected )
		return;

	if ( m_bChallengeValid )
	{
		IGameEvent * event = gameeventmanager->CreateEvent( "zombie_death", false );
		if ( event )
		{
			bool bHeadshot = ( info.GetDamageType() & DMG_HEADSHOT ) != 0;
			bool bBlast = ( info.GetDamageType() & DMG_BLAST ) != 0; 

			CBaseEntity *pInflictor = info.GetInflictor();
			bool bMinigun = pInflictor && 
				( ( Q_stricmp( pInflictor->GetClassname(), "prop_minigun" ) == 0 ) || ( pInflictor && Q_stricmp( pInflictor->GetClassname(), "prop_minigun_l4d1" ) == 0 ) ); 

			if ( info.GetAttacker() )
			{
				event->SetInt( "attacker", info.GetAttacker()->entindex() );
			}

			CTerrorWeapon* pWeapon = ToTerrorWeapon( info.GetWeapon() );
			if ( pWeapon )
			{
				event->SetInt( "weapon_id", pWeapon->GetWeaponID() );
			}
			else if ( pInflictor && Q_stricmp( pInflictor->GetClassname(), "grenade_launcher_projectile" ) == 0 )
			{
				event->SetInt( "weapon_id", WEAPON_GRENADE_LAUNCHER );
			}

			event->SetInt( "victim", pInfected->entindex() );
			event->SetInt( "gender", pInfected->GetGender() );
			event->SetInt( "infected_id", pInfected->GetClass() );
			event->SetBool( "submerged", pInfected->GetWaterLevel() >= WL_Feet );
			event->SetBool( "headshot", bHeadshot );
			event->SetBool( "minigun", bMinigun );
			event->SetBool( "blast", bBlast );

			gameeventmanager->FireEvent( event );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::TempHealthOnly( void ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "cm_TempHealthOnly", false ) != 0 );
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::SingleScavengeCluster( void ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "cm_SingleScavengeCluster", false ) != 0 );
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::AutoReviveFromSpecialIncap( void ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "cm_AutoReviveFromSpecialIncap", false ) != 0 );
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::AutoSpawnInfectedGhosts( void ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "cm_AutoSpawnInfectedGhosts", false ) != 0 );
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::InfiniteFuel( void ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "cm_InfiniteFuel", false ) != 0 );
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::VIPTarget( void ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "cm_VIPTarget", false ) != 0 );
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::TankRun( void ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "cm_TankRun", false ) != 0 );
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::HeadshotOnly( void ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "cm_HeadshotOnly", false ) != 0 );
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::HealingGnome( void ) const
{
	if ( m_bChallengeValid )
	{
		return ( GetOuter()->GetScriptValue( "cm_HealingGnome", false ) != 0 );
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::IsTransitionAllowed( void ) const
{
	if ( VIPTarget() || HealingGnome())
	{
		// Make sure someone has the gnome
		for ( int i=1; i <= MAX_PLAYERS; i++ )
		{
			CTerrorPlayer *pPlayer = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
			if ( !pPlayer )
				continue;

			CTerrorWeapon *pWeapon = pPlayer->GetActiveTerrorWeapon();
			if ( !pWeapon )
				continue;

			if ( pWeapon->GetWeaponID() == WEAPON_GNOME )
			{
				return true;
			}
		}

		// Fire an instructor message
		IGameEvent *event = gameeventmanager->CreateEvent( "explain_need_gnome_to_continue" );
		if ( event )
		{
			gameeventmanager->FireEvent( event );
		}
		return false;
	}
	
	return true;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::InitiateEndScenarioNonVirtual( void )
{
	if ( IsChallengeModeActive() )
	{
		return EndScriptedMode();
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::OnEndScenarioNonVirtual( EndScenarioGameEventInfo_t *pEventInfo )
{
	if ( IsChallengeModeActive() )
	{
// 		switch ( pEventInfo->reason )
// 		{
// 		case SCENARIO_RESTART:
// 			{
// 				GetOuter()->StartScenarioRestartTimer( 10.f );
// 				return true;
// 			}
// 		case SCENARIO_WON_SHUTDOWN:
// 			{
// 				GetOuter()->StartScenarioExit();
// 				return true;
// 			}
// 		}
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::EndScriptedMode( void )
{
	// Give scripts some control of the end scenario reason,
	// and handle it in OnEndScenarioNonVirtual()
	if ( GetOuter()->m_ScriptOptionsTable.FunctionExists( "EndScriptedMode" ) )
	{
		ScriptVariant_t retval;
		if ( GetOuter()->m_ScriptOptionsTable.Call( "EndScriptedMode", &retval ) == 0)
		{
			m_eScriptedModeEndReason = (int)retval;
			GetOuter()->m_ScriptOptionsTable.Call( "GetScoreboardFilename", &retval, m_eScriptedModeEndReason );
			if ( retval.GetType() == FIELD_CSTRING )
			{
				Q_strncpy( m_szScoreboardFilename, retval, sizeof( m_szScoreboardFilename ) );
				GetOuter()->SetShowRoundEndScoreboard();
			}
			GetOuter()->EndScenario( (ScenarioRestartReason)m_eScriptedModeEndReason );
			return true;
		}
	}
// 	else
// 	{
// 		GetOuter()->SetShowRoundEndScoreboard();
// 		GetOuter()->EndScenario( SCENARIO_RESTART );
// 	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::ShowRoundEndScoreboard( void )
{
	// Using generic message box as a placeholder
	if ( m_szScoreboardFilename[0] )
	{
		KeyValues *data = new KeyValues("data");
		data->SetString( "res", m_szScoreboardFilename );
		CShowViewportPanel showPanel( TEAM_ANY, PANEL_MESSAGE_BOX, true, data );
		ForEachTerrorPlayer( showPanel );
		data->deleteThis();
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::HideScoreboardNonVirtual()
{
	if ( IsChallengeModeActive() )
	{
		CShowViewportPanel hideResults( TEAM_ANY, PANEL_MESSAGE_BOX, false );
		ForEachTerrorPlayer( hideResults );
	}
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::TeamStartTouchIsValid( CBaseTrigger *pTrigger ) const
{
	if ( pTrigger == m_hEscapeTrigger.Get() && ( VIPTarget() || HealingGnome() ) )
	{
		CBaseTrigger *pTrigger = dynamic_cast< CBaseTrigger * >( m_hEscapeTrigger.Get() );
		if ( pTrigger )
		{
			const CUtlVector< EHANDLE > *pTouching = pTrigger->GetTouchingEntities();
			FOR_EACH_VEC( (*pTouching), iter )
			{
				CTerrorPlayer *pPlayer = ToTerrorPlayer( (*pTouching)[iter] );
				if ( !pPlayer )
					continue;

				CTerrorWeapon *pWeapon = pPlayer->GetActiveTerrorWeapon();
				if ( !pWeapon )
					continue;

				if ( pWeapon->GetWeaponID() == WEAPON_GNOME )
				{
					return true;
				}
			}

			// No one is holding the gnome!
			return false;
		}
	}
	return true;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::ScriptAllowDamage( CBaseEntity *pEntity, CTakeDamageInfo &inputInfo )
{
	if ( IsValid( m_hAllowTakeDamageFunc ) )
	{
		ScriptVariant_t vDmgVec = inputInfo.GetDamagePosition();

		g_pScriptVM->SetValue( m_hAllowDamageTable, "Attacker", ToHScript( inputInfo.GetAttacker() ) );
		g_pScriptVM->SetValue( m_hAllowDamageTable, "Victim", ToHScript( pEntity ) );
		g_pScriptVM->SetValue( m_hAllowDamageTable, "DamageDone", inputInfo.GetDamage() );
		g_pScriptVM->SetValue( m_hAllowDamageTable, "DamageType", inputInfo.GetDamageType() );
		g_pScriptVM->SetValue( m_hAllowDamageTable, "Location", vDmgVec );
		g_pScriptVM->SetValue( m_hAllowDamageTable, "Weapon", ToHScript( inputInfo.GetWeapon() ) );
//		DevMsg("TakeDamage CB is _happening_ ( to %s from %s for %f type %d - rp (%f %f %f) )\n", pEntity->GetDebugName(), inputInfo.GetAttacker()->GetDebugName(), inputInfo.GetDamage(), inputInfo.GetDamageType(), vDmg.x, vDmg.y, vDmg.z );

		ScriptVariant_t retval;
		if ( GetOuter()->GetScriptScope( GetChallengeScriptLevel() )->Call( m_hAllowTakeDamageFunc, &retval, m_hAllowDamageTable ) == SCRIPT_DONE )
		{
			if ( (bool)retval == false )
				return false;

			ScriptVariant_t vValue;
			if ( g_pScriptVM->GetValue( m_hAllowDamageTable, "DamageDone", &vValue ) )
			{
				inputInfo.SetDamage( vValue );
			}
		}
		else
		{
			DevWarning( "Failed to call AllowTakeDamage though we think we have one!\n" );
		}
	}
	return true;
}

eScriptAllowBashInfo CDirectorChallengeMode::ScriptAllowBash( CBaseEntity *pAttacker, CBaseEntity *pStruck )
{
	if ( IsValid( m_hAllowBashFunc ) )
	{
		ScriptVariant_t retval;
		if ( GetOuter()->GetScriptScope( GetChallengeScriptLevel() )->Call( m_hAllowBashFunc, &retval, ToHScript(pAttacker), ToHScript(pStruck) ) == SCRIPT_DONE )
			return (eScriptAllowBashInfo)(int)retval;
		else
			DevWarning( "Failed to call AllowBash though we think we have one\n");
	}
	return ALLOW_BASH_ALL;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::ScriptInterceptChat( CBaseEntity *pEntity, const char *pszChatMsg )
{
	if ( IsValid( m_hInterceptChatFunc ) )
	{
		ScriptVariant_t retval;
		if ( GetOuter()->GetScriptScope( GetChallengeScriptLevel() )->Call( m_hInterceptChatFunc, &retval, pszChatMsg, ToHScript(pEntity) ) != SCRIPT_DONE )
		{
			DevWarning( "Tried calling InterceptChat but failed\n" );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
// Bot wants to attack an entity. Give scripts a chance to intervene.
//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::CanTargetEntity( CBaseEntity *pEnt )
{
	bool bCanAttack = true;
	if ( m_bChallengeActive )
	{
		bCanAttack = BotQueryInternal( pEnt, BOT_QUERY_NOTARGET, bCanAttack );
	}
	return bCanAttack;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorChallengeMode::BotQueryInternal( CBaseEntity *pEnt, const int queryFlag, const bool bQueryDefault )
{
	bool bQueryResult = bQueryDefault;

	if ( pEnt->BotQueryIsCached( m_scriptQueryIndex, queryFlag ) )
	{
		bQueryResult = pEnt->GetBotQueryCachedResult( queryFlag );
	}
	else
	{
		CScriptScope *pScriptScope = GetOuter()->GetScriptScope( GetChallengeScriptLevel() );
		HSCRIPT hBotQueryFunc = pScriptScope->LookupFunction( "BotQuery" );
		if ( hBotQueryFunc )
		{
			ScriptVariant_t ret;
			pScriptScope->Call( hBotQueryFunc, &ret, queryFlag, pEnt->GetScriptInstance(), bQueryDefault );
			g_pScriptVM->ReleaseFunction( hBotQueryFunc );
			bQueryResult = ret;
		}
		pEnt->CacheBotQueryResult( m_scriptQueryIndex, queryFlag, bQueryResult );
	}

	return bQueryResult;
}

//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( scripted_user_func, "Call script from this user, with the value", FCVAR_NONE )
{
	CBasePlayer *pPlayer = UTIL_GetCommandClient();
	ScriptVariant_t vArg = args.ArgC() > 1 ? args[1] : null;
	TheDirector->GetChallengeMode()->DoUserConsoleFunc( pPlayer, vArg );
}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::DoUserConsoleFunc( CBasePlayer *pPlayer, ScriptVariant_t vArg )
{
	if ( IsValid( m_hUserConsoleFunc ) )
	{
		ScriptVariant_t retval;
		if ( GetOuter()->GetScriptScope( GetScriptedModeLevel() )->Call( m_hUserConsoleFunc, &retval, ToHScript( pPlayer ), vArg ) != SCRIPT_DONE )
		{
			DevWarning( "ScriptedMode: Failed to successfully call user console func\n");
		}
	}
	else
	{
		DevMsg( "No scripted user function to call\n" );
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::RecordScriptSpawnedEntity( CBaseEntity *pEntity )
{
	m_ScriptSpawnedEnts.AddToTail( pEntity );
}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::RemoveScriptSpawnedEntities( void )
{
	for( int i = 0; i < m_ScriptSpawnedEnts.Count(); ++i )
	{
		UTIL_Remove( m_ScriptSpawnedEnts[i] );
	}
	m_ScriptSpawnedEnts.RemoveAll();
}

//--------------------------------------------------------------------------------------------------------
// Journaling Debug system
//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( scriptedmode_journal, "Toggle journaling - defaults to logging special location.", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY )
{
	TheDirector->GetChallengeMode()->ToggleJournal();
}

// we create all these new slots each wave, which all get brand new timers setup! after wave 1, that is horrible!
// need special "post-startup-spawn-rules" for scriptedmode stage changes!
void CDirectorChallengeMode::ToggleJournal( void )
{
	m_scriptJournal.ToggleJournal();
}

//--------------------------------------------------------------------------------------------------------
void CDirectorChallengeMode::ForceNextStage( void )
{
	GetScriptedEventManager()->IncrementCustomFinaleStage();
}

CON_COMMAND_F( scripted_mode_increment_stage, "Force the scripted mode to move to the next stage in the script.", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY )
{
	TheDirector->GetChallengeMode()->ForceNextStage();
}

CON_COMMAND_F( scripted_mode_activate, "Activate scripted mode.", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY )
{
	TheDirector->GetChallengeMode()->ActivateScriptedMode();
}

CON_COMMAND_F( scripted_mode_shutdown, "Shutdown scripted mode.", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY )
{
	TheDirector->GetChallengeMode()->ShutdownScriptedMode( SCRIPT_SHUTDOWN_MANUAL );
}
