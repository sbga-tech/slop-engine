// SurvivorLegsEnterRescueVehicle.cpp
// Get to the chopper!
// Author: Michael Booth, July 2008

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivorlegsenterrescuevehicle.h"
#include "survivorlegsstayclose.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar SurvivorBotRescueVehicleLoadingRange( "sb_rescue_vehicle_loading_range", "300", FCVAR_CHEAT, "How close to the arrival point of the rescue vehicle SurvivorBots try to get" );

//-----------------------------------------------------------------------------------------------------------------
class FindRescueVehicleLoadingArea
{
public:
	FindRescueVehicleLoadingArea( void )
	{
		m_loadingArea = NULL;
	}

	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;

		if ( area && !area->HasSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_VEHICLE ) )
		{
			m_loadingArea = area;
			return false;
		}

		return true;
	}

	TerrorNavArea *m_loadingArea;
};

//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsMeetRescueVehicleArrival::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	m_path.Invalidate();
	m_loadingArea = NULL;

	if ( TheTerrorNavMesh()->GetRescueVehicleArea() )
	{
		// find first non-rescue vehicle area
		FindRescueVehicleLoadingArea search;
		SearchSurroundingAreas( TheTerrorNavMesh()->GetRescueVehicleArea(), TheTerrorNavMesh()->GetRescueVehicleArea()->GetCenter(), search, 2000.0f, INCLUDE_BLOCKED_AREAS );

		m_loadingArea = search.m_loadingArea;
		me->SpeakIfAllowed( "SurvivorBotMovingToRescueVehicle", SPEECH_PRIORITY_NORMAL );
	}

	if ( m_loadingArea == NULL )
	{
		return Done( "No loading area for rescue vehicle found!" );
	}

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsMeetRescueVehicleArrival::Update( SurvivorBot *me, float interval )
{
	if ( TheDirector->IsFinale() && TheDirector->IsFinaleVehicleReady() )
	{
		// get to the chopper/boat/airplane/APC/etc
		return ChangeTo( new SurvivorLegsEnterRescueVehicle, "The rescue vehicle is here!!!" );
	}

	if ( m_loadingArea == NULL )
	{
		DevMsg( "%3.2f: %s ERROR: No RESCUE_VEHICLE area!\n", gpGlobals->curtime, me->GetDebugIdentifier() );
		return Continue();
	}

	if ( me->IsRangeLessThan( m_loadingArea->GetCenter(), SurvivorBotRescueVehicleLoadingRange.GetFloat() ) )
	{
		// close enough - wait here
		return Continue();
	}

	// move to the vehicle loading area
	const float repathInterval = 3.0f;
	if ( m_path.IsValid() && m_path.GetAge() < repathInterval )
	{
		m_path.Update( me );
	}
	else
	{
		SurvivorBotPathCost cost( me );
		m_path.Compute( me, m_loadingArea->GetCenter(), cost );
	}

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsMeetRescueVehicleArrival::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	m_path.Invalidate();

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLegsMeetRescueVehicleArrival::OnStuck( SurvivorBot *me )
{
	// we're stuck - warp us to our goal
	me->ResolveStuckSituation( &m_path );

	return TryToSustain( RESULT_TRY );
}


//-----------------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsEnterRescueVehicle::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	m_path.Invalidate();

	me->SpeakIfAllowed( "SurvivorBotEnteringRescueVehicle", SPEECH_PRIORITY_NORMAL );

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsEnterRescueVehicle::Update( SurvivorBot *me, float interval )
{
	if ( TheTerrorNavMesh()->GetRescueVehicleArea() == NULL )
	{
		DevMsg( "%3.2f: %s ERROR: No RESCUE_VEHICLE area!\n", gpGlobals->curtime, me->GetDebugIdentifier() );
		return Continue();
	}

	// move to the vehicle
	if ( me->GetLastKnownArea() != TheTerrorNavMesh()->GetRescueVehicleArea() )
	{
		const float repathInterval = 3.0f;
		if ( m_path.IsValid() && m_path.GetAge() < repathInterval )
		{
			m_path.Update( me );
		}
		else
		{
			SurvivorBotPathCost cost( me );
			m_path.Compute( me, TheTerrorNavMesh()->GetRescueVehicleArea()->GetCenter(), cost );
		}
	}
	else
	{
		// We are in the vehicle. Only stay if at least one human stays, if all humans leave the vehicle,
		// then leave and try to escort them.
		NumHumansInRescueVehicleScan scan;
		ForEachSurvivor( scan );
		if( scan.GetCount() < 1 )
		{
			return ChangeTo( new SurvivorLegsStayClose, "Leaving vehicle with humans" );
		}
	}

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsEnterRescueVehicle::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	m_path.Invalidate();

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLegsEnterRescueVehicle::OnStuck( SurvivorBot *me )
{
	// we're stuck - warp us to our goal
	me->ResolveStuckSituation( &m_path );

	return TryToSustain( RESULT_TRY );
}
