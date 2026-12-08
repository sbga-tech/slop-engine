// TerrorPlayerResource.h
// Terror's custom CPlayerResource
// Copyright (c) 2006 Turtle Rock Studios, Inc.

#ifndef TERROR_PLAYER_RESOURCE_H
#define TERROR_PLAYER_RESOURCE_H

#ifdef _WIN32
#pragma once
#endif

#include "player_resource.h"

class CTerrorPlayerResource : public CPlayerResource
{
	DECLARE_CLASS( CTerrorPlayerResource, CPlayerResource );

public:
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CTerrorPlayerResource();

	virtual void UpdatePlayerData( void );
	virtual void Spawn( void );

	void SetBecomeGhostAt( int iIndex, float flBecomeGhostAt );

protected:

	CNetworkArray( int, m_maxHealth, MAX_PLAYERS+1 );
	CNetworkArray( int, m_primaryWeapon, MAX_PLAYERS+1 );
	CNetworkArray( int, m_grenade, MAX_PLAYERS+1 );
	CNetworkArray( int, m_firstAidSlot, MAX_PLAYERS+1 );
	CNetworkArray( int, m_pillsSlot, MAX_PLAYERS+1 );
	CNetworkArray( bool, m_isGhost, MAX_PLAYERS+1 );
	CNetworkArray( bool, m_isIncapacitated, MAX_PLAYERS+1 );
	CNetworkArray( bool, m_wantsToPlay, MAX_PLAYERS+1 );
	CNetworkArray( int, m_zombieClass, MAX_PLAYERS+1 );
	CNetworkArray( int, m_tankTickets, MAX_PLAYERS+1 );
	CNetworkArray( bool, m_listenServerHost, MAX_PLAYERS+1 );
	CNetworkArray( int, m_TeamSwitchRule, MAX_PLAYERS+1 );
	CNetworkArray( float, m_flSurvivalRecordTime, MAX_PLAYERS+1 );
	CNetworkArray( int, m_nSurvivalTopMedal, MAX_PLAYERS+1 );
	CNetworkArray( float, m_flBecomeGhostAt, MAX_PLAYERS+1 );

	CNetworkVar( float, m_tankLotteryEntryRatio );
	CNetworkVar( float, m_tankLotterySelectionRatio );
	CNetworkVar( int, m_pendingTankPlayerIndex );
	CNetworkVar( bool, m_isFinale );

	CNetworkVar( bool, m_isSurvivorTeamReadyTime );
	CNetworkVar( int, m_survivorTeamReadyTime );
	CNetworkVar( int, m_nRoundSetupTimeRemaining );
	CNetworkVar( int, m_tempoState );

	CNetworkVar( bool, m_hasAnySurvivorLeftSafeArea );
	CNetworkVar( bool, m_isTeamFrozen );
	CNetworkVar( int, m_missionDuration );
	CNetworkVar( int, m_missionWipes );

	CNetworkVar( float, m_sharedRandomSeed );
};

#endif // TERROR_PLAYER_RESOURCE_H
