// Director.cpp
// Drama manager for Terror
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "director_tactical.h"
#include "nextbotmanager.h"
#include "zombiebot/infected/infected.h"
#include "team.h"
#include "terrorfunctorutils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
/**
 * TODO: Optimize me
 */
int CDirectorTacticalServices::GetCommonInfectedCount( CommonInfectedCountType type ) const
{
	CommonInfectedCollector collector( type );
	TheNextBots().ForEachBot( collector );

	return collector.m_commonInfectedVector.Count();
}

float CDirectorTacticalServices::GetRangeToClosestZombie( bool ignoreSpecials, CBaseEntity *entity) const
{
	CommonInfectedCollector collector( CICT_ONLY_ATTACKERS );
	TheNextBots().ForEachBot( collector );
	
	if(collector.m_commonInfectedVector.Count() < 1)
		return 0.0;

	float minRange = collector.m_commonInfectedVector[0]->GetRangeTo(entity);
	for( int i = 0; i < collector.m_commonInfectedVector.Count(); i++)
	{
		float nextMin = collector.m_commonInfectedVector[i]->GetRangeTo(entity);
		minRange = MIN(minRange, nextMin);
	}

	return minRange;
}

int CDirectorTacticalServices::GetZombiesInRange( float maxDist, CUtlVector< float > &CIDistList, CUtlVector< Infected * > &CIList, CBaseEntity *entity, CommonInfectedCountType type) const
{
	int resultNum = 0;

	CommonInfectedCollector collector( type );
	TheNextBots().ForEachBot( collector );
	
	for( int i = 0; i < collector.m_commonInfectedVector.Count(); i++)
	{
		if(collector.m_commonInfectedVector[i]->IsDying())
			continue;
		float dist = collector.m_commonInfectedVector[i]->GetRangeTo(entity->GetAbsOrigin());
		if( dist < maxDist)
		{
			CIDistList.AddToTail(dist);
			CIList.AddToTail(collector.m_commonInfectedVector[i]);
			resultNum++;
		}
	}
	return resultNum;
}
	
int CDirectorTacticalServices::GetSpecialZombiesInRange( float maxDist, CUtlVector< float> &PZDistList, CUtlVector< CTerrorPlayer * > &PZList, CBaseEntity *entity) const
{
	int resultNum = 0;

		// !specials only!
	CTeam *team = GetGlobalTeam( TEAM_ZOMBIE );
	for( int i = 0; i < team->GetNumPlayers(); ++i )
	{
		CTerrorPlayer *player = ToTerrorPlayer( team->GetPlayer(i) );
		if ( player && player->IsAlive())
		{
			//
			Vector to = entity->GetAbsOrigin() - player->GetAbsOrigin();
			float dist = to.Length();
			if(to.Length() < maxDist)
			{
				resultNum++;
				PZDistList.AddToTail(dist);
				PZList.AddToTail(player);
			}
		}
	}
	return resultNum;
}

//--------------------------------------------------------------------------------------------------------
/**
 * Return a random living survivor
 */
CTerrorPlayer *CDirectorTacticalServices::GetRandomSurvivor( void ) const
{
	CTeam *team = GetGlobalTeam( TEAM_SURVIVOR );

	int aliveCount = 0;
	int i;
	for( i = 0; i < team->GetNumPlayers(); ++i )
	{
		if (team->GetPlayer(i)->IsAlive())
		{
			++aliveCount;
		}
	}

	if (aliveCount == 0)
	{
		return NULL;
	}

	int which = RandomInt( 0, aliveCount-1 );
	aliveCount = 0;
	for( i = 0; i < team->GetNumPlayers(); ++i )
	{
		if (team->GetPlayer(i)->IsAlive())
		{
			if (which == aliveCount)
			{
				return ToTerrorPlayer( team->GetPlayer(i) );
			}

			++aliveCount;					
		}
	}

	return NULL;
}


//-----------------------------------------------------------------------------------------------------------------------------
/**
 * Return the living survivor furthest along in the map
 */
CTerrorPlayer *CDirectorTacticalServices::GetHighestFlowSurvivor( TerrorNavArea::FlowType flowType ) const
{
	HighestFlowDistance highFlow( TEAM_SURVIVOR, HighestFlowDistance::IGNORE_NONE, flowType );
	ForEachTerrorPlayer( highFlow );
	return highFlow.m_player;
}

//-----------------------------------------------------------------------------------------------------------------------------
/**
 * Return the living survivor least far along in the map, who has left the starting safe area
 */
CTerrorPlayer *CDirectorTacticalServices::GetLowestFlowSurvivor( void ) const
{
	LowestFlowDistance flow( TEAM_SURVIVOR, LowestFlowDistance::IGNORE_IN_CHECKPOINT );
	ForEachTerrorPlayer( flow );
	return flow.m_player;
}



//-----------------------------------------------------------------------------------------------------------------------------
/** 
 * Return the closest living survivor
 */
CTerrorPlayer *CDirectorTacticalServices::GetClosestSurvivor( const Vector &pos, bool includeIncap, bool includeOnRescueVehicle ) const
{
	ClosestSurvivorScan closest( pos, NULL, includeIncap, includeOnRescueVehicle );
	ForEachTerrorPlayer( closest );
	return ToTerrorPlayer( closest.GetPlayer() );
}


//-----------------------------------------------------------------------------------------------------------------------------
/** 
 * Return the closest living survivor
 */
CTerrorPlayer *CDirectorTacticalServices::GetClosestSurvivor( const CBaseCombatCharacter *actor, bool includeIncap, bool includeOnRescueVehicle ) const
{
	ClosestSurvivorScan closest( actor->WorldSpaceCenter(), actor, includeIncap, includeOnRescueVehicle );
	ForEachTerrorPlayer( closest );
	return ToTerrorPlayer( closest.GetPlayer() );
}

//--------------------------------------------------------------------------------------------------------
class ClosestITActorScan
{
public:
	ClosestITActorScan( const Vector &spot, const CBaseCombatCharacter *ignore = NULL )
	{
		m_spot = spot;
		m_close = NULL;
		m_closeRangeSq = 99999999.9f;
		m_ignore = ignore;
	}

	bool operator() ( CBaseCombatCharacter *pActor )
	{
		if ( pActor == m_ignore )
			return true;

		if ( pActor->IsAlive() && pActor->IsIT() )
		{
			Vector to = pActor->WorldSpaceCenter() - m_spot;
			float rangeSq = to.LengthSqr();
			if ( rangeSq < m_closeRangeSq )
			{
				m_closeRangeSq = rangeSq;
				m_close = pActor;
			}
		}
		return true;
	}

	CBaseCombatCharacter *GetActor( void ) const
	{
		return m_close;
	}

	Vector m_spot;
	CBaseCombatCharacter *m_close;
	float m_closeRangeSq;
	const CBaseCombatCharacter *m_ignore;
};


//-----------------------------------------------------------------------------------------------------------------------------
/** 
 * Return the closest living survivor or infected who is IT
 */
CBaseCombatCharacter *CDirectorTacticalServices::GetClosestCharacterWhoIsIT( const CBaseCombatCharacter *actor ) const
{
	ClosestITActorScan closest( actor->WorldSpaceCenter(), actor );
	ForEachActor( closest );
	return closest.GetActor();
}


//--------------------------------------------------------------------------------------------------------
/**
* Return true if the given position is visible to the given player
*/
bool g_bIsVisibleCallLock = true;
class SetIsVisibleCallLockOnDestruct { public: ~SetIsVisibleCallLockOnDestruct() { g_bIsVisibleCallLock = true; } };
bool IsVisibleToPlayer( const Vector &target, CBasePlayer *player, int team, int modifiers, float maxRange, const CBaseEntity *entityToIgnore, TerrorNavArea **targetArea, bool *bLookedForArea )
{
	Assert( player );

	// Hack! Now we can lock view only during a finale and only for this function.
	g_bIsVisibleCallLock = false;

	// NOTE: This object will set g_bIsVisibleCallLock to true when it goes out of scope (when the function returns). This is
	// useful because there are many paths that return values in this function, and remembering to set g_bIsVisibleCallLock
	// in each of them creates bloat and is error-prone.
	SetIsVisibleCallLockOnDestruct setIsVisibleCallLockOnDestruct;

	if ( !player->IsAlive() )
		return false;

	if ( team != TEAM_ANY && player->GetTeamNumber() != team )
		return false;

	const Vector &eye = player->EyePosition();

	Vector eyeToTarget = eye - target;
	if ( maxRange > 0.0f && eyeToTarget.IsLengthGreaterThan( maxRange ) )
	{
		// too far
		return false;
	}

	// check field of view
	if ( !( modifiers & VMT_DISREGARD_FOV ) && !player->IsInFieldOfView( target ) )
	{
		return false;
	}

	// check fog
	if ( player->IsHiddenByFog( target ) )
	{
		return false;
	}

	// check obscured nav flag
	if ( !(*bLookedForArea) && (*targetArea) == NULL && !( ( modifiers & VMT_DISREGARD_OBSCURED ) && ( modifiers & VMT_DISREGARD_LIGHT ) ) )
	{
		const float MaxDistance = 100.0f;
		(*targetArea) = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( target, false, MaxDistance );
		(*bLookedForArea) = true;
	}

	if ( (*targetArea) && !( modifiers & VMT_DISREGARD_OBSCURED ) && (*targetArea)->HasSpawnAttributes( TerrorNavArea::SPAWN_OBSCURED ) )
	{
		if ( eyeToTarget.IsLengthGreaterThan( NavObscureRange.GetFloat() ) )
		{
			// too far from the dark area
			return false;
		}
	}

	CTraceFilterNoNPCsOrPlayer filter( entityToIgnore, COLLISION_GROUP_NONE );
	trace_t result;

	// Check light info
	// TODO: This has regressed and/or the levels are brighter now and this lets zombies spawn in plain sight. Disabling for now. (MSB)
	/*
	const float MinLightIntensity = 0.1f;
	if ( (*targetArea) && !( modifiers & DISREGARD_LIGHT ) && (*targetArea)->GetLightIntensity() < MinLightIntensity )
	{
	if ( eyeToTarget.IsLengthGreaterThan( NavObscureRange.GetFloat() ) )
	{
	// The target is in darkness, and the player is outside Obscured range.  Now we need to find the light for the point
	// behind the target.
	Vector dir = eyeToTarget;
	dir.NormalizeInPlace();

	UTIL_TraceLine( eye, eye - dir * 100000.0f, MASK_L4D_VISION, &filter, &result );
	if ( result.fraction < 1.0f )	// need to hit something
	{
	if ( ( result.surface.flags & SURF_SKY ) == 0 )	// assume sky is bright
	{
	const float MaxDistance = 100.0f;
	TerrorNavArea *farArea = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( result.endpos, false, MaxDistance );
	if ( farArea && farArea->GetLightIntensity() < MinLightIntensity )
	{
	// Target is in darkness, the wall behind him is too, and we are too far away
	continue;
	}
	}
	}
	}
	}
	*/

	UTIL_TraceLine( eye, target, MASK_L4D_VISION, &filter, &result );

	if ( result.DidHit() )
	{
		return false;
	}
	
	// this player can see the target
	return true;
}


//--------------------------------------------------------------------------------------------------------
/**
* Return true if a character spawned at the given position is visible to anyone on the team
*/
bool CDirectorTacticalServices::IsSpawnLocationVisibleToTeam( const Vector &spawnPos, int team, int modifiers, TerrorNavArea *targetArea, float characterWidth, float characterHeight ) const
{
	const float halfCharacterWidth = characterWidth * 0.5f;

	bool bLookedForArea = false;
	for( int i = 1; i <= gpGlobals->maxClients; ++i )
	{
		CBasePlayer *player = static_cast< CBasePlayer * >( UTIL_PlayerByIndex( i ) );

		if ( player == NULL )
			continue;

		// Build 5 positions to test if this is a valid spawn location. One in the center of the character, and 4 others at the corners.

		Vector vEyePos = player->EyePosition();
		Vector vDir2D = spawnPos - vEyePos;
		vDir2D.z = 0.0f;
		vDir2D.NormalizeInPlace();
		Vector vSide( vDir2D.y, -vDir2D.x, 0.0f );
		Vector vHeight( 0.0f, 0.0f, characterHeight );

		Vector testPositions[5] = {
			Vector( spawnPos + vSide * halfCharacterWidth ),
			Vector( spawnPos - vSide * halfCharacterWidth ),
			Vector( spawnPos + vHeight * 0.5f ),
			Vector( spawnPos + vSide * halfCharacterWidth + vHeight ),
			Vector( spawnPos - vSide * halfCharacterWidth + vHeight )
		};
		for ( int i = 0; i < 5; ++i )
		{
			if ( IsVisibleToPlayer( testPositions[ i ], player, team, modifiers, 0.0f, NULL, &targetArea, &bLookedForArea ) )
			{
				return true;
			}
		}
	}

	return false; // no player could see any tested point at the spawn location
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return true if the given position is visible to anyone on the given team taking into account fog, smoke, etc
 */
bool CDirectorTacticalServices::IsVisibleToTeam( const Vector &target, int team, int modifiers, float maxRange, TerrorNavArea *targetArea, const CBaseEntity *entityToIgnore ) const
{
	bool bLookedForArea = false;
	for( int i = 1; i <= gpGlobals->maxClients; ++i )
	{
		CBasePlayer *player = static_cast< CBasePlayer * >( UTIL_PlayerByIndex( i ) );

		if ( player == NULL )
			continue;

		if ( IsVisibleToPlayer( target, player, team, modifiers, maxRange, entityToIgnore, &targetArea, &bLookedForArea ) )
		{
			return true;
		}		
	}
	return false;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return true if the given position is visible to anyone on the given team taking into account fog, smoke, etc
 */
bool CDirectorTacticalServices::IsVisibleToTeam( const CBaseEntity *target, int team, int modifiers, float maxRange, TerrorNavArea *targetArea ) const
{
	if ( target->GetTeamNumber() == team )
	{
		return true;
	}

	if ( !targetArea )
	{
		CBaseCombatCharacter *pBCC = const_cast<CBaseEntity *>(target)->MyCombatCharacterPointer();
		targetArea = (TerrorNavArea *)(( pBCC ) ? pBCC->GetLastKnownArea() : NULL);
	}

	// check gut
	if ( IsVisibleToTeam( target->WorldSpaceCenter(), team, modifiers, maxRange, targetArea, target ) )
	{
		return true;
	}

	// check feet
	if ( IsVisibleToTeam( target->GetAbsOrigin(), team, modifiers, maxRange, targetArea, target ) )
	{
		return true;
	}

	// check head
	if ( IsVisibleToTeam( target->EyePosition(), team, modifiers, maxRange, targetArea, target ) )
	{
		return true;
	}
	
	return false;
}


//----------------------------------------------------------------------------------------------------------
class VantagePointScan
{
public:
	VantagePointScan( TerrorNavArea *lookAtArea, float maxRangeToLookAtArea )
	{
		m_lookAtArea = lookAtArea;
		m_maxRangeToLookAtArea = maxRangeToLookAtArea;
		m_vantageArea = NULL;
	}

	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;

		if ( area->IsCompletelyVisible( m_lookAtArea ) )
		{
			if ( m_maxRangeToLookAtArea < 0.0f || ( area->GetCenter() - m_lookAtArea->GetCenter() ).IsLengthLessThan( m_maxRangeToLookAtArea ) )
			{
				if ( m_vantageArea )
				{
					if ( m_vantageArea->GetCostSoFar() > area->GetCostSoFar() )
					{
						// we can reach this vantage point faster
						m_vantageArea = area;
					}
				}
				else
				{
					m_vantageArea = area;
				}
			}
		}

		const float farPastRange = 500.0f;
		if ( m_vantageArea && area->GetCostSoFar() - m_vantageArea->GetCostSoFar() > farPastRange )
		{
			// we're searching far past a known good vantage area, stop
			return false;
		}

		return true;
	}

	TerrorNavArea *m_lookAtArea;
	float m_maxRangeToLookAtArea;
	TerrorNavArea *m_vantageArea;
};


//----------------------------------------------------------------------------------------------------------
/**
 * Starting from 'startArea', find the closest area (by travel distance) in which 'lookAtArea' is visible.
 * The vantage area must be closer than 'maxRangeToLookAtArea'.
 */
TerrorNavArea *CDirectorTacticalServices::FindClosestVantagePoint( CBaseCombatCharacter *viewer, TerrorNavArea *lookAtArea, float maxRangeToLookAtArea, float maxSearchRange )
{
	TerrorNavArea *myArea = (TerrorNavArea *)viewer->GetLastKnownArea();
	if ( myArea == NULL )
	{
		return NULL;
	}

	VantagePointScan scan( lookAtArea, maxRangeToLookAtArea );
	SearchSurroundingAreas( myArea, viewer->GetAbsOrigin(), scan, maxSearchRange, 0, viewer->GetTeamNumber() );

	return scan.m_vantageArea;
}

