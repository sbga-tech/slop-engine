// TerrorPlayerResource.cpp
// Terror's custom CPlayerResource
// Copyright (c) 2006 Turtle Rock Studios, Inc.
#include "cbase.h"
#include "terrorplayerresource.h"
#include "terrorplayer.h"
#include "terrorshared.h"
#include "weapon_csbase.h"
#include "playerreport.h"
#include <coordsize.h>
#include "weapons/terrorweapon.h"
#include "director_session.h"
#include "director_scavenge.h"
#include "director_versus.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


// Datatable
IMPLEMENT_SERVERCLASS_ST(CTerrorPlayerResource, DT_TerrorPlayerResource)
	SendPropArray3( SENDINFO_ARRAY3(m_maxHealth), SendPropInt( SENDINFO_ARRAY(m_maxHealth), 16, SPROP_UNSIGNED ) ),
	SendPropArray3( SENDINFO_ARRAY3(m_primaryWeapon), SendPropInt( SENDINFO_ARRAY(m_primaryWeapon), 8, SPROP_UNSIGNED ) ),
	SendPropArray3( SENDINFO_ARRAY3(m_grenade), SendPropInt( SENDINFO_ARRAY(m_grenade), 8, SPROP_UNSIGNED ) ),
	SendPropArray3( SENDINFO_ARRAY3(m_firstAidSlot), SendPropInt( SENDINFO_ARRAY(m_firstAidSlot), 8, SPROP_UNSIGNED ) ),
	SendPropArray3( SENDINFO_ARRAY3(m_pillsSlot), SendPropInt( SENDINFO_ARRAY(m_pillsSlot), 8, SPROP_UNSIGNED ) ),
	SendPropArray3( SENDINFO_ARRAY3(m_isGhost), SendPropInt( SENDINFO_ARRAY(m_isGhost), 1, SPROP_UNSIGNED ) ),
	SendPropArray3( SENDINFO_ARRAY3(m_isIncapacitated), SendPropInt( SENDINFO_ARRAY(m_isIncapacitated), 1, SPROP_UNSIGNED ) ),
	SendPropArray3( SENDINFO_ARRAY3(m_wantsToPlay), SendPropInt( SENDINFO_ARRAY(m_wantsToPlay), 1, SPROP_UNSIGNED ) ),
	SendPropArray3( SENDINFO_ARRAY3(m_zombieClass), SendPropInt( SENDINFO_ARRAY(m_zombieClass), 8, 0 ) ),
	SendPropArray3( SENDINFO_ARRAY3(m_tankTickets), SendPropInt( SENDINFO_ARRAY(m_tankTickets), 16, 0 ) ),
	SendPropArray3( SENDINFO_ARRAY3(m_listenServerHost), SendPropInt( SENDINFO_ARRAY(m_listenServerHost), 1, SPROP_UNSIGNED ) ),
	SendPropArray3( SENDINFO_ARRAY3(m_TeamSwitchRule), SendPropInt( SENDINFO_ARRAY(m_TeamSwitchRule), TEAM_SWITCH_RULE_BITS, SPROP_UNSIGNED ) ),
	SendPropArray3( SENDINFO_ARRAY3(m_flSurvivalRecordTime), SendPropFloat( SENDINFO_ARRAY(m_flSurvivalRecordTime), 32, SPROP_NOSCALE ) ),
	SendPropArray3( SENDINFO_ARRAY3(m_nSurvivalTopMedal), SendPropInt( SENDINFO_ARRAY(m_nSurvivalTopMedal), 8, 0 ) ),
	SendPropArray3( SENDINFO_ARRAY3(m_flBecomeGhostAt), SendPropTime( SENDINFO_ARRAY(m_flBecomeGhostAt) ) ),

	SendPropFloat( SENDINFO(m_tankLotteryEntryRatio) ),
	SendPropFloat( SENDINFO(m_tankLotterySelectionRatio) ),
	SendPropInt( SENDINFO(m_pendingTankPlayerIndex) ),
	SendPropBool( SENDINFO(m_isFinale) ),

	SendPropBool( SENDINFO(m_isSurvivorTeamReadyTime) ),
	SendPropInt( SENDINFO(m_survivorTeamReadyTime) ),
	SendPropInt( SENDINFO(m_nRoundSetupTimeRemaining) ),

	SendPropInt( SENDINFO(m_tempoState) ),

	SendPropBool( SENDINFO(m_hasAnySurvivorLeftSafeArea) ),
	SendPropBool( SENDINFO(m_isTeamFrozen) ),
	SendPropInt( SENDINFO(m_missionDuration) ),
	SendPropInt( SENDINFO(m_missionWipes) ),

	SendPropInt( SENDINFO(m_sharedRandomSeed) ),

END_SEND_TABLE()

BEGIN_DATADESC( CTerrorPlayerResource )
END_DATADESC()

LINK_ENTITY_TO_CLASS( terror_player_manager, CTerrorPlayerResource );


//--------------------------------------------------------------------------------------------------------
CTerrorPlayerResource::CTerrorPlayerResource( void )
{
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayerResource::UpdatePlayerData( void )
{
	int i;

	for ( i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CTerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
		
		if ( player && player->IsConnected() )
		{
			m_maxHealth.Set(i, MAX( 0, player->GetMaxHealth() ) );

			if ( player->GetTeamNumber() == TEAM_ZOMBIE )
			{
				// Mission stats are only current up to the most recent checkpoint. Add checkpoint stats for up-to-the-minute numbers
				m_iScore.Set( i, player->GetMissionSurvivorDamage() /*+ player->GetCheckpointSurvivorDamage()*/ );
			}
			else if ( player->GetTeamNumber() == TEAM_SURVIVOR )
			{
				m_iScore.Set( i, player->GetScore() );
			}
			else
			{
				m_iScore.Set( i, 0 );
			}

			CWeaponCSBase *weapon = (CWeaponCSBase *)player->Weapon_GetSlot( WEAPON_SLOT_PRIMARY );
			m_primaryWeapon.Set( i, weapon ? weapon->GetWeaponID() : WEAPON_NONE );

			m_TeamSwitchRule.Set( i, player->GetTeamSwitchRule() );

			CTerrorWeapon *pWeapon;
			
			pWeapon = ToTerrorWeapon( player->Weapon_GetSlot( WEAPON_SLOT_GRENADES ) );
			m_grenade.Set( i, ( pWeapon ? pWeapon->GetWeaponID() : WEAPON_NONE ) );

			pWeapon = ToTerrorWeapon( player->Weapon_GetSlot( WEAPON_SLOT_PAINPILLS ) );
			m_pillsSlot.Set( i, ( pWeapon ? pWeapon->GetWeaponID() : WEAPON_NONE ) );

			pWeapon = ToTerrorWeapon( player->Weapon_GetSlot( WEAPON_SLOT_FIRSTAID ) );
			m_firstAidSlot.Set( i, ( pWeapon ? pWeapon->GetWeaponID() : WEAPON_NONE ) );

			if( player->IsGhost() )
			{
				m_isGhost.Set( i, 1 );
			}
			else
			{
				m_isGhost.Set( i, 0 );
			}

			if( player->IsIncapacitated() )
			{
				m_isIncapacitated.Set( i, 1 );
			}
			else
			{
				m_isIncapacitated.Set( i, 0 );
			}

			if ( player->WantsToPlay() )
			{
				m_wantsToPlay.Set( i, 1 );
			}
			else
			{
				m_wantsToPlay.Set( i, 0 );
			}

			// Listen server host is only used by the client scoreboard to determine kickability
			// neither splitscreen player on the listen server can be kicked
			CBasePlayer *pSSOwner = player->GetSplitScreenPlayerOwner();
			if ( !pSSOwner )
			{
				pSSOwner = player;
			}
			if ( !engine->IsDedicatedServer() && pSSOwner->entindex() == 1 )
			{
				m_listenServerHost.Set( i, 1 );
			}
			else
			{
				m_listenServerHost.Set( i, 0 );
			}

			if ( !player->IsBot() )
			{
				m_flSurvivalRecordTime.Set( i, player->GetSurvivalRecordTime() );
				m_nSurvivalTopMedal.Set( i, player->GetSurvivalTopMedal() );
			}
			else
			{
				m_flSurvivalRecordTime.Set( i, -1.f );
				m_nSurvivalTopMedal.Set( i, -1 );
			}

			if( player->GetTeamNumber() == TEAM_ZOMBIE )
			{
				m_zombieClass.Set( i, player->GetClass() );
			}
			else
			{
				m_zombieClass.Set( i, -1 );
			}

			// don't update while we are running the raffle.
			if( m_pendingTankPlayerIndex == 0 && player->GetTeamNumber() == TEAM_ZOMBIE )
			{
				if( !player->IsBot() )
				{
					int tickets = player->GetTankTickets();
					m_tankTickets.Set( i, tickets );
				}
				else
				{
					m_tankTickets.Set( i, -1 );
				}
			}
		}
	}

	m_isFinale = TheDirector->IsFinale();

	m_tankLotteryEntryRatio = TheDirector->GetTankLotteryEntryRatio();
	m_tankLotterySelectionRatio = TheDirector->GetTankLotterySelectionRatio();
	m_pendingTankPlayerIndex = TheDirector->GetTankReservedUserID();

	m_isSurvivorTeamReadyTime = TheDirector->GetSessionManager()->IsWaitingForTeamReady();
	m_survivorTeamReadyTime = TheDirector->GetSessionManager()->GetTimeUntilTeamReady();
	m_nRoundSetupTimeRemaining = TheDirector->GetScavengeMode()->GetRoundSetupTimeRemaining();

	m_tempoState = TheDirector->GetTempoState();

	m_hasAnySurvivorLeftSafeArea = TheDirector->HasAnySurvivorLeftSafeArea();
	m_isTeamFrozen = TheDirector->GetSessionManager()->IsTeamFrozen();
	m_missionDuration = TheDirector->GetTotalElapsedMissionTime();
	m_missionWipes = TheDirector->GetMissionWipes();

	m_sharedRandomSeed = RandomInt( INT_MIN, INT_MAX );

	BaseClass::UpdatePlayerData();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayerResource::Spawn( void )
{
	for ( int j=0; j < MAX_PLAYERS+1; j++ )
	{
		m_primaryWeapon.Set( j, WEAPON_NONE );
		m_grenade.Set( j, WEAPON_NONE );
		m_firstAidSlot.Set( j, WEAPON_NONE );
		m_pillsSlot.Set( j, WEAPON_NONE );
		m_isGhost.Set( j, 0 );
		m_isIncapacitated.Set( j, 0 );
		m_wantsToPlay.Set( j, 0 );
		m_zombieClass.Set( j, -1 );
		m_tankTickets.Set( j, -1 );
		m_listenServerHost.Set( j, 0 );
		m_flSurvivalRecordTime.Set( j, -1.f );
		m_nSurvivalTopMedal.Set( j, -1 );
		m_flBecomeGhostAt.Set( j, 0.f );
	}

	m_isFinale = false;

	m_tankLotteryEntryRatio = 0.0f;
	m_tankLotterySelectionRatio = 0.0f;

	m_pendingTankPlayerIndex = 0;
	m_isSurvivorTeamReadyTime = false;
	m_survivorTeamReadyTime = 0;
	m_nRoundSetupTimeRemaining = 0;
	m_tempoState = 0;

	m_hasAnySurvivorLeftSafeArea = TheDirector->HasAnySurvivorLeftSafeArea();
	m_isTeamFrozen = TheDirector->GetSessionManager()->IsTeamFrozen();
	m_missionDuration = 0;
	m_missionWipes = 0;

	BaseClass::Spawn();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayerResource::SetBecomeGhostAt( int iIndex, float flBecomeGhostAt )
{
	if ( iIndex >= 1 && iIndex <= MAX_PLAYERS )
	{
		m_flBecomeGhostAt.Set( iIndex, flBecomeGhostAt );
	}
}