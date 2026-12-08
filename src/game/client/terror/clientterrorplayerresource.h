// ClientTerrorPlayerResource.h
// Terror's custom CPlayerResource
// Copyright (c) 2006 Turtle Rock Studios, Inc.

#ifndef CLIENT_TERROR_PLAYER_RESOURCE_H
#define CLIENT_TERROR_PLAYER_RESOURCE_H

#ifdef _WIN32
#pragma once
#endif

#include "cs_shareddefs.h"
#include "c_playerresource.h"
#include "weapon_csbase.h"
#include "terrorshared.h"


//--------------------------------------------------------------------------------------------------------
class C_TerrorPlayerResource : public C_PlayerResource
{
	DECLARE_CLASS( C_TerrorPlayerResource, C_PlayerResource );
public:
	DECLARE_CLIENTCLASS();

					C_TerrorPlayerResource();
	virtual			~C_TerrorPlayerResource();

	int				GetMaxHealth( int index );
	CSWeaponID		GetPrimaryWeapon( int index );
	CSWeaponID		GetGrenade( int index );
	CSWeaponID		GetFirstAidSlot( int index );
	CSWeaponID		GetPillsSlot( int index );
	bool			IsGhost( int iIndex );
	bool			IsIncapacitated( int iIndex );
	bool			WantsToPlay( int iIndex );
	SurvivorCharacterType GetCharacter( int iIndex );
	ZombieClassType GetZombieClass( int iIndex );
	int				GetTankTickets( int iIndex );
	bool			IsListenServerHost( int iIndex );
	int				GetTeamSwitchRule( int iIndex );
	void			SetSurvivalRecordTime( int iIndex, float flTime );
	float			GetSurvivalRecordTime( int iIndex );
	int				GetSurvivalTopMedal( int iIndex );
	const char *	GetSurvivalTopMedalIcon( int iIndex );
	bool			IsFinale( void ) const;

	bool			GetTankLotteryActive( int iIndex );

	float			GetTankLotteryEntryRatio( void ) const;
	float			GetTankLotterySelectionRatio( void ) const;
	int				GetPendingTankPlayerIndex( void ) const;

	bool			IsWaitingForSurvivorTeamReady( void ) const;
	int				GetTimeUntilSurvivorTeamIsReady( void ) const;

	bool			InRoundSetupTime( void ) const;
	int				GetRoundSetupTimeRemaining( void ) const;

	bool			HasAnySurvivorLeftSafeArea( void ) const;
	bool			IsTeamFrozen( void ) const;
	int				GetMissionDuration( void ) const;
	int				GetMissionWipes( void ) const;

	float			GetStarRating( void ) const { return m_starRating; }
	int				GetSharedRandomSeed( void ) const { return m_sharedRandomSeed; }

	enum TempoStateType
	{
		BUILD_UP,
		SUSTAIN_PEAK,
		PEAK_FADE,
		RELAX
	};
	TempoStateType GetTempoState( void ) const
	{
		return (TempoStateType)m_tempoState;
	}

	virtual const char *GetPlayerName( int index );

	float GetBecomeGhostAt( int index );

	//
	// Special modifiers when data gets networked from the server
	// as part of an earlier message
	//
public:
	void			UnfreezeTeam( void ) { m_isTeamFrozen = false; }

protected:

	int			m_maxHealth[MAX_PLAYERS+1];
	CSWeaponID	m_primaryWeapon[MAX_PLAYERS+1];
	CSWeaponID	m_grenade[MAX_PLAYERS+1];
	CSWeaponID	m_firstAidSlot[MAX_PLAYERS+1];
	CSWeaponID	m_pillsSlot[MAX_PLAYERS+1];
	bool		m_isGhost[MAX_PLAYERS+1];
	bool		m_isIncapacitated[MAX_PLAYERS+1];
	bool		m_wantsToPlay[MAX_PLAYERS+1];
	ZombieClassType m_zombieClass[MAX_PLAYERS+1];
	int			m_tankTickets[MAX_PLAYERS+1];
	bool		m_listenServerHost[MAX_PLAYERS+1];
	int			m_teamSwitchRule[MAX_PLAYERS+1];
	float		m_flSurvivalRecordTime[MAX_PLAYERS+1];
	int			m_nSurvivalTopMedal[MAX_PLAYERS+1];
	float		m_flBecomeGhostAt[MAX_PLAYERS+1];

	float		m_tankLotteryEntryRatio;
	float		m_tankLotterySelectionRatio;
	int			m_pendingTankPlayerIndex;
	bool		m_isFinale;

	bool		m_isSurvivorTeamReadyTime;
	int			m_survivorTeamReadyTime;
	int			m_nRoundSetupTimeRemaining;
	int			m_tempoState;

	bool		m_hasAnySurvivorLeftSafeArea;
	bool		m_isTeamFrozen;
	int			m_missionDuration;
	int			m_missionWipes;

	float		m_starRating;
	int			m_sharedRandomSeed;
};


//--------------------------------------------------------------------------------------------------------
inline C_TerrorPlayerResource* TerrorPlayerResource()
{
	return assert_cast<C_TerrorPlayerResource*>(g_PR);
}


#endif // CLIENT_TERROR_PLAYER_RESOURCE_H
