// GrenadeExpertAwardTemplate.cpp
// An award given for successfully and safely using many grenades of one type
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "grenadeexpertawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define REQUIRED_THROWS 3

//-----------------------------------------------------------------------------------------------------------
CGrenadeExpertAwardTemplate::CGrenadeExpertAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_pipeBombsThrown = 0;				
	m_donePipeBombFriendlyFire = false;	
	m_sawPipeBombDamageThisThrow = true;	
	m_sawMissedPipeBombThrow = false;		

	m_molotovsThrown = 0;				
	m_doneMolotovFriendlyFire = false;	
	m_sawMolotovDamageThisThrow = true;	
	m_sawMissedMolotovThrow = false;		

	m_everDied = false;
	m_playedWholeMission = false;
}

//-----------------------------------------------------------------------------------------------------------
CGrenadeExpertAwardTemplate::~CGrenadeExpertAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CGrenadeExpertAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "infected_hurt" );
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "weapon_fire" );
	ListenForGameEvent( "player_first_spawn" );
	ListenForGameEvent( "finale_win" );
	ListenForGameEvent( "player_death" );
}

//-----------------------------------------------------------------------------------------------------------
void CGrenadeExpertAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "player_incapacitated") )
	{
		CBaseEntity *victim = NULL;
		CTerrorPlayer *victimAsPlayer = NULL;
		if( event->GetInt( "userid" ) )
		{
			victimAsPlayer = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
			victim = victimAsPlayer;
		}
		else if( event->GetInt( "entityid" ) )
			victim = UTIL_EntityByIndex( event->GetInt( "entityid" ) );
		else
			return;

		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && (attacker == owner) )
		{
			const char *weaponName = event->GetString("weapon");
			if( FStrEq(weaponName, "pipe_bomb") )
			{
				if( victim->GetTeamNumber() == owner->GetTeamNumber() )
				{
					if( !m_donePipeBombFriendlyFire )
						AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Bomber- Did FF - incap.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					m_donePipeBombFriendlyFire = true;
				}
				else
				{
					if( !m_sawPipeBombDamageThisThrow )
						AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Bomber- Got incap.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					m_sawPipeBombDamageThisThrow = true;
				}
			}
			else if( FStrEq(weaponName, "molotov") || FStrEq(weaponName, "inferno") )
			{
				if( victim->GetTeamNumber() == owner->GetTeamNumber() )
				{
					if( !m_doneMolotovFriendlyFire )
						AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Pyromaniac- Did FF - incap.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					m_doneMolotovFriendlyFire = true;
				}
				else
				{
					if( !m_sawMolotovDamageThisThrow )
						AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Pyromaniac- Got incap.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					m_sawMolotovDamageThisThrow = true;
				}
			}
		}
	}
	else if( FStrEq(eventName, "player_hurt") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );

		int damageType = event->GetInt( "type" );

		if( victim && (attacker == owner) )
		{
			if( (damageType & DMG_BLAST) && !(damageType & DMG_BLAST_SURFACE) )// grenade, not boomer
			{
				if( victim->GetTeamNumber() == owner->GetTeamNumber() )
				{
					if( !m_donePipeBombFriendlyFire )
						AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Bomber- Did FF - damage.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					m_donePipeBombFriendlyFire = true;
				}
				else
				{
					if( !m_sawPipeBombDamageThisThrow )
						AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Bomber- Got damage.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					m_sawPipeBombDamageThisThrow = true;
				}
			}
			else if( damageType & DMG_BURN )
			{
				if( victim->GetTeamNumber() == owner->GetTeamNumber() && !(damageType & DMG_BLAMELESS_FRIENDLY_FIRE) )// and not old molotov
				{
					if( !m_doneMolotovFriendlyFire )
						AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Pyromaniac- Did FF - damage.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					m_doneMolotovFriendlyFire = true;
				}
				else if( victim->GetTeamNumber() != owner->GetTeamNumber() )
				{
					if( !m_sawMolotovDamageThisThrow )
						AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Pyromaniac- Got damage.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					m_sawMolotovDamageThisThrow = true;
				}
			}
		}
	}
	else if( FStrEq(eventName, "infected_hurt") )
	{
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );

		int damageType = event->GetInt( "type" );

		if( attacker == owner )
		{
			if( (damageType & DMG_BLAST) && !(damageType & DMG_BLAST_SURFACE) )// Grenade, not boomer
			{
				if( !m_sawPipeBombDamageThisThrow )
					AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Bomber- Got damage.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_sawPipeBombDamageThisThrow = true;
			}
			else if( (damageType & DMG_BURN) && !(damageType & DMG_BLAMELESS_FRIENDLY_FIRE) )// Molotov, but not old molotov
			{
				if( !m_sawMolotovDamageThisThrow )
					AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Pyromaniac- Got damage.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_sawMolotovDamageThisThrow = true;
			}
		}
	}
	else if( FStrEq(eventName, "weapon_fire") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner == player )
		{
			const char *weaponName = event->GetString("weapon");
			if( FStrEq(weaponName, "pipe_bomb") )
			{
				if( !m_sawPipeBombDamageThisThrow )
				{
					m_sawMissedPipeBombThrow = true;
					AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Bomber- We saw a grenade thrown when the previous one did nothing.\n", owner->GetPlayerName(), owner->GetUserID(), m_pipeBombsThrown ) );
				}

				m_pipeBombsThrown++;
				m_sawPipeBombDamageThisThrow = false;
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Bomber- New throw, now %d.\n", owner->GetPlayerName(), owner->GetUserID(), m_pipeBombsThrown ) );
			}
			else if( FStrEq(weaponName, "molotov") || FStrEq(weaponName, "inferno") )
			{
				if( !m_sawMolotovDamageThisThrow )
				{
					m_sawMissedMolotovThrow = true;
					AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Pyromaniac- We saw a molotov thrown when the previous one did nothing.\n", owner->GetPlayerName(), owner->GetUserID(), m_pipeBombsThrown ) );
				}

				m_molotovsThrown++;
				m_sawMolotovDamageThisThrow = false;
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Pyromaniac- New throw, now %d.\n", owner->GetPlayerName(), owner->GetUserID(), m_molotovsThrown ) );
			}
		}
	}
	else if( FStrEq(eventName, "finale_win") )
	{
		if( m_everDied )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Bomber- Failed: Died.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Pyromaniac- Failed: Died.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else if( !m_playedWholeMission )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Bomber- Failed: Didn't play whole mission.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Pyromaniac- Failed: Didn't play whole mission.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		}
		else 
		{
			if( m_pipeBombsThrown < REQUIRED_THROWS )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Bomber- Failed: Didn't throw enough grenades.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else if( m_donePipeBombFriendlyFire )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Bomber- Failed: did grenade FF.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else if( m_sawMissedPipeBombThrow )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Bomber- Failed: Threw a grenade to no effect.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else if( !m_sawPipeBombDamageThisThrow )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Bomber- Failed: Threw last grenade to no effect.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Bomber- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_BOMBER );
			}

			if( m_molotovsThrown < REQUIRED_THROWS )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Pyromaniac- Failed: Didn't throw enough molotovs.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else if( m_doneMolotovFriendlyFire )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Pyromaniac- Failed: did molotov FF.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else if( m_sawMissedMolotovThrow )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Pyromaniac- Failed: Threw a molotov to no effect.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else if( !m_sawMolotovDamageThisThrow )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Pyromaniac- Failed: Threw last molotov to no effect.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
			else
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Pyromaniac- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_PYROMANIAC );
			}
		}
	}
	else if( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner == player )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Bomber- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_pipeBombsThrown = 0;				
			m_donePipeBombFriendlyFire = false;	
			m_sawPipeBombDamageThisThrow = true;	
			m_sawMissedPipeBombThrow = false;		

			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Pyromaniac- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_molotovsThrown = 0;				
			m_doneMolotovFriendlyFire = false;	
			m_sawMolotovDamageThisThrow = true;	
			m_sawMissedMolotovThrow = false;		

			m_everDied = false;

			if( owner->GetSpawnArea() && owner->GetSpawnArea()->HasSpawnAttributes(TerrorNavArea::SPAWN_PLAYER_START) )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Bomber- First spawn in player start.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Pyromaniac- First spawn in player start.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_playedWholeMission = true;
			}
			else
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Bomber- First spawn not in player start.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Pyromaniac- First spawn not in player start.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_playedWholeMission = false;
			}
		}
	}
	else if( FStrEq(eventName, "player_death") )
	{		
		CBaseEntity *victim = NULL;
		if( event->GetInt( "userid" ) )
			victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		else
			return;

		if( victim && (victim == owner) )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Bomber- I died.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Pyromaniac- I died.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_everDied = true;
		}
	}
}



