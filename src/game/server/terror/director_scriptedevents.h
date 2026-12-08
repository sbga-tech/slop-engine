// Director.h
// Drama manager for Terror
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#ifndef DIRECTOR_SCRIPTEDEVENTS_H
#define DIRECTOR_SCRIPTEDEVENTS_H

#include "director.h"

class CDirectorScriptedEventManager : public CDirectorComponent
{
	DECLARE_CLASS( CDirectorScriptedEventManager, CDirectorComponent )
public:
	CDirectorScriptedEventManager();

	void ResetNonVirtual( void );
	bool InitScriptsNonVirtual();
	void OnRoundStartNonVirtual( void );											// A new round is starting.  This can either be a mission start, or transitioning into a checkpoint
	void OnRestartMap();
	void StartPanicEvent( int waveCount = 0, CBasePlayer *pPlayerActivator = NULL );

	void InitScriptedSetupStage( void );
	bool UpdateScriptedSetupStage( void );
	void UpdateScriptedPanicStage( int waveCount );
	void UpdateClearNWaitStage( void );
	void InitScriptedDelayStage( void );
	bool UpdateScriptedDelayStage( int delaySeconds );
	void InitScriptedTankStage( void );
	bool UpdateScriptedTankStage( int &tankCount );
	void InitScriptedEscapeStage( void );
	void UpdateScriptedEscapeStage( void );
	void InitScriptedResultsStage( void );
	bool UpdateScriptedResultsStage( int delaySeconds );

	bool GetSpecialRespawnInterval( float *pResult );
	float GetScriptedEventStageRemainingTime( void );

	void OnFinaleStarted( FinaleType_t finaleType = FT_STANDARD );		// The boss monsters are dead, so bring in the escape vehicle
	bool UpdateFinale( void );
	void OnFinaleGauntletStopPanic();
	void IncrementCustomFinaleStage();

	int DrawDebugNonVirtual( int );
	bool OnMapInvokedPanicEventNonVirtual( CBasePlayer *pPlayerActivator = NULL, panic_event_reason_t reason = PANIC_EVENT_REASON_DEFAULT );	// an entity in the map emitted a "panic" event
	void UpdateGauntlet();

	enum ScriptedEventStage
	{
		FINALE_GAUNTLET_1,
		FINALE_HORDE_ATTACK_1,
		FINALE_HALFTIME_BOSS,
		FINALE_GAUNTLET_2,
		FINALE_HORDE_ATTACK_2,
		FINALE_FINAL_BOSS,
		FINALE_HORDE_ESCAPE,

		FINALE_CUSTOM_PANIC,
		FINALE_CUSTOM_TANK,
		FINALE_CUSTOM_SCRIPTED,
		FINALE_CUSTOM_DELAY,
		FINALE_CUSTOM_CLEAROUT, 

		FINALE_GAUNTLET_START,
		FINALE_GAUNTLET_HORDE,
		FINALE_GAUNTLET_HORDE_BONUSTIME,
		FINALE_GAUNTLET_BOSS_INCOMING,
		FINALE_GAUNTLET_BOSS,
		FINALE_GAUNTLET_ESCAPE,

		FINALE_CUSTOM_NONE,
		FINALE_CUSTOM_SETUP,
		FINALE_CUSTOM_SPECIAL_EVENT,
		FINALE_CUSTOM_ESCAPE,
		FINALE_CUSTOM_RESULTS,

		NUM_EVENT_STAGES
	};

	enum FinaleCustomStageType
	{
		CUSTOM_STAGE_PANIC,
		CUSTOM_STAGE_TANK,
		CUSTOM_STAGE_DELAY,
		CUSTOM_STAGE_SCRIPTED,
		CUSTOM_STAGE_CLEAROUT,
		CUSTOM_STAGE_SETUP,
		CUSTOM_STAGE_SPECIAL_EVENT,
		CUSTOM_STAGE_ESCAPE,
		CUSTOM_STAGE_RESULTS,
		CUSTOM_STAGE_NONE,
	};

	void UpdateScriptedEvents( void );
	void ChangeScriptedEventStage( int nextStage, const char *pMusicName );
	bool UpdateScriptedEventStage( void );
	int GetNextScriptedStage( void );

	bool IsGauntletFinaleEscape() const; // this serves two purposes, need to clean up [7/15/2009 tom]
	bool IsCustomScriptedStageActive( void ) const;
	ScriptedEventStage GetScriptedEventStage() const { return m_scriptedEventStage; }
	void ResetCustomFinaleRandomPrefix( void ) { m_CustomFinaleRandomPrefix = 0; }


	bool IsBattlefieldWon( void ) const;								// return true if this map's major battlefield has been played out

	void EndCustomScriptedStage( void );
	bool IsMobRushAllowed( void ) const;
	bool ShouldPanicForever();
	void OnPanicEventFinished( void );

	void UpdatePanicEvents( void );

	void PlayMegaMobWarningSounds( void );

	bool AreAllSurvivorsInBattlefield( void ) const;					// are all of the Survivors in a "battlefield" area
	bool IsBattlefieldPanicEventActive( void ) const;					// return true if a major Panic Event in a battlefield is underway
	bool IsPanicEventActive( void ) const;								// return true if a Panic Event is in play

	bool IsAnySurvivorInBattlefieldOrFinaleArea( void ) const;			// is any Survivor in a "battlefield" or "finale" area

	bool IsFinale( void ) const;										// return true if the finale has started

	bool IsCustomFinale( void ) const;
	bool IsCustomPanicFinale( void ) const;							// Really is a custom panic event, but it uses the custom finale code
	bool IsGauntletFinale( void ) const;
	bool IsScavengeFinale( void ) const;
	bool IsSacrificeFinale( void ) const;
	bool IsSacrificeFinaleWon( void ) const;

	void SendInRescueVehicle( void );
	void OnRescueVehicleReady( void );
	void StartRunToEscapeVehicle( void );

	int GetCurrentCustomFinaleStage( void ) const;
	float GetTimeSpentInCurrentStage( void ) const;
	int GetNumCustomFinaleStages( void ) const;

	void OnFinaleTriggerSpawned( void );
	void OnSacrificeFinaleFailed( void );
	void OnSacrificeFinaleSucceeded( void );

	void SetHoldoutCooldownEndTime( float fTime );
	float GetHoldoutCooldownEndTime( void );

protected: // private:

	void GetFinaleData( void );

	FinaleType_t m_finaleType;
	ScriptedEventStage m_scriptedEventStage;
	char m_pszScriptString[128];

	void ChangeFinaleStage( ScriptedEventStage type, const char *pszMusicOverride = NULL );

	bool m_bGauntletComplete;
	bool m_bStartedRunToEscapeVehicle;

	bool m_hasTankSpawned;
	bool m_isWaitingForTankToSpawn;
	float m_fFlowOnGauntletTankSpawn;
	CountdownTimer m_finaleBetweenStageTimer;

	float m_fFlowMovementThreshold;
	float m_fBonusTime;
	CountdownTimer m_MovementTimer;
	CountdownTimer m_BonusTimer;

	IntervalTimer m_CurrentStageTimer;

	// Clearout
	CountdownTimer m_clearoutTimer; // timer for not getting stuck if a guy gets stuck during clear
	int m_nClearoutInfected;
	CountdownTimer m_clearoutSpecialTimer;
	int m_nClearoutSpecials;

	int m_iCustomFinaleNumStages;	 // how many custom stages do we anticipate
	int m_iCustomFinaleStageCount;   // which custom stage are we currently working on
	int m_iScriptedStageValue;		 // used to specify how many panic waves, how many tanks, how long a delay, etc
	char m_CustomFinaleRandomPrefix; // which finale 'template' we use out of the script file

	CountdownTimer m_TankSpawnTimer; // timer for spacing out tanks

	int				m_nCustomFinaleStagesToSkip;	// how many script-based custom finale stages should be skipped
	CountdownTimer	m_MinCustomFinaleLengthTimer;	// whether we're allowed to skip a custom finale stage yet

	bool m_hasBattlefieldBeenUsed;
	bool m_isBattlefieldPanicEventActive;

	bool           m_bClearNWaitForceFinish;
	int            m_clearNWaitInfectedCount;
	int            m_clearNWaitSpecialCount;
	CountdownTimer m_ClearNWaitTimer; // timer for not getting stuck if a guy gets stuck during clear

	enum PanicEventStageType
	{
		STAGE_INITIAL_DELAY,
		STAGE_MEGA_MOB,
		STAGE_WAIT_FOR_COMBAT_TO_END,
		STAGE_PAUSE,
		STAGE_DONE,
	};

	PanicEventStageType m_panicStage;
	CountdownTimer m_panicStageTimer;
	int m_panicAttackCount;
	int m_panicAttackWaveCount;
	void ResetPanicEvent( void );
	bool IsACrecendoEvent( void ) const;

	void UpdateSacrificeFinaleFailure( void );
	bool m_bIsSacrificeFinaleMap;
	bool m_bSacrificeFinaleWon;
	bool m_bSacrificeFinaleLost;
	CountdownTimer m_sacrificeFinaleFailureMessageTimer;

	// these probably need to become more first-class at some point, but for now, this is a lightweight way to add them
	bool m_bInHoldoutMode;   // when can we finish getting rid of this?
};

inline bool CDirectorScriptedEventManager::IsFinale( void ) const
{
	return ( m_finaleType != FT_NONE );
}

inline bool CDirectorScriptedEventManager::IsGauntletFinale( void ) const
{
	return ( m_finaleType == FT_GAUNTLET );
}

inline bool CDirectorScriptedEventManager::IsGauntletFinaleEscape() const 
{
	return IsGauntletFinale() && ( m_scriptedEventStage == FINALE_GAUNTLET_ESCAPE );
}

inline bool CDirectorScriptedEventManager::IsScavengeFinale( void ) const
{
	return ( m_finaleType == FT_SCAVENGE );
}

inline bool CDirectorScriptedEventManager::IsCustomFinale( void ) const
{
	return ( ( m_finaleType == FT_CUSTOM ) || ( m_finaleType == FT_CUSTOMPANIC ) || ( m_finaleType == FT_SCAVENGE ) );
}

inline bool CDirectorScriptedEventManager::IsCustomPanicFinale( void ) const
{
	return ( m_finaleType == FT_CUSTOMPANIC );
}

inline bool CDirectorScriptedEventManager::IsSacrificeFinale( void ) const
{
	return m_bIsSacrificeFinaleMap;
}

inline bool CDirectorScriptedEventManager::IsSacrificeFinaleWon( void ) const
{
	return m_bSacrificeFinaleWon;
}

inline bool CDirectorScriptedEventManager::IsBattlefieldPanicEventActive( void ) const
{
	return m_isBattlefieldPanicEventActive;
}

inline bool CDirectorScriptedEventManager::IsPanicEventActive( void ) const
{
	return m_panicStage != STAGE_DONE;
}

inline bool CDirectorScriptedEventManager::IsCustomScriptedStageActive( void ) const
{
	return m_scriptedEventStage == FINALE_CUSTOM_SCRIPTED;
}

inline bool CDirectorScriptedEventManager::IsBattlefieldWon( void ) const
{
	bool isBattleWon = !IsFinale() && m_hasBattlefieldBeenUsed && !m_isBattlefieldPanicEventActive;
	bool isFinaleWon = IsFinale() && m_scriptedEventStage == FINALE_HORDE_ESCAPE;

	return isBattleWon || isFinaleWon;
}

inline float CDirectorScriptedEventManager::GetTimeSpentInCurrentStage( void ) const
{
	return m_CurrentStageTimer.GetElapsedTime();
}

inline int CDirectorScriptedEventManager::GetCurrentCustomFinaleStage( void ) const
{
	return m_iCustomFinaleStageCount;
}

inline int CDirectorScriptedEventManager::GetNumCustomFinaleStages( void ) const
{
	return m_iCustomFinaleNumStages;
}

#endif // DIRECTOR_SCRIPTEDEVENTS_H
