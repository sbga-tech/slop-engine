// Director.h
// Drama manager for Terror
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.
 
#ifndef DIRECTOR_SURVIVAL_H
#define DIRECTOR_SURVIVAL_H

#include "director.h"

class CDirectorSurvivalMode : public CDirectorComponent
{
	DECLARE_CLASS( CDirectorSurvivalMode, CDirectorComponent )
public:
	CDirectorSurvivalMode();

	void ResetNonVirtual( void );
	void OnMapLoadedNonVirtual( void );

	// Survival mode
	enum SurvivalTriggerType
	{
		SURVIVAL_TRIGGER_FINALE,
		SURVIVAL_TRIGGER_BATTLEFIELD,

		NUM_SURVIVAL_TRIGGER_TYPES,
	};

	void OnSurvivalRoundStarted( SurvivalTriggerType eType, bool bStartTimer = true );
	bool IsSurvivalRoundActive( void ) const;
	void VoteRestartSurvivalRound( void );
	void RestartSurvivalRound();
	SurvivalTriggerType GetSurvivalTriggerType( void ) const { return m_survivalTriggerType; }
	bool OnEndScenarioNonVirtual( EndScenarioGameEventInfo_t *pEventInfo );
	void OnGameplayStart( void );

	bool GetMaxPlayerZombies( int *pResult ) const;								// return maximum allowed number of specials
	bool GetBaseSpecialLimit( ZombieClassType zombieClass, int *pResult ) const;
	bool GetTankLimit( int *pResult ) const;

	ThreeState_t OnMapInvokedPanicEventNonVirtual( CBasePlayer *pPlayerActivator = NULL, panic_event_reason_t reason = PANIC_EVENT_REASON_DEFAULT );	// an entity in the map emitted a "panic" event

	bool InitiateEndScenarioNonVirtual();

	ThreeState_t ShouldAllowSpecialSpawnsNonVirtual( void );			// Can we spawn specials right now?
	bool GetSpecialRespawnInterval( float *pResult );
	int DrawDebugNonVirtual( int );

	bool UpdateSurvival( void );

protected: // private:
	// Survival mode
	bool m_bSurvivalActive;
	bool m_bSurvivalShuttingDown;
	bool m_bRoundTimerStarted;
	SurvivalTriggerType m_survivalTriggerType;

	CountdownTimer m_survivalHordeStageTimer;
	CountdownTimer m_survivalTankStageTimer;
	CountdownTimer m_survivalSpecialStageTimer;
	CountdownTimer m_survivalDurationTimer;
	CountdownTimer m_survivalLullTimer;
	CountdownTimer m_survivalSetupTimer;

	// The last element is the total number of specials allowed
	int m_nSurvivalSpecialLimits[NUM_SPECIAL_ZOMBIES + 1];
	int m_nSurvivalTankLimit;
	int m_nMaxTankStagesPerWave;

	float m_flSurvivalHordeStageInterval;
	float m_flSurvivalTankStageInterval;
	float m_flSurvivalSpecialSpawnInterval;
	float m_flSurvivalLullTime;

	int m_nCurrentWave;
	int m_nTanksDesiredThisStage;
	int m_nTanksSpawnedThisStage;
	int m_nTankStagesDesiredThisWave;
	int m_nTankStagesCompletedThisWave;
	int m_iCurrentTankStage;
	int m_nNextSetupTimeWarning;

	void StartSurvivalPanicEvent( void );
	void EndSurvivalRound( void );
};

inline bool CDirectorSurvivalMode::IsSurvivalRoundActive( void ) const
{
	return m_bSurvivalActive;
}

#endif // DIRECTOR_SURVIVAL_H
