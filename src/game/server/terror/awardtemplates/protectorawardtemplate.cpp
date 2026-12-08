// ProtectorAwardTemplate.cpp
// An award given for killing an enemy threatening a friend that couldn't do it themself right then
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "protectorawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//---------------------------------------------------------------------------------------------------------------------------
// This functor is to find if any survivors were in immediate danger from a given enemy
class FindFriendInDanger
{
public:
	FindFriendInDanger( CBaseCombatCharacter *threat, float maxDistSq )
	{
		m_threat = threat;
		m_maxDistSq = maxDistSq;
		m_threatenedDistance = -1;
		m_threatened = NULL;
	}

	bool operator() ( CTerrorPlayer *survivor )
	{
		if( !survivor->IsAlive() )
			return true;

		if( m_threat == NULL )
			return true;

		// This survivor is in danger if the threat is close, and looking at him with good LOS
		if( !m_threat->IsInFieldOfView( survivor ) )
			return true;

		float distanceToSurvivor = m_threat->GetAbsOrigin().DistToSqr( survivor->GetAbsOrigin() );
		if( distanceToSurvivor > m_maxDistSq )
			return true;

		// Close and looking, so record if he is the best choice
		if( (m_threatened == NULL)  ||  (distanceToSurvivor < m_threatenedDistance) )
		{
			if( !m_threat->IsLineOfSightClear( survivor ) )
				return true;

			m_threatened = survivor;
			m_threatenedDistance = distanceToSurvivor;
		}

		return true;
	}

	CTerrorPlayer *GetThreatenedSurvivor( void ) const
	{
		return m_threatened;
	}

	CBaseCombatCharacter *m_threat;
	float m_maxDistSq;

	float m_threatenedDistance;
	CTerrorPlayer *m_threatened;
};

//-----------------------------------------------------------------------------------------------------------
CProtectorAwardTemplate::CProtectorAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CProtectorAwardTemplate::~CProtectorAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CProtectorAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_death" );
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "player_first_spawn" );
}

//-----------------------------------------------------------------------------------------------------------
void CProtectorAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "player_death") )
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

		if( m_awardSupressedTimer.HasStarted() && !m_awardSupressedTimer.IsElapsed() )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Protector- Failed: Delay between Protector awards.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			return;
		}

		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && (attacker == owner) && (owner->GetTeamNumber() != victim->GetTeamNumber()) )
		{
			if( ToTerrorPlayer( victim ) && ToTerrorPlayer( victim )->IsA( ZOMBIE_BOOMER ) )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Protector- Failed: Not good idea to Protect someone from Boomers.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				return;
			}

			// This award is triggered if we kill an enemy threatening a friend, and the friend is unable to do anything about it
			bool friendNeedsHelp = false;

			// To be threatening, the victim needs to be close to and facing a friend
			const float MAX_THREAT_DISTANCE_SQ = 200 * 200;
			FindFriendInDanger friendFinder( victim->MyCombatCharacterPointer(), MAX_THREAT_DISTANCE_SQ );
			ForEachSurvivor( friendFinder );
			CTerrorPlayer *threatenedFriend = friendFinder.GetThreatenedSurvivor();
			if( threatenedFriend == NULL )
			{
				AWARD_LOG( 3, UTIL_VarArgs("%s(%d) -Protector- Failed: Victim not threatening anyone.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				return;
			}
			if( threatenedFriend == owner )
			{
				AWARD_LOG( 3, UTIL_VarArgs("%s(%d) -Protector- Failed: Victim threatening killer himself.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				return;
			}

			// Then for the friend to need help, he needs to not be able to see the enemy, or be healing, or be unable to attack
			if( threatenedFriend->IsHangingFromTongue() )
			{
				friendNeedsHelp = true;
			}
			else if( threatenedFriend->IsHangingFromLedge() )
			{
				friendNeedsHelp = true;
			}
			else if( threatenedFriend->IsProgressBarActive() )
			{
				friendNeedsHelp = true;
			}
			else if( threatenedFriend->IsReloading() )
			{
				friendNeedsHelp = true;
			}
			else if( !threatenedFriend->IsInFieldOfView( victim ) )
			{
				friendNeedsHelp = true;
			}

			if( threatenedFriend && friendNeedsHelp )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Protector- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_PROTECTOR, threatenedFriend );
				float PROTECTOR_FREQUENCY = 2.0f;
				m_awardSupressedTimer.Start( PROTECTOR_FREQUENCY );
			}
			else
			{
				AWARD_LOG( 3, UTIL_VarArgs("%s(%d) -Protector- Failed: Threatened guy didn't need help.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			}
		}
	}
	else if( FStrEq(eventName, "map_transition") )
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Protector- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		m_awardSupressedTimer.Invalidate();
	}
	else if( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner == player )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Protector- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			m_awardSupressedTimer.Invalidate();
		}
	}
}



