// ClientTerrorPlayerResource.cpp
// Terror's custom CPlayerResource
// Copyright (c) 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "clientterrorplayerresource.h"
#include <shareddefs.h>
#include <cs_shareddefs.h>
#include "hud.h"
#include "weapon_csbase.h"
#include "clientterrorplayer.h"
#include "survivorbot/survivorbotclient.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT(C_TerrorPlayerResource, DT_TerrorPlayerResource, CTerrorPlayerResource)
	RecvPropArray3( RECVINFO_ARRAY(m_maxHealth), RecvPropInt( RECVINFO(m_maxHealth[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_primaryWeapon), RecvPropInt( RECVINFO(m_primaryWeapon[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_grenade), RecvPropInt( RECVINFO(m_grenade[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_firstAidSlot), RecvPropInt( RECVINFO(m_firstAidSlot[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_pillsSlot), RecvPropInt( RECVINFO(m_pillsSlot[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_isGhost), RecvPropInt( RECVINFO(m_isGhost[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_isIncapacitated), RecvPropInt( RECVINFO(m_isIncapacitated[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_wantsToPlay), RecvPropInt( RECVINFO(m_wantsToPlay[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_zombieClass), RecvPropInt( RECVINFO(m_zombieClass[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_tankTickets), RecvPropInt( RECVINFO(m_tankTickets[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_listenServerHost), RecvPropInt( RECVINFO(m_listenServerHost[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_teamSwitchRule), RecvPropInt( RECVINFO(m_teamSwitchRule[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_flSurvivalRecordTime), RecvPropFloat( RECVINFO(m_flSurvivalRecordTime[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_nSurvivalTopMedal), RecvPropInt( RECVINFO(m_nSurvivalTopMedal[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_flBecomeGhostAt), RecvPropFloat( RECVINFO(m_flBecomeGhostAt[0]))),

	RecvPropFloat( RECVINFO(m_tankLotteryEntryRatio) ),
	RecvPropFloat( RECVINFO(m_tankLotterySelectionRatio) ),
	RecvPropInt( RECVINFO(m_pendingTankPlayerIndex) ),
	RecvPropBool( RECVINFO(m_isFinale) ),

	RecvPropBool( RECVINFO(m_isSurvivorTeamReadyTime) ),
	RecvPropInt( RECVINFO(m_survivorTeamReadyTime) ),
	RecvPropInt( RECVINFO(m_nRoundSetupTimeRemaining) ),
	RecvPropInt( RECVINFO(m_tempoState) ),

	RecvPropBool( RECVINFO(m_hasAnySurvivorLeftSafeArea) ),
	RecvPropBool( RECVINFO(m_isTeamFrozen) ),
	RecvPropInt( RECVINFO(m_missionDuration) ),
	RecvPropInt( RECVINFO(m_missionWipes) ),

	RecvPropFloat( RECVINFO(m_starRating) ),
	RecvPropInt( RECVINFO(m_sharedRandomSeed) ),

END_RECV_TABLE()


//--------------------------------------------------------------------------------------------------------
C_TerrorPlayerResource::C_TerrorPlayerResource()
{
	memset( m_maxHealth, 0, sizeof( m_maxHealth ) );
	memset( m_primaryWeapon, 0, sizeof( m_primaryWeapon ) );
	memset( m_grenade, 0, sizeof( m_grenade ) );
	memset( m_firstAidSlot, 0, sizeof( m_firstAidSlot ) );
	memset( m_pillsSlot, 0, sizeof( m_pillsSlot ) );
	memset( m_isGhost, 0, sizeof( m_isGhost ) );
	memset( m_isIncapacitated, 0, sizeof( m_isIncapacitated ) );
	memset( m_wantsToPlay, 0, sizeof( m_wantsToPlay ) );
	memset( m_zombieClass, 0, sizeof( m_zombieClass ) );
	memset( m_tankTickets, 0, sizeof( m_tankTickets ) );
	memset( m_listenServerHost, 0, sizeof( m_listenServerHost ) );
	memset( m_flBecomeGhostAt, 0, sizeof( m_flBecomeGhostAt ) );

	for ( int i = 0; i < MAX_PLAYERS + 1; ++i )
	{
		m_flSurvivalRecordTime[i] = -1.f;
		m_nSurvivalTopMedal[i] = -1;
	}

	m_tankLotteryEntryRatio = 0.0f;
	m_tankLotterySelectionRatio = 0.0f;
	m_pendingTankPlayerIndex = 0;
	m_isFinale = false;
	m_isSurvivorTeamReadyTime = false;
	m_survivorTeamReadyTime = 0;
	m_nRoundSetupTimeRemaining = 0;
	m_tempoState = 0;

	m_hasAnySurvivorLeftSafeArea = false;
	m_isTeamFrozen = false;
	m_missionDuration = 0;
	m_missionWipes = 0;

	m_starRating = 3.0;
	m_sharedRandomSeed = 0;
}


//--------------------------------------------------------------------------------------------------------
C_TerrorPlayerResource::~C_TerrorPlayerResource()
{
}


//--------------------------------------------------------------------------------------------------------
int	C_TerrorPlayerResource::GetMaxHealth( int iIndex )
{
	if ( !IsConnected( iIndex ) )
		return 0;

	return m_maxHealth[iIndex];
}


//--------------------------------------------------------------------------------------------------------
CSWeaponID C_TerrorPlayerResource::GetPrimaryWeapon( int iIndex )
{
	return m_primaryWeapon[iIndex];
}

//--------------------------------------------------------------------------------------------------------
CSWeaponID C_TerrorPlayerResource::GetGrenade( int iIndex )
{
	return m_grenade[iIndex];
}


//--------------------------------------------------------------------------------------------------------
CSWeaponID C_TerrorPlayerResource::GetFirstAidSlot( int iIndex )
{
	return m_firstAidSlot[iIndex];
}


//--------------------------------------------------------------------------------------------------------
CSWeaponID C_TerrorPlayerResource::GetPillsSlot( int iIndex )
{
	return m_pillsSlot[iIndex];
}


//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayerResource::IsGhost( int iIndex )
{
	return m_isGhost[iIndex];
}


//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayerResource::IsIncapacitated( int iIndex )
{
	return m_isIncapacitated[iIndex];
}


//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayerResource::WantsToPlay( int iIndex )
{
	return GetTeam( iIndex ) == TEAM_SPECTATOR && m_wantsToPlay[iIndex];
}

//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayerResource::IsListenServerHost( int iIndex )
{
	return m_listenServerHost[iIndex];
}

//--------------------------------------------------------------------------------------------------------
int C_TerrorPlayerResource::GetTeamSwitchRule( int iIndex )
{
	return m_teamSwitchRule[iIndex];
}

//--------------------------------------------------------------------------------------------------------
float C_TerrorPlayerResource::GetSurvivalRecordTime( int iIndex )
{
	return m_flSurvivalRecordTime[iIndex];
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayerResource::SetSurvivalRecordTime( int iIndex, float flTime )
{
	m_flSurvivalRecordTime[iIndex] = flTime;
}

//--------------------------------------------------------------------------------------------------------
int C_TerrorPlayerResource::GetSurvivalTopMedal( int iIndex )
{
	return m_nSurvivalTopMedal[iIndex];
}

//--------------------------------------------------------------------------------------------------------
const char *C_TerrorPlayerResource::GetSurvivalTopMedalIcon( int iIndex )
{
	int iMedal = GetSurvivalTopMedal( iIndex );
	switch( iMedal )
	{
	case 0:
		return "icon_bronze_medal_small";
	case 1:
		return "icon_silver_medal_small";
	case 2:
		return "icon_gold_medal_small";
	default:
		return "icon_player_record_small";
	}
}

//--------------------------------------------------------------------------------------------------------
SurvivorCharacterType C_TerrorPlayerResource::GetCharacter( int iIndex )
{
	if ( !IsConnected( iIndex ) )
		return INVALID_SURVIVOR_CHARACTER;

	// Survivors are always transmitted, so we can look it up directly
	C_TerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByIndex( iIndex ) );
	if ( !player )
		return INVALID_SURVIVOR_CHARACTER;

	if ( player->IsDormant() )
		return INVALID_SURVIVOR_CHARACTER;

	if ( !player->IsOnASurvivorTeam() )
		return INVALID_SURVIVOR_CHARACTER;

	return player->GetCharacter();
}


//--------------------------------------------------------------------------------------------------------
ZombieClassType C_TerrorPlayerResource::GetZombieClass( int iIndex )
{
	return m_zombieClass[iIndex];
}

//--------------------------------------------------------------------------------------------------------
int C_TerrorPlayerResource::GetTankTickets( int iIndex )
{
	return m_tankTickets[iIndex];
}

//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayerResource::GetTankLotteryActive( int iIndex )
{
	return m_tankLotteryEntryRatio > 0.0f || m_tankLotterySelectionRatio > 0.0f;
}

//--------------------------------------------------------------------------------------------------------
float C_TerrorPlayerResource::GetTankLotteryEntryRatio( void ) const
{
	return m_tankLotteryEntryRatio;
}

//--------------------------------------------------------------------------------------------------------
float C_TerrorPlayerResource::GetTankLotterySelectionRatio( void ) const
{
	return m_tankLotterySelectionRatio;
}

//--------------------------------------------------------------------------------------------------------
int C_TerrorPlayerResource::GetPendingTankPlayerIndex( void ) const
{
	return m_pendingTankPlayerIndex;
}

//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayerResource::IsFinale( void ) const
{
	return m_isFinale;
}


//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayerResource::IsWaitingForSurvivorTeamReady( void ) const
{
	return m_isSurvivorTeamReadyTime;
}


//--------------------------------------------------------------------------------------------------------
int C_TerrorPlayerResource::GetTimeUntilSurvivorTeamIsReady( void ) const
{
	return m_survivorTeamReadyTime;
}


//--------------------------------------------------------------------------------------------------------
int C_TerrorPlayerResource::GetRoundSetupTimeRemaining( void ) const
{
	return m_nRoundSetupTimeRemaining;
}


//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayerResource::HasAnySurvivorLeftSafeArea( void ) const
{
	return m_hasAnySurvivorLeftSafeArea;
}


//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayerResource::IsTeamFrozen( void ) const
{
	return m_isTeamFrozen;
}


//--------------------------------------------------------------------------------------------------------
int C_TerrorPlayerResource::GetMissionDuration( void ) const
{
	return m_missionDuration;
}


//--------------------------------------------------------------------------------------------------------
int C_TerrorPlayerResource::GetMissionWipes( void ) const
{
	return m_missionWipes;
}

//-----------------------------------------------------------------------------
// Purpose: map bot names to their human spectators if they are representing idle players
//-----------------------------------------------------------------------------
const char *C_TerrorPlayerResource::GetPlayerName( int iIndex )
{
	if ( IsFakePlayer(iIndex) )
	{
		C_BasePlayer *pPlayer = UTIL_PlayerByIndex( iIndex );

		if ( pPlayer && pPlayer->IsBot() && pPlayer->GetTeamNumber() == TEAM_SURVIVOR )
		{
			C_SurvivorBot *pBot = ToSurvivorBot( pPlayer );
			if ( pBot )
			{
				int iPlayerIndex = pBot->GetHumanSpectatorEntIndex();
				if ( iPlayerIndex > 0 )
				{
					iIndex = iPlayerIndex;
				}
			}
		}
	}
	else if ( IsPressDemoMode() )
	{
		C_BasePlayer *pPlayer = UTIL_PlayerByIndex( iIndex );
		if ( pPlayer )
		{
			return pPlayer->GetCharacterDisplayName();
		}
	}

	return BaseClass::GetPlayerName( iIndex );
}

//--------------------------------------------------------------------------------------------------------
float C_TerrorPlayerResource::GetBecomeGhostAt( int iIndex )
{
	if ( iIndex >= 1 && iIndex <= MAX_PLAYERS )
	{
		return m_flBecomeGhostAt[iIndex];
	}

	return 0.f;
}
