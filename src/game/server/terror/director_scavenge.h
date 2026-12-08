// Director.h
// Drama manager for Terror
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#ifndef DIRECTOR_SCAVENGE_H
#define DIRECTOR_SCAVENGE_H

#include "director.h"

class CDirectorScavengeMode : public CDirectorComponent
{
	DECLARE_CLASS( CDirectorScavengeMode, CDirectorComponent )
public:
	CDirectorScavengeMode();

	int GetRoundSetupTimeRemaining( void ) const;

	bool IsScavengeRoundActive( void ) const;
	void ResetNonVirtual( void );
	void OnMapLoadedNonVirtual( void );
	void FullRestart( void );
	void OnForcedRestartNonVirtual();

	void SwapTeams();

	void OnBeginRoundSetupTime( void );
	void OnEndRoundSetupTime( void );
	void OnStartIntro( void );
	void OnFinishIntro( void );
	void OnGameplayStart( void );

	void OnScavengeRoundStarted( void );
	void EndScavengeRound( void );
	void RestartScavengeRound( void );
	bool InitiateEndScenarioNonVirtual();
	void IncrementScavengeTeamScoreNonVirtual( int iTeam );
	bool GameModeHasRoundsNonVirtual();
	int SpawnAllScavengeItemsNonVirtual( void );

	bool OnRoundTimeExpired( void );
	bool ShouldStartOvertime( void );
	void OnStartOvertime( void );
	void OnEndOvertime( bool bTimeAdded );
	bool IsInOvertime()	const	{ return m_bInOvertime; }
	bool UpdateOvertimeState( void );

	bool ShouldLockTempoNonVirtual();
	bool AreWanderersAllowed( bool *pResult ) const;						// return true if wandering zombies can spawn right now
	bool AreBossesProhibited( bool *pResult ) const;
	bool UpdateScavengeMobSpawns( void );

	bool OnFirstSurvivorLeftSafeAreaNonVirtual( CTerrorPlayer *player );			// one guy left the safe area

	void HideScoreboardNonVirtual();

	bool ShouldUpdateTeamReadiness( void );

	void OnTeamsReadyNonVirtual( void );

	bool ScavengeModeAreTeamsFlipped( void ) { return m_bAreScavengeTeamsFlipped; }

	void ScavengeUpdateScenarioState( void );
	void UpdateMusicIntensity( void );
	void OnScavengeMatchFinished( void );

	Vector GetScavengePourPosition( void ) const;
	bool SpawnNextScavengeCluster( void );
	void ClearScavengeItem( EHANDLE hSpawnerEnt );

	float GetScavengeRoundInitialTime( void ) const;
	float GetScavengeScoreBonusTime( void ) const;
	float GetScavengeClusterBonusTime( void ) const;

protected: // private:

	bool m_bScavengeShuttingDown;
	float m_flLastScoreTime;
	bool m_bScavengeRoundActive;
	bool m_bApproachingScavengeRoundWin;
	bool m_bAreScavengeTeamsFlipped;
	bool m_bInOvertime;
	bool m_bEnteredOvertime;
	CountdownTimer m_roundSetupTimer;
	CountdownTimer m_scavengeOvertimeGraceTimer;
	int m_iPreviousMusicIntensity;

	CUtlVector< CUtlVector< EHANDLE > > m_vecScavengeClusters;
	CUtlVector< int > m_vecSavedClusterChoices;
	Vector	m_vScavengePourPosition;
	int		m_iActiveClusterIdx;
	int		m_iSavedClusterIdx;
};

inline bool CDirectorScavengeMode::IsScavengeRoundActive( void ) const
{
	return m_bScavengeRoundActive;
}

inline Vector CDirectorScavengeMode::GetScavengePourPosition( void ) const
{
	return m_vScavengePourPosition;
}



#endif // DIRECTOR_SCAVENGE_H
