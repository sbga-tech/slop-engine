// Director.h
// Drama manager for Terror
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#ifndef DIRECTOR_VERSUS_H
#define DIRECTOR_VERSUS_H

#include "director.h"

class CDirectorVersusMode : public CDirectorComponent
{
	DECLARE_CLASS( CDirectorVersusMode, CDirectorComponent )
public:
	CDirectorVersusMode();

	void ResetNonVirtual( void );

	DirectorHealthkitConversionMode_t GetHealthkitConversionMode( float *pPercentageIfFixed );

	void RestartVsMode();
	void FullRestart();
	bool IsVersusVoteRestarting() { return m_bVoteRestarted; }
	void VoteRestartVersusLevel();
	void RestartVersusLevelOnVote();

	void OnMapLoadedNonVirtual( void );
	void OnRoundStartNonVirtual( void );											// A new round is starting.  This can either be a mission start, or transitioning into a checkpoint

	void ForceVersusStart( void );										// force start of the game before survivors leave safe room

	void SwapTeams();

	void EndVersusModeRound( bool bSurvivorsWon );

	bool	VersusModeAreTeamsFlipped( void ) { return m_bAreVersusTeamsFlipped; }

	void SetVersusActive( bool bActive );
	bool IsVersusActive( void ) const;

	void	TestVersusBossSpawning();

	void OnForcedRestartNonVirtual();

	void OnVersusRoundStarted( void );

	void ClearTeamScoresNonVirtual( bool bCampaign );

	void VersusUpdateScenarioState( void );

	void	InitVersusBossSpawning();	
	void	UpdateVersusBossSpawning();
	void	UpdateMarkersReached();

	int GetFinaleTankLimit();
	bool GetSpecialRespawnInterval( float *pResult );
	bool GetWanderingZombieDensityModifier( float *pResult ) const;
	bool AreBossesProhibited( bool *pResult ) const;

	bool IsVersusMode() const;
	bool ExitScenarioNonVirtual();
	bool InitiateEndScenarioNonVirtual();

	void UpdateNonVirtual();

	void HideScoreboardNonVirtual();

	virtual bool ShouldReselectCustomFinale();
	bool ShouldShowCreditsNonVirtual();

	void FireGameEventNonVirtual( IGameEvent *gameEvent );

	bool IsOverridingThreats(); 

	virtual bool SurvivorsCanLevelChange( void );

	bool ShouldLockTempoNonVirtual();
	bool ShouldDiscardOrphanInfectedInFinale();
	bool GameModeHasRoundsNonVirtual();

	bool InFinaleMap( void ) const;
	float GetFinaleTravelCompletionValue( void ) const;
	FinaleType_t GetFinaleType( void ) const { return m_finaleType; }

	void OnFinaleTriggerSpawned( void );
	void GetFinaleData( void );

protected:
	void	UpdateCampaignScores( void );
	bool	GetMissionVersusBossSpawning(float &flMinFlow, float &flMaxFlow, float &flTankChance, float &flWitchChance); // retrieves the boss spawning values for the current map 

	// Versus mode
	bool	m_bVersusActive;
	bool	m_bAreVersusTeamsFlipped;			// if true, TEAM_ZOMBIE's score is represented in the score array by TEAM_SURVIVOR, and vice versa
	bool	m_bVersusShuttingDown;
	int		m_iVersusCampaignScore[2];					// Stored here so they persist over level changes, then passed to gamerules for networking
	int		m_iVersusCampaignScoreRoundStart[2];		// Scores at the beginning of round so that in the case of a vote restart we can easily restore them
	bool	m_bVoteRestarted;
	CountdownTimer m_versusForceStartTimer;								// check for forcing a start of the game to prevent survivors staying in the safe room forever

	float	m_flTankSpawningFlow[2];			// flow distance at which the tank will spawn
	float	m_flWitchSpawningFlow[2];			// flow distance at which the witch will spawn
	bool	m_bSpawnVersusTank[2];				// whether we need to spawn a tank for each team
	bool	m_bSpawnVersusWitch[2];				// whether we need to spawn a witch for each team

	float	m_flFinaleTravelCompletion;			// percent of the completion score that can be attained through travel along the flow
	FinaleType_t m_finaleType;
	bool	m_bInFinaleMap;

	int		m_iMarkerReached;
	int		m_iNumMarkers;
	CountdownTimer m_MarkerUpdateTimer;
};

inline void CDirectorVersusMode::SetVersusActive( bool bActive )
{
	m_bVersusActive = bActive;
}

inline bool CDirectorVersusMode::IsVersusActive( void ) const
{
	return m_bVersusActive;
}

#endif // DIRECTOR_VERSUS_H
