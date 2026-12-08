//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//
// TerrorNavChecker.cpp

#include "cbase.h"
#include "terrornav.h"
#include "checkpoint.h"
#include "nav_pathfind.h"
#include "func_break.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


Vector WalkableTraceMins( -2.5, -2.5, 0 );
Vector WalkableTraceMaxs( 2.5, 2.5, HumanCrouchHeight );

//--------------------------------------------------------------------------------------------------------
ConVar nav_trouble_test_area( "nav_trouble_test_area", "0", FCVAR_CHEAT, "If nonzero, tests will be run against this areaID only" );
ConVar nav_trouble_test_debug_duration( "nav_trouble_test_debug_duration", "10", FCVAR_CHEAT );
int s_testNavID = 0;
static bool IsAreaTestable( CNavArea *area )
{
	if ( s_testNavID > 0 )
		return s_testNavID == (int)area->GetID();

	return !nav_trouble_test_area.GetBool() || nav_trouble_test_area.GetInt() == (int)area->GetID();
}


//--------------------------------------------------------------------------------------------------------
static void DrawTroubleSweptHull( CNavArea *area, const Vector &start, const Vector &end, const Vector &mins, const Vector &maxs, float r, float g, float b, float a )
{
	if ( (s_testNavID == (int)area->GetID() || nav_trouble_test_area.GetInt() == (int)area->GetID()) && nav_trouble_test_debug_duration.GetFloat() > 0.0f )
	{
		const float duration = nav_trouble_test_debug_duration.GetFloat();
		NDebugOverlay::SweptBox( start, end, mins, maxs, vec3_angle, r, g, b, a, duration );
	}
}


//--------------------------------------------------------------------------------------------------------
static void DrawTroubleHull( CNavArea *area, const Vector &start, const Vector &mins, const Vector &maxs, float r, float g, float b, float a )
{
	if ( (s_testNavID == (int)area->GetID() || nav_trouble_test_area.GetInt() == (int)area->GetID()) && nav_trouble_test_debug_duration.GetFloat() > 0.0f )
	{
		const float duration = nav_trouble_test_debug_duration.GetFloat();
		NDebugOverlay::Box( start, mins, maxs, r, g, b, a, duration );
	}
}


//--------------------------------------------------------------------------------------------------------
class CTroubleReport
{
	NavAreaCollector *m_troubleAreas;
	int m_oldCount;
	const char *m_title;
public:

	CTroubleReport( NavAreaCollector *troubleAreas, const char *title ) : m_troubleAreas( troubleAreas ), m_title( title )
	{
		m_oldCount = troubleAreas->m_area.Count();
	}

	~CTroubleReport()
	{
		int newCount = m_troubleAreas->m_area.Count();
		if ( newCount > m_oldCount )
		{
			Warning( "%s found %d areas\n", m_title, newCount - m_oldCount );
		}
		else
		{
			Msg( "%s passed\n", m_title );
		}
	}
};


//--------------------------------------------------------------------------------------------------------
static void SelectOrphanAreas( NavAreaCollector *troubleAreas )
{
	CTroubleReport troubleReport( troubleAreas, "Orphan check" );

	if ( TheTerrorNavMesh()->GetCheckpointCount() )
	{
		TheNavMesh->ClearSelectedSet();
		int connections = INCLUDE_BLOCKED_AREAS | INCLUDE_INCOMING_CONNECTIONS;
		const Checkpoint *checkpoint = TheTerrorNavMesh()->GetCheckpoint( 0 );
		if ( checkpoint )
		{
			TerrorNavArea *area = checkpoint->GetLargestArea();
			FloodSelectCollector collector( area, TerrorNavArea::SPAWN_INVALID_ATTRIBUTE, TerrorNavArea::SPAWN_INVALID_ATTRIBUTE );
			SearchSurroundingAreas( area, area->GetCenter(), collector, -1, connections );
		}

		// Build a list of all areas not in the selected set
		FOR_EACH_VEC( TheNavAreas, it )
		{
			CNavArea *area = TheNavAreas[it];
			if ( !TheNavMesh->IsInSelectedSet( area ) )
			{
				if ( !IsAreaTestable( area ) )
					continue;

				(*troubleAreas)( area );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
static void SelectOrphanBattlefieldAreas( NavAreaCollector *troubleAreas )
{
	CTroubleReport troubleReport( troubleAreas, "Missing Battlefield check" );

	TheNavMesh->ClearSelectedSet();
	int connections = INCLUDE_BLOCKED_AREAS | INCLUDE_INCOMING_CONNECTIONS;
	for ( int i=0; i<TheTerrorNavMesh()->GetCheckpointCount(); ++i )
	{
		const Checkpoint *checkpoint = TheTerrorNavMesh()->GetCheckpoint( i );
		if ( checkpoint )
		{
			TerrorNavArea *area = checkpoint->GetLargestArea();
			FloodSelectCollector collector( area, TerrorNavArea::SPAWN_INVALID_ATTRIBUTE, TerrorNavArea::SPAWN_BATTLEFIELD );
			SearchSurroundingAreas( area, area->GetCenter(), collector, -1, connections );
		}
	}

	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_BATTLEFIELD ) && area->GetFlowDistance() > -1.0f )
		{
			FloodSelectCollector collector( area, TerrorNavArea::SPAWN_BATTLEFIELD, TerrorNavArea::SPAWN_INVALID_ATTRIBUTE );
			SearchSurroundingAreas( area, area->GetCenter(), collector, -1, connections );
			break;
		}
	}

	// Build a list of all areas not in the selected set
	FOR_EACH_VEC( TheNavAreas, it )
	{
		CNavArea *area = TheNavAreas[it];
		if ( !TheNavMesh->IsInSelectedSet( area ) )
		{
			if ( !IsAreaTestable( area ) )
				continue;

			(*troubleAreas)( area );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
static void SelectOrphanFinaleAreas( NavAreaCollector *troubleAreas )
{
	CTroubleReport troubleReport( troubleAreas, "Missing Finale check" );

	TheNavMesh->ClearSelectedSet();
	int connections = INCLUDE_BLOCKED_AREAS | INCLUDE_INCOMING_CONNECTIONS;
	for ( int i=0; i<TheTerrorNavMesh()->GetCheckpointCount(); ++i )
	{
		const Checkpoint *checkpoint = TheTerrorNavMesh()->GetCheckpoint( i );
		if ( checkpoint )
		{
			TerrorNavArea *area = checkpoint->GetLargestArea();
			FloodSelectCollector collector( area, TerrorNavArea::SPAWN_INVALID_ATTRIBUTE, TerrorNavArea::SPAWN_FINALE );
			SearchSurroundingAreas( area, area->GetCenter(), collector, -1, connections );
		}
	}

	// Build a list of all areas not in the selected set
	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
		if ( !TheNavMesh->IsInSelectedSet( area ) && !area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) )
		{
			if ( !IsAreaTestable( area ) )
				continue;

			(*troubleAreas)( area );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
static void SelectOrphanCheckpointAreas( NavAreaCollector *troubleAreas )
{
	CTroubleReport troubleReport( troubleAreas, "Missing Checkpoint check" );

	// Flood select checkpoint areas, flood select non-checkpoint areas from highest non-checkpoint flow area, invert
	TheNavMesh->ClearSelectedSet();
	int connections = INCLUDE_BLOCKED_AREAS | INCLUDE_INCOMING_CONNECTIONS;
	for ( int i=0; i<TheTerrorNavMesh()->GetCheckpointCount(); ++i )
	{
		const Checkpoint *checkpoint = TheTerrorNavMesh()->GetCheckpoint( i );
		if ( checkpoint )
		{
			TerrorNavArea *area = checkpoint->GetLargestArea();
			FloodSelectCollector collector( area, TerrorNavArea::SPAWN_CHECKPOINT, TerrorNavArea::SPAWN_INVALID_ATTRIBUTE );
			SearchSurroundingAreas( area, area->GetCenter(), collector, -1, connections );
		}
	}

	TerrorNavArea *highestFlowNonCheckpointArea = NULL;
	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
		if ( !area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) && area->GetFlowDistance() > 0.0f )
		{
			if ( !highestFlowNonCheckpointArea || highestFlowNonCheckpointArea->GetFlowDistance() < area->GetFlowDistance() )
			{
				highestFlowNonCheckpointArea = area;
			}
		}
	}
	if ( highestFlowNonCheckpointArea )
	{
		FloodSelectCollector collector( highestFlowNonCheckpointArea, TerrorNavArea::SPAWN_INVALID_ATTRIBUTE, TerrorNavArea::SPAWN_CHECKPOINT );
		SearchSurroundingAreas( highestFlowNonCheckpointArea, highestFlowNonCheckpointArea->GetCenter(), collector, -1, connections );
	}

	// Build a list of all areas not in the selected set
	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
		if ( !TheNavMesh->IsInSelectedSet( area ) )
		{
			if ( !IsAreaTestable( area ) )
				continue;

			(*troubleAreas)( area );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
static void SelectAreasOverlappingAreas( NavAreaCollector *troubleAreas )
{
	CTroubleReport troubleReport( troubleAreas, "Overlap check" );

	TheNavMesh->ClearSelectedSet();
	SelectOverlappingAreas overlapCheck;
	TheNavMesh->ForAllAreas( overlapCheck );

	// Build a list of all areas in the selected set
	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
		if ( TheNavMesh->IsInSelectedSet( area ) )
		{
			if ( !IsAreaTestable( area ) )
				continue;

			(*troubleAreas)( area );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
static void SelectCornerToCornerAreas( NavAreaCollector *troubleAreas )
{
	CTroubleReport troubleReport( troubleAreas, "Corner-to-corner connection check" );

	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
		if ( !IsAreaTestable( area ) )
			continue;

		for ( int dir=0; dir<NUM_DIRECTIONS; ++dir )
		{
			const NavConnectVector *connectList = area->GetAdjacentAreas( NavDirType(dir) );
			if ( connectList )
			{
				FOR_EACH_VEC( (*connectList), it )
				{
					NavConnect connect = (*connectList)[ it ];
					if ( connect.area )
					{
						TerrorNavArea *connectedArea = static_cast< TerrorNavArea * >(connect.area);

						Vector center;
						float halfWidth;
						area->ComputePortal( connectedArea, NavDirType(dir), &center, &halfWidth );
						if ( halfWidth < 1.0f )
						{
							//Msg( "area %d connects to %d in dir %d with portal width of %.1f\n", area->GetID(), connectedArea->GetID(), dir, halfWidth );
							(*troubleAreas)( area );
							(*troubleAreas)( connectedArea );
						}
					}
				}
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
static void SelectClimbUpFromStairs( NavAreaCollector *troubleAreas )
{
	CTroubleReport troubleReport( troubleAreas, "Climb links from stairs check" );

	// Build a list of all areas with up links links from stairs
	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
		if ( !area->HasAttributes( NAV_MESH_STAIRS ) )
			continue;
		if ( !IsAreaTestable( area ) )
			continue;

		for ( int dir=0; dir<NUM_DIRECTIONS; ++dir )
		{
			const NavConnectVector *connectList = area->GetAdjacentAreas( NavDirType(dir) );
			if ( connectList )
			{
				FOR_EACH_VEC( (*connectList), it )
				{
					NavConnect connect = (*connectList)[ it ];
					if ( connect.area )
					{
						TerrorNavArea *connectedArea = static_cast< TerrorNavArea * >(connect.area);

						Vector portalStart, portalEnd;
						Vector center;
						float halfWidth;
						area->ComputePortal( connectedArea, NavDirType(dir), &center, &halfWidth );
						if ( halfWidth < 1.0f )
						{
							// Corner-to-corner connection!
							continue;
						}

						portalEnd = portalStart = center;
						switch( dir )
						{
						case NORTH:
						case SOUTH:
							AddDirectionVector( &portalStart, EAST, halfWidth );
							AddDirectionVector( &portalEnd, WEST, halfWidth );
							break;
						case EAST:
						case WEST:
							AddDirectionVector( &portalStart, NORTH, halfWidth );
							AddDirectionVector( &portalEnd, SOUTH, halfWidth );
							break;
						}

						Vector connectedPortalStart, connectedPortalEnd;
						connectedArea->GetClosestPointOnArea( portalStart, &connectedPortalStart );
						connectedArea->GetClosestPointOnArea( portalEnd, &connectedPortalEnd );

						if ( portalStart.z + StepHeight < connectedPortalStart.z || portalEnd.z + StepHeight < connectedPortalEnd.z )
						{
							(*troubleAreas)( area );
						}
					}
				}
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
static void SelectConnectionsToOverlappingAreas( NavAreaCollector *troubleAreas )
{
	CTroubleReport troubleReport( troubleAreas, "Connection to overlapping area check" );

	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
		if ( !IsAreaTestable( area ) )
			continue;

		Extent areaExtent;
		area->GetExtent( &areaExtent );

		for ( int dir=0; dir<NUM_DIRECTIONS; ++dir )
		{
			const NavConnectVector *connectList = area->GetAdjacentAreas( NavDirType(dir) );
			if ( connectList )
			{
				FOR_EACH_VEC( (*connectList), it )
				{
					NavConnect connect = (*connectList)[ it ];
					if ( connect.area )
					{
						TerrorNavArea *connectedArea = static_cast< TerrorNavArea * >(connect.area);
						Extent connectedAreaExtent;
						connectedArea->GetExtent( &connectedAreaExtent );

						// force a Z overlap so we can use IsOverlapping for 2D overlap check
						connectedAreaExtent.lo.z = areaExtent.lo.z;
						connectedAreaExtent.hi.z = areaExtent.hi.z;

						// Pull extents in to not catch adjacent areas
						const Vector fudge( 1.0f, 1.0f, 0.0f );
						areaExtent.lo += fudge;
						areaExtent.hi -= fudge;
						connectedAreaExtent.lo += fudge;
						connectedAreaExtent.hi -= fudge;
						if ( areaExtent.IsOverlapping( connectedAreaExtent ) )
						{
							(*troubleAreas)( area );
							(*troubleAreas)( connectedArea );
						}
					}
				}
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
static void SelectLongHorizontalConnectionAreas( NavAreaCollector *troubleAreas )
{
	CTroubleReport troubleReport( troubleAreas, "Long horizontal connection check" );

	const float toleranceZ = 5.0f;
	const float tolerance2DSqr = Sqr( GenerationStepSize ); // a gap of GenerationStepSize is probably wrong

	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
		if ( !IsAreaTestable( area ) )
			continue;

		for ( int dir=0; dir<NUM_DIRECTIONS; ++dir )
		{
			const NavConnectVector *connectList = area->GetAdjacentAreas( NavDirType(dir) );
			if ( connectList )
			{
				FOR_EACH_VEC( (*connectList), it )
				{
					NavConnect connect = (*connectList)[ it ];
					if ( connect.area )
					{
						TerrorNavArea *connectedArea = static_cast< TerrorNavArea * >(connect.area);

						Vector portalCenter;
						float halfWidth;
						area->ComputePortal( connectedArea, NavDirType(dir), &portalCenter, &halfWidth );
						if ( halfWidth < 1.0f )
						{
							// Corner-to-corner connection!
							continue;
						}

						Vector connectedPortalCenter;
						connectedArea->ComputePortal( area, OppositeDirection(NavDirType(dir)), &connectedPortalCenter, &halfWidth );

						if ( fabs( portalCenter.z - connectedPortalCenter.z ) <= toleranceZ )
						{
							if ( portalCenter.AsVector2D().DistToSqr( connectedPortalCenter.AsVector2D() ) >= tolerance2DSqr )
							{
								trace_t result;

								Vector start = (portalCenter + connectedPortalCenter) * 0.5f;
								Vector end( start );
								end.z -= JumpHeight;
								CTraceFilterWalkableEntities filter( NULL, COLLISION_GROUP_NONE, WALK_THRU_EVERYTHING );
								UTIL_TraceHull( start, end, WalkableTraceMins, WalkableTraceMaxs, MASK_ZOMBIESOLID_BRUSHONLY, &filter, &result );
								if ( result.startsolid || result.fraction < 1.0f )
								{
									(*troubleAreas)( area );
									(*troubleAreas)( connectedArea );
								}
							}
						}
					}
				}
			}
		}
	}
}

//--------------------------------------------------------------------------------------------------------
static void SelectLongVerticalConnectionAreas( NavAreaCollector *troubleAreas )
{
	CTroubleReport troubleReport( troubleAreas, "Long vertical connection check" );

	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
		if ( !IsAreaTestable( area ) )
			continue;

		for ( int dir=0; dir<NUM_DIRECTIONS; ++dir )
		{
			const NavConnectVector *connectList = area->GetAdjacentAreas( NavDirType(dir) );
			if ( connectList )
			{
				FOR_EACH_VEC( (*connectList), it )
				{
					NavConnect connect = (*connectList)[ it ];
					if ( connect.area )
					{
						TerrorNavArea *connectedArea = static_cast< TerrorNavArea * >(connect.area);

						float zFromArea = area->GetZDeltaAtEdgeToArea( *connectedArea );
						float zFromConnected = -area->GetZDeltaAtEdgeToArea( *area );
						const float MAX_CONNECTION_Z_GAP = 180.0f;
						if ( zFromArea > MAX_CONNECTION_Z_GAP || zFromConnected > MAX_CONNECTION_Z_GAP )
						{
							(*troubleAreas)( area );
							(*troubleAreas)( connectedArea );
						}
					}
				}
			}
		}
	}
}

//--------------------------------------------------------------------------------------------------------
static void SelectShortVerticalOneWayConnectionAreas( NavAreaCollector *troubleAreas )
{
	CTroubleReport troubleReport( troubleAreas, "Short vertical one way connection check" );

	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
		if ( !IsAreaTestable( area ) )
			continue;

		for ( int dir=0; dir<NUM_DIRECTIONS; ++dir )
		{
			const NavConnectVector *connectList = area->GetAdjacentAreas( NavDirType(dir) );
			if ( !connectList )
				continue;

			FOR_EACH_VEC( (*connectList), it )
			{
				NavConnect connect = (*connectList)[ it ];
				if ( !connect.area )
					continue;

				TerrorNavArea *connectedArea = static_cast< TerrorNavArea * >(connect.area);

				if ( connectedArea->IsConnected( area, OppositeDirection( NavDirType(dir) ) ) )
					continue;

				float zFromArea = area->GetZDeltaAtEdgeToArea( *connectedArea );
				float zFromConnected = -area->GetZDeltaAtEdgeToArea( *area );

				const float ONE_WAY_CONNECTION_RESTRICTED_HEIGHT = 32.0f;

				if ( fabs( zFromArea ) <= ONE_WAY_CONNECTION_RESTRICTED_HEIGHT && fabs( zFromConnected ) <= ONE_WAY_CONNECTION_RESTRICTED_HEIGHT )
				{
					(*troubleAreas)( area );
					(*troubleAreas)( connectedArea );
				}
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
// Look for JumpHeight obstructions larger than 10x10
static void SelectLargeObstructedAreas( NavAreaCollector *troubleAreas )
{
	CTroubleReport troubleReport( troubleAreas, "Large obstruction check" );

	const float MaxObstructionSize = GenerationStepSize * 10.0f;
	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
		if ( !IsAreaTestable( area ) )
			continue;

		if ( area->HasAvoidanceObstacle( JumpHeight ) )
		{
			if ( area->GetSizeX() > MaxObstructionSize || area->GetSizeY() > MaxObstructionSize )
			{
				(*troubleAreas)( area );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
class CLadderTroubleReport
{
	NavLadderVector *m_troubleLadders;
	int m_oldCount;
	const char *m_title;
public:

	CLadderTroubleReport( NavLadderVector *troubleLadders, const char *title ) : m_troubleLadders( troubleLadders ), m_title( title )
	{
		m_oldCount = m_troubleLadders->Count();
	}

	void AddLadder( CNavLadder *ladder )
	{
		if ( m_troubleLadders->HasElement( ladder ) )
			return;

		m_troubleLadders->AddToTail( ladder );
	}

	~CLadderTroubleReport()
	{
		int newCount = m_troubleLadders->Count();
		if ( newCount > m_oldCount )
		{
			Warning( "%s found %d ladders\n", m_title, newCount - m_oldCount );
		}
		else
		{
			Msg( "%s passed\n", m_title );
		}
	}
};


//--------------------------------------------------------------------------------------------------------
static void CheckForDisconnectedLadders( NavLadderVector *troubleLadders )
{
	CLadderTroubleReport troubleReport( troubleLadders, "Disconnected ladder check" );

	NavLadderVector& ladders = TheNavMesh->GetLadders();
	for ( int ladderIndex = 0; ladderIndex < ladders.Count(); ++ladderIndex )
	{
		CNavLadder *ladder = ladders[ladderIndex];

		bool isConnectedOutgoingTop = (ladder->m_topForwardArea != NULL || ladder->m_topLeftArea != NULL || ladder->m_topRightArea != NULL);
		bool isConnectedOutgoingBottom = (ladder->m_bottomArea != NULL);
		bool isConnectedIncomingTop = false;
		bool isConnectedIncomingBottom = false;

		FOR_EACH_VEC( TheNavAreas, it )
		{
			TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
			const NavLadderConnectVector *areaLadders = area->GetLadders( CNavLadder::LADDER_DOWN );
			for ( int i=0; i<areaLadders->Count(); ++i )
			{
				CNavLadder *areaLadder = (*areaLadders)[i].ladder;
				if ( areaLadder == ladder )
				{
					isConnectedIncomingTop = true;
				}
			}

			areaLadders = area->GetLadders( CNavLadder::LADDER_UP );
			for ( int i=0; i<areaLadders->Count(); ++i )
			{
				CNavLadder *areaLadder = (*areaLadders)[i].ladder;
				if ( areaLadder == ladder )
				{
					isConnectedIncomingBottom = true;
				}
			}
		}

		if ( isConnectedIncomingTop && !isConnectedOutgoingBottom )
		{
			troubleReport.AddLadder( ladder );
		}
		else if ( isConnectedIncomingBottom && !isConnectedOutgoingTop )
		{
			troubleReport.AddLadder( ladder );
		}
		else if ( !isConnectedOutgoingTop && !isConnectedOutgoingBottom )
		{
			troubleReport.AddLadder( ladder );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
// only select if at least one area has a place
static void SelectNoPlaceAreas( NavAreaCollector *troubleAreas )
{
	CTroubleReport troubleReport( troubleAreas, "Missing population check" );

	bool isAnyPlaceUsed = false;
	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
		if ( !IsAreaTestable( area ) )
			continue;

		if ( area->GetPlace() != UNDEFINED_PLACE )
		{
			isAnyPlaceUsed = true;
			break;
		}
	}

	if ( !isAnyPlaceUsed )
		return;

	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
		if ( !IsAreaTestable( area ) )
			continue;

		if ( area->GetPlace() == UNDEFINED_PLACE )
		{
			(*troubleAreas)( area );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
static void SelectMultipleConnectionsToOneArea( NavAreaCollector *troubleAreas )
{
	CTroubleReport troubleReport( troubleAreas, "Double connections check" );

	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
		if ( !IsAreaTestable( area ) )
			continue;

		NavAreaVector connectedAreas;

		for ( int dir=0; dir<NUM_DIRECTIONS; ++dir )
		{
			const NavConnectVector *connectList = area->GetAdjacentAreas( NavDirType(dir) );
			if ( connectList )
			{
				FOR_EACH_VEC( (*connectList), it )
				{
					NavConnect connect = (*connectList)[ it ];
					if ( connect.area )
					{
						TerrorNavArea *connectedArea = static_cast< TerrorNavArea * >(connect.area);
						if ( connectedAreas.HasElement( connectedArea ) )
						{
							(*troubleAreas)( area );
							(*troubleAreas)( connectedArea );
							connectedAreas.AddToTail( connectedArea );
						}
					}
				}
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
static void CheckForOverlappingLadders( NavLadderVector *troubleLadders )
{
	CLadderTroubleReport troubleReport( troubleLadders, "Overlapping ladder check" );

	const float tolerance = GenerationStepSize * 2;

	NavLadderVector& ladders = TheNavMesh->GetLadders();
	for ( int ladderIndex = 0; ladderIndex < ladders.Count(); ++ladderIndex )
	{
		CNavLadder *ladder = ladders[ladderIndex];

		for ( int otherLadderIndex = ladderIndex + 1; otherLadderIndex < ladders.Count(); ++otherLadderIndex )
		{
			CNavLadder *otherLadder = ladders[otherLadderIndex];

			if ( (ladder->m_top - otherLadder->m_top).IsLengthLessThan( tolerance ) )
			{
				if ( (ladder->m_bottom - otherLadder->m_bottom).IsLengthLessThan( tolerance ) )
				{
					troubleReport.AddLadder( ladder );
					troubleReport.AddLadder( otherLadder );
				}
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
static void CheckForNonClimbableLadders( NavLadderVector *troubleLadders )
{
	CLadderTroubleReport troubleReport( troubleLadders, "Non-climbable ladder check" );

	const float tolerance = GenerationStepSize * 2;
	Vector bloat( tolerance, tolerance, tolerance );

	NavLadderVector& ladders = TheNavMesh->GetLadders();
	for ( int ladderIndex = 0; ladderIndex < ladders.Count(); ++ladderIndex )
	{
		CNavLadder *ladder = ladders[ladderIndex];
		Extent ladderExtent;
		ladderExtent.lo = ladder->m_bottom - bloat;
		ladderExtent.hi = ladder->m_top + bloat;

		CBaseEntity *funcLadder = gEntList.FindEntityByClassnameWithin( NULL, "func_simpleladder", ladderExtent.lo, ladderExtent.hi );
		if ( !funcLadder )
		{
			CBaseEntity *funcNavBlocker = gEntList.FindEntityByClassnameWithin( NULL, "func_nav_blocker", ladderExtent.lo, ladderExtent.hi );
			if ( !funcNavBlocker )
			{
				troubleReport.AddLadder( ladder );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
// Look for areas that are smaller than 5 inches on either x or y axis.
static void SelectTinyNavAreas( NavAreaCollector *troubleAreas )
{
	CTroubleReport troubleReport( troubleAreas, "Tiny nav area check" );

	const float flSideTooShort = 1.0f;

	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
		if ( !IsAreaTestable( area ) )
			continue;

		if ( area->GetSizeX() < flSideTooShort || area->GetSizeY() < flSideTooShort )
		{
			(*troubleAreas)( area );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
static void SelectFloatingOrInterpenetratingAreas( NavAreaCollector *troubleAreas )
{
	CTroubleReport troubleReport( troubleAreas, "Floating/interpenetrating world check" );

	CUtlVector< CBaseEntity * > navBlockers;
	CBaseEntity *ent = NULL;
	while ( (ent = gEntList.FindEntityByClassname( ent, "func_nav_blocker" )) != NULL )
	{
		navBlockers.AddToTail( ent );
	}

	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
		if ( !IsAreaTestable( area ) )
			continue;

		// If something is marking the area as damaging, it's in a valid play area
		if ( area->IsDamaging() )
			continue;

		// If something is marking the area as blocked, it's in a valid play space
		if ( area->IsBlocked( TEAM_ANY ) )
			continue;

		if ( area->HasAttributes( TerrorNavArea::NAV_MOB_ONLY ) )
			continue;

		if ( area->HasAttributes( TerrorNavArea::NAV_TANK_ONLY ) )
			continue;

		Extent areaExtent;
		area->GetExtent( &areaExtent );
		bool isOverlappingNavBlocker = false;
		for ( int i=0; i<navBlockers.Count(); ++i )
		{
			Extent extent;
			extent.Init( navBlockers[i] );

			Vector bloat( 100, 100, 100 );
			extent.lo -= bloat;
			extent.hi += bloat;

			if ( areaExtent.IsOverlapping( extent ) )
			{
				isOverlappingNavBlocker = true;
				break;
			}
		}

		if ( isOverlappingNavBlocker )
			continue;

		trace_t result;

		Vector start = area->GetCenter();
		start.z += StepHeight;

		Vector end( start );
		end.z += 1000;

		Vector maxs( WalkableTraceMaxs );
		maxs.z = HalfHumanHeight - StepHeight;

		// Trace up then down, in case we're under a displacement.  Ignore props and clipbrushes - this is for "embedded in the world"
		CTraceFilterWalkableEntities filter( NULL, COLLISION_GROUP_PLAYER_MOVEMENT, WALK_THRU_DOORS | WALK_THRU_BREAKABLES );
		UTIL_TraceHull( start, end, WalkableTraceMins, maxs, MASK_SOLID_BRUSHONLY, &filter, &result );
		if ( result.startsolid )
		{
			DrawTroubleSweptHull( area, start, end, WalkableTraceMins, maxs, 255, 0, 0, 0 );
			(*troubleAreas)( area );
		}
		else
		{
			start = result.endpos;
			end.z = area->GetCenter().z + StepHeight;
			UTIL_TraceHull( start, end, WalkableTraceMins, maxs, MASK_SOLID_BRUSHONLY, &filter, &result );
			if ( result.startsolid )
			{
				DrawTroubleSweptHull( area, start, end, WalkableTraceMins, maxs, 0, 255, 0, 0 );
				(*troubleAreas)( area );
			}
			else
			{
				// Trace down, hitting all clipbrushes - this is for "floating"
				start = area->GetCenter();
				start.z += StepHeight;
				end.z = area->GetCenter().z - HumanHeight;
				UTIL_TraceHull( start, end, WalkableTraceMins, maxs, MASK_ZOMBIESOLID, &filter, &result );
				if ( result.startsolid )
				{
					DrawTroubleHull( area, start, WalkableTraceMins, maxs, 255, 0, 0, 0 );
					if ( !result.m_pEnt || result.m_pEnt->IsWorld() )
					{
						(*troubleAreas)( area );
					}
				}
				else if ( result.fraction >= 1.0f )
				{
					DrawTroubleSweptHull( area, start, end, WalkableTraceMins, maxs, 255, 0, 0, 0 );
					(*troubleAreas)( area );
				}
				else
				{
					DrawTroubleSweptHull( area, start, end, WalkableTraceMins, maxs, 0, 0, 255, 0 );
				}
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
ConVar nav_trouble_walkable_backtrace( "nav_trouble_walkable_backtrace", "0", FCVAR_CHEAT );
static void SelectAreasWithNonWalkableConnections( NavAreaCollector *troubleAreas )
{
	CTroubleReport troubleReport( troubleAreas, "Areas with non-walkable connections check" );

	CUtlVector< CBaseEntity * > navBlockers;
	CBaseEntity *ent = NULL;
	while ( (ent = gEntList.FindEntityByClassname( ent, "func_nav_blocker" )) != NULL )
	{
		navBlockers.AddToTail( ent );
	}

	// Make a list of areas that get a pass on walkability for some reason
	CUtlVector< CNavArea * > walkableAreas;
	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);

		// If something is marking the area as damaging, it's in a valid play area
		if ( area->IsDamaging() )
		{
			walkableAreas.AddToTail( area );
			continue;
		}

		// If something is marking the area as blocked, it's in a valid play space
		if ( area->IsBlocked( TEAM_ANY ) )
		{
			walkableAreas.AddToTail( area );
			continue;
		}

		Extent areaExtent;
		area->GetExtent( &areaExtent );
		bool isOverlappingNavBlocker = false;
		for ( int i=0; i<navBlockers.Count(); ++i )
		{
			Extent extent;
			extent.Init( navBlockers[i] );

			Vector bloat( 100, 100, 100 );
			extent.lo -= bloat;
			extent.hi += bloat;

			if ( areaExtent.IsOverlapping( extent ) )
			{
				isOverlappingNavBlocker = true;
				break;
			}
		}

		if ( isOverlappingNavBlocker )
		{
			walkableAreas.AddToTail( area );
			continue;
		}

		if ( area->HasAttributes( TerrorNavArea::NAV_MOB_ONLY ) || area->HasAttributes( TerrorNavArea::NAV_TANK_ONLY ) )
		{
			walkableAreas.AddToTail( area );
			continue;
		}
	}

	Vector maxs( WalkableTraceMaxs );
	maxs.z = HalfHumanHeight - StepHeight;

	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
		if ( !IsAreaTestable( area ) )
			continue;

		bool isAreaKnownWalkable = walkableAreas.HasElement( area );

		for ( int dir=0; dir<NUM_DIRECTIONS; ++dir )
		{
			const NavConnectVector *connectList = area->GetAdjacentAreas( NavDirType(dir) );
			if ( connectList )
			{
				FOR_EACH_VEC( (*connectList), it )
				{
					NavConnect connect = (*connectList)[ it ];
					if ( connect.area )
					{
						TerrorNavArea *connectedArea = static_cast< TerrorNavArea * >(connect.area);
						bool isConnectedAreaKnownWalkable = walkableAreas.HasElement( connectedArea );
						if ( isAreaKnownWalkable && isConnectedAreaKnownWalkable )
							continue;

						Vector portalCenter;
						float halfWidth;

						trace_t result;
						CTraceFilterWalkableEntities filter( NULL, COLLISION_GROUP_PLAYER_MOVEMENT, WALK_THRU_EVERYTHING );
						if ( !isAreaKnownWalkable )
						{
							Vector start = area->GetCenter();
							start.z += StepHeight;

							area->ComputePortal( connectedArea, (NavDirType)dir, &portalCenter, &halfWidth );
							Vector end = portalCenter;
							end.z += StepHeight;

							// pull the end back from the edge of the nav area
							AddDirectionVector( &end, OppositeDirection( (NavDirType)dir ), maxs.x );

							UTIL_TraceHull( start, end, WalkableTraceMins, maxs, MASK_SOLID_BRUSHONLY, &filter, &result );
							DrawTroubleSweptHull( area, start, end, WalkableTraceMins, maxs, 0, 0, 255, 0 );
							if ( result.startsolid || result.fraction < 1.0f )
							{
								(*troubleAreas)( area );
							}
							else
							{
								Vector connectedPortalCenter;
								connectedArea->ComputePortal( area, OppositeDirection( (NavDirType)dir ), &connectedPortalCenter, &halfWidth );
								if ( connectedPortalCenter.z + StepHeight < portalCenter.z )
								{
									// this is a dropdown - test farther out for railings
									start = end;
									AddDirectionVector( &end, (NavDirType)dir, HalfHumanWidth * 2 );
									UTIL_TraceHull( start, end, WalkableTraceMins, maxs, MASK_SOLID_BRUSHONLY, &filter, &result );
									DrawTroubleSweptHull( area, start, end, WalkableTraceMins, maxs, 0, 0, 255, 0 );
									if ( result.startsolid || result.fraction < 1.0f )
									{
										(*troubleAreas)( area );
									}
								}
							}
						}

						if ( !isConnectedAreaKnownWalkable && nav_trouble_walkable_backtrace.GetBool() )
						{
							Vector start = connectedArea->GetCenter();
							start.z += StepHeight;

							connectedArea->ComputePortal( area, OppositeDirection( (NavDirType)dir ), &portalCenter, &halfWidth );
							Vector end = portalCenter;
							end.z += StepHeight;

							// pull the end back from the edge of the nav area
							AddDirectionVector( &end, (NavDirType)dir, maxs.x );

							UTIL_TraceHull( start, end, WalkableTraceMins, maxs, MASK_SOLID_BRUSHONLY, &filter, &result );
							DrawTroubleSweptHull( area, start, end, WalkableTraceMins, maxs, 0, 0, 255, 0 );
							if ( result.startsolid || result.fraction < 1.0f )
							{
								(*troubleAreas)( area );
							}
						}
					}
				}
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
enum TroubleReportType
{
	NAV_TROUBLE_REPORT_ORPHANS								= 1 << 0,
	NAV_TROUBLE_REPORT_BATTLEFIELD							= 1 << 1,
	NAV_TROUBLE_REPORT_FINALE								= 1 << 2,
	NAV_TROUBLE_REPORT_CHECKPOINT							= 1 << 3,
	NAV_TROUBLE_REPORT_OVERLAPPING_AREAS					= 1 << 4,
	NAV_TROUBLE_REPORT_CORNER_TO_CORNER						= 1 << 5,
	NAV_TROUBLE_REPORT_CLIMB_UP_FROM_STAIRS					= 1 << 6,
	NAV_TROUBLE_REPORT_CONNECTION_TO_OVERLAPPING_AREA		= 1 << 7,
	NAV_TROUBLE_REPORT_LONG_HORIZONTAL_CONNECTION			= 1 << 8,
	NAV_TROUBLE_REPORT_MULTIPLE_CONNECTIONS					= 1 << 9,
	NAV_TROUBLE_REPORT_FLOATING_OR_INTERPENETRATING			= 1 << 10,
	NAV_TROUBLE_REPORT_NON_WALKABLE_CONNECTIONS				= 1 << 11,
	NAV_TROUBLE_REPORT_LADDER_DISCONNECTED					= 1 << 12,
	NAV_TROUBLE_REPORT_LADDER_OVERLAPPING					= 1 << 13,
	NAV_TROUBLE_REPORT_LADDER_NOT_CLIMBABLE					= 1 << 14,
	NAV_TROUBLE_REPORT_TOO_SMALL							= 1 << 15,
	NAV_TROUBLE_REPORT_LONG_VERTICAL_CONNECTION				= 1 << 16,
	NAV_TROUBLE_REPORT_SHORT_VERTICAL_ONE_WAY_CONNECTION	= 1 << 17,
	NAV_TROUBLE_REPORT_ALL									= ~0,
};


//--------------------------------------------------------------------------------------------------------
struct TroubleReportLookup
{
	const char *name;
	TroubleReportType reportType;	
};


//--------------------------------------------------------------------------------------------------------
static TroubleReportLookup troubleReportTable[] =
{
	{ "orphan", NAV_TROUBLE_REPORT_ORPHANS },
	{ "battlefield", NAV_TROUBLE_REPORT_BATTLEFIELD },
	{ "finale", NAV_TROUBLE_REPORT_FINALE },
	{ "checkpoint", NAV_TROUBLE_REPORT_CHECKPOINT },
	{ "overlapping_areas", NAV_TROUBLE_REPORT_OVERLAPPING_AREAS },
	{ "corner_to_corner", NAV_TROUBLE_REPORT_CORNER_TO_CORNER },
	{ "climb_up_from_stairs", NAV_TROUBLE_REPORT_CLIMB_UP_FROM_STAIRS },
	{ "connection_to_overlapping_area", NAV_TROUBLE_REPORT_CONNECTION_TO_OVERLAPPING_AREA },
	{ "long_horizontal_connections", NAV_TROUBLE_REPORT_LONG_HORIZONTAL_CONNECTION },
	{ "multiple_connections", NAV_TROUBLE_REPORT_MULTIPLE_CONNECTIONS },
	{ "floating_or_interpenetrating_areas", NAV_TROUBLE_REPORT_FLOATING_OR_INTERPENETRATING },
	{ "non_walkable_connections", NAV_TROUBLE_REPORT_NON_WALKABLE_CONNECTIONS },
	{ "ladder_disconnected", NAV_TROUBLE_REPORT_LADDER_DISCONNECTED },
	{ "ladder_overlapping", NAV_TROUBLE_REPORT_LADDER_OVERLAPPING },
	{ "ladder_not_climbable", NAV_TROUBLE_REPORT_LADDER_NOT_CLIMBABLE },
	{ "too_small", NAV_TROUBLE_REPORT_TOO_SMALL },
	{ "long_vertical_connections", NAV_TROUBLE_REPORT_LONG_VERTICAL_CONNECTION },
	{ "short_vertical_one_way_connections", NAV_TROUBLE_REPORT_SHORT_VERTICAL_ONE_WAY_CONNECTION },
	{ "all", NAV_TROUBLE_REPORT_ALL },
	{ NULL, NAV_TROUBLE_REPORT_ALL }
};


//--------------------------------------------------------------------------------------------------------
static TroubleReportType NameToTroubleReport( const char *name )
{
	for( unsigned int i=0; troubleReportTable[i].name; ++i )
	{
		if ( !Q_stricmp( troubleReportTable[i].name, name ) )
		{
			return troubleReportTable[i].reportType;
		}
	}

	return NAV_TROUBLE_REPORT_ALL;
}


//--------------------------------------------------------------------------------------------------------
static int NavTroubleReportAutoComplete( char const *partial, char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ] )
{
	if ( Q_strlen( partial ) >= COMMAND_COMPLETION_ITEM_LENGTH )
	{
		return 0;
	}

	char command[ COMMAND_COMPLETION_ITEM_LENGTH+1 ];
	Q_strncpy( command, partial, sizeof( command ) );

	// skip to start of argument
	char *partialArg = Q_strrchr( command, ' ' );
	if ( partialArg == NULL )
	{
		return 0;
	}

	// chop command from partial argument
	*partialArg = '\000';
	++partialArg;

	int partialArgLength = Q_strlen( partialArg );

	int count = 0;
	for( unsigned int i=0; troubleReportTable[i].name && count < COMMAND_COMPLETION_MAXITEMS; ++i )
	{
		if ( !Q_strnicmp( troubleReportTable[i].name, partialArg, partialArgLength ) )
		{
			// Add to the autocomplete array
			Q_snprintf( commands[ count++ ], COMMAND_COMPLETION_ITEM_LENGTH, "%s %s", command, troubleReportTable[i].name );
		}
	}

	return count;
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F_COMPLETION( nav_trouble_report, "Selects areas that may be breaking the map checklist for inspection", FCVAR_CHEAT, NavTroubleReportAutoComplete )
{
	TroubleReportType reportType  = NAV_TROUBLE_REPORT_ALL;
	if ( args.ArgC() > 1 )
	{
		reportType = NameToTroubleReport( args[1] );
	}

	CNavArea *area = TheNavMesh->GetMarkedArea();
	if ( area )
	{
		s_testNavID = area->GetID();
	}
	else
	{
		s_testNavID = 0;
	}

	NavAreaCollector troubleAreas( true );
	if ( reportType & NAV_TROUBLE_REPORT_ORPHANS ) SelectOrphanAreas( &troubleAreas );
	if ( reportType & NAV_TROUBLE_REPORT_BATTLEFIELD ) SelectOrphanBattlefieldAreas( &troubleAreas );
	if ( reportType & NAV_TROUBLE_REPORT_FINALE ) SelectOrphanFinaleAreas( &troubleAreas );
	if ( reportType & NAV_TROUBLE_REPORT_CHECKPOINT ) SelectOrphanCheckpointAreas( &troubleAreas );
	if ( reportType & NAV_TROUBLE_REPORT_OVERLAPPING_AREAS ) SelectAreasOverlappingAreas( &troubleAreas );
	if ( reportType & NAV_TROUBLE_REPORT_CORNER_TO_CORNER ) SelectCornerToCornerAreas( &troubleAreas );
	if ( reportType & NAV_TROUBLE_REPORT_CLIMB_UP_FROM_STAIRS ) SelectClimbUpFromStairs( &troubleAreas );
	if ( reportType & NAV_TROUBLE_REPORT_CONNECTION_TO_OVERLAPPING_AREA ) SelectConnectionsToOverlappingAreas( &troubleAreas );
	if ( reportType & NAV_TROUBLE_REPORT_LONG_HORIZONTAL_CONNECTION ) SelectLongHorizontalConnectionAreas( &troubleAreas );
	if ( reportType & NAV_TROUBLE_REPORT_MULTIPLE_CONNECTIONS ) SelectMultipleConnectionsToOneArea( &troubleAreas );	// area A has 2+ connections to B
	if ( reportType & NAV_TROUBLE_REPORT_FLOATING_OR_INTERPENETRATING ) SelectFloatingOrInterpenetratingAreas( &troubleAreas );
	if ( reportType & NAV_TROUBLE_REPORT_NON_WALKABLE_CONNECTIONS ) SelectAreasWithNonWalkableConnections( &troubleAreas );
	if ( reportType & NAV_TROUBLE_REPORT_LONG_VERTICAL_CONNECTION ) SelectLongVerticalConnectionAreas( &troubleAreas );
	if ( reportType & NAV_TROUBLE_REPORT_SHORT_VERTICAL_ONE_WAY_CONNECTION ) SelectShortVerticalOneWayConnectionAreas( &troubleAreas );

	NavLadderVector troubleLadders;
	if ( reportType & NAV_TROUBLE_REPORT_LADDER_DISCONNECTED ) CheckForDisconnectedLadders( &troubleLadders );
	if ( reportType & NAV_TROUBLE_REPORT_LADDER_OVERLAPPING ) CheckForOverlappingLadders( &troubleLadders ); // only care if tops and bottoms are similar height
	if ( reportType & NAV_TROUBLE_REPORT_LADDER_NOT_CLIMBABLE ) CheckForNonClimbableLadders( &troubleLadders );

	if ( reportType & NAV_TROUBLE_REPORT_TOO_SMALL ) SelectTinyNavAreas( &troubleAreas );


	// Select the trouble areas and output info
	s_testNavID = 0;
	TheNavMesh->ClearSelectedSet();

	for ( int i=0; i<troubleAreas.m_area.Count(); ++i )
	{
		TheNavMesh->AddToSelectedSet( troubleAreas.m_area[i] );
	}

	if ( TheNavMesh->GetSelecteSetSize() || troubleLadders.Count() )
	{
		Warning( "Selected %d trouble areas\n", TheNavMesh->GetSelecteSetSize() );
		if ( troubleLadders.Count() )
		{
			for ( int i=0; i<troubleLadders.Count(); ++i )
			{
				Warning( "Ladder %d isn't fully connected or overlaps another ladder\n", troubleLadders[i]->GetID() );
			}
		}
	}
	else
	{
		Msg( "No trouble areas selected\n" );
	}
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( nav_trouble_report_invalid, "Selects areas that can break game mechanics", FCVAR_CHEAT )
{
	CNavArea *area = TheNavMesh->GetMarkedArea();
	if ( area )
	{
		s_testNavID = area->GetID();
	}
	else
	{
		s_testNavID = 0;
	}

	NavAreaCollector troubleAreas( true );

	SelectOrphanAreas( &troubleAreas );
	SelectOrphanBattlefieldAreas( &troubleAreas );
	SelectOrphanFinaleAreas( &troubleAreas );
	SelectOrphanCheckpointAreas( &troubleAreas );
	SelectClimbUpFromStairs( &troubleAreas );

	// Select the trouble areas and output info
	s_testNavID = 0;
	TheNavMesh->ClearSelectedSet();

	for ( int i=0; i<troubleAreas.m_area.Count(); ++i )
	{
		TheNavMesh->AddToSelectedSet( troubleAreas.m_area[i] );
	}

	if ( TheNavMesh->GetSelecteSetSize() )
	{
		Warning( "Selected %d trouble areas\n", TheNavMesh->GetSelecteSetSize() );
	}
	else
	{
		Msg( "No trouble areas selected\n" );
	}
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( nav_trouble_report_corner_to_corner, "Selects areas that can break game mechanics", FCVAR_CHEAT )
{
	CNavArea *area = TheNavMesh->GetMarkedArea();
	if ( area )
	{
		s_testNavID = area->GetID();
	}
	else
	{
		s_testNavID = 0;
	}

	NavAreaCollector troubleAreas( true );

	SelectCornerToCornerAreas( &troubleAreas );

	// Select the trouble areas and output info
	s_testNavID = 0;
	TheNavMesh->ClearSelectedSet();

	for ( int i=0; i<troubleAreas.m_area.Count(); ++i )
	{
		TheNavMesh->AddToSelectedSet( troubleAreas.m_area[i] );
	}

	if ( TheNavMesh->GetSelecteSetSize() )
	{
		Warning( "Selected %d trouble areas\n", TheNavMesh->GetSelecteSetSize() );
	}
	else
	{
		Msg( "No trouble areas selected\n" );
	}
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( nav_trouble_report_suggestions, "Selects areas that do not have a population set, only if any area has a population", FCVAR_CHEAT )
{
	NavAreaCollector troubleAreas( true );

	SelectLargeObstructedAreas( &troubleAreas );
	SelectNoPlaceAreas( &troubleAreas ); // only select if at least one area has a place

	// Select the trouble areas and output info
	TheNavMesh->ClearSelectedSet();

	for ( int i=0; i<troubleAreas.m_area.Count(); ++i )
	{
		TheNavMesh->AddToSelectedSet( troubleAreas.m_area[i] );
	}

	if ( TheNavMesh->GetSelecteSetSize() )
	{
		Warning( "Selected %d trouble areas\n", TheNavMesh->GetSelecteSetSize() );
	}
	else
	{
		Msg( "No trouble areas selected\n" );
	}
}


//--------------------------------------------------------------------------------------------------------
