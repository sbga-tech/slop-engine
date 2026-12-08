// SurvivorCheckpointReached.cpp	
// We're in the checkpoint waiting for the rest of the team to arrive
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"
#include "basepropdoor.h"

#include "checkpoint.h"
#include "survivorbot/survivorbot.h"
#include "survivorcheckpointreached.h"
#include "terrorfunctorutils.h"

#include "survivorbot/survivorbehavior/combatbehavior/survivorattack.h"
#include "survivorbot/survivorbehavior/survivoruseobject.h"
#include "survivorbot/survivorlegs/survivorlegsapproach.h"
#include "survivorbot/survivorlegs/survivorlegswait.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// SurvivorBots won't close doors for now - useful lesson for humans to learn
ConVar SurvivorBotCloseCheckpointDoorInterval( "sb_close_checkpoint_door_interval", "2", FCVAR_CHEAT );


//----------------------------------------------------------------------------------------------
SurvivorAction *SurvivorCheckpointReached::InitialContainedAction( SurvivorBot *me )
{
	return new SurvivorAttack;
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorCheckpointReached::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	m_goalCheckpoint = TheTerrorNavMesh()->GetLastCheckpoint();

	// move as soon as we enter the checkpoint
	m_moveTimer.Invalidate();

	// wait for a bit so we get IN the checkpoint before trying to close the door
	m_closeDoorTimer.Start( SurvivorBotCloseCheckpointDoorInterval.GetFloat() );

	me->GetIntentionInterface()->PushLegsStack( new SurvivorLegsWait );

	me->SpeakIfAllowed( "SurvivorBotReachedCheckpoint", SPEECH_PRIORITY_NORMAL );

	return Continue();
}


//----------------------------------------------------------------------------------------------
class SealCheckpointCheck
{
public:
	SealCheckpointCheck( const Checkpoint *checkpoint, CBasePropDoor *openDoor )
	{
		m_checkpoint = checkpoint;
		m_isEveryoneInside = true;
		m_areAllHumansIncapacitated = true;
		m_openDoor = openDoor;
		m_closest = NULL;
		m_closeRangeSq = 99999999.9f;
	}

	bool operator() ( CTerrorPlayer *survivor )
	{
		if ( !survivor->IsAlive() )
		{
			return true;
		}

		if ( !m_checkpoint->ContainsArea( survivor->GetLastKnownArea() ) )
		{
			m_isEveryoneInside = false;
		}

		if ( !survivor->IsBot() )
		{
			// we are a human Survivor
			if ( !survivor->IsIncapacitated() )
			{
				// this human is standing
				m_areAllHumansIncapacitated = false;
			}

			return true;
		}

	   if ( survivor->IsRevivingSomeone() )
		   return true;

		// track the SurvivorBot who is closest to the open door
		float rangeSq = ( m_openDoor->WorldSpaceCenter() - survivor->WorldSpaceCenter() ).LengthSqr();
		if ( rangeSq < m_closeRangeSq )
		{
			m_closest = survivor;
			m_closeRangeSq = rangeSq;
		}

		return true;
	}

	const Checkpoint *m_checkpoint;
	CBasePropDoor *m_openDoor;
	bool m_isEveryoneInside;
	bool m_areAllHumansIncapacitated;
	CTerrorPlayer *m_closest;
	float m_closeRangeSq;
};

//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorCheckpointReached::Update( SurvivorBot *me, float interval )
{
	if ( !m_goalCheckpoint || !m_goalCheckpoint->ContainsArea( me->GetLastKnownArea() ) )
	{
		// we left the checkpoint somehow
		return Done( "We left the checkpoint" );
	}

	// If a tank is in play and a human survivor has not yet made it into the checkpoint, we help. The thinking here
	// is that the human survivors want help fighting the tank if they have not yet entered the safehouse. If they HAVE
	// entered the safehouse, they probably intend to try to shut the tank out and end the level, so the survivorbots 
	// attempt to follow the lead set by the humans. We also do the same if someone is dominated (sjb:bots)
	if( me->ShouldLeaveSaferoomToHelpTeammates() )
	{
		return Done( "We're leaving the checkpoint to help a teammate" );
	}

	if ( m_moveTimer.IsElapsed() )
	{
		m_moveTimer.Start( RandomFloat( 1.0f, 2.0f ) );

		// if everyone is in the checkpoint and I'm closest to an open door, close it
		CBasePropDoor *openDoor = m_goalCheckpoint->GetOpenDoor();
		if ( openDoor )
		{
			if ( m_closeDoorTimer.IsElapsed() )
			{
				m_closeDoorTimer.Start( SurvivorBotCloseCheckpointDoorInterval.GetFloat() );

				SealCheckpointCheck check( m_goalCheckpoint, openDoor );
				ForEachSurvivor( check );

				// only close the door if we're an all-bot team, or all the humans are incapacitated in the checkpoint
				if ( TheDirector->IsAllBotSurvivorTeam() || check.m_areAllHumansIncapacitated )
				{
					if ( check.m_isEveryoneInside && me->IsSelf( check.m_closest ) )
					{
						// everyone is in, and I'm closest to the door - close it
						me->SpeakIfAllowed( "SurvivorBotMovingToCloseCheckpointDoor", SPEECH_PRIORITY_NORMAL );
						me->GetBodyInterface()->AimHeadTowards( openDoor->WorldSpaceCenter(), IBody::CRITICAL, 5.0f, NULL, "Look at door we're closing" );
						return SuspendFor( new SurvivorUseObject( openDoor ), "Closing the checkpoint door" );
					}
				}
			}


			const float farAwayRange = 150.0f;

			if ( me->IsRangeLessThan( openDoor, farAwayRange ) )
			{
				// tell legs to move far away from the door to let others in
				TerrorNavArea *away = m_goalCheckpoint->GetAreaFarthestFrom( openDoor->WorldSpaceCenter() );

				if ( away )
				{
					const Vector vec = away->FindRandomSpot();
					me->GetIntentionInterface()->ChangeLegs( new SurvivorLegsApproach( vec ) );
				}
			}
			else
			{
				// we are away from the door - wait here
				me->GetIntentionInterface()->ChangeLegs( new SurvivorLegsWait );
			}
		}
	}

	// if someone is in big trouble, help them
	PERFORM( SaveFriendsInImmediateTrouble );

	// keep team healthy
	PERFORM( UseHealingItems );

	// help friends who cant help themselves
	PERFORM( RescueImmobilizedFriends );

	// are there any goodies nearby to collect?
	// TODO: only scavenge items within the checkpoint?
	PERFORM( ScavengeNearbyItems );

	return Continue();
}


//----------------------------------------------------------------------------------------------
void SurvivorCheckpointReached::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
	me->GetIntentionInterface()->PopLegsStack();
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorCheckpointReached::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	return Continue();
}


//----------------------------------------------------------------------------------------------
/**
 * If the desired item was available right now, should we pick it up?
 */
QueryResultType SurvivorCheckpointReached::ShouldPickUp( const INextBot *me, CBaseEntity *item ) const
{
	if ( item && item->ClassMatches( "weapon_first_aid_kit*" ) )
	{
		// wait until after transition so we can account for everyone's 
		// inventory and health before we decide whether we should take this
		return ANSWER_NO;
	}

	return ANSWER_YES;
}
