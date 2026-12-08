//========= Copyright (c) 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: Manage rule changes associated with challenge modes
//
//=============================================================================//

#ifndef DIRECTOR_CHALLENGE_H
#define DIRECTOR_CHALLENGE_H

#include "director.h"
#include "scriptjournal.h"
#include "scripthud.h"

class CBaseTrigger;
class CTriggerMultiple;
class CTerrorWeaponInfo;

enum BotQueryResults_t
{
	BOT_QUERY_NOTARGET	=	0x00000001,
};

enum ScriptedSpawnSetRule
{
	SCRIPTED_SPAWN_FINALE,
	SCRIPTED_SPAWN_SURVIVORS,
	SCRIPTED_SPAWN_BATTLEFIELD,
	SCRIPTED_SPAWN_POSITIONAL,
};

enum eShutdownReason
{
	SCRIPT_SHUTDOWN_MANUAL,
	SCRIPT_SHUTDOWN_ROUND_RESTART,
	SCRIPT_SHUTDOWN_TEAM_SWAP,
	SCRIPT_SHUTDOWN_LEVEL_TRANSITION,
	SCRIPT_SHUTDOWN_EXIT_GAME,
};

enum eScriptBotCmds
{
	SCRIPT_BOT_CMD_ATTACK,
	SCRIPT_BOT_CMD_MOVE,
	SCRIPT_BOT_CMD_RETREAT,
	SCRIPT_BOT_CMD_RESET,
};

enum eScriptAllowBashInfo
{
	ALLOW_BASH_ALL,
	ALLOW_BASH_PUSHONLY,
	ALLOW_BASH_NONE,
};

class CDirectorChallengeMode : public CDirectorComponent
{
	DECLARE_CLASS( CDirectorChallengeMode, CDirectorComponent )
public:
	CDirectorChallengeMode();

	void InitScriptsNonVirtual( void );
	void ActivateScriptedMode( void );
	void ShutdownScriptedMode( eShutdownReason reason, const char *pNextMap = "" );

	bool IsChallengeModeActive( void ) { return m_bChallengeActive; }
	bool IsScriptedModeValid( void ) { return m_bChallengeValid; }

	void TermScripts();
	void ResetNonVirtual( void );
	void AddEnumsToScope( void );
	void OnRoundStartNonVirtual( void );

	bool InitiateEndScenarioNonVirtual( void );
	bool OnEndScenarioNonVirtual( EndScenarioGameEventInfo_t *pEventInfo );
	void SaveScriptTable( const char *pName, HSCRIPT hTable );
	void RestoreScriptTable( const char *pName, HSCRIPT hTable );
	void ClearSavedScriptTables( void );

	void OnGameplayStart( void );
	void UpdateChallengeMode( void );
	bool EndScriptedMode( void );
	void ShowRoundEndScoreboard( void );
	void HideScoreboardNonVirtual( void );
	bool UpdateMobSpawns( void );
	ThreeState_t ShouldAllowSpecialSpawnsNonVirtual( void ); // Can we spawn specials right now?

	bool GetMaxPlayerZombies( int *pResult ) const;	// return maximum allowed number of specials
	bool GetSpecialRespawnInterval( float *pResult ) const;
	bool GetSpecialSlotCountdownTime( float *pResult ) const;

	bool GetBaseCommonAttackDamage( float *pResult ) const;
	bool GetBaseSpecialLimit( ZombieClassType zombieClass, int *pResult ) const;
	bool GetCommonInfectedLimit( int *pResult ) const;
	bool GetWanderingZombieDensityModifier( float *pResult ) const;
	bool GetTankLimit( int *pResult ) const;
	bool GetWitchLimit( int *pResult ) const;

	bool AreBossesProhibited( bool *pResult ) const;
	bool NoSurvivorBots( bool *pResult ) const;
	int GetAdditionalInfectedFlags( void ) const;
	bool AllowWeaponSpawn( const CSWeaponID weapon ) const;
	bool ConvertWeaponSpawn( const CSWeaponID weapon, char *pBuffer, const int nBufferBytes ) const;
	int  ConvertZombieClass( int zombieClass ) const;
	bool GiveDefaultItems( CTerrorPlayer *pPlayer );
	bool ShouldAvoidItem( CSWeaponID weapon ) const;
	bool AllowSurvivorRescue( bool bDefaultValue ) const;
	bool AllowPillConversion( void ) const;
	bool AllowTeamSwap( void ) const;
	bool EnforceFinaleSpawnRules( void ) const;
	bool IgnoreNavThreatAreas( void ) const;

	// some bot behavior queries for script
	bool ShouldHurry( void ) const;
	bool ShouldEscortHumanPlayers( void ) const;
	bool CanTargetEntity( CBaseEntity *pEnt );
	void ClearCachedBotQueries( void ) { ++m_scriptQueryIndex; }

	bool AggresiveSpecials( void ) const;
	bool SpecialsShouldRetreatToCover( void ) const;
	bool SpecialsShouldAssault( void ) const;
	bool AllowCrescendoEvents( void ) const;
	bool AllowWitchesInCheckpoints( void ) const;
	bool ShouldPlayBossMusic( bool *pResult ) const;

	bool CanPickupObject( CTerrorPlayer *pPlayer, CBaseEntity *pObject );
	void OnInfectedKilled( const CBaseCombatCharacter* pInfected, const CTakeDamageInfo& info );

	bool TempHealthOnly( void ) const;
	bool SingleScavengeCluster( void ) const;
	bool AutoReviveFromSpecialIncap( void ) const;
	bool AutoSpawnInfectedGhosts( void ) const;
	bool InfiniteFuel( void ) const;
	bool VIPTarget( void ) const;
	bool TankRun( void ) const;
	bool HeadshotOnly( void ) const;
	bool HealingGnome( void ) const;
	bool IsTransitionAllowed( void ) const;
	bool TeamStartTouchIsValid( CBaseTrigger *pTrigger ) const;

	void OnFinaleEscapeForceSurvivorPositions( const CUtlVector< CTerrorPlayer * > &survivors );
	CTriggerMultiple *FindRescueAreaTrigger( void );
	void ModifyRescueAreaTrigger( void );

	// HUD Table support
	CScriptHud &GetScriptHud( void ) { return m_scriptHud; }
	CScriptJournal &GetScriptJournal( void ) { return m_scriptJournal; }

	void ToggleJournal( void );

	// for damage filtering
	// returns true to allow damage to proceed, else bail
	bool  ScriptAllowDamage( CBaseEntity *pEntity, CTakeDamageInfo &inputInfo );
	eScriptAllowBashInfo ScriptAllowBash( CBaseEntity *pAttacker, CBaseEntity *pStruck );
	
	// returns true if we modified our weapon info
	bool ScriptModifyWeaponInfo( CTerrorPlayer *pPlayer, CTerrorWeapon *pWeapon, CTerrorWeaponInfo &info );

	// for chat interception
	void  ScriptInterceptChat( CBaseEntity *pEntity, const char *pszChatMsg );
	void  DoUserConsoleFunc( CBasePlayer *pPlayer, ScriptVariant_t vArg );

	ScriptedSpawnSetRule GetSpawnSetRule( void )   { return m_SpawnSetRule; }     // how does this mode want to gather spawn areas?
	void SetSpawnSetRule( ScriptedSpawnSetRule rule ) { m_SpawnSetRule = rule; }

	// Debugging
	void ForceNextStage( void );

	void RecordScriptSpawnedEntity( CBaseEntity *pEntity );
	void RemoveScriptSpawnedEntities( void );

	CDirector::ScriptLevels_t GetChallengeScriptLevel( void ) { return CDirector::CHALLENGE_SCRIPT; }
	CDirector::ScriptLevels_t GetScriptedModeLevel( void ) { return CDirector::MAP_SCRIPT; }

	HSCRIPT GetNextStageFunc() { return m_hGetNextStageFunc; }

private:
	bool m_bChallengeActive;
	bool m_bChallengeValid;

	int m_eScriptedModeEndReason;
	char m_szScoreboardFilename[ MAX_PATH ];

	ScriptedSpawnSetRule m_SpawnSetRule;

	HSCRIPT m_hGetNextStageFunc;

	// allow fast tick, special calls, etc
	bool m_bIsADebugMode;
	HSCRIPT m_hDebugTickFunc;

	// combat
	HSCRIPT m_hAllowTakeDamageFunc;
	HSCRIPT m_hAllowDamageTable;
	HSCRIPT m_hAllowBashFunc;

	// weapon info
	HSCRIPT m_hWeaponInfoFunc;
	HSCRIPT m_hWeaponInfoTable;

	// chat an console
	HSCRIPT m_hInterceptChatFunc;
	HSCRIPT m_hUserConsoleFunc;  // called if a con command

	// bot AI queries
	bool BotQueryInternal( CBaseEntity *pEnt, const int queryFlag, const bool bQueryDefault );
	int m_scriptQueryIndex;

	EHANDLE m_hEscapeTrigger;

	CScriptScope *m_pScriptedModeScope;
	CScriptScope *m_pActiveModeScope;

	CUtlVector< EHANDLE > m_ScriptSpawnedEnts;

	CScriptHud m_scriptHud;
	CScriptJournal m_scriptJournal;

	KeyValues *m_kvPersists;
};

#define MAX_CLASS_NAME_LEN	64

#endif // DIRECTOR_SCAVENGE_H
