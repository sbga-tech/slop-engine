// TerrorFunctorUtils.h
// Terror-specific Useful functors
// Author: Michael Booth, August 2005, Copyright 2005 Turtle Rock Studios, Inc.

#ifndef _TERROR_FUNCTOR_UTILS_H_
#define _TERROR_FUNCTOR_UTILS_H_

#include "terrorplayer.h"
#include "functorutils.h"
#include "terrornav.h"
#include "nextbot.h"
#include "nextbotutil.h"
#include "checkpoint.h"
#include "director_tactical.h"

//---------------------------------------------------------------------------------------------------------------------------
class AI_CriteriaSet;
class CTerrorPlayer;
class TerrorNavArea;
class CBasePropDoor;


//----------------------------------------------------------------------------------------------
/**
 * Collect all areas of the scan into a CUtlVector
 */
class TerrorNavAreaCollector
{
public:
	bool operator() ( TerrorNavArea *area )
	{
		m_areaVector.AddToTail( area );
		return true;
	}

	CUtlVector< TerrorNavArea * > m_areaVector;
};


//---------------------------------------------------------------------------------------------------------------------------
class LowestFlowDistance
{
public:
	enum IgnoreType
	{
		IGNORE_NONE					= 0x00,
		IGNORE_INCAPACITATED		= 0x01,
		IGNORE_NOT_INCAPACITATED	= 0x02,
		IGNORE_IN_CHECKPOINT		= 0x04,
	};

	LowestFlowDistance( int team = TEAM_SURVIVOR, IgnoreType ignore = IGNORE_NONE )
	{
		m_flow = 999999999.9f;
		m_team = team;
		m_teamCount = 0;
		m_player = NULL;
		m_ignore = ignore;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( !player->IsAlive() || player->GetTeamNumber() != m_team )
			return true;

		if ( player->IsIncapacitated() && ( m_ignore & IGNORE_INCAPACITATED ) )
		{
			return true;
		}

		if ( !player->IsIncapacitated() && ( m_ignore & IGNORE_NOT_INCAPACITATED ) )
		{
			return true;
		}

		TerrorNavArea *area = (TerrorNavArea *)player->GetLastKnownArea();
		if ( !area )
		{
			return true;
		}
			
		if ( !area->IsFlowValid() )
		{
			return true;
		}

		if ( m_ignore & IGNORE_IN_CHECKPOINT )
		{
			const Checkpoint *startCheckpoint = TheTerrorNavMesh()->GetInitialCheckpoint();
			if ( startCheckpoint && startCheckpoint->ContainsArea( area ) )
			{
				return true;
			}

			const Checkpoint *endCheckpoint = TheTerrorNavMesh()->GetLastCheckpoint();
			if ( endCheckpoint && endCheckpoint->ContainsArea( area ) )
			{
				return true;
			}
		}

		if ( !m_player || m_flow > area->GetFlowDistance() )
		{
			m_player = player;
			m_flow = area->GetFlowDistance();
		}
		
		++m_teamCount;
		
		return true;
	}

	float m_flow;
	int m_team;
	int m_teamCount;
	CTerrorPlayer *m_player;
	IgnoreType m_ignore;
};


//---------------------------------------------------------------------------------------------------------------------------
class HighestFlowDistance
{
public:
	enum IgnoreType
	{
		IGNORE_NONE					= 0x00,
		IGNORE_INCAPACITATED		= 0x01,
		IGNORE_NOT_INCAPACITATED	= 0x02,
		IGNORE_IN_START_CHECKPOINT	= 0x04,
		IGNORE_IN_EXIT_CHECKPOINT	= 0x08,
		IGNORE_IN_CHECKPOINT		= IGNORE_IN_START_CHECKPOINT | IGNORE_IN_EXIT_CHECKPOINT,
	};

	HighestFlowDistance( int team = TEAM_SURVIVOR, IgnoreType ignore = IGNORE_NONE, TerrorNavArea::FlowType flowType = TerrorNavArea::INCREASING_TOWARD_GOAL )
	{
		m_flow = INVALID_FLOW;
		m_team = team;
		m_teamCount = 0;
		m_player = NULL;
		m_ignore = ignore;
		m_flowType = flowType;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( !player->IsAlive() || player->GetTeamNumber() != m_team )
			return true;

		if ( player->IsIncapacitated() && ( m_ignore & IGNORE_INCAPACITATED ) )
		{
			return true;
		}

		if ( !player->IsIncapacitated() && ( m_ignore & IGNORE_NOT_INCAPACITATED ) )
		{
			return true;
		}

		TerrorNavArea *area = (TerrorNavArea *)player->GetLastKnownArea();
		if ( !area )
		{
			return true;
		}

		if ( !area->IsFlowValid() )
		{
			return true;
		}

		if ( m_ignore & IGNORE_IN_START_CHECKPOINT )
		{
			const Checkpoint *startCheckpoint = TheTerrorNavMesh()->GetInitialCheckpoint();
			if ( startCheckpoint && startCheckpoint->ContainsArea( area ) )
			{
				return true;
			}
		}

		if ( m_ignore & IGNORE_IN_EXIT_CHECKPOINT )
		{
			const Checkpoint *endCheckpoint = TheTerrorNavMesh()->GetLastCheckpoint();
			if ( endCheckpoint && endCheckpoint->ContainsArea( area ) )
			{
				return true;
			}
		}

		if ( !m_player || m_flow < area->GetFlowDistance( m_flowType ) )
		{
			m_player = player;
			m_flow = area->GetFlowDistance( m_flowType );
		}

		++m_teamCount;

		return true;
	}

	float m_flow;
	int m_team;
	int m_teamCount;
	CTerrorPlayer *m_player;
	IgnoreType m_ignore;
	TerrorNavArea::FlowType m_flowType;
};


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Find the minimum flow difference between the given flow value
 * and the flow value for each member of the given team
 */
class MinimumFlowDifference
{
public:
	MinimumFlowDifference( float baseFlow, int team )
	{
		m_baseFlow = baseFlow;
		m_minFlowDifference = 99999999.9f;
		m_flow = INVALID_FLOW;
		m_player = NULL;
		m_team = team;
		m_teamCount = 0;
	}

	bool operator() ( CBasePlayer *player )
	{
		if ( !player->IsAlive() || player->GetTeamNumber() != m_team )
			return true;

		TerrorNavArea *area = (TerrorNavArea *)player->GetLastKnownArea();
		if ( !area )
			return true;

		if ( !area->IsFlowValid() )
			return true;
			
		float delta = fabs( area->GetFlowDistance() - m_baseFlow );
		
		if ( delta < m_minFlowDifference )
		{
			m_minFlowDifference = delta;
			m_flow = area->GetFlowDistance();
			m_player = player;
		}

		++m_teamCount;

		return true;
	}

	bool IsDifferenceLessThan( float flDiff )
	{
		return ( m_minFlowDifference < flDiff );
	}

	float m_baseFlow;
	float m_minFlowDifference;
	float m_flow;
	CBasePlayer *m_player;			// the player with the minimum flow difference
	int m_team;
	int m_teamCount;
};

//---------------------------------------------------------------------------------------------------------------------------
class AverageFlowDistance
{
public:
	enum IgnoreType
	{
		IGNORE_NONE					= 0x00,
		IGNORE_INCAPACITATED		= 0x01,
		IGNORE_NOT_INCAPACITATED	= 0x02,
		IGNORE_IN_START_CHECKPOINT	= 0x04,
		IGNORE_IN_EXIT_CHECKPOINT	= 0x08,
		IGNORE_IN_CHECKPOINT		= IGNORE_IN_START_CHECKPOINT | IGNORE_IN_EXIT_CHECKPOINT,
	};

	AverageFlowDistance( int team = TEAM_SURVIVOR, IgnoreType ignore = IGNORE_NONE, TerrorNavArea::FlowType flowType = TerrorNavArea::INCREASING_TOWARD_GOAL )
	{
		m_flow = INVALID_FLOW;
		m_team = team;
		m_teamCount = 0;
		m_ignore = ignore;
		m_flowType = flowType;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( !player->IsAlive() || player->GetTeamNumber() != m_team )
			return true;

		if ( player->IsIncapacitated() && ( m_ignore & IGNORE_INCAPACITATED ) )
		{
			return true;
		}

		if ( !player->IsIncapacitated() && ( m_ignore & IGNORE_NOT_INCAPACITATED ) )
		{
			return true;
		}

		TerrorNavArea *area = (TerrorNavArea *)player->GetLastKnownArea();
		if ( !area )
		{
			return true;
		}

		if ( !area->IsFlowValid() )
		{
			return true;
		}

		if ( m_ignore & IGNORE_IN_START_CHECKPOINT )
		{
			const Checkpoint *startCheckpoint = TheTerrorNavMesh()->GetInitialCheckpoint();
			if ( startCheckpoint && startCheckpoint->ContainsArea( area ) )
			{
				return true;
			}
		}

		if ( m_ignore & IGNORE_IN_EXIT_CHECKPOINT )
		{
			const Checkpoint *endCheckpoint = TheTerrorNavMesh()->GetLastCheckpoint();
			if ( endCheckpoint && endCheckpoint->ContainsArea( area ) )
			{
				return true;
			}
		}

		// add our flow to the average
		m_flow = ( ( m_flow * m_teamCount ) + area->GetFlowDistance( m_flowType ) ) / ( m_teamCount + 1 );

		++m_teamCount;

		return true;
	}

	float m_flow;
	int m_team;
	int m_teamCount;
	IgnoreType m_ignore;
	TerrorNavArea::FlowType m_flowType;
};

//---------------------------------------------------------------------------------------------------------------------------
/**
* Count the number of living players on a given team (or TEAM_ANY)
*/
class LiveSurvivorCounter
{
public:
	enum IgnoreType
	{
		SKIP_NONE = 0,
		SKIP_INCAPACITATED = 1,
		SKIP_NOT_INCAPACITATED = 2,
		SKIP_BOTS = 4,
	};

	LiveSurvivorCounter( unsigned int skip = SKIP_NONE )
	{
		m_skip = skip;
		m_count = 0;
	}

	bool operator() ( CBasePlayer *player )
	{
		CTerrorPlayer *terrorPlayer = ToTerrorPlayer( player );
		if (terrorPlayer && terrorPlayer->IsAlive() && terrorPlayer->GetTeamNumber() == TEAM_SURVIVOR)
		{
			if ( (m_skip & SKIP_BOTS) && terrorPlayer->IsBot() )
			{
				return true;
			}

			if ( terrorPlayer->IsIncapacitated() && (m_skip & SKIP_INCAPACITATED) )
			{
				return true;
			}

			if ( !terrorPlayer->IsIncapacitated() && (m_skip & SKIP_NOT_INCAPACITATED) )
			{
				return true;
			}

			++m_count;
		}
		return true;
	}

	int GetCount( void ) const
	{
		return m_count;
	}

private:
	unsigned int m_skip;
	int m_count;
};

//---------------------------------------------------------------------------------------------------------------------------
/**
* Count the number of Survivors with bile on them
*/
class ITCounter
{
public:

	ITCounter( )
	{
		m_count = 0;
	}

	bool operator() ( CBasePlayer *player )
	{
		CTerrorPlayer *terrorPlayer = ToTerrorPlayer( player );
		if ( terrorPlayer && terrorPlayer->IsAlive() )
		{
			if ( terrorPlayer->IsIT() )
			{
				++m_count;
			}
		}

		return true;
	}

	int GetCount( void ) const
	{
		return m_count;
	}

private:
	int m_count;
};


//--------------------------------------------------------------------------------------------------------
// Dispatches a response to all Survivor team players
class DispatchResponseToSurvivors
{
	CTerrorPlayer *m_ignoredPlayer;
public:
	DispatchResponseToSurvivors( const char *concept, const char *modifiers = NULL, CTerrorPlayer *playerToIgnore = NULL )
	{
		m_concept = concept;
		m_modifiers = modifiers;
		m_ignoredPlayer = playerToIgnore;
	}
	bool operator() ( CBasePlayer *player );

	const char *m_concept;
	const char *m_modifiers;
};



//--------------------------------------------------------------------------------------------------------
// Dispatches a response to all Survivor team players and include visibility info
class DispatchResponseToSurvivorsWithVisibility
{
	CTerrorPlayer *m_ignoredPlayer;
public:
	DispatchResponseToSurvivorsWithVisibility( const char *concept, const char *modifiers = NULL, CTerrorPlayer *playerToIgnore = NULL )
	{
		m_concept = concept;
		m_modifiers = modifiers;
		m_ignoredPlayer = playerToIgnore;
	}
	bool operator() ( CBasePlayer *player );

	const char *m_concept;
	const char *m_modifiers;
};


//--------------------------------------------------------------------------------------------------------
/**
 * Return the closest survivor, ignoring incap.  If you care about incap players, use ClosestPlayerScan.
 */
class ClosestSurvivorScan
{
public:
	static const bool INCLUDE_INCAPACITATED = true;
	ClosestSurvivorScan( const Vector &spot, const CBaseCombatCharacter *ignore = NULL, bool includeIncap = false, bool ignoreRescueVehicle = false )
	{
		m_spot = spot;
		m_close = NULL;
		m_closeRangeSq = 99999999.9f;
		m_ignore = ignore;
		m_includeIncap = includeIncap;
		m_ignoreRescueVehicle = ignoreRescueVehicle;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( player == m_ignore )
			return true;

		if ( player->IsAlive() && player->GetTeamNumber() == TEAM_SURVIVOR )
		{
			bool bIsEffectivelyIncapacitated = player->IsIncapacitated() || player->IsPounceVictim() || player->IsTongueVictim() || player->IsPummelVictim() || player->IsJockeyVictim();

			if ( m_includeIncap || !bIsEffectivelyIncapacitated )
			{
				if ( m_ignoreRescueVehicle )
				{
					TerrorNavArea *area = static_cast< TerrorNavArea * >(player->GetLastKnownArea());
					if ( area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_VEHICLE ) )
					{
						return true;
					}
				}

				Vector to = player->WorldSpaceCenter() - m_spot;
				float rangeSq = to.LengthSqr();
				if (rangeSq < m_closeRangeSq)
				{
					m_closeRangeSq = rangeSq;
					m_close = player;
				}
			}
		}
		return true;
	}

	CTerrorPlayer *GetPlayer( void ) const
	{
		return m_close;
	}

	bool IsCloserThan( float range )
	{
		return (m_closeRangeSq < (range * range));
	}

	bool IsFartherThan( float range )
	{
		return (m_closeRangeSq > (range * range));
	}

	Vector m_spot;
	CTerrorPlayer *m_close;
	float m_closeRangeSq;
	const CBaseCombatCharacter *m_ignore;
	bool m_includeIncap;
	bool m_ignoreRescueVehicle;
};


//--------------------------------------------------------------------------------------------------------
/**
 * Return the farthest survivor, possibly ignoring incap.
 */
class FarthestSurvivorScan
{
public:
	static const bool INCLUDE_INCAPACITATED = true;
	FarthestSurvivorScan( const Vector &spot, const CBaseCombatCharacter *ignore = NULL, bool includeIncap = false )
	{
		m_spot = spot;
		m_far = NULL;
		m_farRangeSq = -1.0f;
		m_ignore = ignore;
		m_includeIncap = includeIncap;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( player == m_ignore )
			return true;

		if ( player->IsAlive() && player->GetTeamNumber() == TEAM_SURVIVOR )
		{
			bool bIsEffectivelyIncapacitated = player->IsIncapacitated() || player->IsPounceVictim() || player->IsTongueVictim() || player->IsPummelVictim() || player->IsJockeyVictim();

			if ( m_includeIncap || !bIsEffectivelyIncapacitated )
			{
				Vector to = player->WorldSpaceCenter() - m_spot;
				float rangeSq = to.LengthSqr();
				if (rangeSq > m_farRangeSq)
				{
					m_farRangeSq = rangeSq;
					m_far = player;
				}
			}
		}
		return true;
	}

	CTerrorPlayer *GetPlayer( void ) const
	{
		return m_far;
	}

	bool IsCloserThan( float range )
	{
		return (m_farRangeSq < (range * range));
	}

	bool IsFartherThan( float range )
	{
		return (m_farRangeSq > (range * range));
	}

	Vector m_spot;
	CTerrorPlayer *m_far;
	float m_farRangeSq;
	const CBaseCombatCharacter *m_ignore;
	bool m_includeIncap;
};


//--------------------------------------------------------------------------------------------------------
/**
 * Return the closest visible survivor, ignoring incap.
 */
class ClosestVisibleSurvivorScan
{
public:
	ClosestVisibleSurvivorScan( const Vector &spot, const CBaseCombatCharacter *ignore = NULL, bool ignoreIncap = true, bool ignoreRescueVehicle = false )
	{
		m_spot = spot;
		m_close = NULL;
		m_closeRangeSq = 99999999.9f;
		m_ignore = ignore;
		m_ignoreIncap = ignoreIncap;
		m_ignoreRescueVehicle = ignoreRescueVehicle;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if (player == m_ignore)
			return true;

		if (player->IsAlive() && player->GetTeamNumber() == TEAM_SURVIVOR )
		{
			if ( m_ignoreIncap )
			{
				if ( player->IsIncapacitated() || player->IsPounceVictim() || player->IsTongueVictim() || player->IsPummelVictim() || player->IsJockeyVictim() )
				{
					return true;
				}
			}

			if ( m_ignoreRescueVehicle )
			{
				TerrorNavArea *area = static_cast< TerrorNavArea * >(player->GetLastKnownArea());
				if ( area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_VEHICLE ) )
				{
					return true;
				}
			}

			Vector to = player->WorldSpaceCenter() - m_spot;
			float rangeSq = to.LengthSqr();
			if (rangeSq < m_closeRangeSq)
			{
				trace_t result;
				NextBotTraceFilterIgnoreActors filter( NULL, COLLISION_GROUP_NONE );
				UTIL_TraceLine( m_spot, player->WorldSpaceCenter(), MASK_L4D_VISION, &filter, &result );
				if ( result.fraction >= 1.0f && !result.startsolid )
				{
					m_closeRangeSq = rangeSq;
					m_close = player;
				}
			}
		}
		return true;
	}

	CTerrorPlayer *GetPlayer( void ) const
	{
		return m_close;
	}

	bool IsCloserThan( float range )
	{
		return (m_closeRangeSq < (range * range));
	}

	bool IsFartherThan( float range )
	{
		return (m_closeRangeSq > (range * range));
	}

	Vector m_spot;
	CTerrorPlayer *m_close;
	float m_closeRangeSq;
	const CBaseCombatCharacter *m_ignore;
	bool m_ignoreIncap;
	bool m_ignoreRescueVehicle;
};


//--------------------------------------------------------------------------------------------------------
/**
 * Return visible survivors within a range
 */
class VisibleSurvivorsInRangeScan
{
public:
	VisibleSurvivorsInRangeScan( const Vector &spot, float fRange, const CBaseCombatCharacter *ignore = NULL, bool ignoreIncap = true, bool ignoreRescueVehicle = false )
	{
		m_fMaxRangeSQ = fRange * fRange;
		m_spot = spot;
		m_close = NULL;
		m_closeRangeSq = 99999999.9f;
		m_ignore = ignore;
		m_ignoreIncap = ignoreIncap;
		m_ignoreRescueVehicle = ignoreRescueVehicle;
		m_fClosestRangeSq = 99999999.9f;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if (player == m_ignore)
		{
			m_playersOutOfRange.AddToTail( player );
			return true;
		}

		if (player->IsAlive() && player->GetTeamNumber() == TEAM_SURVIVOR )
		{
			if ( m_ignoreIncap )
			{
				if ( player->IsIncapacitated() || player->IsPounceVictim() || player->IsTongueVictim() || player->IsPummelVictim() || player->IsJockeyVictim() )
				{
					m_playersOutOfRange.AddToTail( player );
					return true;
				}
			}

			if ( m_ignoreRescueVehicle )
			{
				TerrorNavArea *area = static_cast< TerrorNavArea * >(player->GetLastKnownArea());
				if ( area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_VEHICLE ) )
				{
					m_playersOutOfRange.AddToTail( player );
					return true;
				}
			}

			Vector to = player->WorldSpaceCenter() - m_spot;
			float rangeSq = to.LengthSqr();
			if( rangeSq < m_fClosestRangeSq )
			{
				m_fClosestRangeSq = rangeSq;
			}
			if ( rangeSq < m_fMaxRangeSQ )
			{
				trace_t result;
				NextBotTraceFilterIgnoreActors filter( NULL, COLLISION_GROUP_NONE );
				UTIL_TraceLine( m_spot, player->WorldSpaceCenter(), MASK_L4D_VISION, &filter, &result );
				if ( result.fraction >= 1.0f && !result.startsolid )
				{
					m_playersInRange.AddToTail( player );

					// get closest while we're at it
					if( rangeSq < m_closeRangeSq )
					{
						m_closeRangeSq = rangeSq;
						m_close = player;
					}
					return true;
				}
			}
		}
		m_playersOutOfRange.AddToTail( player );
		return true;
	}

	CTerrorPlayer *GetPlayer( void ) const
	{
		return m_close;
	}

	bool IsCloserThan( float range )
	{
		return (m_closeRangeSq < (range * range));
	}

	bool IsFartherThan( float range )
	{
		return (m_closeRangeSq > (range * range));
	}
	float GetClosest( void )
	{
		return m_fClosestRangeSq;
	}

	float m_fMaxRangeSQ;
	Vector m_spot;
	CTerrorPlayer *m_close;
	float m_closeRangeSq;
	float m_fClosestRangeSq;
	const CBaseCombatCharacter *m_ignore;
	bool m_ignoreIncap;
	bool m_ignoreRescueVehicle;
	CUtlVector < CTerrorPlayer * > m_playersInRange;
	CUtlVector < CTerrorPlayer * > m_playersOutOfRange;

};

class ClosestVisibleHelplessSurvivorScan
{
public:
	ClosestVisibleHelplessSurvivorScan( const Vector &spot, const CBaseCombatCharacter *ignore = NULL, bool ignoreIncap = true, bool ignoreRescueVehicle = false )
	{
		m_spot = spot;
		m_close = NULL;
		m_closeRangeSq = 99999999.9f;
		m_ignore = ignore;
		m_ignoreIncap = ignoreIncap;
		m_ignoreRescueVehicle = ignoreRescueVehicle;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if (player == m_ignore)
			return true;

		if (player->IsAlive() && player->GetTeamNumber() == TEAM_SURVIVOR)
		{
			if ( m_ignoreIncap )
			{
				if ( player->IsIncapacitated() || player->IsPounceVictim() || player->IsTongueVictim() || player->IsPummelVictim() || player->IsJockeyVictim() )
				{
					return true;
				}
			}

			if ( m_ignoreRescueVehicle )
			{
				TerrorNavArea *area = static_cast< TerrorNavArea * >(player->GetLastKnownArea());
				if ( area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_VEHICLE ) )
				{
					return true;
				}
			}

			Vector to = player->WorldSpaceCenter() - m_spot;
			float range = to.Length();

			if( player->IsGettingUp() )
			{
				// This is the helpless part. If this survivor is trying to get up, 
				// bias the selection towards them by artificially making them 
				// register as nearer to me.
				range *= 0.5f;
			}

			float rangeSq = Square( range );

			if (rangeSq < m_closeRangeSq)
			{
				trace_t result;
				NextBotTraceFilterIgnoreActors filter( NULL, COLLISION_GROUP_NONE );
				UTIL_TraceLine( m_spot, player->WorldSpaceCenter(), MASK_L4D_VISION, &filter, &result );
				if ( result.fraction >= 1.0f && !result.startsolid )
				{
					m_closeRangeSq = rangeSq;
					m_close = player;
				}
			}
		}
		return true;
	}

	CTerrorPlayer *GetPlayer( void ) const
	{
		return m_close;
	}

	bool IsCloserThan( float range )
	{
		return (m_closeRangeSq < (range * range));
	}

	bool IsFartherThan( float range )
	{
		return (m_closeRangeSq > (range * range));
	}

	Vector m_spot;
	CTerrorPlayer *m_close;
	float m_closeRangeSq;
	const CBaseCombatCharacter *m_ignore;
	bool m_ignoreIncap;
	bool m_ignoreRescueVehicle;
};

//---------------------------------------------------------
// Builds a list of survivors that are dominated by a 
// special infected right now.
//---------------------------------------------------------
class SurvivorsDominatedScan
{
public:
	SurvivorsDominatedScan( bool bHumansOnly )
	{
		m_bHumansOnly = bHumansOnly;
	}

	bool operator() ( CTerrorPlayer *pPlayer )
	{
		if( pPlayer->IsAlive() && (pPlayer->IsDominatedBySpecialInfected() || pPlayer->IsIT()) )
		{
			if( !m_bHumansOnly || !pPlayer->IsBot() )
			{
				dominatedPlayers.AddToTail( pPlayer );
			}
		}

		return true;
	}

public:
	CUtlVector<CTerrorPlayer*>dominatedPlayers;

private:
	bool m_bHumansOnly;
};

//---------------------------------------------------------
// Categorize the number of human (not survivorbot) players
// that are safely in the saferoom.
//---------------------------------------------------------
class HumanSurvivorsInCheckPointScan
{
public:
	HumanSurvivorsInCheckPointScan()
	{
		m_nTotalHumans = 0;
		m_nHumansInSaferoom = 0;
	}

	enum HumansInSafeRoom
	{
		NO_HUMANS_IN_SAFEROOM = -1,
		SOME_HUMANS_IN_SAFEROOM,
		ALL_HUMANS_IN_SAFEROOM,
	};

	bool operator() ( CTerrorPlayer *pPlayer )
	{
		if( pPlayer->GetTeamNumber() != TEAM_SURVIVOR )
			return true;

		if( !pPlayer->IsFakeClient() && pPlayer->IsAlive() )
		{
			m_nTotalHumans++;

			if( pPlayer->GetLastKnownArea() && pPlayer->GetLastKnownArea()->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
			{
				m_nHumansInSaferoom++;
			}
		}

		if( m_nHumansInSaferoom == 0 || m_nTotalHumans == 0 )
		{
			m_nResult = NO_HUMANS_IN_SAFEROOM;
		}
		else if( m_nHumansInSaferoom < m_nTotalHumans )
		{
			m_nResult = SOME_HUMANS_IN_SAFEROOM;
		}
		else
		{
			m_nResult = ALL_HUMANS_IN_SAFEROOM;
		}

		return true;
	}

private:
	int m_nTotalHumans;
	int m_nHumansInSaferoom;

public:
	int m_nResult;
};

//--------------------------------------------------------------------------------------------------------
/**
* Invoked when a zombie dies
*/
class ZombieDeath
{
public:
	ZombieDeath( CBaseCombatCharacter *zombie, ZombieClassType type )
	{
		m_zombie = zombie;
		m_type = type;
	}

	bool operator() ( CBasePlayer *basePlayer );

	CBaseCombatCharacter *m_zombie;
	ZombieClassType m_type;
};

//--------------------------------------------------------------------------------------------------------
class FindEnemyLookingAtMe
{
public:
	FindEnemyLookingAtMe( CBaseEntity *me, float maxDistance, float cosTolerance, bool requireFlashlightOn )
	{
		m_me = me;
		m_maxDistance = maxDistance;
		m_cosTolerance = cosTolerance;
		m_isFlashlightRequired = requireFlashlightOn;

		m_playerLooking = NULL;
	}

	bool operator() ( CBasePlayer *basePlayer );

	CBasePlayer *GetPlayerLooking( void ){ return m_playerLooking; }

	CBaseEntity *m_me;
	float m_maxDistance;
	float m_cosTolerance;
	bool m_isFlashlightRequired;

	CBasePlayer *m_playerLooking;
};


//--------------------------------------------------------------------------------------------------------
class ZombieCounter
{
public:
	ZombieCounter( void )
	{
		m_tankCount = 0;
		m_witchCount = 0;
		m_normalCount = 0;
		m_bIncludeDeadPlayers = false;
		memset( m_specialsCounts, 0, sizeof(m_specialsCounts) );
		memset( m_specialsAliveCounts, 0, sizeof(m_specialsAliveCounts) );
	}

	bool operator() ( CBaseCombatCharacter *character );

	int m_tankCount;
	int m_witchCount;
	int m_normalCount;
	int m_specialsCounts[NUM_SPECIAL_ZOMBIES];
	int m_specialsAliveCounts[NUM_SPECIAL_ZOMBIES];
	
	bool m_bIncludeDeadPlayers;
};


//--------------------------------------------------------------------------------------------------------
class MobAlert
{
public:
	enum MobType
	{
		MOB_NONE,
		MOB_NORMAL,
		MOB_FINALE,
		MOB_IT
	};

	MobAlert( MobType isIT )
	{
		m_isIT = (isIT == MOB_IT);
	}

	bool operator()( CTerrorPlayer *player )
	{
		player->OnMobSpawned( m_isIT );
		return true;
	}

private:
	bool m_isIT;
};


//--------------------------------------------------------------------------------------------------------
class RespawnPlayer
{
public:
	bool operator()( CTerrorPlayer *player )
	{
		switch ( player->GetTeamNumber() )
		{
		case TEAM_SURVIVOR:
		case TEAM_L4D1_SURVIVOR:
			player->RoundRespawn();
			break;
		case TEAM_ZOMBIE:
			player->BecomeGhost( true );
			break;
		default:
			player->ObserverRoundRespawn();
			break;
		}

		return true;
	}
};


//-------------------------------------------------------------------------------------------------
class PZCounter
{
public:
	PZCounter( void )
	{
		m_boomerCount = 0;
		m_smokerCount = 0;
		m_hunterCount = 0;
		m_tankCount = 0;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( player->GetTeamNumber() != TEAM_ZOMBIE )
			return true;

		if ( player->IsAlive() )
		{
			Increment( player->GetClass() );
		}

		return true;
	}

	int m_boomerCount;
	int m_smokerCount;
	int m_hunterCount;
	int m_tankCount;

private:

	void Increment( ZombieClassType pzClass )
	{
		switch( pzClass )
		{
		case ZOMBIE_BOOMER:		++m_boomerCount;	break;
		case ZOMBIE_SMOKER:		++m_smokerCount;	break;
		case ZOMBIE_HUNTER:		++m_hunterCount;	break;
		case ZOMBIE_TANK:		++m_tankCount;		break;
		default: break;
		}
	}
};


//--------------------------------------------------------------------------------------------------------
/**
 * Return false if any Survivor is not in the finale area
 */
class SurvivorsInFinaleScan
{
public:
	SurvivorsInFinaleScan( bool bCountIncappedPlayers = true )
	{
		m_isTeamEmpty = true;
		m_bCountIncappedPlayers = bCountIncappedPlayers;
	}
	
	bool operator() ( CTerrorPlayer *player )
	{
		if ( player->IsAlive() && player->GetTeamNumber() == TEAM_SURVIVOR && ( m_bCountIncappedPlayers || !player->IsIncapacitated() ) )
		{
			m_isTeamEmpty = false;

			TerrorNavArea *area = (TerrorNavArea *)player->GetLastKnownArea();
			
			if ( !area || !area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) )
			{
				// this survivor is NOT in the finale area
				return false;
			}
		}
		return true;
	}
	
	bool m_isTeamEmpty;
	bool m_bCountIncappedPlayers;
};


//--------------------------------------------------------------------------------------------------------
/**
 * Return false if any Survivor is not in a battlefield area.
 * Battlefields are areas where the Survivors prepare for an attack.
 */
class SurvivorsInBattlefieldScan
{
public:
	SurvivorsInBattlefieldScan( void )
	{
		m_isTeamEmpty = true;
	}
	
	bool operator() ( CTerrorPlayer *player )
	{
		if ( player->IsAlive() && player->GetTeamNumber() == TEAM_SURVIVOR )
		{
			m_isTeamEmpty = false;

			TerrorNavArea *area = (TerrorNavArea *)player->GetLastKnownArea();
			
			if ( !area || !area->HasSpawnAttributes( TerrorNavArea::SPAWN_BATTLEFIELD | TerrorNavArea::SPAWN_FINALE ) )
			{
				// this survivor is NOT in the battlefield area
				return false;
			}
		}
		return true;
	}
	
	bool m_isTeamEmpty;
};


//--------------------------------------------------------------------------------------------------------
class EnsureTeamSize : public IPlayerFunctor
{
	int m_maxPlayers;
	int m_teamNumber;
	int m_fallbackTeam;
	CUtlVector< CTerrorPlayer * > m_bots;
	CUtlVector< CTerrorPlayer * > m_humans;

public:
	EnsureTeamSize( int teamNumber, int fallbackTeam, int numPlayers )
	{
		m_teamNumber = teamNumber;
		m_fallbackTeam = fallbackTeam;
		m_maxPlayers = numPlayers;
	}

	bool operator()( CBasePlayer *player )
	{
		if ( !ToTerrorPlayer( player ) || player->GetTeamNumber() != m_teamNumber )
			return true;

		if ( player->IsBot() )
		{
			m_bots.AddToTail( ToTerrorPlayer( player ) );
		}
		else
		{
			m_humans.AddToTail( ToTerrorPlayer( player ) );
		}

		return true;
	}

	virtual void OnEndIteration( bool allElementsIterated )
	{
		// first just make sure humans fit under the cap
		while ( m_humans.Count() > 0 && m_maxPlayers < m_humans.Count() )
		{
			m_humans[0]->CommitSuicide();
			m_humans[0]->ChangeTeam( m_fallbackTeam );
			m_humans[0]->SetWantsToPlay( true );
			m_humans.Remove( 0 );
		}

		CDirectorTacticalServices *pTacticalServices = TheDirector->GetTacticalServices();

		// once humans are under the cap, kick bots until the sum is under the cap
		while ( m_bots.Count() > 0 && m_maxPlayers < m_humans.Count() + m_bots.Count() )
		{
			bool botRemoved = false;
			for ( int i=0; i<m_bots.Count(); ++i )
			{
				CTerrorPlayer *bot = m_bots[i];
				if ( bot->IsAlive() && !bot->IsGhost() && (bot->IsA( ZOMBIE_TANK ) || pTacticalServices->IsVisibleToTeam( bot, TEAM_SURVIVOR ) ) )
				{
					continue;
				}

				engine->ServerCommand( UTIL_VarArgs( "kickid %d team size exceeded\n", m_bots[i]->GetUserID() ) );
				m_bots.Remove( i );
				botRemoved = true;
				break;
			}

			if ( !botRemoved )
				break;
		}
	}
};


//-------------------------------------------------------------------------------------------------
/**
 * Collect living Survivors into a vector
 */
class SurvivorCollector
{
public:
	bool operator() ( CTerrorPlayer *me )
	{
		if ( me->IsAlive() )
		{
			m_survivor.AddToTail( me );
		}
		return true;
	}

	CUtlVector< CTerrorPlayer * > m_survivor;
};


//-------------------------------------------------------------------------------------------------
/**
* Collect living, walking, Survivors into a vector
*/
class AmbulatorySurvivorCollector
{
public:
	bool operator() ( CTerrorPlayer *me )
	{
		if ( me->IsAlive() && !me->IsIncapacitated() && !me->IsHangingFromLedge() && !me->IsDominatedBySpecialInfected() )
		{
			m_survivor.AddToTail( me );
		}
		return true;
	}

	CUtlVector< CTerrorPlayer * > m_survivor;
};


//--------------------------------------------------------------------------------------------------------
class RescueAreaCollector
{
public:
	RescueAreaCollector( void )
	{
	}

	bool operator() ( CNavArea *baseArea );

	CUtlVector< TerrorNavArea * > m_rescueAreas;
	CUtlVector< CBasePropDoor * > m_rescueDoors;
};


//--------------------------------------------------------------------------------------------------------
/**
 * Functor used with NavAreaBuildPath() - path cost for general survivor reachability
 */
class SurvivorPathCost
{
public:
	enum IgnoreType
	{
		IGNORE_NONE					= 0x00,
		IGNORE_DARKNESS				= 0x01,
		IGNORE_DAMAGING				= 0x02,
	};

	SurvivorPathCost( unsigned int ignore ) : m_ignore( ignore ) {}
	float operator() ( CNavArea *baseArea, CNavArea *fromArea, const CNavLadder *ladder, const CFuncElevator *elevator, float length );

private:
	unsigned int m_ignore;
};

//---------------------------------------------------------------------------------------------------------------------------
// Collect the players on the specified team into a list
class CollectPlayersOnTeam
{
public:
	CollectPlayersOnTeam( int team = TEAM_SURVIVOR )
	{
		m_team = team;
		m_count = 0;
	}

	bool operator() ( CBasePlayer *player )
	{
		if ( player->GetTeamNumber() == m_team )
		{
			m_player[m_count] = player;
			m_count++;
		}
		return true;
	}

	CBasePlayer *m_player[ MAX_PLAYERS ];
	int m_count;
	int m_team;
};


//=========================================================
// This functor collects the requested number of nearby
// common infected.
//=========================================================
class CollectClosestCommonInfectedScan
{
public:
	CollectClosestCommonInfectedScan( const Vector &vecOrigin, CBaseCombatCharacter *pIgnore = NULL, float flMaxRange = 120.0f, int nNumToCollect = 1 )
	{
		m_vecOrigin = vecOrigin;
		m_flMaxDistSqr = Square( flMaxRange );
		m_pIgnore = pIgnore;
		m_nNumToCollect = nNumToCollect;
	}

	virtual bool operator() ( CBaseCombatCharacter *them )
	{
		VPROF( "CollectClosestCommonInfectedScan()" );
		if ( them->IsAlive() && them->IsA( ZOMBIE_NORMAL ) && them != m_pIgnore )
		{
			// See if they are closer than the closest so far. 
			float flDistSqr = m_vecOrigin.DistToSqr( them->GetAbsOrigin() );
			if( flDistSqr > m_flMaxDistSqr )
			{
				// Farther away than our max range.
				return true;
			}

			if( m_InfectedList.Count() < m_nNumToCollect )
			{
				// Just stuff this guy in the tail.
				m_InfectedList.AddToTail( them );
				m_DistanceList.AddToTail( flDistSqr );
				return true;
			}
			else
			{
				// The Vector is already full. See if we're closer than one of
				// the other infected that has already made the list.
				int nIndexToReplace = -1;
				for( int i = 0 ; i < m_InfectedList.Count() ; i++ )
				{
					if( flDistSqr < m_DistanceList[ i ] )
					{
						if( nIndexToReplace != -1 )
						{
							if( m_DistanceList[ i ] < m_DistanceList[ nIndexToReplace ] )
							{
								nIndexToReplace = i;
							}
						}
					}
				}

				if( nIndexToReplace != -1 )
				{
					m_InfectedList.Remove( nIndexToReplace );
					m_DistanceList.Remove( nIndexToReplace );
					m_InfectedList.AddToTail( them );
					m_DistanceList.AddToTail( flDistSqr );
				}

				return true;
			}
		}

		return true;
	}

	CBaseCombatCharacter *GetClosestInfected( int nIndex ) const
	{
		Assert( nIndex >= 0 && nIndex <= m_InfectedList.Count() );
		return m_InfectedList[ nIndex ];
	}
	const int Count() const
	{
		return m_InfectedList.Count();
	}

protected:

	Vector	m_vecOrigin;			// The origin around which to collect common infected
	float	m_flMaxDistSqr;			// The maximum search distance.
	int		m_nNumToCollect;		// The maximum number of infected to collect.
	CBaseCombatCharacter *m_pIgnore;// Don't select this character

	CUtlVector<CBaseCombatCharacter*>	m_InfectedList;
	CUtlVector<float>					m_DistanceList;
};


#endif // _TERROR_FUNCTOR_UTILS_H_
