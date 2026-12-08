// WeaponExpertAwardTemplate.cpp
// An award given for getting a ton of kills with one weapon
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "weaponexpertawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CWeaponExpertAwardTemplate::CWeaponExpertAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_pistolKills = 0;
	m_dualPistolKills = 0;
	m_smgKills = 0;
	m_pumpShotgunKills = 0;
	m_rifleKills = 0;
	m_huntingRifleKills = 0;
	m_autoShotgunKills = 0;
	m_totalKills = 0;
}

//-----------------------------------------------------------------------------------------------------------
CWeaponExpertAwardTemplate::~CWeaponExpertAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CWeaponExpertAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_death" );
	ListenForGameEvent( "finale_win" );
	ListenForGameEvent( "player_first_spawn" );
}

//-----------------------------------------------------------------------------------------------------------
void CWeaponExpertAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "player_death") )
	{
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );

		if( attacker == owner )
		{
			CBaseEntity *victim = NULL;
			if( event->GetInt( "userid" ) )
				victim = UTIL_PlayerByUserId( event->GetInt( "userid" ) );
			else if( event->GetInt( "entityid" ) )
				victim = UTIL_EntityByIndex( event->GetInt( "entityid" ) );
			else
				return;

			if( victim && owner->GetTeamNumber() != victim->GetTeamNumber() )
			{
				// Score one kill for the right weapon.  Weapons are transmitted as strings because not everything that 
				// kills is a weapon, so there is no enum to use.  I guess.  I didn't write it.
				const char *weaponName = event->GetString("weapon");
				if( FStrEq(weaponName, "pistol") )
				{
					m_pistolKills++;
					m_totalKills++;
				}
				else if( FStrEq(weaponName, "dual_pistols") )
				{
					m_dualPistolKills++;
					m_totalKills++;
				}
				else if( FStrEq(weaponName, "smg") )
				{
					m_smgKills++;
					m_totalKills++;
				}
				else if( FStrEq(weaponName, "pumpshotgun") )
				{
					m_pumpShotgunKills++;
					m_totalKills++;
				}
				else if( FStrEq(weaponName, "rifle") )
				{
					m_rifleKills++;
					m_totalKills++;
				}
				else if( FStrEq(weaponName, "hunting_rifle") )
				{
					m_huntingRifleKills++;
					m_totalKills++;
				}
				else if( FStrEq(weaponName, "autoshotgun") )
				{
					m_autoShotgunKills++;
					m_totalKills++;
				}
			}
		}
	}
	else if( FStrEq(eventName, "finale_win") )
	{
		// This award is triggered if we win the game with nn% of our kills from one weapon, and that is more than mm kills.
		const float REQUIRED_PERCENTAGE = 0.80f;
		const int REQUIRED_KILLS = 100;

		if( m_pistolKills >= REQUIRED_KILLS && (m_pistolKills / (float)m_totalKills) >= REQUIRED_PERCENTAGE )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -WeaponExpert- SUCCESS for Pistol.  %d of %d kills.\n", owner->GetPlayerName(), owner->GetUserID(), m_pistolKills, m_totalKills ) );
			OnConditionsMet( AWARD_PISTOL_EXPERT );
		}
		else if( m_dualPistolKills >= REQUIRED_KILLS && (m_dualPistolKills / (float)m_totalKills) >= REQUIRED_PERCENTAGE )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -WeaponExpert- SUCCESS for Dual Pistol.  %d of %d kills.\n", owner->GetPlayerName(), owner->GetUserID(), m_dualPistolKills, m_totalKills ) );
			OnConditionsMet( AWARD_DUAL_PISTOL_EXPERT );
		}
		else if( m_smgKills >= REQUIRED_KILLS && (m_smgKills / (float)m_totalKills) >= REQUIRED_PERCENTAGE )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -WeaponExpert- SUCCESS for SMG.  %d of %d kills.\n", owner->GetPlayerName(), owner->GetUserID(), m_smgKills, m_totalKills ) );
			OnConditionsMet( AWARD_SMG_EXPERT );
		}
		else if( m_pumpShotgunKills >= REQUIRED_KILLS && (m_pumpShotgunKills / (float)m_totalKills) >= REQUIRED_PERCENTAGE )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -WeaponExpert- SUCCESS for Pump Shotgun.  %d of %d kills.\n", owner->GetPlayerName(), owner->GetUserID(), m_pumpShotgunKills, m_totalKills ) );
			OnConditionsMet( AWARD_PUMPSHOTGUN_EXPERT );
		}
		else if( m_rifleKills >= REQUIRED_KILLS && (m_rifleKills / (float)m_totalKills) >= REQUIRED_PERCENTAGE )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -WeaponExpert- SUCCESS for Assault Rifle.  %d of %d kills.\n", owner->GetPlayerName(), owner->GetUserID(), m_rifleKills, m_totalKills ) );
			OnConditionsMet( AWARD_ASSAULT_RIFLE_EXPERT );
		}
		else if( m_huntingRifleKills >= REQUIRED_KILLS && (m_huntingRifleKills / (float)m_totalKills) >= REQUIRED_PERCENTAGE )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -WeaponExpert- SUCCESS for Hunting Rifle.  %d of %d kills.\n", owner->GetPlayerName(), owner->GetUserID(), m_huntingRifleKills, m_totalKills ) );
			OnConditionsMet( AWARD_HUNTING_RIFLE_EXPERT );
		}
		else if( m_autoShotgunKills >= REQUIRED_KILLS && (m_autoShotgunKills / (float)m_totalKills) >= REQUIRED_PERCENTAGE )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -WeaponExpert- SUCCESS for Auto Shotgun.  %d of %d kills.\n", owner->GetPlayerName(), owner->GetUserID(), m_autoShotgunKills, m_totalKills ) );
			OnConditionsMet( AWARD_AUTOSHOTGUN_EXPERT );
		}
		else
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -WeaponExpert- Failure.  %d Pistol, %d DualPistol, %d SMG, %d PumpShotgun, %d AssaultRifle, %d HuntingRifle, %d AutoShotgun, for %d total kills.\n", 
				owner->GetPlayerName(), owner->GetUserID(), m_pistolKills, m_dualPistolKills, m_smgKills, m_pumpShotgunKills, m_rifleKills, m_huntingRifleKills, m_autoShotgunKills, m_totalKills ) );
		}
	}
	else if( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner == player )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -WeaponExpert- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_pistolKills = 0;
			m_dualPistolKills = 0;
			m_smgKills = 0;
			m_pumpShotgunKills = 0;
			m_rifleKills = 0;
			m_huntingRifleKills = 0;
			m_autoShotgunKills = 0;
			m_totalKills = 0;
		}
	}
}



