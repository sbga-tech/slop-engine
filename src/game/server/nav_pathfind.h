//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//
// nav_pathfind.h
// Path-finding mechanisms using the Navigation Mesh
// Author: Michael S. Booth (mike@turtlerockstudios.com), January 2003

#ifndef _NAV_PATHFIND_H_
#define _NAV_PATHFIND_H_

#include "tier0/vprof.h"
#include "mathlib/ssemath.h"
#include "nav_area.h"

extern int g_DebugPathfindCounter;


//-------------------------------------------------------------------------------------------------------------------
/**
 * Used when building a path to determine the kind of path to build
 */
enum RouteType
{
	FASTEST_ROUTE,
	SAFEST_ROUTE,
	RETREAT_ROUTE,
};


//--------------------------------------------------------------------------------------------------------------
/**
 * Functor used with NavAreaBuildPath()
 */
class ShortestPathCost
{
public:
	float operator() ( CNavArea *area, CNavArea *fromArea, const CNavLadder *ladder, const CFuncElevator *elevator, float length )
	{
		if ( fromArea == NULL )
		{
			// first area in path, no cost
			return 0.0f;
		}
		else
		{
			// compute distance traveled along path so far
			float dist;

			if ( ladder )
			{
				dist = ladder->m_length;
			}
			else if ( length > 0.0 )
			{
				dist = length;
			}
			else
			{
				dist = ( area->GetCenter() - fromArea->GetCenter() ).Length();
			}

			float cost = dist + fromArea->GetCostSoFar();

			// if this is a "crouch" area, add penalty
			if ( area->GetAttributes() & NAV_MESH_CROUCH )
			{
				const float crouchPenalty = 20.0f;		// 10
				cost += crouchPenalty * dist;
			}

			// if this is a "jump" area, add penalty
			if ( area->GetAttributes() & NAV_MESH_JUMP )
			{
				const float jumpPenalty = 5.0f;
				cost += jumpPenalty * dist;
			}

			return cost;
		}
	}
};

//--------------------------------------------------------------------------------------------------------------
/**
 * Find path from startArea to goalArea via an A* search, using supplied cost heuristic.
 * If cost functor returns -1 for an area, that area is considered a dead end.
 * This doesn't actually build a path, but the path is defined by following parent
 * pointers back from goalArea to startArea.
 * If 'closestArea' is non-NULL, the closest area to the goal is returned (useful if the path fails).
 * If 'goalArea' is NULL, will compute a path as close as possible to 'goalPos'.
 * If 'goalPos' is NULL, will use the center of 'goalArea' as the goal position.
 * If 'maxPathLength' is nonzero, path building will stop when this length is reached.
 * Returns true if a path exists.
 */
#define IGNORE_NAV_BLOCKERS true
template< typename CostFunctor >
bool NavAreaBuildPath( CNavArea *startArea, CNavArea *goalArea, const Vector* startPos, const Vector *goalPos, CostFunctor &costFunc, CNavArea **closestArea = NULL, float maxPathLength = 0.0f, int teamID = TEAM_ANY, bool ignoreNavBlockers = false )
{
	VPROF_BUDGET( "NavAreaBuildPath", "NavAreaBuildPath" );

	if ( closestArea )
	{
		*closestArea = startArea;
	}

	bool isDebug = ( g_DebugPathfindCounter-- > 0 );

	if (startArea == NULL)
		return false;

	if (goalArea != NULL && goalArea->IsBlocked( teamID, ignoreNavBlockers ))
		goalArea = NULL;

	if (goalArea == NULL && goalPos == NULL)
		return false;

	bool result = false;

	startArea->SetParent( NULL );

	// if we are already in the goal area, build trivial path
	if (startArea == goalArea)
	{
		goalArea->SetParent( NULL );
		return true;
	}

	// determine actual start and goal positions
	Vector actualStartPos = (startPos) ? *startPos : startArea->GetCenter();
	Vector actualGoalPos = (goalPos) ? *goalPos : goalArea->GetCenter();

	// start search
	CNavArea::ClearSearchLists();

	// compute estimate of path length
	/// @todo Cost might work as "manhattan distance"
	startArea->SetTotalCost( (startArea->GetCenter() - actualGoalPos).Length() );

	float initCost = costFunc( startArea, NULL, NULL, NULL, -1.0f );	
	if (initCost < 0.0f)
		return false;
	startArea->SetCostSoFar( initCost );
	startArea->SetPathLengthSoFar( 0.0 );

	startArea->AddToOpenList();

	// keep track of the area we visit that is closest to the goal
	if (closestArea)
		*closestArea = startArea;
	float closestAreaDist = startArea->GetTotalCost();

	// do A* search
	while( !CNavArea::IsOpenListEmpty() )
	{
		// get next area to check
		CNavArea *area = CNavArea::PopOpenList();

		if ( isDebug )
		{
			area->DrawFilled( 0, 255, 0, 128, 30.0f );
		}

		// don't consider blocked areas
		if ( area->IsBlocked( teamID, ignoreNavBlockers ) )
			continue;

		// check if we have found the goal area or position
		if (area == goalArea || (goalArea == NULL && goalPos && area->Contains( *goalPos )))
		{
			if (closestArea)
			{
				*closestArea = area;
			}

			result = true;
			break;
		}

		// search adjacent areas
		enum SearchType
		{
			SEARCH_FLOOR, SEARCH_LADDERS, SEARCH_ELEVATORS
		};
		SearchType searchWhere = SEARCH_FLOOR;
		int searchIndex = 0;

		int dir = NORTH;
		const NavConnectVector *floorList = area->GetAdjacentAreas( NORTH );

		bool ladderUp = true;
		const NavLadderConnectVector *ladderList = NULL;
		enum { AHEAD = 0, LEFT, RIGHT, BEHIND, NUM_TOP_DIRECTIONS };
		int ladderTopDir = AHEAD;
		bool bHaveMaxPathLength = ( maxPathLength > 0.0f );
		float length = -1;
		
		while( true )
		{
			CNavArea *newArea = NULL;
			NavTraverseType how;
			const CNavLadder *ladder = NULL;
			const CFuncElevator *elevator = NULL;

			//
			// Get next adjacent area - either on floor or via ladder
			//
			if ( searchWhere == SEARCH_FLOOR )
			{
				// if exhausted adjacent connections in current direction, begin checking next direction
				if ( searchIndex >= floorList->Count() )
				{
					++dir;

					if ( dir == NUM_DIRECTIONS )
					{
						// checked all directions on floor - check ladders next
						searchWhere = SEARCH_LADDERS;

						ladderList = area->GetLadders( CNavLadder::LADDER_UP );
						searchIndex = 0;
						ladderTopDir = AHEAD;
					}
					else
					{
						// start next direction
						floorList = area->GetAdjacentAreas( (NavDirType)dir );
						searchIndex = 0;
					}

					continue;
				}

				const NavConnect &floorConnect = floorList->Element( searchIndex );
				newArea = floorConnect.area;
				
				//If this iteration doesn't originate from the start area or end in the goal area, use the length from the connection
				if( area != startArea && newArea != goalArea )
				{					
					length = floorConnect.length; //This length is the difference between centers
				}
				else if( area == startArea && newArea == goalArea ) //Moving directly from start to goal
				{
					Vector vStartToEnd = actualGoalPos - actualStartPos;
					length = vStartToEnd.Length();
				}
				else if( area == startArea ) //Moving from the start area
				{
					//use the distance from the start pos to the center of the new area instead
					Vector vStartToCenter = newArea->GetCenter() - actualStartPos;
					length = vStartToCenter.Length();
				}
				else //if ( newArea == goalArea ) //Moving to the goal area
				{
					Vector vCenterToEnd = actualGoalPos - area->GetCenter();
					length = vCenterToEnd.Length();
				}
				
				how = (NavTraverseType)dir;
				++searchIndex;

				if ( IsX360() )
				{
					if ( searchIndex < floorList->Count() )
					{
						PREFETCH360( floorList->Element( searchIndex ).area, 0  );
					}
					else
					{
						int nextDir = dir + 1;
						if ( nextDir < NUM_DIRECTIONS )
						{
							const NavConnectVector *nextFloorList = area->GetAdjacentAreas( (NavDirType)nextDir );
							if ( nextFloorList->Count() )
							{
								PREFETCH360( nextFloorList->Element( 0 ).area, 0  );
							}
						}
					}
				}
			}
			else if ( searchWhere == SEARCH_LADDERS )
			{
				if ( searchIndex >= ladderList->Count() )
				{
					if ( !ladderUp )
					{
						// checked both ladder directions - check elevators next
						searchWhere = SEARCH_ELEVATORS;
						searchIndex = 0;
						ladder = NULL;
					}
					else
					{
						// check down ladders
						ladderUp = false;
						ladderList = area->GetLadders( CNavLadder::LADDER_DOWN );
						searchIndex = 0;
					}
					continue;
				}

				if ( ladderUp )
				{
					ladder = ladderList->Element( searchIndex ).ladder;

					// do not use BEHIND connection, as its very hard to get to when going up a ladder
					if ( ladderTopDir == AHEAD )
					{
						newArea = ladder->m_topForwardArea;
					}
					else if ( ladderTopDir == LEFT )
					{
						newArea = ladder->m_topLeftArea;
					}
					else if ( ladderTopDir == RIGHT )
					{
						newArea = ladder->m_topRightArea;
					}
					else
					{
						++searchIndex;
						ladderTopDir = AHEAD;
						continue;
					}

					how = GO_LADDER_UP;
					++ladderTopDir;
				}
				else
				{
					newArea = ladderList->Element( searchIndex ).ladder->m_bottomArea;
					how = GO_LADDER_DOWN;
					ladder = ladderList->Element(searchIndex).ladder;
					++searchIndex;
				}

				if ( newArea == NULL )
					continue;

				length = -1.0f;
			}
			else // if ( searchWhere == SEARCH_ELEVATORS )
			{
				if ( !area->HasElevator() )
				{
					// done searching connected areas
					elevator = NULL;
					break;
				}

				const NavConnectVector &elevatorAreas = area->GetElevatorAreas();

				elevator = area->GetElevator();

				if ( elevator == NULL || searchIndex >= elevatorAreas.Count() )
				{
					// done searching connected areas
					elevator = NULL;
					break;
				}

				newArea = elevatorAreas[ searchIndex++ ].area;
				if ( newArea->GetCenter().z > area->GetCenter().z )
				{
					how = GO_ELEVATOR_UP;
				}
				else
				{
					how = GO_ELEVATOR_DOWN;
				}

				length = -1.0f;
			}


			// don't backtrack
			if ( newArea == area )
				continue;

			// don't consider blocked areas
			if ( newArea->IsBlocked( teamID, ignoreNavBlockers ) )
				continue;

			float newCostSoFar = costFunc( newArea, area, ladder, elevator, length );
			
			// check if cost functor says this area is a dead-end
			if ( newCostSoFar < 0.0f )
				continue;
				
			// stop if path length limit reached
			if ( bHaveMaxPathLength )
			{
				// keep track of path length so far
				float deltaLength = ( newArea->GetCenter() - area->GetCenter() ).Length();
				float newLengthSoFar = area->GetPathLengthSoFar() + deltaLength;
				if ( newLengthSoFar > maxPathLength )
					continue;
				
				newArea->SetPathLengthSoFar( newLengthSoFar );
			}

			if ( ( newArea->IsOpen() || newArea->IsClosed() ) && newArea->GetCostSoFar() <= newCostSoFar )
			{
				// this is a worse path - skip it
				continue;
			}
			else
			{
				// compute estimate of distance left to go
				float distSq = ( newArea->GetCenter() - actualGoalPos ).LengthSqr();
				float newCostRemaining = ( distSq > 0.0 ) ? FastSqrtEst( distSq ) : 0.0 ;

				// track closest area to goal in case path fails
				if ( closestArea && newCostRemaining < closestAreaDist )
				{
					*closestArea = newArea;
					closestAreaDist = newCostRemaining;
				}
				
				newArea->SetCostSoFar( newCostSoFar );
				newArea->SetTotalCost( newCostSoFar + newCostRemaining );

				if ( newArea->IsClosed() )
				{
					newArea->RemoveFromClosedList();
				}

				if ( newArea->IsOpen() )
				{
					// area already on open list, update the list order to keep costs sorted
					newArea->UpdateOnOpenList();
				}
				else
				{
					newArea->AddToOpenList();
				}

				newArea->SetParent( area, how );
			}
		}

		// we have searched this area
		area->AddToClosedList();
	}

	return result;
}


//--------------------------------------------------------------------------------------------------------------
/**
 * Compute distance between two areas. Return -1 if can't reach 'endArea' from 'startArea'.
 */
template< typename CostFunctor >
float NavAreaTravelDistance( CNavArea *startArea, CNavArea *endArea, CostFunctor &costFunc, float maxPathLength = 0.0f )
{
	if (startArea == NULL)
		return -1.0f;

	if (endArea == NULL)
		return -1.0f;

	if (startArea == endArea)
		return 0.0f;

	// compute path between areas using given cost heuristic
	if (NavAreaBuildPath( startArea, endArea, NULL, NULL, costFunc, NULL, maxPathLength ) == false)
		return -1.0f;

	// compute distance along path
	float distance = 0.0f;
	for( CNavArea *area = endArea; area->GetParent(); area = area->GetParent() )
	{
		distance += (area->GetCenter() - area->GetParent()->GetCenter()).Length();
	}

	return distance;
}



//--------------------------------------------------------------------------------------------------------------
/**
 * Do a breadth-first search, invoking functor on each area.
 * If functor returns 'true', continue searching from this area. 
 * If functor returns 'false', the area's adjacent areas are not explored (dead end).
 * If 'maxRange' is 0 or less, no range check is done (all areas will be examined).
 *
 * NOTE: Returns all areas that overlap range, even partially
 *
 * @todo Use ladder connections
 */


struct OpenListInfo_t
{
	CNavArea *m_pNavArea;
	float m_flTotalCost;
};

class COpenListLessFunc
{
public:
	bool operator()( const OpenListInfo_t &l, const OpenListInfo_t &r, bool (*LessFuncPtr)( OpenListInfo_t const&, OpenListInfo_t const& ) )	
	{ 
		return l.m_flTotalCost > r.m_flTotalCost;
	}
};

typedef CUtlPriorityQueue< OpenListInfo_t, COpenListLessFunc, CUtlMemoryFixedGrowable< OpenListInfo_t, 4096 > > OpenList_t;

FORCEINLINE float CalcSqrDistanceToNavArea( const Vector2D &nw, const Vector2D &se, const Vector2D &point )
{
	Assert( nw.x <= se.x && nw.y <= se.y );

	float flDelta;
	float flDistSqr = 0.0f;

	if ( point.x < nw.x )
	{
		flDelta = (nw.x - point.x);
		flDistSqr += flDelta * flDelta;
	}
	else if ( point.x > se.x )
	{
		flDelta = (point.x - se.x);
		flDistSqr += flDelta * flDelta;
	}

	if ( point.y < nw.y )
	{
		flDelta = (nw.y - point.y);
		flDistSqr += flDelta * flDelta;
	}
	else if ( point.y > se.y )
	{
		flDelta = (point.y - se.y);
		flDistSqr += flDelta * flDelta;
	}

	return flDistSqr;
}

inline void AddAreaToOpenList( OpenList_t &openList, CNavArea *area, CNavArea *parent, const Vector &startPos, float flMaxTravelDist, float flMaxRangeSq )
{
	if ( area == NULL || area->IsMarked() || area->IsOpen() )
		return;

	area->Mark();
	area->SetParent( parent );

	if ( flMaxTravelDist <= 0.0f )
	{
		area->SetTotalCost( 0.0f );
		area->SetCostSoFar( 0.0f );
		OpenListInfo_t info;
		info.m_pNavArea = area;
		info.m_flTotalCost = 0.0f;
		openList.Insert( info );
		area->MarkOpen();
		return;
	}

	// make sure this area overlaps range
	float flSqrDist = CalcSqrDistanceToNavArea( area->GetNWCorner().AsVector2D(), area->GetSECorner().AsVector2D(), startPos.AsVector2D() );
	if ( flSqrDist >= flMaxRangeSq )
		return;

	// compute approximate distance along path to limit travel range, too
	float distAlong = parent->GetCostSoFar();
	distAlong += area->GetCenter().DistTo( parent->GetCenter() );
	area->SetCostSoFar( distAlong );
	area->SetTotalCost( distAlong );
	if ( distAlong >= flMaxTravelDist )
		return;

	OpenListInfo_t info;
	info.m_pNavArea = area;
	info.m_flTotalCost = distAlong;
	openList.Insert( info );
	area->MarkOpen();
}


#define INCLUDE_INCOMING_CONNECTIONS	0x1
#define INCLUDE_BLOCKED_AREAS			0x2
#define EXCLUDE_OUTGOING_CONNECTIONS	0x4
#define EXCLUDE_ELEVATORS				0x8
template < typename Functor >
void SearchSurroundingAreas( CNavArea *startArea, const Vector &startPos, Functor &func, float maxRange = -1.0f, unsigned int options = 0, int teamID = TEAM_ANY )
{
//	VPROF_BUDGET( "SearchSurroundingAreas", "SearchSurroundingAreas" );
	if ( startArea == NULL )
		return;

	CNavArea::MakeNewMarker();
	CNavArea::ClearSearchLists();

	OpenList_t openList( 0, 4096 );
	AddAreaToOpenList( openList, startArea, NULL, startPos, 0.0f, 0.0f );

	float flMaxRangeSq;
	if ( maxRange > 0.0f )
	{
		flMaxRangeSq = maxRange * maxRange;

		// allow for some fudge due to large size areas
		maxRange *= 1.5f;
	}
	else
	{
		flMaxRangeSq = maxRange;
	}

#ifdef _DEBUG
	float flLastPathDist = 0.0f;
#endif
	
	while( openList.Count() > 0 )
	{
		// get next area to check
		const OpenListInfo_t &info = openList.ElementAtHead();
		CNavArea *area = info.m_pNavArea;
		
#ifdef _DEBUG
		Assert( area->GetTotalCost() == info.m_flTotalCost );
		Assert( info.m_flTotalCost >= flLastPathDist );
		flLastPathDist = area->GetCostSoFar();
#endif

		openList.RemoveAtHead();

		// don't use blocked areas
		if ( !(options & INCLUDE_BLOCKED_AREAS) )
		{
			if ( area->IsBlocked( teamID ) )
				continue;
		}

		// invoke functor on area
		if ( !func( area ) )
			continue;

		// explore adjacent floor areas
		for( int dir=0; dir<NUM_DIRECTIONS; ++dir )
		{
			int count = area->GetAdjacentCount( (NavDirType)dir );
			for( int i=0; i<count; ++i )
			{
				CNavArea *adjArea = area->GetAdjacentArea( (NavDirType)dir, i );
				if ( options & EXCLUDE_OUTGOING_CONNECTIONS )
				{
					if ( !adjArea->IsConnected( area, NUM_DIRECTIONS ) )
						continue;	// skip this outgoing connection
				}

				AddAreaToOpenList( openList, adjArea, area, startPos, maxRange, flMaxRangeSq );
			}
		}

		// potentially include areas that connect TO this area via a one-way link
		if ( options & INCLUDE_INCOMING_CONNECTIONS )
		{
			for( int dir=0; dir<NUM_DIRECTIONS; ++dir )
			{
				const NavConnectVector *list = area->GetIncomingConnections( (NavDirType)dir );

				FOR_EACH_VEC( (*list), it )
				{
					NavConnect connect = (*list)[ it ];				

					AddAreaToOpenList( openList, connect.area, area, startPos, maxRange, flMaxRangeSq );
				}
			}
		}


		// explore adjacent areas connected by ladders

		// check up ladders
		const NavLadderConnectVector *ladderList = area->GetLadders( CNavLadder::LADDER_UP );
		if ( ladderList )
		{
			FOR_EACH_VEC( (*ladderList), it )
			{
				const CNavLadder *ladder = (*ladderList)[ it ].ladder;

				// do not use BEHIND connection, as its very hard to get to when going up a ladder
				AddAreaToOpenList( openList, ladder->m_topForwardArea, area, startPos, maxRange, flMaxRangeSq );
				AddAreaToOpenList( openList, ladder->m_topLeftArea, area, startPos, maxRange, flMaxRangeSq );
				AddAreaToOpenList( openList, ladder->m_topRightArea, area, startPos, maxRange, flMaxRangeSq );
			}
		}

		// check down ladders
		ladderList = area->GetLadders( CNavLadder::LADDER_DOWN );
		if ( ladderList )
		{
			FOR_EACH_VEC( (*ladderList), it )
			{
				const CNavLadder *ladder = (*ladderList)[ it ].ladder;

				AddAreaToOpenList( openList, ladder->m_bottomArea, area, startPos, maxRange, flMaxRangeSq );
			}
		}

		if ( (options & EXCLUDE_ELEVATORS) == 0 )
		{
			const NavConnectVector &elevatorList = area->GetElevatorAreas();
			FOR_EACH_VEC( elevatorList, it )
			{
				CNavArea *elevatorArea = elevatorList[ it ].area;
				AddAreaToOpenList( openList, elevatorArea, area, startPos, maxRange, flMaxRangeSq );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------------
/**
 * Fuctor that returns lowest cost for farthest away areas
 * For use with FindMinimumCostArea()
 */
class FarAwayFunctor
{
public:
	float operator() ( CNavArea *area, CNavArea *fromArea, const CNavLadder *ladder )
	{
		if (area == fromArea)
			return 9999999.9f;

		return 1.0f/(fromArea->GetCenter() - area->GetCenter()).Length();
	}
};

/**
 * Fuctor that returns lowest cost for areas farthest from given position
 * For use with FindMinimumCostArea()
 */
class FarAwayFromPositionFunctor 
{
public:
	FarAwayFromPositionFunctor( const Vector &pos ) : m_pos( pos )
	{
	}

	float operator() ( CNavArea *area, CNavArea *fromArea, const CNavLadder *ladder )
	{
		return 1.0f/(m_pos - area->GetCenter()).Length();
	}

private:
	const Vector &m_pos;
};


/**
 * Pick a low-cost area of "decent" size
 */
template< typename CostFunctor >
CNavArea *FindMinimumCostArea( CNavArea *startArea, CostFunctor &costFunc )
{
	const float minSize = 150.0f;

	// collect N low-cost areas of a decent size
	enum { NUM_CHEAP_AREAS = 32 };
	struct 
	{
		CNavArea *area;
		float cost;
	}
	cheapAreaSet[ NUM_CHEAP_AREAS ];
	int cheapAreaSetCount = 0;

	FOR_EACH_VEC( TheNavAreas, iter )
	{
		CNavArea *area = TheNavAreas[iter];

		// skip the small areas
		if ( area->GetSizeX() < minSize || area->GetSizeY() < minSize)
			continue;

		// compute cost of this area
		float cost = costFunc( area, startArea, NULL, NULL );

		if (cheapAreaSetCount < NUM_CHEAP_AREAS)
		{
			cheapAreaSet[ cheapAreaSetCount ].area = area;
			cheapAreaSet[ cheapAreaSetCount++ ].cost = cost;
		}
		else
		{
			// replace most expensive cost if this is cheaper
			int expensive = 0;
			for( int i=1; i<NUM_CHEAP_AREAS; ++i )
				if (cheapAreaSet[i].cost > cheapAreaSet[expensive].cost)
					expensive = i;

			if (cheapAreaSet[expensive].cost > cost)
			{
				cheapAreaSet[expensive].area = area;
				cheapAreaSet[expensive].cost = cost;
			}
		}
	}

	if (cheapAreaSetCount)
	{
		// pick one of the areas at random
		return cheapAreaSet[ RandomInt( 0, cheapAreaSetCount-1 ) ].area;
	}
	else
	{
		// degenerate case - no decent sized areas - pick a random area
		int numAreas = TheNavAreas.Count();
		int which = RandomInt( 0, numAreas-1 );

		FOR_EACH_VEC( TheNavAreas, iter )
		{
			if (which-- == 0)
				return TheNavAreas[iter];
		}

	}
	return cheapAreaSet[ RandomInt( 0, cheapAreaSetCount-1 ) ].area;
}


#endif // _NAV_PATHFIND_H_
