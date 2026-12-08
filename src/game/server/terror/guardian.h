#ifndef PLAYERCOLLECTOR_H
#include "playercollector.h"
#endif

//--------------------------------------------------------------------------------------------------------
/**
 * Return Survivor that can reach 'item' the fastest 
 * This is only valid for Survivors.
 */
template < typename FilterFunctor >
CTerrorPlayer *CDirectorTacticalServices::GetSurvivorAbleToReachEntityFirst( CBaseEntity *item, const FilterFunctor &filter, float *resultTravelDistance ) const
{
	PlayerCollector collector( TEAM_SURVIVOR, PlayerCollector::ALIVE );
	ForEachSurvivor( collector );

	// find the closest survivor to 'teammate' via travel distance
	ShortestPathCost cost;
	CTerrorPlayer *guardian = NULL;
	float guardianDistance = FLT_MAX;

	for( int j=0; j<collector.m_playerVector.Count(); ++j )
	{
		CTerrorPlayer *them = collector.m_playerVector[j];

		if ( them->entindex() == item->entindex() )
		{
			continue;
		}

		if ( filter( them ) == false )
		{
			continue;
		}

		if ( !them->IsAbleToMove() )
		{
			continue;
		}

		CNavArea *itemArea = ( item->MyCombatCharacterPointer() == NULL ) ? TheNavMesh->GetNearestNavArea( item->GetAbsOrigin() ) : item->MyCombatCharacterPointer()->GetLastKnownArea();

		float distance = NavAreaTravelDistance( them->GetLastKnownArea(), itemArea, cost );

		// break ties in the event we are in the same nav area
		distance += them->GetCharacter();

		if ( distance < guardianDistance )
		{
			guardian = them;
			guardianDistance = distance;
		}
	}

	if ( resultTravelDistance )
	{
		*resultTravelDistance = guardianDistance;
	}

	return guardian;
}

