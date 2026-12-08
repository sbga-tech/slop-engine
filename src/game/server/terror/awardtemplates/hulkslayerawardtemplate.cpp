// HulkSlayerAwardTemplate.h
// An award given for pretty much single handedly killing a hulk
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "hulkslayerawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CHulkSlayerAwardTemplate::CHulkSlayerAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	for( int playerIndex = 0; playerIndex < MAX_PLAYERS; playerIndex++ )
	{
		m_damageDoneToHulks[playerIndex] = 0;
	}
}

//-----------------------------------------------------------------------------------------------------------
CHulkSlayerAwardTemplate::~CHulkSlayerAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CHulkSlayerAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "player_spawn" );
}

//-----------------------------------------------------------------------------------------------------------
void CHulkSlayerAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "player_hurt") )
	{
		// We keep track of all the damage we do to a hulk so when he dies we see if we did enough to deserve the award

		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );

		if( victim && attacker == owner && victim->IsA( ZOMBIE_TANK ) && event->GetInt( "type" ) != DMG_POISON )
		{
			int damageDone = event->GetInt( "dmg_health" );
			int hulkIndex = victim->entindex();
			if( hulkIndex < MAX_PLAYERS )
			{
				AWARD_LOG( 3, UTIL_VarArgs("%s(%d) -TankSlayer- doing %d damage to Tank %d.  Was %d.\n", owner->GetPlayerName(), owner->GetUserID(), damageDone, hulkIndex, m_damageDoneToHulks[hulkIndex] ) );
				m_damageDoneToHulks[hulkIndex] += damageDone;
			}
		}
	}
	else if( FStrEq(eventName, "player_incapacitated") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );

		if( victim && attacker == owner && victim->IsA( ZOMBIE_TANK ) )
		{
			const float REQUIRED_PERCENT = 0.80f;
			int hulkMaxHealth = victim->GetMaxHealth();
			int hulkIndex = victim->entindex();
			if( hulkIndex < MAX_PLAYERS )
			{
				float damagePercent = m_damageDoneToHulks[hulkIndex] / (float)hulkMaxHealth;
				if( damagePercent >= REQUIRED_PERCENT )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TankSlayer- SUCCESS for Tank %d.  Did %d of %d health ourselves.\n", owner->GetPlayerName(), owner->GetUserID(), hulkIndex, m_damageDoneToHulks[hulkIndex], hulkMaxHealth ) );
					OnConditionsMet( AWARD_HULK_SLAYER );
				}
				else
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TankSlayer- Failure for Tank %d.  Did %d of %d health ourselves.\n", owner->GetPlayerName(), owner->GetUserID(), hulkIndex, m_damageDoneToHulks[hulkIndex], hulkMaxHealth ) );
				}
			}
		}
	}
	else if( FStrEq(eventName, "player_spawn") )
	{
		CTerrorPlayer *spawner = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( spawner && spawner->entindex() < MAX_PLAYERS && spawner->IsA( ZOMBIE_TANK ) )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -TankSlayer- Reseting for Tank %d.\n", owner->GetPlayerName(), owner->GetUserID(), spawner->entindex() ) );
			m_damageDoneToHulks[spawner->entindex()] = 0;
		}
	}
}



