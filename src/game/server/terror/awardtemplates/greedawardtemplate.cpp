// GreedAwardTemplate.cpp
// An award given for taking or using an item that someone else needs more
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "greedawardtemplate.h"

#include "terrornav.h"
#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar SurvivorLimpHealth;

//-----------------------------------------------------------------------------------------------------------
CGreedAwardTemplate::CGreedAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CGreedAwardTemplate::~CGreedAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CGreedAwardTemplate::OnCreate()
{
	ListenForGameEvent( "heal_success" );
	ListenForGameEvent( "heal_begin" );
}

//-----------------------------------------------------------------------------------------------------------
void CGreedAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "heal_begin") )
	{
		// We mark if this is greedy or not at the start of the heal so we don't punish for things that change after the decision.
		m_isGreedyHeal = false;

		CTerrorPlayer *healed = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "subject" ) );
		if( healed == owner )
		{
			// The first aid side of this award is using a kit when somebody who doesn't have one has less than 85% of your health
			// Pill health does count.  And you can't get this this way in a checkpoint.
			if( owner->GetLastKnownArea() && ((TerrorNavArea *)owner->GetLastKnownArea())->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT | TerrorNavArea::SPAWN_PLAYER_START ) )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Greed- Failure. Healed in Checkpoint.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				return;
			}

			HealthLevel ourHealthLevel = GetHealthLevelForPlayer( owner );

			// Just scan through the living survivors, and if we find someone who had way less than we did, we are greedy.
			for( int playerIndex = 0; playerIndex < MAX_PLAYERS; playerIndex++ )
			{
				CTerrorPlayer *currentPlayer = ToTerrorPlayer( UTIL_PlayerByIndex( playerIndex ) );
				if( currentPlayer && (currentPlayer != owner) && currentPlayer->GetTeamNumber() == TEAM_SURVIVOR && currentPlayer->IsAlive() )
				{
					HealthLevel theirHealthlevel = GetHealthLevelForPlayer( currentPlayer );

					if( theirHealthlevel < ourHealthLevel )
					{
						// Uh oh, they are hurting, if they don't have their own kit, we are a jerk
						if ( !currentPlayer->GetTerrorWeapon( WEAPON_FIRST_AID_KIT ) )
						{
							AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Greed- Tentative SUCCESS. %s(%d) has level %d, we had %d.\n", 
								owner->GetPlayerName(), owner->GetUserID(), 
								currentPlayer->GetPlayerName(), currentPlayer->GetUserID(), 
								theirHealthlevel, ourHealthLevel ) );

							m_isGreedyHeal = true;
							break;
						}
						else
						{
							AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Greed- Failure. %s(%d) has own kit.\n", 
								owner->GetPlayerName(), owner->GetUserID(), 
								currentPlayer->GetPlayerName(), currentPlayer->GetUserID() ) );
						}
					}
					else
					{
						AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Greed- Failure. %s(%d) has enough health; has level %d, we had %d.\n", 
							owner->GetPlayerName(), owner->GetUserID(), 
							currentPlayer->GetPlayerName(), currentPlayer->GetUserID(), 
							theirHealthlevel, ourHealthLevel ) );
					}
				}
			}
		}
	}
	else if( FStrEq(eventName, "heal_success") )
	{
		CTerrorPlayer *healed = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "subject" ) );
		if( healed == owner )
		{
			if( m_isGreedyHeal )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Greed- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_GREED );

				m_isGreedyHeal = false;
			}
		}
	}
}

//-----------------------------------------------------------------------------------------------------------
CGreedAwardTemplate::HealthLevel CGreedAwardTemplate::GetHealthLevelForPlayer( CTerrorPlayer *player )
{
	int totalHealth = player->GetHealth() + player->GetHealthBuffer();

	if( player->IsIncapacitated() )
		return LIMP; // We don't return the worse state, because it is good to heal self when limping to go save a incap, and he will limp when he stands up.

	if( totalHealth > SurvivorLimpHealth.GetFloat() )
		return HEALTHY;

	if( totalHealth <= 1 )
		return MAJOR_LIMP;

	return LIMP;
}
