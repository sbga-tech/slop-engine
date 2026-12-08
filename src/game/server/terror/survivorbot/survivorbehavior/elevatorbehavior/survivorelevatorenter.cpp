// SurvivorElevatorEnter.cpp	
// Get into the elevator and wait for a quorum of friends before going up
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "func_elevator.h"
#include "trains.h"
#include "director.h"
#include "survivorbot/survivorbot.h"
#include "terrorfunctorutils.h"

#include "survivorelevatorenter.h"
#include "survivorelevatorride.h"
#include "survivorbot/survivorbehavior/survivoruseobject.h"
#include "survivorbot/survivorbehavior/combatbehavior/survivorattack.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//----------------------------------------------------------------------------------------------
SurvivorAction *SurvivorElevatorEnter::InitialContainedAction( SurvivorBot *me )
{
	return new SurvivorAttack;
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorElevatorEnter::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	m_inElevatorTimer.Start();

	return Continue();
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorElevatorEnter::Update( SurvivorBot *me, float interval )
{
	if ( !me->GetMovingPlatform() )
	{
		// we have left the elevator
		return Done( "No longer on an elevator" );
	}

	// if someone is in big trouble, help them
	PERFORM( SaveFriendsInImmediateTrouble );

	// keep team healthy
	PERFORM( UseHealingItems );

	// help friends who cant help themselves
	PERFORM( RescueImmobilizedFriends );

	// try to push the elevator button
	PERFORM( InteractWithUsables );

	if ( me->IsOnMovingPlatformInMotion() )
	{
		// the elevator is moving - wait for it to stop
		return ChangeTo( new SurvivorElevatorRide, "The elevator is moving" );
	}

	// give friends a moment to get on the elevator before we try pressing the button
	const SurvivorTeamSituation &team = me->GetTeamSituation();
	const float waitForFriendsTime = 5.0f;
	if ( team.IsSurvivingTeamAllBots() && m_inElevatorTimer.IsGreaterThen( waitForFriendsTime ) )
	{
		CFuncTrackTrain *pTrackTrain = dynamic_cast< CFuncTrackTrain * >( me->GetMovingPlatform() );

		if( pTrackTrain )
		{
			// New L4D2 code - this is a track train.
			// try to find a nearby button and assume it is for this track train
			static CGameString buttonStr( "func_button" );
			CBaseEntity *button = gEntList.FindEntityByClassnameNearestFast( buttonStr, me->WorldSpaceCenter(), 500.0f );

			if ( button )
			{
				CTerrorPlayer *closest = TheDirector->GetTacticalServices()->GetClosestSurvivor( button->WorldSpaceCenter(), CDirectorTacticalServices::IGNORE_INCAPACITATED );
				if ( me->IsSelf( closest ) )
				{
					// press the button to start the elevator
					return SuspendFor( new SurvivorUseObject( button ), "Pressing the button to start the track train" );
				}
			}
			else
			{
				m_inElevatorTimer.Reset();
			}
		}
		else
		{
			// Old, L4D1 code - assume elevator
			{
				// if I'm closest to the button, press it
				CFuncElevator *pElevator = dynamic_cast< CFuncElevator * >( me->GetMovingPlatform() );
				assert( pElevator != NULL );
				if( pElevator == NULL )
				{
					return Continue();
				}

				const FloorInfo *floor = pElevator->GetFloor( pElevator->GetCurrentFloor() );
				if ( floor )
				{
					CBaseEntity *button = floor->button;
					if ( !button )
					{
						// try to find a nearby button and assume its for this elevator
						static CGameString buttonStr( "func_button" );
						button = gEntList.FindEntityByClassnameNearestFast( buttonStr, me->WorldSpaceCenter(), 500.0f );
					}

					if ( button )
					{
						CTerrorPlayer *closest = TheDirector->GetTacticalServices()->GetClosestSurvivor( button->WorldSpaceCenter(), CDirectorTacticalServices::IGNORE_INCAPACITATED );
						if ( me->IsSelf( closest ) )
						{
							// press the button to start the elevator
							return SuspendFor( new SurvivorUseObject( button ), "Pressing the button to start the elevator" );
						}
					}
				}
			}
		}
	}
	return Continue();
}


//----------------------------------------------------------------------------------------------
void SurvivorElevatorEnter::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorElevatorEnter::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	return Continue();
}


