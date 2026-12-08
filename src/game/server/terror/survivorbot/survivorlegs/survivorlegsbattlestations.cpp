// SurvivorLegsBattleStations.cpp
// Stay near each other and assume defensive positions
// Author: Michael Booth, July 2008

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivorlegsbattlestations.h"
#include "survivorbot/survivorlegs/survivorlegsstayclose.h"
#include "survivorbot/survivorlegs/survivorlegsenterrescuevehicle.h"
#include "survivorbot/survivorlegs/survivorlegsretreat.h"
#include "director_scriptedevents.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar SurvivorBotMaxBattlestationRangeFromHuman( "sb_max_battlestation_range_from_human", "750", FCVAR_CHEAT );
ConVar SurvivorBotBattlestationGiveUpRangeFromHuman( "sb_battlestation_give_up_range_from_human", "1500", FCVAR_CHEAT );


//-----------------------------------------------------------------------------------------------------------------
class FindBattlestationScan
{
public:
	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;

		if ( !area->HasSpawnAttributes( TerrorNavArea::SPAWN_BATTLEFIELD | TerrorNavArea::SPAWN_FINALE ) )
		{
			return false;
		}

		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_BATTLESTATION ) )
		{
			m_battlestationVector.AddToTail( area );
		}

		return true;
	}

	CUtlVector< TerrorNavArea * > m_battlestationVector;
};


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsBattleStations::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	m_path.Invalidate();
	m_battlestationArea = NULL;

	TerrorNavArea *myArea = me->GetLastKnownArea();
	CFmtStr modifiers( "Where:%s", ( myArea && myArea->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) ) ? "FINALE" : "BATTLEFIELD" );
	me->SpeakIfAllowed( "SurvivorBotMovingToBattleStation", SPEECH_PRIORITY_NORMAL, modifiers );

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
/**
 * Legs must be a slave to the main behavior, and can only stop Approaching when told
 */
SurvivorActionResult SurvivorLegsBattleStations::Update( SurvivorBot *me, float interval )
{
	if ( TheDirector->IsFinale() && TheDirector->GetScriptedEventManager()->IsBattlefieldWon() && me->IsAllowedToMoveToRescueVehicle() )
	{
		// move to where the escape vehicle will arrive
		return ChangeTo( new SurvivorLegsMeetRescueVehicleArrival, "Moving to meet the incoming rescue vehicle" );
	}

	if ( TheDirector->IsFinale() && TheDirector->IsFinaleVehicleReady() && me->IsAllowedToMoveToRescueVehicle() )
	{
		// get to the chopper/boat/airplane/APC/etc
		return ChangeTo( new SurvivorLegsEnterRescueVehicle, "The rescue vehicle is here!!!" );
	}

	if ( TheDirector->GetScriptedEventManager()->IsBattlefieldWon() )
	{
		// the battle is over, resume moving towards the next checkpoint
		return Done( "The battle is over, move on" );
	}

	if ( TheDirector->IsTankInPlay() )
	{
		// ignore battlestations while a Tank is active
		return Done( "A Tank is coming" );
	}

	TerrorNavArea *myArea = me->GetLastKnownArea();
	if ( myArea == NULL )
	{
		return Done( "I'm off the mesh" );
	}

	// pay attention to threat areas as we move
	switch( me->GetPace() )
	{
		case SurvivorBot::STOP:
			// wait until we clear some areas before moving on
			return Continue();

		case SurvivorBot::WALK:
			me->PressWalkButton();
			break;
	}

	const SurvivorTeamSituation &team = me->GetTeamSituation();

	// move towards a "battlestation" until the event is over
	if ( m_battlestationArea )
	{
		if ( myArea == m_battlestationArea )
		{
			// I'm at a battlestation - hold still
			if ( m_retryTimer.IsElapsed() )
			{
				if ( team.m_closestHuman && ( team.m_closestHuman->GetAbsOrigin() - m_battlestationArea->GetCenter() ).IsLengthGreaterThan( SurvivorBotBattlestationGiveUpRangeFromHuman.GetFloat() ) )
				{
					// closest human is really far away - give up holding this battlestation
					m_battlestationArea = NULL;
				}

				// periodically pick a new battlestation to stay close to teammates
				m_battlestationArea = FindBattleStation( me, m_battlestationArea );

				// randomize so all bots don't move at the same instant
				m_retryTimer.Start( RandomFloat( 0.5f, 2.0f ) );
			}
		}
		else
		{
			// moving to my battlestation

			// check validity
			if ( m_battlestationArea->IsBlocked( TEAM_SURVIVOR ) || 
				 m_battlestationArea->IsDamaging() || 
				 IsOccupied( me, m_battlestationArea ) ||
				 ( team.m_closestHuman && ( team.m_closestHuman->GetAbsOrigin() - m_battlestationArea->GetCenter() ).IsLengthGreaterThan( SurvivorBotMaxBattlestationRangeFromHuman.GetFloat() ) ) )
			{
				// my battlestation became invalid
				m_battlestationArea = NULL;
			}
			else
			{
				// periodically repath to avoid getting stuck
				if ( m_repathTimer.IsElapsed() && !me->GetLocomotionInterface()->IsScrambling() )
				{
					m_repathTimer.Start( 2.0f );

					SurvivorBotPathCost cost( me );
					if ( m_path.Compute( me, m_battlestationArea->GetCenter(), cost ) == false )
					{
						return Done( "No path to battlestation" );
					}
				}

				// move to the battlestation
				m_path.Update( me );

				// continuously reset timer while we move so we get the full countdown once we actually reach our destination
				m_retryTimer.Start( RandomFloat( 5.0f, 10.0f ) );
			}
		}

		return Continue();
	}

	// find a battlestation
	m_battlestationArea = FindBattleStation( me, m_battlestationArea );

	if ( m_battlestationArea == NULL )
	{
		return Done( "No practical battlestation found" );
	}

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
ConVar SurvivorBotBattlestationHumanHoldTime( "sb_battlestation_human_hold_time", "4", FCVAR_CHEAT, "How long the nearest human must hold their place before SurvivorBots will re-evaluate their Battlestations" );

TerrorNavArea *SurvivorLegsBattleStations::FindBattleStation( SurvivorBot *me, TerrorNavArea *currentBattlestation )
{
	const SurvivorTeamSituation &team = me->GetTeamSituation();
	TerrorNavArea *myArea = me->GetLastKnownArea();

	if ( myArea == NULL || !m_findBattlestationTimer.IsElapsed() )
	{
		return currentBattlestation;
	}

	m_findBattlestationTimer.Start( RandomFloat( 0.5f, 2.0f ) );


	// find a battlestation
	FindBattlestationScan scan;
	SearchSurroundingAreas( myArea, me->GetPosition(), scan );

	if ( scan.m_battlestationVector.Count() == 0 )
	{
		return currentBattlestation;
	}

	if ( team.m_closestHuman )
	{
		// if human is moving, keep our current battlestation (even if we don't have one). when they stop next, we'll reselect
		if ( !team.m_closestHuman->IsStill( MOVEMENT_ONLY ) || team.m_closestHuman->GetStillTime( MOVEMENT_ONLY ) < SurvivorBotBattlestationHumanHoldTime.GetFloat() )
		{
			return currentBattlestation;
		}

		// closest human has been still for awhile
		if ( currentBattlestation )
		{
			if ( ( team.m_closestHuman->GetAbsOrigin() - currentBattlestation->GetCenter() ).IsLengthGreaterThan( SurvivorBotMaxBattlestationRangeFromHuman.GetFloat() ) )
			{
				// humans have moved too far away to keep our current battlestation
				currentBattlestation = NULL;
			}
		}

		TerrorNavArea *humanArea = team.m_closestHuman->GetLastKnownArea();

		if ( humanArea == NULL )
		{
			return currentBattlestation;
		}

		// if current battlestation is no longer visible, it's invalid
		if ( !humanArea->IsPotentiallyVisible( currentBattlestation ) )
		{
			currentBattlestation = NULL;
		}

		// find closest unoccupied battlestation to a human player
		TerrorNavArea *closeArea = currentBattlestation;
		float closeRangeSq = currentBattlestation ? ( 0.5f * ( team.m_closestHuman->GetAbsOrigin() - currentBattlestation->GetCenter() ).LengthSqr() ) : ( SurvivorBotMaxBattlestationRangeFromHuman.GetFloat() * SurvivorBotMaxBattlestationRangeFromHuman.GetFloat() );

		FOR_EACH_VEC( scan.m_battlestationVector, it )
		{
			TerrorNavArea *area = scan.m_battlestationVector[ it ];

			if ( area->IsBlocked( TEAM_SURVIVOR ) || area->IsDamaging() || IsOccupied( me, area ) )
			{
				continue;
			}

			// available battlestation
			float rangeSq = ( team.m_closestHuman->GetAbsOrigin() - area->GetCenter() ).LengthSqr();
			if ( rangeSq < closeRangeSq )
			{
				// must be visible to human
				if ( humanArea->IsPotentiallyVisible( area ) )
				{
					closeRangeSq = rangeSq;
					closeArea = area;
				}
			}
		}

		return closeArea;
	}

	// pick a random spot for all-bot teams
	return scan.m_battlestationVector[ RandomInt( 0, scan.m_battlestationVector.Count()-1 ) ];
}


//-----------------------------------------------------------------------------------------------------------------
bool SurvivorLegsBattleStations::IsOccupied( SurvivorBot *me, TerrorNavArea *area )
{
	const float perPlayerArea = 75.0f * 75.0f; // 2500.0f;	// 50x50

	int playerCount = area->GetPlayerCount( TEAM_SURVIVOR );

	if ( me->GetLastKnownArea() && me->GetLastKnownArea()->GetID() == area->GetID() )
	{
		// don't count myself
		--playerCount;
	}

	int allowedCount = ( area->GetSizeX() * area->GetSizeY() ) / perPlayerArea;
	if ( allowedCount < 1 )
	{
		allowedCount = 1;
	}

	return playerCount >= allowedCount;
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsBattleStations::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	// need to repath since we may have moved far from where we were
	m_path.Invalidate();

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLegsBattleStations::OnStuck( SurvivorBot *me )
{
	// we're stuck - warp us to our goal
	me->ResolveStuckSituation( &m_path );

	return TryToSustain( RESULT_TRY );
}


