// SurvivorCheckpointLeaving.cpp	
// We're healing up and getting ready to press on
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivorcheckpointleaving.h"
#include "terrorfunctorutils.h"

#include "survivorbot/survivorbehavior/survivorcollectobject.h"
#include "survivorbot/survivorbehavior/survivorhealself.h"
#include "survivorbot/survivorbehavior/combatbehavior/survivorattack.h"
#include "survivorbot/survivorlegs/survivorlegsapproach.h"
#include "survivorbot/survivorlegs/survivorlegswait.h"

#include "basepropdoor.h"
#include "doors.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//----------------------------------------------------------------------------------------------
SurvivorAction *SurvivorCheckpointLeaving::InitialContainedAction( SurvivorBot *me )
{
	return new SurvivorAttack;
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorCheckpointLeaving::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	m_tookMyKit = false;

	// wait a bit before collecting items to avoid a "feeding frenzy"
	m_delayTimer.Start( RandomFloat( 2.0f, 4.0f ) );

	me->GetIntentionInterface()->PushLegsStack( NULL );
	m_wanderArea = NULL;
	m_moveTimer.Invalidate();
	m_wanderAreaSpot.Init();

	return Continue();
}


//----------------------------------------------------------------------------------------------
/**
 * We're safely in the checkpoint, either at the start of the campaign, or
 * just after a map transition.  Get ready to press on.
 */
SurvivorActionResult SurvivorCheckpointLeaving::Update( SurvivorBot *me, float interval )
{
	if ( !m_delayTimer.IsElapsed() )
	{
		// just wait a bit before doing anything
		return Continue();
	}

	me->SetReadyToLeaveCheckpoint( false );

	// if someone is in big trouble, help them
	PERFORM( SaveFriendsInImmediateTrouble );

	// keep team healthy
	PERFORM( UseHealingItems );

	// help friends who cant help themselves
	PERFORM( RescueImmobilizedFriends );

	// are there any goodies nearby to collect?
	PERFORM( ScavengeNearbyItems );

	// we can only get here if there is nothing else to scavenge in the checkpoint, since
	// we scavenge as fast as we can when in a checkpoint

	// top off our health
	if ( me->IsAvailable() && GetDifficulty() != DIFFICULTY_IMPOSSIBLE )
	{
		const float lowHealth = 75.0f;
		if ( me->GetHealth() < lowHealth && ( me->GetTerrorWeapon( WEAPON_FIRST_AID_KIT ) != NULL ) )
		{
			// heal myself
			return SuspendFor( new SurvivorHealSelf );
		}
	}

	if( me->CheckIfReadyToLeaveCheckpoint() )
	{
		me->SetReadyToLeaveCheckpoint( true );
	}

	PERFORM( TryLeaveCheckpoint );

	if ( me->HasDoneOnLeavingCheckpoint() )
	{
		// we have left the checkpoint
		return Done( "I've walked out of the checkpoint" );
	}

	// if anyone has left the checkpoint, move out
	if ( TheDirector->HasAnySurvivorLeftSafeArea() )
	{
		me->SpeakIfAllowed( "SurvivorBotLeavingCheckpoint", SPEECH_PRIORITY_NORMAL );

		return Done( "Someone has left the safe area, time to go!" );
	}

	// if the closest human is far away, it's time to go
	const SurvivorTeamSituation &team = me->GetTeamSituation();
// 	if ( team.m_closestHuman )
// 	{
// 		const float tooFarRange = 500.0f;
// 		if ( me->IsRangeGreaterThan( team.m_closestHuman, tooFarRange ) )
// 		{
// 			return Done( "Human has moved too far away" );
// 		}
// 	}

	// wander around the checkpoint
	me->PressWalkButton();

	// we don't collide with other survivors, so check if we're bumping and need to give up moving
	if ( team.m_closest )
	{
		const float tooCloseRange = 50.0f;
		Vector to = team.m_closest->GetAbsOrigin() - me->GetAbsOrigin();
		float range = to.NormalizeInPlace();

		if ( range < tooCloseRange && DotProduct( me->GetBodyInterface()->GetViewVector(), to ) > 0.5f )
		{
			// bumped into a friend - stop moving and wait for a bit
			m_wanderArea = NULL;
			m_moveTimer.Start( RandomFloat( 1.0f, 3.0f ) );
			me->GetIntentionInterface()->ChangeLegs( new SurvivorLegsWait );
		}
	}

	if ( m_wanderArea == NULL )
	{
		if ( m_moveTimer.HasStarted() )
		{
			// we are moving to our wander spot - stop when we get there
			const float atGoalRange = 20.0f;
			if ( me->IsRangeLessThan( m_wanderAreaSpot, atGoalRange ) )
			{
				me->GetIntentionInterface()->ChangeLegs( new SurvivorLegsWait );
			}
		}

		if ( m_moveTimer.IsElapsed() )
		{
			CNavArea *myArea = me->GetLastKnownArea();

			if ( myArea && ( !m_wanderArea || myArea == m_wanderArea ) )
			{
				// pick a new area to wander to
				m_wanderArea = myArea->GetRandomAdjacentArea( (NavDirType)RandomInt( 0, NUM_DIRECTIONS-1 ) );

				if ( m_wanderArea )
				{
					TerrorNavArea *testArea = static_cast< TerrorNavArea * >( m_wanderArea );
					if ( testArea->GetDoor() || !testArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
					{
						// Don't wander out of the checkpoint, or into areas with doors - they might be the exit door...
						m_wanderArea = NULL;
					}

					// don't drop down or climb up
					if ( m_wanderArea && 
						m_wanderArea->GetPlayerCount( TEAM_SURVIVOR ) == 0 && 
						fabs( myArea->ComputeHeightChange( m_wanderArea ) ) < 0.5f * me->GetLocomotionInterface()->GetStepHeight() )
					{
						m_wanderAreaSpot = ((TerrorNavArea *)m_wanderArea)->FindRandomSpot();
					}
					else
					{
						m_wanderArea = NULL;
					}
				}
			}
		}
	}

	if ( m_wanderArea )
	{
		// look toward the area before we move there
		me->GetBodyInterface()->AimHeadTowards( Vector( m_wanderAreaSpot.x, m_wanderAreaSpot.y, me->EyePosition().z ), IBody::INTERESTING, 1.0f, NULL, "Looking towards next wander spot" );

		if ( me->GetBodyInterface()->IsHeadAimingOnTarget() )
		{
			me->GetIntentionInterface()->ChangeLegs( new SurvivorLegsApproach( m_wanderAreaSpot ) );
			m_wanderArea = NULL;
			m_moveTimer.Start( RandomFloat( 3.0f, 20.0f ) );
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
void SurvivorCheckpointLeaving::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
	me->GetIntentionInterface()->PopLegsStack();
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorCheckpointLeaving::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	return Continue();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorCheckpointLeaving::OnPickUp( SurvivorBot *me, CBaseEntity *item, CBaseCombatCharacter *giver )
{
	if ( item && item->ClassMatches( "weapon_first_aid_kit*" ) )
	{
		// picked up a First Aid Kit
		m_tookMyKit = true;
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorCheckpointLeaving::OnContact( SurvivorBot *me, CBaseEntity *other, CGameTrace *result )
{
	CBasePropDoor *door = dynamic_cast< CBasePropDoor * >( other );
	if ( door )
	{
		// bumped into a door - stop moving
		m_wanderArea = NULL;
		m_moveTimer.Start( RandomFloat( 1.0f, 3.0f ) );

		if ( door->IsCheckpointExitDoor() )
		{
			me->GetLocomotionInterface()->ClearStuckStatus();	// don't warp into doors while wandering
		}
	}
	else	// func_door
	{
		CBaseDoor *door = dynamic_cast< CBaseDoor * >( other );
		if ( door )
		{
			// bumped into a door - stop moving
			m_wanderArea = NULL;
			m_moveTimer.Start( RandomFloat( 1.0f, 3.0f ) );
		}
	}

	// don't let bots open the checkpoint door if there are humans on the team
	if ( !TheDirector->IsAllBotSurvivorTeam() )
	{
		return TryToSustain( RESULT_CRITICAL );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * If the desired item was available right now, should we pick it up?
 */
QueryResultType SurvivorCheckpointLeaving::ShouldPickUp( const INextBot *me, CBaseEntity *item ) const
{
	if ( item && item->ClassMatches( "weapon_first_aid_kit*" ) )
	{
		// I'm entitled to one kit - it's important that I take it to use on newbies who may not take theirs
		if ( m_tookMyKit == false )
		{
			return ANSWER_YES;
		}

		// take another kit if all humans are healthy and have kits
		const float healthy = 75.0f;

		SurvivorCollector roster;
		ForEachSurvivor( roster );

		int i;
		for( i=0; i<roster.m_survivor.Count(); ++i )
		{
			if ( roster.m_survivor[i]->IsBot() )
			{
				if ( !static_cast< SurvivorBot * >( roster.m_survivor[i] )->IsPlaceholderForLoadingHuman() )
				{
					// ignore what other SurvivorBots want
					continue;
				}
			}

			if ( roster.m_survivor[i]->GetHealth() < healthy || roster.m_survivor[i]->GetTerrorWeapon( WEAPON_FIRST_AID_KIT ) == NULL )
			{
				// this human has no kit, or is still hurt badly
				break;
			}
		}

		if ( i < roster.m_survivor.Count() )
		{
			// leave this for the human
			return ANSWER_NO;
		}
	}

	return ANSWER_YES;
}
