//========= Copyright © 1996-2010, Valve Corporation, All rights reserved. ============//
//
// Purpose: battle stations legs for l4d1 survivors
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivorbot/survivorlegs/l4d1survivorlegsbattlestations.h"
#include "survivorbot/survivorlegs/survivorlegsstayclose.h"
#include "survivorbot/survivorlegs/survivorlegsenterrescuevehicle.h"
#include "survivorbot/survivorlegs/survivorlegsretreat.h"
#include "director_scriptedevents.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar SurvivorBotMaxBattlestationRangeFromHuman;
extern ConVar SurvivorBotBattlestationGiveUpRangeFromHuman;
extern ConVar SurvivorBotBattlestationHumanHoldTime;

//-----------------------------------------------------------------------------------------------------------------
class FindL4D1BattlestationScan
{
public:
	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;

		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_BATTLESTATION ) )
		{
			m_battlestationVector.AddToTail( area );
		}

		return true;
	}

	CUtlVector< TerrorNavArea * > m_battlestationVector;
};


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult L4D1SurvivorLegsBattleStations::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	m_path.Invalidate();
	m_battlestationArea = NULL;

	//TerrorNavArea *myArea = me->GetLastKnownArea();
	//CFmtStr modifiers( "Where:%s", ( myArea && myArea->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) ) ? "FINALE" : "BATTLEFIELD" );
	//me->SpeakIfAllowed( "SurvivorBotMovingToBattleStation", SPEECH_PRIORITY_NORMAL, modifiers );

	return Continue();
}

//----------------------------------------------------------------------------------------------
void L4D1SurvivorLegsBattleStations::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult L4D1SurvivorLegsBattleStations::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	// need to repath since we may have moved far from where we were
	m_path.Invalidate();

	return Continue();
}

//-----------------------------------------------------------------------------------------------------------------
/**
* Legs must be a slave to the main behavior, and can only stop Approaching when told
*/
SurvivorActionResult L4D1SurvivorLegsBattleStations::Update( SurvivorBot *me, float interval )
{
	/*
	if ( TheDirector->IsFinale() && TheDirector->GetScriptedEventManager()->IsBattlefieldWon() && me->IsAllowedToMoveToRescueVehicle() )
	{
		// move to where the escape vehicle will arrive
		return ChangeTo( new SurvivorLegsMeetRescueVehicleArrival, "Moving to meet the incoming rescue vehicle" );
	}*/
	
	/*
	if ( TheDirector->IsFinale() && TheDirector->IsFinaleVehicleReady() && me->IsAllowedToMoveToRescueVehicle() )
	{
		// get to the chopper/boat/airplane/APC/etc
		return ChangeTo( new SurvivorLegsEnterRescueVehicle, "The rescue vehicle is here!!!" );
	}*/

	/*
	if ( TheDirector->GetScriptedEventManager()->IsBattlefieldWon() )
	{
		// the battle is over, resume moving towards the next checkpoint
		return Done( "The battle is over, move on" );
	}*/
	
	/*
	if ( TheDirector->IsTankInPlay() )
	{
		// ignore battlestations while a Tank is active
		return Done( "A Tank is coming" );
	}*/
	
	TerrorNavArea *myArea = me->GetLastKnownArea();
	if ( !myArea )
	{
		Assert( 0 );
		return Continue();
	}	

	//const SurvivorTeamSituation &team = me->GetTeamSituation();

	// find a battlestation
	m_battlestationArea = FindBattleStation( me, m_battlestationArea );

	// move towards a "battlestation" until the event is over
	if ( m_battlestationArea )
	{
		if ( myArea == m_battlestationArea )
		{
			// I'm at a battlestation - hold still
			if ( m_retryTimer.IsElapsed() )
			{
				/*
				if ( team.m_closestHuman && ( team.m_closestHuman->GetAbsOrigin() - m_battlestationArea->GetCenter() ).IsLengthGreaterThan( SurvivorBotBattlestationGiveUpRangeFromHuman.GetFloat() ) )
				{
					// closest human is really far away - give up holding this battlestation
					m_battlestationArea = NULL;
				}
				*/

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
				IsOccupied( me, m_battlestationArea )	)	// ||
				//( team.m_closestHuman && ( team.m_closestHuman->GetAbsOrigin() - m_battlestationArea->GetCenter() ).IsLengthGreaterThan( SurvivorBotMaxBattlestationRangeFromHuman.GetFloat() ) ) )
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
	}

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
TerrorNavArea *L4D1SurvivorLegsBattleStations::FindBattleStation( SurvivorBot *me, TerrorNavArea *currentBattlestation )
{
	TerrorNavArea *myArea = me->GetLastKnownArea();

	if ( !myArea || !m_findBattlestationTimer.IsElapsed() )
	{
		return currentBattlestation;
	}

	// find a battlestation
	FindL4D1BattlestationScan scan;	// does not require areas to be in a battlefield
	SearchSurroundingAreas( myArea, me->GetPosition(), scan );

	TerrorNavArea *pFound = currentBattlestation;

	if ( scan.m_battlestationVector.Count() > 0 )
	{
		// pick a random spot
		pFound = scan.m_battlestationVector[ RandomInt( 0, scan.m_battlestationVector.Count()-1 ) ];
	}

	if ( !pFound )
	{
		m_findBattlestationTimer.Start( RandomFloat( 0.5f, 2.0f ) );
	}
	else
	{
		m_findBattlestationTimer.Start( RandomFloat( 10.0f, 15.0f ) );
	}

	return pFound;
}


//-----------------------------------------------------------------------------------------------------------------
bool L4D1SurvivorLegsBattleStations::IsOccupied( SurvivorBot *me, TerrorNavArea *area )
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
SurvivorEventDesiredResult L4D1SurvivorLegsBattleStations::OnStuck( SurvivorBot *me )
{
	// we're stuck - warp us to our goal
	me->ResolveStuckSituation( &m_path );

	return TryToSustain( RESULT_IMPORTANT );
}