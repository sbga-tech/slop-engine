// Director.h
// Drama manager for Terror
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#ifndef DIRECTOR_SESSION_H
#define DIRECTOR_SESSION_H

#include "director.h"

class CDirectorSessionManager : public CDirectorComponent
{
	DECLARE_CLASS( CDirectorSessionManager, CDirectorComponent )
public:
	CDirectorSessionManager();

	void Reset();
	virtual void OnServerShutdown( void );
	virtual void OnMapLoaded( void );

	virtual bool UpdateSession();

	virtual void UpdateTeamReadiness( void );

	void KickIdleSpectators();

	virtual void OnBeginChangeLevel( void );
	virtual void OnGameplayStart( void );

	virtual void OnFirstSurvivorLeftSafeArea( CTerrorPlayer *player );			// one guy left the safe area

	void UnfreezeTeam( void );
	bool IsTeamFrozen( void ) { return m_isTeamFrozen; }

	bool IsWaitingForTeamReady( void ) const;
	int GetTimeUntilTeamReady( void ) const;
	void BeginTeamReadyCountdown( float countdown = 0.f );

	void SetAllowBotTakeover( bool bAllow ) { m_bAllowBotTakeover = bAllow; }
	bool AllowBotTakeover( void ) { return m_bAllowBotTakeover; }


	bool UpdatePlaytestSetup( void );
	void UpdateNewPlayers( void );
	void UpdateDisconnectedPlayers( void );

	virtual void OnPlayerFullyConnected( CTerrorPlayer *player );				// invoked later, when the player is fully loaded and ready to play
	virtual void OnPlayerDisconnected( CTerrorPlayer *player );					// invoked when a player disconnects from the server

	void FireGameEvent( IGameEvent *gameEvent );
	bool MapAllowsPlayers( void ) const;

	bool AreAnyLowViolenceClientsConnected( void ) const { return m_isLowViolenceClientConnected; }

	void	MakeLowViolenceServer( void );

	virtual int DrawDebug( int iLine );

	CUtlVector<int> m_fullyConnectedUserIDs;							// list of players who we know are fully connected (ready to be in-engine on client side)

private:
	void FillRemainingSurvivorTeamSlotsWithBots();

protected: // private:

	bool m_isTeamReady;													// Do we have a full survivor team that has had time to equip itself?
	CountdownTimer m_teamReadyCountdown;								// Time for survivors to equip themselves after everyone connects
	bool m_isTeamFrozen;												// Is survivor team frozen waiting for players to join
	float m_flTeamUnfreezeTime;											// Time at which we will unfreeze the team
	float m_flForceUnfreezeTime;										// Time to force the team to unfreeze
	bool m_bAllowBotTakeover;
	bool m_createdTransitioningPlayers;
	bool m_bRecentPlayerDisconnect;											// flag set when a player disconnects; if we are left with an all-bot team, kick bots so we have an empty server
	bool m_isLowViolenceClientConnected;

	CUtlVector< DirectorNewPlayerType_t > m_newPlayers;

};

#endif // _DIRECTOR_H_
