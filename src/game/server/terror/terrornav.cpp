// TerrorNav.cpp
// Terror nav areas
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "serverhooks.h"
static ServerHooks::CNamedPoint s_TerrorNavMesh_ComputeFlowDistances( "TerrorNavMesh::ComputeFlowDistances",
	ServerHooks::Type::Void, ServerHooks::Type::Address );
#include "fmtstr.h"

#include "world.h"
#include "func_break.h"
#include "func_elevator.h"
#include "doors.h"
#include "basepropdoor.h"

#include "tier0/vprof.h"
#include "tier0/tslist.h"
#include "tier1/utlhash.h"
#include "tier1/generichash.h"
#include "vstdlib/jobthread.h"
#include "collisionutils.h"

#include "nav_mesh.h"
#include "nav_node.h"
#include "nav_pathfind.h"
#include "team.h"
#include "terrornav.h"
#include "zombiemanager.h"
#include "playerspawn.h"
#include "shared_util.h"
#include "changelevel.h"
#include "escaperoute.h"
#include "checkpoint.h"
#include "bot_util.h"
#include "terrorfunctorutils.h"
#include "terrorpanels.h"
#include "playercollector.h"
#include "fogcontroller.h"
#include "terrorgamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar z_spew_areas( "z_spew_areas", "0", FCVAR_CHEAT );

ConVar ZombieShowClear( "z_show_clear", "0", FCVAR_CHEAT );
ConVar ZombieShowTraffic( "z_show_traffic", "0", FCVAR_CHEAT );
ConVar ZombieShowFlowDelta( "z_show_flow_delta", "0", FCVAR_CHEAT );
ConVar ZombieShowBottlenecks( "z_show_bottlenecks", "0", FCVAR_CHEAT );
ConVar ZombieShowDamaging( "z_show_damaging", "0", FCVAR_CHEAT );
ConVar ZombieShowEscapeRoute( "z_show_escape_route", "0", FCVAR_CHEAT );

ConVar ZombieShowPopulationDensity( "z_show_population_density", "0", FCVAR_CHEAT );

ConVar ZombieShowPotentiallyVisible( "z_show_potentially_visible", "0", FCVAR_CHEAT );
ConVar ZombieShowMutuallyVisibleSet( "z_show_mutually_visible_set", "0", FCVAR_CHEAT );
ConVar ZombieShowPotentiallyVisibleToSurvivorTeam( "z_show_potentially_visible_to_survivor_team", "0", FCVAR_CHEAT );
ConVar ZombieShowCompletelyVisibleToSurvivorTeam( "z_show_completely_visible_to_survivor_team", "0", FCVAR_CHEAT );

ConVar ZombieClearRange( "z_clear_range", "750", FCVAR_CHEAT );

ConVar ZombieClearMinTime( "z_clear_min_time", "0.2", FCVAR_CHEAT );
ConVar ZombieClearMinTimeRange( "z_clear_min_time_range", "300", FCVAR_CHEAT );
ConVar ZombieClearMaxTime( "z_clear_max_time", "5", FCVAR_CHEAT );

const float DEF_NAV_VIEW_DISTANCE = 1500.0;

ConVar NavMaxViewDistance( "nav_max_view_distance", "0", FCVAR_CHEAT, "Maximum range for precomputed nav mesh visibility (0 = default 1500 units)" );
ConVar NavUpdateVisibilityOnEdit( "nav_update_visibility_on_edit", "0", FCVAR_CHEAT, "If nonzero editing the mesh will incrementally recompue visibility" );
ConVar NavObscureRange( "nav_obscure_range", "400", FCVAR_CHEAT );
ConVar NavPotentiallyVisibleDotTolerance( "nav_potentially_visible_dot_tolerance", "0.98", FCVAR_CHEAT );

ConVar ZombieBoundarySpreadSpeed( "z_boundary_spread_speed", "200", FCVAR_CHEAT );
ConVar ZombieBoundaryMaxRange( "z_boundary_max_range", "5000", FCVAR_CHEAT );
ConVar ZombieBoundaryClearType( "z_boundary_clear_type", "1", FCVAR_CHEAT, "0 = floodfill, 1 = new creep" );

ConVar NavFogEdit( "nav_fog_edit", "0", FCVAR_CHEAT );

ConVar ZombiePopulation( "z_population", "default", FCVAR_NONE, "Default population on the current map (saved/loaded in the nav mesh)" );

ConVar NavMaxVisDeltaListLength( "nav_max_vis_delta_list_length", "64", FCVAR_CHEAT );

ConVar NavDebugFinaleArea( "nav_debug_finale_area", "0", FCVAR_CHEAT, "Show extents of finale area and selected finale center" );

// TODO: Need a way to ask the bot system things without actually being a bot
ConVar NavFlowMaxSurvivorDropHeight( "nav_flow_max_survivor_drop_height", "240", FCVAR_CHEAT, "Maximum Survivor drop-down height used during flow computation" );	// Was 200.0f, which doesn't damage Survivors at all (MSB)
ConVar NavFlowMaxSurvivorClimbHeight( "nav_flow_max_survivor_climb_height", "66", FCVAR_CHEAT, "Maximum Survivor climb-up height used during flow computation" );

ConVar nav_flood_select_tolerance( "nav_flood_select_tolerance", "0", FCVAR_CHEAT, "Allowable z distance of selectable areas from the start area." );

ConVar NavLyingDownPercent( "nav_lying_down_percent", "50", FCVAR_CHEAT, "Chance that wandering infected will be lying down in a SPAWN_LYINGDOWN area." );

ConVar director_output_population_visits( "director_output_population_visit", "0", FCVAR_CHEAT );

extern ConVar DirectorNoSpecials;

extern ConVar ZombieBackgroundLimit;
extern ConVar ZombieDebugSpawnSet;


uint32 TerrorNavArea::s_nCurrVisTestCounter = 0;

//--------------------------------------------------------------------------------------------------------

int AreaSortFunc(const TerrorNavArea::AreaBindInfo *pLeft, const TerrorNavArea::AreaBindInfo *pRight)
{
	return ( pLeft->GetArea() - pRight->GetArea() );
}

struct TerrorNavVisPair_t
{
	void SetPair( TerrorNavArea *pArea1, TerrorNavArea *pArea2 )
	{
		int iArea1 = (int)( pArea1 > pArea2 );
		int iArea2 = ( iArea1 + 1 ) % 2;
		pAreas[iArea1] = pArea1;
		pAreas[iArea2] = pArea2;
	}

	TerrorNavArea *pAreas[2];
};

class CVisPairHashFuncs
{
public:
	CVisPairHashFuncs( int ) {}

	bool operator()( const TerrorNavVisPair_t &lhs, const TerrorNavVisPair_t &rhs ) const
	{
		return ( lhs.pAreas[0] == rhs.pAreas[0] && lhs.pAreas[1] == rhs.pAreas[1] );
	}

	unsigned int operator()( const TerrorNavVisPair_t &item ) const
	{
		// The pair is ordered by area pointer, so the two 32-bit nav area IDs identify it.
		COMPILE_TIME_ASSERT( sizeof( ((TerrorNavArea*)0)->GetID() ) == 4 );
		unsigned int key[2] = { item.pAreas[0]->GetID(), item.pAreas[1]->GetID() };
		return Hash8( key );
	}
};

CUtlHash<TerrorNavVisPair_t, CVisPairHashFuncs, CVisPairHashFuncs> *g_pTerrorNavVisPairHash;


//--------------------------------------------------------------------------------------------------------
TerrorNavArea::TerrorNavArea( void )
{
	m_spawnAttributes = 0;
	m_spawnCount = 0;
	m_hScriptInstance = NULL;
	m_terrorMark = 0;
	m_fogPlace = UNDEFINED_PLACE;

	m_isCleared = 0;
	m_clearedTimer.Invalidate();
	m_isInActiveSet = 0;
	m_potentialSurvivorVisibility = 0;
	m_completeSurvivorVisibility = 0;
	m_pInheritVisibilityFrom = NULL;
	m_isInheritedFrom = false;
	m_nVisTestCounter = 0;

	for( int i=0; i<NUM_FLOW_TYPES; ++i )
	{
		m_flowDistance[i] = 0.0f;
	}
}


//--------------------------------------------------------------------------------------------------------
TerrorNavArea::~TerrorNavArea()
{
	ReleaseScriptInstance();

	if ( TheDirector )
	{
		TheDirector->OnNavAreaRemoved( this );
	}

	if ( TheZombieManager )
	{
		TheZombieManager->OnNavAreaRemoved( this );
	}
}


//--------------------------------------------------------------------------------------------------------
bool TerrorNavArea::IsAbleToMergeWith( CNavArea *other ) const
{
	TerrorNavArea *terrorOther = static_cast< TerrorNavArea * >(other);
	if ( (m_spawnAttributes & SPAWN_SAVED_ATTRIBUTES) != (terrorOther->m_spawnAttributes & SPAWN_SAVED_ATTRIBUTES) )
		return false;

	if ( ( m_attributeFlags & NAV_PLAYERCLIP ) != ( terrorOther->m_attributeFlags & NAV_PLAYERCLIP ) )
		return false;

	return CNavArea::IsAbleToMergeWith( other );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when map is initially loaded
 */
void TerrorNavArea::OnServerActivate( void )
{
	CNavArea::OnServerActivate();
}


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked for each area when the round restarts
 */
void TerrorNavArea::OnRoundRestart( void )
{
	CNavArea::OnRoundRestart();

	//
	// Defaults
	//

	// NOTE: don't reset m_spawnCount here, as TerrorNavMesh will recompute it

	m_terrorMark = 0;

	m_isInActiveSet = 0;
	m_potentialSurvivorVisibility = 0;
	m_completeSurvivorVisibility = 0;
	m_isCleared = 0;
	m_clearedTimer.Invalidate();
	m_notClearedTimer.Start();
}


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked for each area when the round restarts, but before entities are deleted and recreated
 */
void TerrorNavArea::OnRoundRestartPreEntity( void )
{
	if ( !TheDirector->IsMapRestart() )
		return;

	if ( !TheDirector->IsInTransition() )
	{
		if ( HasAttributes( TerrorNavArea::NAV_TANK_ONLY ) )
		{
			UTIL_LogPrintf( "OnRoundRestartPreEntity: Area %d removing NAV_TANK_ONLY\n", GetID() );
			RemoveAttributes( TerrorNavArea::NAV_TANK_ONLY );
		}

		if ( HasAttributes( TerrorNavArea::NAV_MOB_ONLY ) )
		{
			UTIL_LogPrintf( "OnRoundRestartPreEntity: Area %d removing NAV_MOB_ONLY\n", GetID() );
			RemoveAttributes( TerrorNavArea::NAV_MOB_ONLY );
		}
	}

	if ( HasSpawnAttributes( SPAWN_DOOR ) )
	{
		RemoveSpawnAttributes( SPAWN_DOOR );
	}
}


//--------------------------------------------------------------------------------------------------------
void TerrorNavArea::InheritAttributes( CNavArea *firstArea, CNavArea *secondArea )
{
	TerrorNavArea *first = static_cast< TerrorNavArea * >(firstArea);
	TerrorNavArea *second = static_cast< TerrorNavArea * >(secondArea);

	CNavArea::InheritAttributes( first, second );

	if ( first && second )
	{
		m_spawnAttributes = first->m_spawnAttributes | second->m_spawnAttributes;

		// if both areas have the same place, the new area inherits it
		if ( first->GetFogPlace() == second->GetFogPlace() )
		{
			SetFogPlace( first->GetFogPlace() );
		}
		else if ( first->GetFogPlace() == UNDEFINED_PLACE )
		{
			SetFogPlace( second->GetFogPlace() );
		}
		else if ( second->GetFogPlace() == UNDEFINED_PLACE )
		{
			SetFogPlace( first->GetFogPlace() );
		}
		else
		{
			// both have valid, but different places - pick on at random
			if ( RandomInt( 0, 100 ) < 50 )
				SetFogPlace( first->GetFogPlace() );
			else
				SetFogPlace( second->GetFogPlace() );
		}
	}
	else if ( first )
	{
		m_spawnAttributes = m_spawnAttributes | first->m_spawnAttributes;

		if ( GetFogPlace() == UNDEFINED_PLACE )
		{
			SetFogPlace( first->GetFogPlace() );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when player enters this area
 */
void TerrorNavArea::OnEnter( CBaseCombatCharacter *who, CNavArea *baseAreaJustLeft )
{
	if ( who == NULL )
		return;

	CTerrorPlayer *player = ToTerrorPlayer( who );
	TerrorNavArea *areaJustLeft = (TerrorNavArea *)baseAreaJustLeft;

	if ( !who->IsAlive() || who->IsGhost() )
		return;

	// emit event when entering a checkpoint
	if ( areaJustLeft == NULL || !areaJustLeft->HasSpawnAttributes( SPAWN_CHECKPOINT ) )
	{
		if ( HasSpawnAttributes( SPAWN_CHECKPOINT ) )
		{
			MEM_ALLOC_CREDIT();
			bool isMissionStartCheckpoint = false;
			const Checkpoint *checkpoint = TheTerrorNavMesh()->GetCheckpoint( GetCenter() );
			if ( checkpoint )
			{
				if ( !checkpoint->IsOutwardFacing() )
				{
					if ( TheDirector->GetMapNumber() == 0 )
					{
						isMissionStartCheckpoint = true;
					}
				}
			}

			if ( isMissionStartCheckpoint )
			{
				if ( player )
				{
					IGameEvent *event = gameeventmanager->CreateEvent( "player_entered_start_area" );
					if ( event )
					{
						event->SetInt( "userid", player->GetUserID() );
						gameeventmanager->FireEvent( event );
					}
				}
			}
			else
			{
				// Find the nearest checkpoint door within 25 feet, that must be the door I passed through. 
				static CGameString doorStr( "prop_door_rotating_checkpoint" );
				CBaseEntity *pCheckpointDoor = gEntList.FindEntityByClassnameNearestFast( doorStr, who->GetAbsOrigin(), 300.0f );

				if ( pCheckpointDoor )	// can be farther away if we're being respawned in the checkpoint, and we don't need the event then
				{
					IGameEvent *event = gameeventmanager->CreateEvent( "player_entered_checkpoint" );
					if ( event )
					{
						if ( player )
							event->SetInt( "userid", player->GetUserID() );
						else
							event->SetInt( "entityid", who->entindex() );

						event->SetInt( "door", pCheckpointDoor->entindex() );

						event->SetInt( "area", GetID() );

						event->SetString( "doorname", pCheckpointDoor->GetEntityName().ToCStr() );

						gameeventmanager->FireEvent( event );
					}
				}
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when player leaves this area
 */
void TerrorNavArea::OnExit( CBaseCombatCharacter *who, CNavArea *baseAreaJustEntered )
{
	if ( who == NULL )
		return;

	CTerrorPlayer *player = ToTerrorPlayer( who );
	TerrorNavArea *areaJustEntered = (TerrorNavArea *)baseAreaJustEntered;

	if ( HasSpawnAttributes( SPAWN_CHECKPOINT ) )
	{
		// emit event when leaving a checkpoint
		if ( areaJustEntered == NULL || !areaJustEntered->HasSpawnAttributes( SPAWN_CHECKPOINT ) )
		{
			MEM_ALLOC_CREDIT();
			IGameEvent *event = gameeventmanager->CreateEvent( "player_left_checkpoint" );
			if ( event )
			{
				if ( player )
					event->SetInt( "userid", player->GetUserID() );
				else
					event->SetInt( "entityid", who->entindex() );

				event->SetInt( "area", GetID() );

				gameeventmanager->FireEvent( event );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when given area is going away
 */
void TerrorNavArea::OnDestroyNotify( CNavArea *dead )
{
	CNavArea::OnDestroyNotify( dead );
	
	if ( TheNavMesh->IsGenerating() )
	{
		return;
	}

	// remove it from our visible list
	AreaBindInfo info( (TerrorNavArea *)dead, NOT_VISIBLE );
	
	m_potentiallyVisibleAreas.FindAndRemove( info );
	if ( m_pInheritVisibilityFrom == dead )
		m_pInheritVisibilityFrom = NULL;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when given area has just been added to the mesh in edit mode
 */
void TerrorNavArea::OnEditCreateNotify( CNavArea *newArea )
{
	if ( TheNavMesh->IsGenerating() )
	{
		return;
	}

	// recompute visibility
	if ( NavUpdateVisibilityOnEdit.GetBool() )
	{
		if ( newArea == this)
		{
			// analyze us
			CustomAnalysis();
			m_potentiallyVisibleAreas.Sort( &AreaSortFunc );
		}
		else
		{
			// a new area was added - update my visibility list
			TerrorNavArea *area = (TerrorNavArea *)newArea;

			VisibilityType vis = ComputeVisibility( area, false );

			if ( vis != NOT_VISIBLE )
			{
				AreaBindInfo info( area, vis );
				m_potentiallyVisibleAreas.AddToTail( info );
				m_potentiallyVisibleAreas.Sort( &AreaSortFunc );
			}		
		}
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return true if wandering Infected should be populated here
 */
bool TerrorNavArea::IsValidForWanderingPopulation( void ) const
{
	// don't spawn in crouch or jump areas or they'll be stuck
	if ( GetAttributes() & (NAV_MESH_CROUCH | NAV_MESH_JUMP) )
	{
		return false;
	}

	// don't spawn in blocked areas
	if ( IsBlocked( TEAM_ZOMBIE ) )
	{
		return false;
	}

	// don't spawn in "empty" or checkpoint areas, or areas inaccessible to Survivors
	if ( HasSpawnAttributes( SPAWN_EMPTY | SPAWN_CHECKPOINT | SPAWN_PLAYER_START | SPAWN_RESCUE_CLOSET ) || GetFlowDistance( TerrorNavArea::INCREASING_AWAY_FROM_START ) < 0.0f )
	{
		return false;
	}

	if ( HasAttributes( NAV_TANK_ONLY | NAV_MOB_ONLY ) )
	{
		// these areas may be inside of walls - don't use
		return false;
	}

	return true;
}



//--------------------------------------------------------------------------------------------------------
/**
 * Update area population by recycling dead or unused zombies
 */
void TerrorNavArea::MaintainWanderingPopulation( void )
{
	if ( director_output_population_visits.GetBool() )
	{
		static int frameCounted;
		static int frameCount;
		if ( frameCounted != gpGlobals->framecount )
		{
			if ( frameCount )
			{
				Msg( "MWP %d: %d\n", frameCounted, frameCount );
			}
			frameCount = 1;
			frameCounted = gpGlobals->framecount;
		}
		else
		{
			frameCount++;
		}
	}

	if ( !TheDirector->AreWanderersAllowed() )
	{
		// don't add any additional wanderers if the team was already stressed out
		m_spawnCount = 0;
		return;
	}

	if ( m_spawnCount <= 0 || TheDirector->IsBackgroundMap() )
	{
		// nothing to do
		return;
	}

	if ( CTerrorGameRules::IsSurvivalMode() )
	{
		// No wanderers in survival mode
		return;
	}

	if ( TheDirector->IsFinale() ||
		 !IsSpawningAllowed() ||
		 IsPotentiallyVisibleToSurvivorTeam() )
	{
		if ( ZombieDebug.GetBool() )
		{
			NDebugOverlay::Cross3D( GetCenter(), 5.0f, 255, 0, 0, true, 15.0f );

			char reason[8];
			int i = 0;

			if ( TheDirector->IsFinale() )
			{
				reason[ i++ ] = 'F';
			}

			if ( !IsSpawningAllowed() )
			{
				reason[ i++ ] = 'N';
			}

			if ( IsPotentiallyVisibleToSurvivorTeam() )
			{
				reason[ i++ ] = 'V';
			}

			reason[i] = '\000';

			NDebugOverlay::Text( GetCenter(), reason, false, 15.0f );
		}

		return;
	}

	// populate the area
	int limit = TheDirector->GetCommonInfectedLimit();
	while( m_spawnCount && TheDirector->GetTacticalServices()->GetCommonInfectedCount() < limit )
	{
		const Vector spot = FindRandomSpot();

		// can a survivor see us?
		if ( TheDirector->GetTacticalServices()->IsVisibleToTeam( spot + Vector( 0, 0, 1.0f ), TEAM_SURVIVOR, VMT_DISREGARD_LIGHT, 0, this ) ||
			 TheDirector->GetTacticalServices()->IsVisibleToTeam( spot + Vector( 0, 0, HalfHumanHeight ), TEAM_SURVIVOR, VMT_DISREGARD_LIGHT, 0, this ) ||
			 TheDirector->GetTacticalServices()->IsVisibleToTeam( spot + Vector( 0, 0, 0.8f * HumanHeight ), TEAM_SURVIVOR, VMT_DISREGARD_LIGHT, 0, this ) )
		{
			if( !TheDirector->IsLocationFoggedToSurvivors( spot ) )
			{
				// this area is visible to the Survivors - clear it, thus preventing further spawns
				MarkAreaCleared();

				if ( ZombieDebug.GetBool() )
				{
					NDebugOverlay::Cross3D( spot, 5.0f, 0, 255, 255, true, 15.0f );
				}

				return;
			}
		}

		CBaseCombatCharacter *zombie = TheZombieManager->SpawnCommonZombie( this, spot, ZombieManager::DIRECTIVE_NONE );

		if ( zombie )
		{
			--m_spawnCount;
		}
		else
		{
			// it likely that an object is blocking this area - move the zombie to
			// an adjacent area

			// build set of valid adjacent areas
			CUtlVector< TerrorNavArea * > adjAreaSet;		
			for( int dir=0; dir<NUM_DIRECTIONS; ++dir )
			{
				for( int c=0; c<GetAdjacentCount( (NavDirType)dir ); ++c )
				{
					TerrorNavArea *area = (TerrorNavArea *)GetAdjacentArea( (NavDirType)dir, c );

					if ( area->IsValidForWanderingPopulation() )
					{
						adjAreaSet.AddToTail( area );
					}
				}
			}

			if ( adjAreaSet.Count() > 0 )
			{
				TerrorNavArea *toArea = adjAreaSet[ RandomInt( 0, adjAreaSet.Count()-1 ) ];

				// "move" virtual zombie to adjacent area
				toArea->AddSpawnCount( 1 );
				--m_spawnCount;

				if ( ZombieDebug.GetBool() )
				{
					NDebugOverlay::HorzArrow( GetCenter(), toArea->GetCenter(), 5.0f, 255, 0, 0, 255, true, 15.0f );
				}
			}

			// try again when Survivor next crosses nav area boundary
			break;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when the area enters the "active set" of the given Survivor
 */
void TerrorNavArea::OnEnterActiveSet( SurvivorCharacterType who )
{
	if ( m_isInActiveSet == 0 )
	{
		// just entered a Survivor's AAS after being outside of everyone's AAS
		if ( m_spawnCount )
		{
			gm_wanderingPopulationRequests.AddToTail( this );
		}

		if ( !HasSpawnAttributes( SPAWN_PLAYER_START | SPAWN_CHECKPOINT | SPAWN_EMPTY | SPAWN_RESCUE_CLOSET ) &&
			 HasSpawnAttributes( SPAWN_THREAT ) )
		{
			// tell the Director to put something scary here
			if ( TheDirector->OnThreatEncountered( this ) )
			{
				RemoveSpawnAttributes( SPAWN_THREAT );
			}
		}
	}

	// set this Survivor's flag
	m_isInActiveSet |= ( 1 << who );
}

//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when the area leaves the "active set" of the given Survivor
 */
void TerrorNavArea::OnLeaveActiveSet( SurvivorCharacterType who )
{
	m_isInActiveSet &= ~( 1 << who );

	// if flags are all zero, we just left everyone's AAS
	if ( m_isInActiveSet == 0 )
	{
		if ( TheZombieManager )
		{
			TheZombieManager->OnNavAreaVacated( this );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return a random spot in this area
 */
Vector TerrorNavArea::FindRandomSpot( void ) const
{
	const float margin = 25.0f;
	Vector spot;
	
	if (GetSizeX() < 2.0f * margin || GetSizeY() < 2.0f * margin)
	{
		spot = GetCenter();
		spot.z += 10.0f;
	}
	else
	{
		spot.x = GetCorner( NORTH_WEST ).x + margin + RandomFloat( 0.0f, GetSizeX() - 2.0f * margin );
		spot.y = GetCorner( NORTH_WEST ).y + margin + RandomFloat( 0.0f, GetSizeY() - 2.0f * margin );
		spot.z = GetZ( spot.x, spot.y ) + 10.0f;
	}
	
	return spot;
}



//--------------------------------------------------------------------------------------------------------
void TerrorNavArea::Draw( void ) const
{
#ifndef SWDS
	if ( NavFogEdit.GetBool() )
	{
		DrawFog( vec3_origin, false );
		return;
	}

	if (ZombieNavDebug.GetBool() == false)
	{
		// extend		
		CNavArea::Draw();

		return;
	}
#endif
}


//--------------------------------------------------------------------------------------------------------
void TerrorNavArea::DrawSelectedSet( const Vector &shift ) const
{
#ifndef SWDS
	if ( NavFogEdit.GetBool() )
	{
		DrawFog( shift, true );
	}
	else
	{
		CNavArea::DrawSelectedSet( shift );
	}
#endif

}


//--------------------------------------------------------------------------------------------------------
void TerrorNavArea::DrawFog( const Vector &shift, bool asSelectedSet ) const
{
#ifndef SWDS
	NavEditColor color;
	if ( GetFogPlace() == UNDEFINED_PLACE )
	{
		color = NavNoPlaceColor;
	}
	else if ( TheTerrorNavMesh()->GetEditFogPlace() == GetFogPlace() )
	{
		color = NavSamePlaceColor;
	}
	else
	{
		color = NavDifferentPlaceColor;
	}

	Vector nw, ne, sw, se;
	float inset = 0.2f;

	nw = GetCorner( NORTH_WEST );
	ne = GetCorner( NORTH_EAST );
	sw = GetCorner( SOUTH_WEST );
	se = GetCorner( SOUTH_EAST );

	if ( !asSelectedSet )
	{
		/*
		bool isInSelectedSet = TheNavMesh->IsInSelectedSet( this );
		if ( isInSelectedSet )
		{
			// No need to double-draw?
			return;
		}
		*/

		if ( TheNavMesh->GetSelectedArea() == this )
		{
			const char *text = TheTerrorNavMesh()->FogPlaceToName( GetFogPlace() );
			if ( !text )
			{
				text = "";
				if ( GetFogPlace() != UNDEFINED_PLACE )
				{
					text = "INVALID";
					color = NavNoPlaceColor;
				}
			}
			NDebugOverlay::Text( GetCenter() + Vector( 0, 0, 16), text, true, NDEBUG_PERSIST_TILL_NEXT_SERVER );
		}
	}
	else
	{
		nw += shift;
		ne += shift;
		sw += shift;
		se += shift;

		NavDrawFilledTriangle( nw, se, ne, color, true );
		NavDrawFilledTriangle( se, nw, sw, color, true );

		return;
	}

	nw.x += inset;
	nw.y += inset;
	ne.x -= inset;
	ne.y += inset;
	sw.x += inset;
	sw.y -= inset;
	se.x -= inset;
	se.y -= inset;

	NavDrawLine( nw, ne, color );
	NavDrawLine( ne, se, color );
	NavDrawLine( se, sw, color );
	NavDrawLine( sw, nw, color );

	if ( TheNavMesh->GetSelectedArea() == this )
	{
		inset = 2.0f;
		nw.x += inset;
		nw.y += inset;
		ne.x -= inset;
		ne.y += inset;
		sw.x += inset;
		sw.y -= inset;
		se.x -= inset;
		se.y -= inset;

		NavDrawLine( nw, ne, NavSelectedColor );
		NavDrawLine( ne, se, NavSelectedColor );
		NavDrawLine( se, sw, NavSelectedColor );
		NavDrawLine( sw, nw, NavSelectedColor );
	}
#endif
}


//--------------------------------------------------------------------------------------------------------
void TerrorNavArea::DrawSpawn( void ) const
{
#ifndef SWDS
	if ( ZombieShowFlowDelta.GetBool() )
	{
		DrawFlowDelta();
	}

	// Only DrawSpawn on the selected area with z_debug 1.
	if ( ZombieDebug.GetInt() < 2 && !( ZombieDebug.GetBool() && this == TheNavMesh->GetSelectedArea() ) )
		return;

	bool ignoreLOS = ( ZombieDebug.GetInt() < 3 );

	const float deltaT = NDEBUG_PERSIST_TILL_NEXT_SERVER;
	int r, g, b;
	
	// list all attributes of area we are pointing at
	if (TheTerrorNavMesh()->GetEditArea() == this)
	{
		char buffer[256];

		buffer[0] = '\000';

		if (HasSpawnAttributes( SPAWN_EMPTY ))
		{
			strcat( buffer, " EMPTY" );
		}

		if (HasSpawnAttributes( SPAWN_STOP_SCAN ))
		{
			strcat( buffer, " STOP_SCAN" );
		}

		if (HasSpawnAttributes( SPAWN_FINALE ))
		{
			strcat( buffer, " FINALE" );
		}

		if (HasSpawnAttributes( SPAWN_BATTLEFIELD ))
		{
			strcat( buffer, " BATTLEFIELD" );
		}

		if (HasSpawnAttributes( SPAWN_BATTLESTATION ))
		{
			strcat( buffer, " BATTLESTATION" );
		}

		if (HasSpawnAttributes( SPAWN_NO_MOBS ))
		{
			strcat( buffer, " NO_MOBS" );
		}

		if (HasSpawnAttributes( SPAWN_RESCUE_VEHICLE ))
		{
			strcat( buffer, " RESCUE_VEHICLE" );
		}

		if (HasSpawnAttributes( SPAWN_PLAYER_START ))
		{
			strcat( buffer, " PLAYER_START" );
		}

		if (HasSpawnAttributes( SPAWN_IGNORE_VISIBILITY ))
		{
			strcat( buffer, " IGNORE_VISIBILITY" );
		}

		if (HasSpawnAttributes( SPAWN_NOT_CLEARABLE ))
		{
			strcat( buffer, " NOT_CLEARABLE" );
		}

		if (HasSpawnAttributes( SPAWN_CHECKPOINT ))
		{
			strcat( buffer, " CHECKPOINT" );
		}

		if (HasSpawnAttributes( SPAWN_OBSCURED ))
		{
			strcat( buffer, " OBSCURED" );
		}

		if (HasSpawnAttributes( SPAWN_THREAT ))
		{
			strcat( buffer, " THREAT" );
		}

		if (HasSpawnAttributes( SPAWN_NOTHREAT ))
		{
			strcat( buffer, " NOTHREAT" );
		}

		if (HasSpawnAttributes( SPAWN_LYINGDOWN ))
		{
			strcat( buffer, " LYINGDOWN" );
		}

		if ( HasSpawnAttributes( SPAWN_RESCUE_CLOSET ) )
		{
			strcat( buffer, " RESCUE_CLOSET" );
		}

		if ( HasSpawnAttributes( SPAWN_ESCAPE_ROUTE ) )
		{
			strcat( buffer, " ESCAPE_ROUTE" );
		}

		if ( HasAttributes( NAV_TANK_ONLY ) )
		{
			strcat( buffer, " TANK_ONLY" );
		}

		if ( HasAttributes( NAV_MOB_ONLY ) )
		{
			strcat( buffer, " MOB_ONLY" );
		}

		if ( HasSpawnAttributes( SPAWN_DOOR ) )
		{
			CBaseEntity *door = GetDoor();
			if ( door )
			{
				strcat( buffer, " DOOR" );
			}
			else
			{
				strcat( buffer, " DESTROYED_DOOR" );
			}
		}

		NDebugOverlay::Text( GetCenter() + Vector( 0, 0, 25 ), buffer, !ignoreLOS, deltaT );
	}

	Vector nw = GetCorner( NORTH_WEST );
	Vector ne = GetCorner( NORTH_EAST );
	Vector sw = GetCorner( SOUTH_WEST );
	Vector se = GetCorner( SOUTH_EAST );

	if ( ZombieShowBottlenecks.GetBool() )
	{
		if ( IsBottleneck() )
		{
			r = 255, g = 0, b = 0;

			NDebugOverlay::Triangle( nw, se, ne, r, g, b, 128, ignoreLOS, deltaT );
			NDebugOverlay::Triangle( se, nw, sw, r, g, b, 128, ignoreLOS, deltaT );
		}

		return;
	}

	if ( ZombieShowDamaging.GetBool() )
	{
		if ( IsDamaging() )
		{
			r = 255, g = 0, b = 0;

			NDebugOverlay::Triangle( nw, se, ne, r, g, b, 128, ignoreLOS, deltaT );
			NDebugOverlay::Triangle( se, nw, sw, r, g, b, 128, ignoreLOS, deltaT );
		}

		return;
	}

	if ( ZombieShowPopulationDensity.GetBool() )
	{
		int density = ( GetSpawnAttributes() >> 17 ) & 0x3;

		switch( density )
		{
		default:
		case 0:	r = 0; g = 50; b = 0;		break;
		case 1:	r = 255; g = 255; b = 0;	break;
		case 2:	r = 255; g = 0; b = 0;		break;
		case 3:	r = 255; g = 0; b = 100;	break;
		}
		NDebugOverlay::Triangle( nw, se, ne, r, g, b, 15, ignoreLOS, deltaT );
		NDebugOverlay::Triangle( se, nw, sw, r, g, b, 15, ignoreLOS, deltaT );

		if ( m_spawnCount )
		{
			char str[80];
			Q_snprintf( str, sizeof(str), "%d", m_spawnCount );
			NDebugOverlay::Text( GetCenter(), str, !ignoreLOS, deltaT );
		}

		return;
	}

	// display navigation attributes
	if ( HasAttributes( NAV_TANK_ONLY ) )
	{
		r = 0, g = 150, b = 0;

		NDebugOverlay::Triangle( nw, se, ne, r, g, b, 128, ignoreLOS, deltaT );
		NDebugOverlay::Triangle( se, nw, sw, r, g, b, 128, ignoreLOS, deltaT );
	}
	else if ( HasAttributes( NAV_MOB_ONLY ) )
	{
		r = 150, g = 150, b = 0;

		NDebugOverlay::Triangle( nw, se, ne, r, g, b, 128, ignoreLOS, deltaT );
		NDebugOverlay::Triangle( se, nw, sw, r, g, b, 128, ignoreLOS, deltaT );
	}

/*	
	if (!IsEnabled())
	{
		r = 200; g = 0; b = 0;
		NDebugOverlay::Line( nw, se, r, g, b, true, deltaT );
		NDebugOverlay::Line( ne, sw, r, g, b, true, deltaT );
	}
*/

	if ( ZombieShowFlowDistance.GetBool() )
	{
		char str[80];
		Q_snprintf( str, sizeof(str), "Flow: %3.0f / %3.0f", m_flowDistance[ INCREASING_TOWARD_GOAL ], m_flowDistance[ INCREASING_AWAY_FROM_START ] );
		NDebugOverlay::Text( GetCenter() + Vector( 0, 0, 10 ), str, !ignoreLOS, deltaT );
	}

	// fill in area	
	if ( ZombieShowMutuallyVisibleSet.GetBool() )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavMesh->GetMarkedArea();

		if (area)
		{
			if (area->ComputeVisibility( this, false ) != NOT_VISIBLE &&
				this->ComputeVisibility( area, false ) != NOT_VISIBLE )
			{
				r = 255; g = 0; b = 255;
				NDebugOverlay::Triangle( nw, se, ne, r, g, b, 50, ignoreLOS, deltaT );
				NDebugOverlay::Triangle( se, nw, sw, r, g, b, 50, ignoreLOS, deltaT );
			}
		}
	}
	else if ( ZombieShowPotentiallyVisible.GetBool() )
	{
		CCSPlayer *player = (CCSPlayer *)UTIL_GetClosestPlayer( GetCenter(), TEAM_SURVIVOR );
		if ( player && player->GetLastKnownArea() )
		{
			TerrorNavArea *eyepointArea = (TerrorNavArea *)player->GetLastKnownArea();

			r = 200; g = 100; b = 100;

			if ( eyepointArea->IsCompletelyVisible( this ) )
			{
				r = 100; g = 100; b = 200;
				NDebugOverlay::Triangle( nw, se, ne, r, g, b, 150, ignoreLOS, deltaT );
				NDebugOverlay::Triangle( se, nw, sw, r, g, b, 150, ignoreLOS, deltaT );
			}
			else if ( eyepointArea->IsPotentiallyVisible( this ) && ZombieShowPotentiallyVisible.GetInt() == 1 )
			{
				r = 100; g = 200; b = 100;
				NDebugOverlay::Triangle( nw, se, ne, r, g, b, 150, ignoreLOS, deltaT );
				NDebugOverlay::Triangle( se, nw, sw, r, g, b, 150, ignoreLOS, deltaT );
			}
		}
	}
	else if ( ZombieShowPotentiallyVisibleToSurvivorTeam.GetBool() )
	{
		if ( IsPotentiallyVisibleToSurvivorTeam() )
		{
			r = 100; g = 200; b = 100;
			NDebugOverlay::Triangle( nw, se, ne, r, g, b, 150, ignoreLOS, deltaT );
			NDebugOverlay::Triangle( se, nw, sw, r, g, b, 150, ignoreLOS, deltaT );
		}
	}
	else if ( ZombieShowCompletelyVisibleToSurvivorTeam.GetBool() )
	{
		if ( IsCompletelyVisibleToSurvivorTeam() )
		{
			r = 100; g = 200; b = 100;
			NDebugOverlay::Triangle( nw, se, ne, r, g, b, 150, ignoreLOS, deltaT );
			NDebugOverlay::Triangle( se, nw, sw, r, g, b, 150, ignoreLOS, deltaT );
		}
	}
	else if ( ZombieShowClear.GetBool() )
	{
		if ( IsCleared() )
		{
			const float awhile = 10.0f;
			if ( GetTimeSinceCleared() > awhile )
			{
				r = 255; 
				g = 100;
			}
			else
			{
				float t = GetTimeSinceCleared()/awhile;
				r = 100 + 155 * t;
				g = 255 - 155 * t;
			}
			b = 100;

			NDebugOverlay::Triangle( nw, se, ne, r, g, b, 50, ignoreLOS, deltaT );
			NDebugOverlay::Triangle( se, nw, sw, r, g, b, 50, ignoreLOS, deltaT );
		}
	}
	if ( ZombieShowEscapeRoute.GetBool() )
	{
		if ( HasSpawnAttributes( SPAWN_ESCAPE_ROUTE ) )
		{
			r = 50; g = 50; b = 250;
			NDebugOverlay::Triangle( nw, se, ne, r, g, b, 50, ignoreLOS, deltaT );
			NDebugOverlay::Triangle( se, nw, sw, r, g, b, 50, ignoreLOS, deltaT );
		}
	}
	else if (HasSpawnAttributes( SPAWN_THREAT | SPAWN_NOTHREAT | SPAWN_OBSCURED | SPAWN_FINALE | SPAWN_BATTLEFIELD | SPAWN_BATTLESTATION | SPAWN_NO_MOBS | SPAWN_RESCUE_VEHICLE | SPAWN_STOP_SCAN | SPAWN_EMPTY | SPAWN_PLAYER_START | SPAWN_CHECKPOINT ))
	{
		if (HasSpawnAttributes( SPAWN_STOP_SCAN ))
		{
			r = 75; g = 0; b = 0;
		}
		else if (HasSpawnAttributes( SPAWN_BATTLESTATION ))
		{
			r = 0; g = 255; b = 0;
		}
		else if (HasSpawnAttributes( SPAWN_PLAYER_START | SPAWN_THREAT ))
		{
			r = 200; g = 0; b = 200;
		}
		else if (HasSpawnAttributes( SPAWN_NOTHREAT ))
		{
			r = 255; g = 105; b = 180;
		}
		else if (HasSpawnAttributes( SPAWN_CHECKPOINT | SPAWN_RESCUE_VEHICLE ))
		{
			r = 0; g = 200; b = 200;
		}
		else if (HasSpawnAttributes( SPAWN_NO_MOBS ))
		{
			r = 100; g = 100; b = 200;
		}
		else if (HasSpawnAttributes( SPAWN_FINALE | SPAWN_BATTLEFIELD ))
		{
			r = 100; g = 200; b = 200;
		}
		else if (HasSpawnAttributes( SPAWN_OBSCURED ))
		{
			r = 200; g = 100; b = 100;
		}
		else // SPAWN_EMPTY
		{
			r = 100; g = 75; b = 0;
		}

		NDebugOverlay::Triangle( nw, se, ne, r, g, b, 50, ignoreLOS, deltaT );
		NDebugOverlay::Triangle( se, nw, sw, r, g, b, 50, ignoreLOS, deltaT );

		if ( this == TheTerrorNavMesh()->GetRescueVehicleArea() )
		{
			NDebugOverlay::VertArrow( GetCenter() + Vector( 0, 0, 100.0f ), GetCenter(), 5.0f, 0, 255, 0, 255, ignoreLOS, deltaT );
		}
	}
	else if (HasSpawnAttributes( 0xFFFF ))
	{
		// to warn us something is flagged here
		r = 50; g = 50; b = 75;
		NDebugOverlay::Triangle( nw, se, ne, r, g, b, 50, ignoreLOS, deltaT );
		NDebugOverlay::Triangle( se, nw, sw, r, g, b, 50, ignoreLOS, deltaT );
	}

	
	// outline the area
	if ( m_spawnCount == 0 )
	{
		r = 100; g = 75; b = 0;
	}
	else
	{
		r = 200; g = 150; b = 0;
		
		char str[80];
		Q_snprintf( str, sizeof(str), "%d", m_spawnCount );
		NDebugOverlay::Text( GetCenter(), str, !ignoreLOS, deltaT );
	}

	// Debug player counts
	if ( ZombieShowTraffic.GetBool() )
	{
		if ( GetPlayerCount( TEAM_SURVIVOR ) || GetPlayerCount( TEAM_ZOMBIE ) )
		{
			r = 255; g = 0; b = 0;

			char str[80];
			Q_snprintf( str, sizeof(str), "S(%d) Z(%d)", GetPlayerCount( TEAM_SURVIVOR ), GetPlayerCount( TEAM_ZOMBIE ) );
			NDebugOverlay::Text( GetCenter(), str, !ignoreLOS, deltaT );
		}
	}

	NDebugOverlay::Line( nw, ne, r, g, b, ignoreLOS, deltaT );
	NDebugOverlay::Line( nw, sw, r, g, b, ignoreLOS, deltaT );
	NDebugOverlay::Line( sw, se, r, g, b, ignoreLOS, deltaT );
	NDebugOverlay::Line( se, ne, r, g, b, ignoreLOS, deltaT );
#endif
}


//--------------------------------------------------------------------------------------------------------
/**
 * Visualize the derivative of flow through the nav mesh
 */
void TerrorNavArea::DrawFlowDelta( void ) const
{
#ifndef SWDS
	if ( ZombieShowFlowDelta.GetInt() == 1 )
	{
		// only show for the selected area
		if ( this != TheNavMesh->GetSelectedArea() )
		{
			return;
		}
	}

	TerrorNavArea *ahead = GetNextEscapeStep();
	if ( ahead )
	{
		if ( this == TheNavMesh->GetSelectedArea() )
		{
			NDebugOverlay::HorzArrow( GetCenter(), ahead->GetCenter(), 10.0f, 255, 255, 100, 255, true, NDEBUG_PERSIST_TILL_NEXT_SERVER );
		}
		else
		{
			NDebugOverlay::HorzArrow( GetCenter(), ahead->GetCenter(), 10.0f, 128, 128, 0, 255, true, NDEBUG_PERSIST_TILL_NEXT_SERVER );
		}
	}
#endif
}



struct Info
{
	Info( TerrorNavArea *a, NavTraverseType d )
	{
		area = a;
		dir = d;
	}

	TerrorNavArea *area;
	NavTraverseType dir;
};

//--------------------------------------------------------------------------------------------------------
/**
 * Return adjacent area along Survivor escape route
 */
TerrorNavArea *TerrorNavArea::GetNextEscapeStep( NavTraverseType *nextDir ) const
{
	TerrorNavArea *ahead = NULL;
	float aheadFlow = -9999999.9f;


	CUtlVector< Info > adjAreaSet;

	for( int i=0; i<NUM_DIRECTIONS; ++i )
	{
		NavDirType dir = (NavDirType)i;

		int count = GetAdjacentCount( dir );

		for( int a=0; a<count; ++a )
		{
			TerrorNavArea *adjArea = (TerrorNavArea *)GetAdjacentArea( dir, a );

			Vector closeFrom, closeTo;

			this->GetClosestPointOnArea( adjArea->GetCenter(), &closeFrom );
			adjArea->GetClosestPointOnArea( this->GetCenter(), &closeTo );

			float deltaZ = closeTo.z - closeFrom.z;

			if ( deltaZ > NavFlowMaxSurvivorClimbHeight.GetFloat() )
			{
				// too high to jump
				continue;
			}
			else if ( -deltaZ > NavFlowMaxSurvivorDropHeight.GetFloat() )
			{
				// too far down to drop
				continue;
			}

			adjAreaSet.AddToTail( Info( adjArea, (NavTraverseType)dir ) );
		}
	}

	// check up ladders
	const NavLadderConnectVector *ladders = GetLadders( CNavLadder::LADDER_UP );
	if ( ladders )
	{
		FOR_EACH_VEC( (*ladders), it )
		{
			const CNavLadder *ladder = (*ladders)[ it ].ladder;
			if ( !ladder->IsUsableByTeam( TEAM_SURVIVOR ) )
				continue;

			// do not use BEHIND connection, as its very hard to get to when going up a ladder
			if ( ladder->m_topForwardArea )
			{
				adjAreaSet.AddToTail( Info( (TerrorNavArea *)ladder->m_topForwardArea, GO_LADDER_UP ) );
			}

			if ( ladder->m_topLeftArea )
			{
				adjAreaSet.AddToTail( Info( (TerrorNavArea *)ladder->m_topLeftArea, GO_LADDER_UP ) );
			}

			if ( ladder->m_topRightArea )
			{
				adjAreaSet.AddToTail( Info( (TerrorNavArea *)ladder->m_topRightArea, GO_LADDER_UP ) );
			}
		}
	}

	// check down ladders
	ladders = GetLadders( CNavLadder::LADDER_DOWN );
	if ( ladders )
	{
		FOR_EACH_VEC( (*ladders), it )
		{
			const CNavLadder *ladder = (*ladders)[ it ].ladder;
			if ( !ladder->IsUsableByTeam( TEAM_SURVIVOR ) )
				continue;

			if ( ladder->m_bottomArea )
			{
				adjAreaSet.AddToTail( Info( (TerrorNavArea *)ladder->m_bottomArea, GO_LADDER_DOWN ) );
			}
		}
	}

	// check elevators
	const NavConnectVector &elevatorAreas = GetElevatorAreas();
	FOR_EACH_VEC( elevatorAreas, eit )
	{
		CNavArea *elevatorArea = elevatorAreas[ eit ].area;

		adjAreaSet.AddToTail( Info( (TerrorNavArea *)elevatorArea, ( elevatorArea->GetCenter().z > GetCenter().z ) ? GO_ELEVATOR_UP : GO_LADDER_DOWN ) );
	}

	FOR_EACH_VEC( adjAreaSet, ait )
	{
		TerrorNavArea *adj = adjAreaSet[ ait ].area;

		if ( adj->HasAttributes( TerrorNavArea::NAV_TANK_ONLY | TerrorNavArea::NAV_MOB_ONLY | TerrorNavArea::NAV_PLAYERCLIP ) )
		{
			// don't pass through special walls
			continue;
		}

		if ( adj->GetFlowDistance() > aheadFlow )
		{
			// keep track of largest increase in flow - the most "ahead"
			ahead = adj;
			aheadFlow = adj->GetFlowDistance();

			if ( nextDir )
			{
				*nextDir = adjAreaSet[ ait ].dir;
			}
		}
	}

	return ahead;
}


//--------------------------------------------------------------------------------------------------------
static byte m_PVS[PAD_NUMBER( MAX_MAP_CLUSTERS,8 ) / 8];
static int m_nPVSSize;		// PVS size in bytes
static EnginePVSContext_t m_PVSContext;	// owns the accumulated m_PVS between ResetPVS and the last AddOriginToPVS


//--------------------------------------------------------------------------------------------------------
void TerrorNavArea::SetupPVS( void ) const
{
	m_nPVSSize = sizeof( m_PVS );
	engine->ResetPVS( &m_PVSContext, m_PVS, m_nPVSSize );

	const float margin = GenerationStepSize/2.0f;
	Vector eye( 0, 0, 0.75f * HumanHeight );

	// step across area checking visibility to given area
	Vector shift( eye );
	for( shift.y = margin; shift.y <= GetSizeY() - margin; shift.y += GenerationStepSize )
	{
		for( shift.x = margin; shift.x <= GetSizeX() - margin; shift.x += GenerationStepSize )
		{
			// Optimization:
			// If we are already POTENTIALLY_VISIBLE, and no longer COMPLETELY_VISIBLE, there's
			// no way for vis to change again.
			Vector testPos( GetCorner( NORTH_WEST ) + shift );
			testPos.z = GetZ( testPos ) + eye.z;

			engine->AddOriginToPVS( &m_PVSContext, testPos );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Do actual line-of-sight traces to determine if any part of given area is visible from this area
 */
TerrorNavArea::VisibilityType TerrorNavArea::ComputeVisibility( const TerrorNavArea *area, bool isPVSValid, bool bCheckPVS, bool *pOutsidePVS ) const
{
	float distanceSq = area->GetCenter().DistToSqr( GetCenter() );

	if ( NavMaxViewDistance.GetFloat() > 0.00001f )
	{
		// limit range of visibility check
		if ( distanceSq > Sqr( NavMaxViewDistance.GetFloat() ) )
		{
			// too far to be visible
			return NOT_VISIBLE;
		}
	}

	if ( !isPVSValid )
	{
		SetupPVS();
	}

	Vector eye( 0, 0, 0.75f * HumanHeight );

	if ( bCheckPVS )
	{
		Extent areaExtent;
		areaExtent.lo = areaExtent.hi = area->GetCenter() + eye;
		areaExtent.Encompass( area->GetCorner( NORTH_WEST ) + eye );
		areaExtent.Encompass( area->GetCorner( NORTH_EAST ) + eye );
		areaExtent.Encompass( area->GetCorner( SOUTH_WEST ) + eye );
		areaExtent.Encompass( area->GetCorner( SOUTH_EAST ) + eye );
		if ( !engine->CheckBoxInPVS( areaExtent.lo, areaExtent.hi, m_PVS, m_nPVSSize ) )
		{
			if ( pOutsidePVS )
				*pOutsidePVS = true;
			return NOT_VISIBLE;
		}

		if ( pOutsidePVS )
			*pOutsidePVS = false;
	}

	//------------------------------------
	Vector vThisNW = GetCorner( NORTH_WEST ) + eye;
	Vector vThisNE = GetCorner( NORTH_EAST ) + eye;
	Vector vThisSW = GetCorner( SOUTH_WEST ) + eye;
	Vector vThisSE = GetCorner( SOUTH_EAST ) + eye;
	Vector vThisCenter = GetCenter() + eye;

	Vector vTraceMins( vThisNW );
	Vector vTraceMaxs( vThisSE );

	vTraceMins.z = MIN( MIN( MIN( vThisNW.z, vThisNE.z ), vThisSE.z ), vThisSW.z );
	vTraceMaxs.z = MAX( MAX( MAX( vThisNW.z, vThisNE.z ), vThisSE.z ), vThisSW.z ) + 0.1;

	vTraceMins -= vThisCenter;
	vTraceMaxs -= vThisCenter;

	Vector vOtherMins( area->GetCorner( NORTH_WEST) );
	Vector vOtherMaxs( area->GetCorner( SOUTH_EAST) );

	Vector vTarget;
	CalcClosestPointOnAABB( vOtherMins, vOtherMaxs, vThisCenter, vTarget );
	vTarget.z = area->GetZ( vTarget ) + eye.z;

	trace_t tr;
	CTraceFilterNoNPCsOrPlayer traceFilter( NULL, COLLISION_GROUP_NONE );

	UTIL_TraceHull( vThisCenter, vTarget, vTraceMins, vTraceMaxs, MASK_L4D_VISION, &traceFilter, &tr );

	if ( tr.fraction == 1.0 ||  ( tr.endpos.x > vOtherMins.x && tr.endpos.x < vOtherMaxs.x && tr.endpos.y > vOtherMins.y && tr.endpos.y < vOtherMaxs.y ) )
	{
		return COMPLETELY_VISIBLE; // Counter-intuitive: the way this function was written, "COMPLETELY_VISIBLE" actually means "I am completely visible to the other"
	}

	//------------------------------------
	// check line of sight between areas
	unsigned char vis = COMPLETELY_VISIBLE;

	const float margin = GenerationStepSize/2.0f;

	Vector shift( 0, 0, 0.75f * HumanHeight );

	// always check center to catch very small areas
	if ( area->IsPartiallyVisible( GetCenter() + eye ) )
	{
		vis |= POTENTIALLY_VISIBLE;
	}
	else
	{
		vis &= ~COMPLETELY_VISIBLE;
	}

	Vector eyeToCenter( GetCenter() - area->GetCenter() );
	eyeToCenter.NormalizeInPlace();
	float angleTolerance = NavPotentiallyVisibleDotTolerance.GetFloat();	// if corner-to-eye angles are this close to center-to-eye angles, assume the same result and skip the trace

	// step across area checking visibility to given area
	for( shift.y = margin; shift.y <= GetSizeY() - margin; shift.y += GenerationStepSize )
	{
		for( shift.x = margin; shift.x <= GetSizeX() - margin; shift.x += GenerationStepSize )
		{
			// Optimization:
			// If we are already POTENTIALLY_VISIBLE, and no longer COMPLETELY_VISIBLE, there's
			// no way for vis to change again.
			if ( vis == POTENTIALLY_VISIBLE )
				return POTENTIALLY_VISIBLE;

			Vector testPos( GetCorner( NORTH_WEST ) + shift );
			testPos.z = GetZ( testPos ) + eye.z;

			// Optimization - treat long-distance traces that are effectively collinear as the same
			if ( distanceSq > Sqr( 1000 ) )
			{
				Vector eyeToCorner( testPos - (GetCenter() + eye) );
				eyeToCorner.NormalizeInPlace();
				if ( eyeToCorner.Dot( eyeToCenter ) >= angleTolerance )
				{
					continue;
				}
			}

			if ( area->IsPartiallyVisible( testPos ) )
			{
				vis |= POTENTIALLY_VISIBLE;
			}
			else
			{
				vis &= ~COMPLETELY_VISIBLE;
			}
		}
	}

	return (VisibilityType)vis;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return a list of the delta between our visibility list and the given adjacent area
 */
const TerrorNavArea::CAreaBindInfoArray &TerrorNavArea::ComputeVisibilityDelta( const TerrorNavArea *other ) const
{
	static CAreaBindInfoArray delta;

	delta.RemoveAll();
	
	// do not delta from a delta - if 'other' is already inheriting, use its inherited source directly
	if ( other->m_pInheritVisibilityFrom != NULL )
	{
		Assert( false && "Visibility inheriting from inherited area" );

		delta = m_potentiallyVisibleAreas;
		return delta;
	}

	// add any visible areas in my list that are not in 'others' list into the delta
	int i, j;
	for( i=0; i<m_potentiallyVisibleAreas.Count(); ++i )
	{
		if ( m_potentiallyVisibleAreas[i].GetArea() )
		{
			// is my visible area also in adjacent area's vis list
			for( j=0; j<other->m_potentiallyVisibleAreas.Count(); ++j )
			{
				if ( m_potentiallyVisibleAreas[i].GetArea() == other->m_potentiallyVisibleAreas[j].GetArea() &&
					 m_potentiallyVisibleAreas[i].GetVisibilityType() == other->m_potentiallyVisibleAreas[j].GetVisibilityType() )
				{
					// mutually identically visible
					break;
				}
			}

			if ( j == other->m_potentiallyVisibleAreas.Count() )
			{
				// my vis area not in adjacent area's vis list or has different visibility attributes - add to delta
				delta.AddToTail( m_potentiallyVisibleAreas[i] );
			}
		}
	}

	// add explicit NOT_VISIBLE references to areas in 'others' list that are NOT in mine
	for( j=0; j<other->m_potentiallyVisibleAreas.Count(); ++j )
	{
		if ( other->m_potentiallyVisibleAreas[j].GetArea() )
		{
			for( i=0; i<m_potentiallyVisibleAreas.Count(); ++i )
			{
				if ( m_potentiallyVisibleAreas[i].GetArea() == other->m_potentiallyVisibleAreas[j].GetArea() )
				{
					// area in both lists - already handled in delta above
					break;
				}
			}

			if ( i == m_potentiallyVisibleAreas.Count() )
			{
				// 'other' has area in their list that we don't - mark it explicitly NOT_VISIBLE
				AreaBindInfo info( other->m_potentiallyVisibleAreas[j].GetArea(), NOT_VISIBLE );

				delta.AddToTail( info );
			}
		}
	}

	return delta;
}


//--------------------------------------------------------------------------------------------------------
/**
* For game-specific analysis
* Determine visibility between areas.
* Compute full list of all areas visible for each area.  This list will be compressed into deltas
* in the PostCustomAnalysis() step.
*/
void TerrorNavArea::ResetPotentiallyVisibleAreas()
{
	m_potentiallyVisibleAreas.RemoveAll();
}

//--------------------------------------------------------------------------------------------------------
/**
 * For game-specific analysis
 * Determine visibility between areas.
 * Compute full list of all areas visible for each area.  This list will be compressed into deltas
 * in the PostCustomAnalysis() step.
 */

TerrorNavArea *g_pCurVisArea;
CTSListWithFreeList<TerrorNavArea::AreaBindInfo> g_ComputedVis;
void TerrorNavArea::ComputeVisToArea( CNavArea *&pOtherArea )
{
	TerrorNavArea *area = assert_cast<TerrorNavArea *>( pOtherArea );
	VisibilityType visThisToOther = ( area == g_pCurVisArea ) ? COMPLETELY_VISIBLE : NOT_VISIBLE;
	VisibilityType visOtherToThis = NOT_VISIBLE;

	if ( area != g_pCurVisArea )
	{
		bool bOutsidePVS;
		visOtherToThis = g_pCurVisArea->ComputeVisibility( area, true, true, &bOutsidePVS ); // TODO: Hacky right now. Compute visibility for the "complete" case actually returns how completely visible the area is to the other. Should fix it to be more clear [1/30/2009 tom]
		if ( !bOutsidePVS && ( visOtherToThis || ( g_pCurVisArea->GetCenter() - area->GetCenter() ).LengthSqr() < Sqr( DEF_NAV_VIEW_DISTANCE ) ) )
		{
			visThisToOther = area->ComputeVisibility( g_pCurVisArea, true, false );
		}

		if ( !visOtherToThis && visThisToOther )
		{
			visOtherToThis = POTENTIALLY_VISIBLE;
		}

		if ( !visThisToOther && visOtherToThis )
		{
			visThisToOther = POTENTIALLY_VISIBLE;
		}
	}

	TerrorNavArea::AreaBindInfo info;
	if ( visThisToOther != NOT_VISIBLE )
	{
		info.Set( area, visThisToOther );
		g_ComputedVis.PushItem( info );
	}

	if ( visOtherToThis != NOT_VISIBLE )
	{
		info.Set( g_pCurVisArea, visOtherToThis );
		if ( IsDebug() )
		{
			for ( int i = 0; i < area->m_potentiallyVisibleAreas.Count(); i++ )
			{
				Assert(  area->m_potentiallyVisibleAreas[i].GetArea() != g_pCurVisArea );
			}
		}
		area->m_potentiallyVisibleAreas.AddToTail( info );
	}
}


void TerrorNavArea::CustomAnalysis( bool isIncremental )
{
	m_pInheritVisibilityFrom = NULL;

	if ( isIncremental )
	{
		ResetPotentiallyVisibleAreas();
		return;
	}

	m_isInheritedFrom = false;

	NavAreaCollector collector;
	float radius = NavMaxViewDistance.GetFloat();
	if ( radius == 0.0f )
	{
		radius = DEF_NAV_VIEW_DISTANCE;
	}
	collector.m_area.EnsureCapacity( 1000 );
	TheNavMesh->ForAllAreasInRadius( collector, GetCenter(), radius );

	TerrorNavVisPair_t visPair;
	UtlHashHandle_t hHash;

	// First eliminate the ones already calculated
	for ( int i = collector.m_area.Count() - 1; i >= 0; --i )
	{
		visPair.SetPair( this, (TerrorNavArea *)collector.m_area[i] );
		hHash = g_pTerrorNavVisPairHash->Find( visPair );
		if ( hHash != g_pTerrorNavVisPairHash->InvalidHandle() )
		{
			collector.m_area.FastRemove( i );
		}
	}

	SetupPVS();

	g_pCurVisArea = this;
	ParallelProcess( collector.m_area.Base(), collector.m_area.Count(), &ComputeVisToArea );

	m_potentiallyVisibleAreas.EnsureCapacity( g_ComputedVis.Count() );
	Assert( g_ComputedVis.Count() <=  collector.m_area.Count() );
	while ( g_ComputedVis.Count() )
	{
		g_ComputedVis.PopItem( &m_potentiallyVisibleAreas[m_potentiallyVisibleAreas.AddToTail()] );
	}


	FOR_EACH_VEC( collector.m_area, it )
	{
		visPair.SetPair( this, (TerrorNavArea *)collector.m_area[it] );
		Assert( g_pTerrorNavVisPairHash->Find( visPair ) == g_pTerrorNavVisPairHash->InvalidHandle() );
		g_pTerrorNavVisPairHash->Insert( visPair );
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * The center and all four corners must ALL be visible
 */
bool TerrorNavArea::IsEntirelyVisible( const Vector &eye ) const
{
	Vector corner;
	trace_t result;
	CTraceFilterNoNPCsOrPlayer traceFilter( NULL, COLLISION_GROUP_NONE );
	const float offset = 0.75f * HumanHeight;

	// check center
	UTIL_TraceLine( eye, GetCenter() + Vector( 0, 0, offset ), MASK_L4D_VISION, &traceFilter, &result );
	if (result.fraction < 1.0f)
	{
		return false;
	}

	for( int c=0; c<NUM_CORNERS; ++c )
	{
		corner = GetCorner( (NavCornerType)c );
		UTIL_TraceLine( eye, corner + Vector( 0, 0, offset ), MASK_L4D_VISION, &traceFilter, &result );
		if (result.fraction < 1.0f)
		{
			return false;
		}
	}

	// all points are visible
	return true;
}


//--------------------------------------------------------------------------------------------------------
/**
 * The center or any of the four corners may be visible
 */
bool TerrorNavArea::IsPartiallyVisible( const Vector &eye ) const
{
	Vector corner;
	trace_t result;
	CTraceFilterNoNPCsOrPlayer traceFilter( NULL, COLLISION_GROUP_NONE );
	const float offset = 0.75f * HumanHeight;

	// check center
	UTIL_TraceLine( eye, GetCenter() + Vector( 0, 0, offset ), MASK_L4D_VISION, &traceFilter, &result );
	if (result.fraction >= 1.0f)
	{
		return true;
	}

	Vector eyeToCenter( GetCenter() + Vector( 0, 0, offset ) - eye );
	eyeToCenter.NormalizeInPlace();
	float angleTolerance = NavPotentiallyVisibleDotTolerance.GetFloat();	// if corner-to-eye angles are this close to center-to-eye angles, assume the same result and skip the trace

	for( int c=0; c<NUM_CORNERS; ++c )
	{
		corner = GetCorner( (NavCornerType)c ) + Vector( 0, 0, offset );

		// Optimization - treat traces that are effectively collinear as the same
		Vector eyeToCorner( corner - eye );
		eyeToCorner.NormalizeInPlace();
		if ( eyeToCorner.Dot( eyeToCenter ) >= angleTolerance )
		{
			continue;
		}

		UTIL_TraceLine( eye, corner + Vector( 0, 0, offset ), MASK_L4D_VISION, &traceFilter, &result );
		if (result.fraction >= 1.0f)
		{
			return true;
		}
	}

	// nothing is visible
	return false;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return true if any portion of this area is visible to anyone on the given team
 */
bool TerrorNavArea::IsPotentiallyVisibleToTeam( int teamIndex ) const
{
	VPROF_BUDGET( "TerrorNavArea::IsPotentiallyVisibleToTeam", "ZOMBIE" );

	CTeam *team = GetGlobalTeam( teamIndex );

	for( int i = 0; i < team->GetNumPlayers(); ++i )
	{
		if (team->GetPlayer(i)->IsAlive())
		{
			TerrorNavArea *from = (TerrorNavArea *)team->GetPlayer(i)->GetLastKnownArea();
			
			if (from && from->IsPotentiallyVisible( this ))
			{
				return true;
			}
		}
	}
	
	return false;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return true if given area is completely visible from somewhere in this area by someone on the team (very fast)
 */
bool TerrorNavArea::IsCompletelyVisibleToTeam( int teamIndex ) const
{
	CTeam *team = GetGlobalTeam( teamIndex );

	for( int i = 0; i < team->GetNumPlayers(); ++i )
	{
		if ( team->GetPlayer(i)->IsAlive() )
		{
			TerrorNavArea *from = (TerrorNavArea *)team->GetPlayer(i)->GetLastKnownArea();

			if ( from && from->IsCompletelyVisible( this ) )
			{
				return true;
			}
		}
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
void TerrorNavArea::SetSpawnAttributes( unsigned int attrib )
{
	m_spawnAttributes |= attrib;
}


//--------------------------------------------------------------------------------------------------------
void TerrorNavArea::RemoveSpawnAttributes( unsigned int attrib )
{
	m_spawnAttributes &= ~attrib;
}


//--------------------------------------------------------------------------------------------------------
void TerrorNavArea::MarkAreaCleared( CTerrorPlayer *survivor )
{
	if ( TheDirector->GetZombieDontClear() != 0 )
	{
		return;
	}

	bool wasCleared = IsCleared( NULL );
	if ( survivor == NULL )
	{
		// cleared by entire team
		m_isCleared = 0xF;

		// note when we last this area
		m_clearedTimer.Start();

		// clear any un-spawned wanderers
		m_spawnCount = 0;
	}
	else if ( survivor->GetTeamNumber() == TEAM_SURVIVOR && 
			  survivor->GetCharacter() >= 0 && 
			  survivor->GetCharacter() < NUM_SURVIVOR_CHARACTERS )
	{
		m_isCleared |= ( 1 << survivor->GetCharacter() );

		// note when we last this area
		m_clearedTimer.Start();

		// clear any un-spawned wanderers
		m_spawnCount = 0;
	}

	m_notClearedTimer.Invalidate();
	if ( wasCleared )
	{
		TheTerrorNavMesh()->OnAreaCleared( this );
	}
}


//--------------------------------------------------------------------------------------------------------
bool TerrorNavArea::IsCleared( CTerrorPlayer *survivor ) const
{
	// checkpoints and player start areas are always clear
	if ( HasSpawnAttributes( SPAWN_CHECKPOINT | SPAWN_PLAYER_START ) )
	{
		return true;
	}

	if ( HasSpawnAttributes( SPAWN_NOT_CLEARABLE ) )
	{
		// can't be cleared
		return false;
	}

	if ( survivor == NULL )
	{
		// has any Survivor cleared this area
		return ( m_isCleared != 0 /*|| m_potentialSurvivorVisibility != 0*/ ) ? true : false;
	}

	if ( survivor->GetTeamNumber() == TEAM_SURVIVOR && 
		 survivor->GetCharacter() >= 0 && 
		 survivor->GetCharacter() < NUM_SURVIVOR_CHARACTERS )
	{
		return ( m_isCleared & ( 1 << survivor->GetCharacter() ) ) ? true : false;
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
/**
 * No longer clear - mobs can spawn here
 */
void TerrorNavArea::MarkAreaNotCleared( void )
{
	m_notClearedTimer.Start();
	m_clearedTimer.Invalidate();
	m_isCleared = 0;
}


//--------------------------------------------------------------------------------------------------------
TerrorNavArea::SpawnAttributeType TerrorNavArea::SpawnAttributeFromString( const char *str )
{
	if ( FStrEq( str, "empty" ) )
		return SPAWN_EMPTY;
	else if ( FStrEq( str, "stop" ) )
		return SPAWN_STOP_SCAN;
	else if ( FStrEq( str, "finale" ) )
		return SPAWN_FINALE;
	else if ( FStrEq( str, "battlefield" ) )
		return SPAWN_BATTLEFIELD;
	else if ( FStrEq( str, "player_start" ) )
		return SPAWN_PLAYER_START;
	else if ( FStrEq( str, "ignore_visibility" ) )
		return SPAWN_IGNORE_VISIBILITY;
	else if ( FStrEq( str, "not_clearable" ) )
		return SPAWN_NOT_CLEARABLE;
	else if ( FStrEq( str, "checkpoint" ) )
		return SPAWN_CHECKPOINT;
	else if ( FStrEq( str, "obscured" ) )
		return SPAWN_OBSCURED;
	else if ( FStrEq( str, "no_mobs" ) )
		return SPAWN_NO_MOBS;
	else if ( FStrEq( str, "threat" ) )
		return SPAWN_THREAT;
	else if ( FStrEq( str, "nothreat" ) )
		return SPAWN_NOTHREAT;
	else if ( FStrEq( str, "lyingdown" ) )
		return SPAWN_LYINGDOWN;
	else if ( FStrEq( str, "rescue_closet" ) )
		return SPAWN_RESCUE_CLOSET;
	else if ( FStrEq( str, "rescue_vehicle" ) )
		return SPAWN_RESCUE_VEHICLE;

	return SPAWN_INVALID_ATTRIBUTE;
}


//--------------------------------------------------------------------------------------------------------
typedef int (__cdecl *BSearchCompareFunc_t)(const void *, const void *);

bool TerrorNavArea::IsPotentiallyVisible( const TerrorNavArea *viewedArea, bool bIgnoreObscured ) const
{
	if ( viewedArea == NULL )
	{
		return false;
	}

	// can always see ourselves
	if ( viewedArea == this )
	{
		return true;
	}

	// if viewedArea is OBSCURED, just check range
	if ( !bIgnoreObscured && viewedArea->HasSpawnAttributes( SPAWN_OBSCURED ) )
	{
		Vector to = viewedArea->GetCenter() - GetCenter();
		if ( !to.IsLengthLessThan( NavObscureRange.GetFloat() ) )
			return false;
	}
	
#if 0
	// normal visibility check
	for ( int i=0; i<m_potentiallyVisibleAreas.Count(); ++i )
	{
		if ( m_potentiallyVisibleAreas[i].GetArea() == viewedArea )
		{
			// Found area in our list. We might be a delta from another list, 
			// and NOT_VISIBLE overrides that list.
			return ( m_potentiallyVisibleAreas[i].GetVisibilityType() != NOT_VISIBLE );
		}
	}
	// viewedArea is not in our visibility list, check inherited set
	if ( m_pInheritVisibilityFrom )
	{
		CAreaBindInfoArray &inherited = m_pInheritVisibilityFrom->m_potentiallyVisibleAreas;

		for ( int i=0; i<inherited.Count(); ++i )
		{
			if ( inherited[i].GetArea() == viewedArea )
			{
				return ( inherited[i].GetVisibilityType() != NOT_VISIBLE );
			}
		}
	}

#else
	AreaBindInfo *pInfo = NULL;
	AreaBindInfo key( const_cast<TerrorNavArea *>( viewedArea ), NOT_VISIBLE );
	if ( m_potentiallyVisibleAreas.Count() )
	{
		// normal visibility check
		pInfo = (AreaBindInfo *)bsearch( &key, m_potentiallyVisibleAreas.Base(), m_potentiallyVisibleAreas.Count(), sizeof(AreaBindInfo), (BSearchCompareFunc_t)&AreaSortFunc );
	}

	if ( !pInfo && m_pInheritVisibilityFrom )
	{
		// viewedArea is not in our visibility list, check inherited set
		CAreaBindInfoArray &inherited = m_pInheritVisibilityFrom->m_potentiallyVisibleAreas;
		if ( inherited.Count() )
		{
			pInfo = (AreaBindInfo *)bsearch( &key, inherited.Base(), inherited.Count(), sizeof(AreaBindInfo), (BSearchCompareFunc_t)&AreaSortFunc );
		}
	}

	if ( pInfo )
	{
		return ( pInfo->GetVisibilityType() != NOT_VISIBLE );
	}
#endif

	return false;
}


//--------------------------------------------------------------------------------------------------------
bool TerrorNavArea::IsCompletelyVisible( const TerrorNavArea *viewedArea ) const
{
	if ( viewedArea == NULL )
	{
		return false;
	}

	// can always see ourselves
	if ( viewedArea == this )
	{
		return true;
	}

	// if viewedArea is OBSCURED, just check range
	if ( viewedArea->HasSpawnAttributes( SPAWN_OBSCURED ) )
	{
		Vector to = viewedArea->GetCenter() - GetCenter();
		if ( !to.IsLengthLessThan( NavObscureRange.GetFloat() ) )
			return false;
	}

#if 0
	// normal visibility check
	for ( int i=0; i<m_potentiallyVisibleAreas.Count(); ++i )
	{
		if ( m_potentiallyVisibleAreas[i].GetArea() == viewedArea )
		{
			// our list is definitive - viewedArea is in our list, but is not completely visible
			return ( m_potentiallyVisibleAreas[i].GetVisibilityType() & COMPLETELY_VISIBLE ) ? true : false;
		}
	}

	// viewedArea is not in our visibility list, check inherited set
	if ( m_pInheritVisibilityFrom )
	{
		CAreaBindInfoArray &inherited = m_pInheritVisibilityFrom->m_potentiallyVisibleAreas;

		for ( int i=0; i<inherited.Count(); ++i )
		{
			if ( inherited[i].GetArea() == viewedArea )
			{
				return ( inherited[i].GetVisibilityType() & COMPLETELY_VISIBLE ) ? true : false;
			}
		}
	}
#else
	AreaBindInfo *pInfo = NULL;
	// normal visibility check
	AreaBindInfo key( const_cast<TerrorNavArea *>( viewedArea ), NOT_VISIBLE );
	if ( m_potentiallyVisibleAreas.Count() )
	{
		pInfo = (AreaBindInfo *)bsearch( &key, m_potentiallyVisibleAreas.Base(), m_potentiallyVisibleAreas.Count(), sizeof(AreaBindInfo), (BSearchCompareFunc_t)&AreaSortFunc );
	}

	if ( !pInfo && m_pInheritVisibilityFrom )
	{
		// viewedArea is not in our visibility list, check inherited set
		CAreaBindInfoArray &inherited = m_pInheritVisibilityFrom->m_potentiallyVisibleAreas;
		if ( inherited.Count() )
		{
			pInfo = (AreaBindInfo *)bsearch( &key, inherited.Base(), inherited.Count(), sizeof(AreaBindInfo), (BSearchCompareFunc_t)&AreaSortFunc );
		}
	}

	if ( pInfo )
	{
		return ( pInfo->GetVisibilityType() & COMPLETELY_VISIBLE ) ? true : false;
	}
#endif

	return false;
}


//--------------------------------------------------------------------------------------------------------
/**
 * A bottleneck is a small nav area with connections on only two opposing sides (ie: a doorway)
 */
bool TerrorNavArea::IsBottleneck( void ) const
{
	const float narrow = 2.1f * GenerationStepSize;

	if ( GetAdjacentCount( NORTH ) == 0 && GetAdjacentCount( SOUTH ) == 0 && 
		 GetAdjacentCount( EAST ) > 0 && GetAdjacentCount( WEST ) > 0 )
	{
		if ( GetSizeY() < narrow )
		{
			return true;
		}
	}
	else if ( GetAdjacentCount( NORTH ) > 0 && GetAdjacentCount( SOUTH ) > 0 && 
			 GetAdjacentCount( EAST ) == 0 && GetAdjacentCount( WEST ) == 0 )
	{
		if ( GetSizeX() < narrow )
		{
			return true;
		}
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------

NavAreaVector TerrorNavArea::gm_wanderingPopulationRequests;

unsigned int TerrorNavArea::m_masterTerrorMark = 1;

void TerrorNavArea::MakeNewTerrorMarker( void )
{
	++m_masterTerrorMark;
}


//--------------------------------------------------------------------------------------------------------
void TerrorNavArea::ResetTerrorMarker( void )
{
	m_masterTerrorMark = 1;
}


//--------------------------------------------------------------------------------------------------------
bool TerrorNavArea::IsTerrorMarked( void ) const
{
	return (m_terrorMark == m_masterTerrorMark);
}


//--------------------------------------------------------------------------------------------------------
void TerrorNavArea::TerrorMark( void )
{
	m_terrorMark = m_masterTerrorMark;
}


//--------------------------------------------------------------------------------------------------------
void TerrorNavArea::SaveToSelectedSet( KeyValues *areaKey ) const
{
	CNavArea::SaveToSelectedSet( areaKey );

	areaKey->SetInt( "SpawnAttributes", GetSpawnAttributes() );
}


//--------------------------------------------------------------------------------------------------------
void TerrorNavArea::RestoreFromSelectedSet( KeyValues *areaKey )
{
	CNavArea::RestoreFromSelectedSet( areaKey );

	RemoveSpawnAttributes( (unsigned int)-1 );
	SetSpawnAttributes( areaKey->GetInt( "SpawnAttributes" ) );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return true if Infected can spawn in this area
 */
bool TerrorNavArea::IsSpawningAllowed( void ) const
{
	return !IsCleared();
}


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when a door is created
 */
void TerrorNavArea::OnDoorCreated( CBaseEntity *door )
{
	m_hDoor = door;
	SetSpawnAttributes( GetSpawnAttributes() | SPAWN_DOOR );
}


//--------------------------------------------------------------------------------------------------------
// return a door contained in this area
CBaseEntity *TerrorNavArea::GetDoor( void ) const
{
	return m_hDoor;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Updates the (un)blocked status of the nav area
 */
void TerrorNavArea::UpdateBlocked( bool force, int teamID )
{
	if ( HasSpawnAttributes( SPAWN_RESCUE_VEHICLE ) )
	{
		// If the rescue vehicle is ready, unblock the nav
		if ( ( TheDirector->IsFinale() && TheDirector->IsFinaleVehicleReady() ) || TheNavMesh->IsRescueVehicleUnblockedByScript() )
		{
			UnblockArea();
		}
	}
	else
	{
		CNavArea::UpdateBlocked( force, teamID );
	}
}


//--------------------------------------------------------------------------------------------------------
class SpawnAttributeClearer
{
public:
	SpawnAttributeClearer( TerrorNavArea::SpawnAttributeType attribute )
	{
		m_attribute = attribute;
	}

	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;
		
		area->RemoveSpawnAttributes( m_attribute );
		
		return true;
	}
	
	TerrorNavArea::SpawnAttributeType m_attribute;
};

void TerrorEditClearAllAttributes( void )
{
	SpawnAttributeClearer clear( (TerrorNavArea::SpawnAttributeType)0xFFFF );
	TheNavMesh->ForAllSelectedAreas( clear );
	TheNavMesh->ClearSelectedSet();
}
static ConCommand ClearAllAttributes( "wipe_attributes", TerrorEditClearAllAttributes, "Clear all attributes of selected area.", FCVAR_CHEAT );


//--------------------------------------------------------------------------------------------------------
struct AttributeLookup
{
	const char *name;
	TerrorNavArea::SpawnAttributeType attribute;	
};

static AttributeLookup spawnAttributeTable[] =
{
	{ "EMPTY", TerrorNavArea::SPAWN_EMPTY },
	{ "STOP_SCAN", TerrorNavArea::SPAWN_STOP_SCAN },
	{ "FINALE", TerrorNavArea::SPAWN_FINALE },
	{ "PLAYER_START", TerrorNavArea::SPAWN_PLAYER_START },
	{ "NOT_CLEARABLE", TerrorNavArea::SPAWN_NOT_CLEARABLE },
	{ "CHECKPOINT", TerrorNavArea::SPAWN_CHECKPOINT },
	{ "OBSCURED", TerrorNavArea::SPAWN_OBSCURED },
	{ "NO_MOBS", TerrorNavArea::SPAWN_NO_MOBS },
	{ "THREAT", TerrorNavArea::SPAWN_THREAT },
	{ "NOTHREAT", TerrorNavArea::SPAWN_NOTHREAT },
	{ "LYINGDOWN", TerrorNavArea::SPAWN_LYINGDOWN },
	{ "RESCUE_CLOSET", TerrorNavArea::SPAWN_RESCUE_CLOSET },
	{ "RESCUE_VEHICLE", TerrorNavArea::SPAWN_RESCUE_VEHICLE },
	{ "BATTLEFIELD", TerrorNavArea::SPAWN_BATTLEFIELD },
	{ "BATTLESTATION", TerrorNavArea::SPAWN_BATTLESTATION },
	{ "ESCAPE_ROUTE", TerrorNavArea::SPAWN_ESCAPE_ROUTE },
	{ "DOOR", TerrorNavArea::SPAWN_DOOR },
	{ NULL, TerrorNavArea::SPAWN_EMPTY }
};


/**
 * Can be used with any command that takes an attribute as its 2nd argument
 */
static int AttributeAutocomplete( const char *input, char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ] )
{
	if ( Q_strlen( input ) >= COMMAND_COMPLETION_ITEM_LENGTH )
	{
		return 0;
	}
	
	char command[ COMMAND_COMPLETION_ITEM_LENGTH+1 ];
	Q_strncpy( command, input, sizeof( command ) );
	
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
	for( unsigned int i=0; spawnAttributeTable[i].name && count < COMMAND_COMPLETION_MAXITEMS; ++i )
	{
		if ( !Q_strnicmp( spawnAttributeTable[i].name, partialArg, partialArgLength ) )
		{
			// Add to the autocomplete array
			Q_snprintf( commands[ count++ ], COMMAND_COMPLETION_ITEM_LENGTH, "%s %s", command, spawnAttributeTable[i].name );
		}
	}

	for( unsigned int i=0; TheNavAttributeTable[i].name && count < COMMAND_COMPLETION_MAXITEMS; ++i )
	{
		if ( !Q_strnicmp( TheNavAttributeTable[i].name, partialArg, partialArgLength ) )
		{
			// Add to the autocomplete array
			Q_snprintf( commands[ count++ ], COMMAND_COMPLETION_ITEM_LENGTH, "%s %s", command, TheNavAttributeTable[i].name );
		}
	}

	return count;
}


static TerrorNavArea::SpawnAttributeType NameToSpawnAttribute( const char *name )
{
	for( unsigned int i=0; spawnAttributeTable[i].name; ++i )
	{
		if ( !Q_stricmp( spawnAttributeTable[i].name, name ) )
		{
			return spawnAttributeTable[i].attribute;
		}
	}
	
	return TerrorNavArea::SPAWN_INVALID_ATTRIBUTE;
}


static const char *SpawnAttributeToName( TerrorNavArea::SpawnAttributeType attribute )
{
	for( unsigned int i=0; spawnAttributeTable[i].name; ++i )
	{
		if ( spawnAttributeTable[i].attribute == attribute )
		{
			return spawnAttributeTable[i].name;
		}
	}

	return NULL;
}


//--------------------------------------------------------------------------------------------------------
void TerrorEditClearAttribute( const CCommand &args )
{
	if ( args.ArgC() < 2 )
	{
		Msg( "Usage: %s <attribute1> [attribute2...]\n", args[0] );
		return;
	}
	
	for ( int i = 1; i < args.ArgC(); ++i )
	{
		TerrorNavArea::SpawnAttributeType spawnAttribute = NameToSpawnAttribute( args[i] );
		NavAttributeType navAttribute = NameToNavAttribute( args[i] );

		if ( spawnAttribute != TerrorNavArea::SPAWN_INVALID_ATTRIBUTE )
		{
			SpawnAttributeClearer clear( spawnAttribute );
			TheNavMesh->ForAllSelectedAreas( clear );
		}
		else if ( navAttribute != NAV_MESH_INVALID )
		{
			NavAttributeClearer clear( navAttribute );
			TheNavMesh->ForAllSelectedAreas( clear );
		}
		else
		{
			Msg( "Unknown attribute '%s'", args[i] );		
		}
	}
}
static ConCommand ClearAttribute( "clear_attribute", TerrorEditClearAttribute, "Remove given attribute from all areas in the selected set.", FCVAR_CHEAT, AttributeAutocomplete );


//--------------------------------------------------------------------------------------------------------
class SpawnAttributeToggler
{
public:
	SpawnAttributeToggler( TerrorNavArea::SpawnAttributeType attribute )
	{
		m_attribute = attribute;
	}
	
	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;
		
		// only toggle if dealing with a single selected area
		if ( TheNavMesh->IsSelectedSetEmpty() && area->HasSpawnAttributes( m_attribute ) )
		{
			area->RemoveSpawnAttributes( m_attribute );
		}
		else
		{
			area->SetSpawnAttributes( m_attribute );
		}
		
		return true;
	}
		
	TerrorNavArea::SpawnAttributeType m_attribute;
};


//--------------------------------------------------------------------------------------------------------
void TerrorEditMarkAttribute( const CCommand &args )
{
	if( !TheNavMesh->TestFilesWritable( ) )
		return;		

	if ( args.ArgC() < 2 )
	{
		Msg( "Usage: %s <attribute> [attribute2...]\n", args[0] );
		return;
	}

	for ( int i = 1; i < args.ArgC(); ++i )
	{
		TerrorNavArea::SpawnAttributeType spawnAttribute = NameToSpawnAttribute( args[i] );
		NavAttributeType navAttribute = NameToNavAttribute( args[i] );

		if ( spawnAttribute != TerrorNavArea::SPAWN_INVALID_ATTRIBUTE )
		{
			SpawnAttributeToggler toggle( spawnAttribute );	
			TheNavMesh->ForAllSelectedAreas( toggle );
		}
		else if ( navAttribute != NAV_MESH_INVALID )
		{
			NavAttributeToggler clear( navAttribute );
			TheNavMesh->ForAllSelectedAreas( clear );
		}
		else
		{
			Msg( "Unknown attribute '%s'", args[i] );	
		}
	}
}
static ConCommand MarkAttribute( "mark", TerrorEditMarkAttribute, "Set attribute of selected area.", FCVAR_CHEAT, AttributeAutocomplete );

//--------------------------------------------------------------------------------------------------------
void TerrorEditSelectInvalidFinaleNoSpawn( void )
{
	TheTerrorNavMesh()->ClearSelectedSet();

	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];

		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_NO_MOBS ) && !area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) )
		{
			TheTerrorNavMesh()->AddToSelectedSet( area );
		}
	}
}
static ConCommand SelectInvalidFinaleNoSpawn( "select_invalid_finale_nospawn", TerrorEditSelectInvalidFinaleNoSpawn, "Selects all FINALE_NOSPAWN areas that aren't also FINALE.", FCVAR_CHEAT );


//--------------------------------------------------------------------------------------------------------
void TerrorEditSelectWithAttribute( const CCommand &args )
{
	TheTerrorNavMesh()->ClearSelectedSet();

	if ( args.ArgC() != 2 )
	{
		Msg( "Usage: %s <attribute>\n", args[0] );
		return;
	}

	TerrorNavArea::SpawnAttributeType spawnAttribute = NameToSpawnAttribute( args[1] );

	int count = 0;

	if ( spawnAttribute != TerrorNavArea::SPAWN_INVALID_ATTRIBUTE )
	{
		FOR_EACH_VEC( TheNavAreas, it )
		{
			TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];

			if ( area->HasSpawnAttributes( spawnAttribute ) )
			{
				TheTerrorNavMesh()->AddToSelectedSet( area );
				++count;
			}
		}
	}
	else
	{
		NavAttributeType navAttribute = NameToNavAttribute( args[1] );
		if ( navAttribute != NAV_MESH_INVALID )
		{
			FOR_EACH_VEC( TheNavAreas, it )
			{
				CNavArea *area = TheNavAreas[ it ];

				if ( area->GetAttributes() & navAttribute )
				{
					TheTerrorNavMesh()->AddToSelectedSet( area );
					++count;
				}
			}
		}
		else
		{
			Msg( "Unknown attribute '%s'", args[1] );		
		}
	}

	Msg( "%d areas added to selection\n", count );
}
static ConCommand SelectWithAttribute( "select_with_attribute", TerrorEditSelectWithAttribute, "Selects areas with the given attribute.", FCVAR_CHEAT, AttributeAutocomplete );


//--------------------------------------------------------------------------------------------------------
void TerrorEditSelectCliff( void )
{
	TheTerrorNavMesh()->ClearSelectedSet();

	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];

		if ( area->GetAttributes() & NAV_MESH_CLIFF )
		{
			TheTerrorNavMesh()->AddToSelectedSet( area );
		}
	}
}
static ConCommand SelectCliff( "select_cliff", TerrorEditSelectCliff, "Selects all NAV_MESH_CLIFF areas.", FCVAR_CHEAT );

//--------------------------------------------------------------------------------------------------------------
void TerrorMeasureTravelDistance( void )
{
	CNavArea *from = TheNavMesh->GetMarkedArea();
	if (!from)
	{
		Warning( "ERROR: First mark the 'from' area.\n" );
		return;
	}

	TerrorNavArea *to = TheTerrorNavMesh()->GetEditArea();
	if (!to)
	{
		Warning( "ERROR: First point at the 'to' area.\n" );
		return;
	}

	ShortestPathCost cost;
	float distance = NavAreaTravelDistance( from, to, cost );
	
	CCSPlayer *player = (CCSPlayer *)UTIL_GetListenServerHost();
	if (player)
	{
		static char str[128];
		Q_snprintf( str, 128, "Travel distance is %3.2f\n", distance );
		player->HintMessage( str, true, true );
	}
	Msg( "Travel distance is %3.2f\n", distance );	
	
	TheNavMesh->CommandNavUnmark();
}
static ConCommand MeasureTravelDistance( "travel_distance", TerrorMeasureTravelDistance, "Build the shortest path from the previously marked area to the currently selected one and print the length of that path.", FCVAR_CHEAT );

void current_flow_distance_f( const CCommand &args )
{
	CTerrorPlayer *player = dynamic_cast<CTerrorPlayer*>( UTIL_GetCommandClient() );
	if ( !player )
		return;

	const float flowDist = player->GetFlowDistance();
	const float flowPct = TheTerrorNavMesh()->GetMaxFlowDistance() > 0 ? 100.0f * player->GetFlowDistance() / TheTerrorNavMesh()->GetMaxFlowDistance() : 0.0f;
	Msg("Current flow distance: %f / %f %% \n", flowDist, flowPct );
}
static ConCommand current_flow_distance( "current_flow_distance", current_flow_distance_f, "Reports the flow distance for the local player", FCVAR_CHEAT );


//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
TerrorNavMesh::TerrorNavMesh( void )
{
	m_editArea = NULL;
	m_editFogPlace = UNDEFINED_PLACE;
	m_maxFlowDistance = 0.0f;
	m_maxNonCheckpointFlowDistance = 0.0f;
	m_battlefieldFlowThreshold = FLT_MAX;
	m_zeroFlowArea = NULL;
	m_rescueVehicleArea = NULL;
	m_goalArea = NULL;
	m_isFlowValid = false;
	m_requiresReanalyze = false;

	m_boundaryAreas.RemoveAll();
	m_boundaryNotClearedAreas.RemoveAll();
	m_boundaryAreaUpdateIndex = 0;
	m_flowRecomputeTimer.Invalidate();
}


//--------------------------------------------------------------------------------------------------------
/**
 * CNavArea factory
 */
static TerrorNavArea *s_pPreallocatedAreaBase;
static TerrorNavArea *s_pNextPreallocatedArea;
static TerrorNavArea *s_pNextPreallocatedLimit;

void TerrorNavMesh::PreLoadAreas( int nAreas )
{
	// The preallocated area array is 128 byte aligned, so every area must span whole cache lines.
	COMPILE_TIME_ASSERT( IsDebug() || sizeof( TerrorNavArea ) % 128 == 0 );

	if ( !IsDebug() )
	{
		if ( sizeof(TerrorNavArea) % 128 != 0 )
		{
#ifndef _LINUX
			Warning( "******** Alignment of TerrorNavArea bad! ( sizeof(TerrorNavArea) %% 128 != 0 ) ******** \n" );
			Warning( "******** If you get this message, double check the placement of all the members of CNavAreaCriticalData ******** \n" );
			Warning( "******** Also doublecheck TerrorNavArea::m_padToCacheLine. Remove stuff from there if necessary.\n" );
			Warning( "******** Size = %d\n", sizeof( TerrorNavArea ) );
			DebuggerBreakIfDebugging();
#endif
		}

		// Before loading areas, need to get contiguous hunk allocation on a 128 byte boundary
		byte *p = (unsigned char*)engine->AllocLevelStaticDataName( nAreas * sizeof(TerrorNavArea) + 128, "navareas" );
		s_pPreallocatedAreaBase = s_pNextPreallocatedArea = AlignValue( (TerrorNavArea *)p, 128 );
		s_pNextPreallocatedLimit = s_pNextPreallocatedArea + nAreas;
	}
	m_requiresReanalyze = false;
}


CNavArea *TerrorNavMesh::CreateArea( void ) const
{
	if ( !IsDebug() && s_pNextPreallocatedArea < s_pNextPreallocatedLimit )
	{
		TerrorNavArea *pArea = s_pNextPreallocatedArea++;
		Construct( pArea );
		return pArea;
	}
	return new TerrorNavArea;
}


//--------------------------------------------------------------------------------------------------------
void TerrorNavMesh::DestroyArea( CNavArea *pArea ) const
{
	TerrorNavArea::gm_wanderingPopulationRequests.RemoveAll();

	int index = pArea->GetIndex();
	TheNavAreas.FastRemove( index );
	if ( index < TheNavAreas.Count() )
	{
		TheNavAreas[index]->SetIndex( index );
	}

	if ( !IsDebug() && pArea >= s_pPreallocatedAreaBase && s_pPreallocatedAreaBase < s_pNextPreallocatedLimit )
	{
		Destruct( pArea );
	}
	else
	{
		delete pArea;
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Remove an area from the mesh
 */
void TerrorNavMesh::RemoveNavArea( CNavArea *area )
{
	CNavMesh::RemoveNavArea( area );

	for ( int i=0; i<m_checkpoints.Count(); ++i )
	{
		m_checkpoints[i]->OnNavAreaRemoved( area );
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * (EXTEND) invoked when server loads a new map
 */
void TerrorNavMesh::OnServerActivate( void )
{
	m_boundaryAreas.RemoveAll();
	m_boundaryNotClearedAreas.RemoveAll();
	m_boundaryAreaUpdateIndex = 0;

	m_maxFlowDistance = 0.0f;
	m_maxNonCheckpointFlowDistance = 0.0f;
	m_zeroFlowArea = NULL;
	m_rescueVehicleArea = NULL;
	m_goalArea = NULL;
	m_isFlowValid = false;
	m_flowRecomputeTimer.Invalidate();

	// set up checkpoints
	InitializeCheckpoints();

	// extend
	CNavMesh::OnServerActivate();

	m_editArea = NULL;
	TerrorNavArea::ResetTerrorMarker();

	m_debugTimer.Invalidate();
}

//--------------------------------------------------------------------------------------------------------
struct ElevatorAreaInfo
{
	CFuncElevator *elevator;
	TerrorNavArea *start;
	TerrorNavArea *end;
};


//--------------------------------------------------------------------------------------------------------
void TerrorNavMesh::OnPlayerSpawned( CTerrorPlayer *player ) const
{
	WarnIfBadFlow( player );
}


//--------------------------------------------------------------------------------------------------------
void TerrorNavMesh::WarnIfBadFlow( CTerrorPlayer *player ) const
{
	// No need to track warnings on the 360 - they won't have a key bound to disable the message box
	if ( !IsPC() || engine->IsDedicatedServerForXbox() )
		return;

	// don't care during credits
	if ( FStrEq( STRING( gpGlobals->mapname ), "credits" ) )
		return;

	// only developers get to see this. Don't want customers ever getting this ugly warning.
	if ( !developer.GetBool() )
		return;

	if ( m_isFlowValid && !m_requiresReanalyze && IsAnalyzed() )
		return;

	// there is a flow error. Find the player and give him the message.
	PlayerCollector players;
	ForEachPlayer( players );
	for ( int i = 0; i < players.m_playerVector.Count(); ++i )
	{
		CBasePlayer *curPlayer = players.m_playerVector[i];
		if ( curPlayer->IsBot() )
			continue;

		// if we specified a player to show this to, skip other players.
		if ( player != NULL && curPlayer != player )
			continue;

		KeyValues *data = new KeyValues("data");
		data->SetString( "res", "Resource/UI/NavErrorMessageBox.res" );
		curPlayer->ShowViewPortPanel( PANEL_MESSAGE_BOX, true, data );
		data->deleteThis();
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Compute "flow" distances for each nav area.  This is the traversal distance to reach the checkpoint.
 * To calculate these, we flood-fill OUTWARDS from the checkpoint, then invert the distances as a post
 * processing step.  This means from any area you can follow a steadily increasing gradient of flow
 * to reach the next checkpoint.
 */
void TerrorNavMesh::InitializeFlowDistances( void )
{
	VPROF_BUDGET( "TerrorNavMesh::InitializeFlowDistances", "ZOMBIE" );

	// Debug.
	ZombieDebugPrint( 0, "Initializing Flow Distances...\n" );

	TerrorNavArea *startArea = ComputeFlowDistances();
	m_isFlowValid = ( startArea != NULL );
	WarnIfBadFlow();
	if ( !m_isFlowValid )
	{
		ZombieDebugPrint( 1, "Flow Error: No starting area found via flow!\n" );
		ZombieDebugPrint( 0, "...Flow done!\n" );
		return;
	}

	// let bot manager know flow distances have changed
	TheZombieManager->OnFlowDistancesInitialized( startArea );
	TheDirector->OnFlowDistancesInitialized( startArea );

	ZombieDebugPrint( 0, "...Flow done!\n" );
}


//--------------------------------------------------------------------------------------------------------
class ScrimmageUpdate
{
public:
	ScrimmageUpdate()
	{
		m_highSurvivor = TheDirector->GetTacticalServices()->GetHighestFlowSurvivor();
		m_highSurvivorFlow = (m_highSurvivor) ? m_highSurvivor->GetFlowDistance() : 0.0f;
		m_lowSurvivor = TheDirector->GetTacticalServices()->GetHighestFlowSurvivor();
		m_lowSurvivorFlow = (m_lowSurvivor) ? m_lowSurvivor->GetFlowDistance() : 0.0f;
	}

	bool operator()( CTerrorPlayer *player )
	{
		if ( player->IsAlive() || player->GetTeamNumber() != TEAM_ZOMBIE )
			return true;

		float flow = player->GetLineOfScrimmageFlow();
		if ( flow > 0 )
		{
			PlayerFlowType data = { player, flow - m_highSurvivorFlow, flow - m_lowSurvivorFlow };
			m_deadPZs.AddToTail( data );
		}

		return true;
	}

	void RecomputeLinesOfScrimmage( void )
	{
		m_highSurvivorFlow = (m_highSurvivor) ? m_highSurvivor->GetFlowDistance() : 0.0f;
		m_lowSurvivorFlow = (m_lowSurvivor) ? m_lowSurvivor->GetFlowDistance() : 0.0f;

		for ( int i=0; i<m_deadPZs.Count(); ++i )
		{
			m_deadPZs[i].player->UpdateLineOfScrimmage( m_deadPZs[i].highFlowDelta + m_highSurvivorFlow, m_deadPZs[i].lowFlowDelta + m_lowSurvivorFlow );
		}
	}

private:
	struct PlayerFlowType
	{
		CTerrorPlayer *player;
		float highFlowDelta;
		float lowFlowDelta;
	};

	CTerrorPlayer *m_highSurvivor;
	float m_highSurvivorFlow;
	CTerrorPlayer *m_lowSurvivor;
	float m_lowSurvivorFlow;
	CUtlVector< PlayerFlowType > m_deadPZs;
};


//--------------------------------------------------------------------------------------------------------
/**
 * Recompute flow due to map geometry change, such as a breakable wall opening
 */
void TerrorNavMesh::RecomputeFlowDistances( void )
{
	VPROF_BUDGET( "TerrorNavMesh::RecomputeFlowDistances", "ZOMBIE" );

	// Debug.
	float startTime = Plat_FloatTime();
	ZombieDebugPrint( 0, "Recomputing Flow Distance...\n" );

	// Save off line of scrimmage distance for dead PZs
	ScrimmageUpdate scrimmageUpdate;
	ForEachTerrorPlayer( scrimmageUpdate );

	// Compute flow distances
	TerrorNavArea *startArea = ComputeFlowDistances();
	m_isFlowValid = ( startArea != NULL );
	WarnIfBadFlow();
	if ( !m_isFlowValid )
	{
		ZombieDebugPrint( 1, "Flow Error: No starting area found via flow!\n" );
		ZombieDebugPrint( 0, "...Flow done!\n" );
		return;
	}

	// Compute a new escape route
	TheZombieManager->OnFlowDistancesRecomputed( startArea );
	TheDirector->OnFlowDistancesRecomputed( startArea );

	// Pick new lines of scrimmage for dead PZs along the new escape route
	scrimmageUpdate.RecomputeLinesOfScrimmage();

	float timeSpent = ( Plat_FloatTime() - startTime ) * 1000.0f;
	ZombieDebugPrint( 0, "...Flow done(%f ms)!\n", timeSpent );
}


//--------------------------------------------------------------------------------------------------------
bool TerrorNavMesh::ComputeDirectedFlowDistances( TerrorNavArea::FlowType type, TerrorNavArea *startArea, TerrorNavArea *endArea )
{
	// keep track of where flow starts
	m_zeroFlowArea = startArea;

	//
	// Flood-fill outwards, marking flow distance as we go.
	// When we reach an area, stop if it already has a lesser flow distance
	//
	CNavArea::ClearSearchLists();

	TerrorNavArea *startSearchArea = ( type == TerrorNavArea::INCREASING_AWAY_FROM_START ) ? startArea : endArea;
	TerrorNavArea *endSearchArea   = ( type == TerrorNavArea::INCREASING_AWAY_FROM_START ) ? endArea : startArea;

	startSearchArea->SetFlowDistance( 0.0f, type );
	startSearchArea->AddToOpenList();
	startSearchArea->Mark();

	float endSearchAreaFlow = 999999999.9f;

	CUtlVectorFixedGrowable< const NavConnect *, 64 > adjAreaVector;
	bool reachedGoal = false;

	float flMaxSurvivorClimbHeight = NavFlowMaxSurvivorClimbHeight.GetFloat();
	float flMaxSurvivorDropHeight = NavFlowMaxSurvivorDropHeight.GetFloat();

	while( !CNavArea::IsOpenListEmpty() )
	{
		// get next area to check
		TerrorNavArea *area = (TerrorNavArea *)CNavArea::PopOpenList();

		if ( area->HasAttributes( TerrorNavArea::NAV_TANK_ONLY | TerrorNavArea::NAV_MOB_ONLY | TerrorNavArea::NAV_PLAYERCLIP ) )
		{
			// don't pass through special walls
			continue;
		}

		if ( area->IsBlocked( TEAM_SURVIVOR, true ) )
		{
			// don't pass through blocked areas
			continue;
		}

		// track lowest/highest travel distance
		if ( area == endSearchArea )
		{
			endSearchAreaFlow = area->GetFlowDistance( type );
			reachedGoal = true;
		}

		// explore adjacent floor areas
		adjAreaVector.RemoveAll();

		if ( type == TerrorNavArea::INCREASING_AWAY_FROM_START )
		{
			// outgoing flow is used by the Infected, so treat all connections as 2-way
			// and ignore vertical discontinuities
			for( int dir=0; dir<NUM_DIRECTIONS; ++dir )
			{
				// gather one-way links INTO this area 
				const NavConnectVector *adjVector = area->GetIncomingConnections( (NavDirType)dir );
				FOR_EACH_VEC( (*adjVector), oit )
				{
					TerrorNavArea *adjArea = (TerrorNavArea *)(*adjVector)[ oit ].area;
					if ( !adjArea->HasAttributes( TerrorNavArea::NAV_PLAYERCLIP ) )
						adjAreaVector.AddToTail( &(*adjVector)[ oit ] );
				}

				// collect all OUTGOING links from this area to adjacent areas
				adjVector = area->GetAdjacentAreas( (NavDirType)dir );
				FOR_EACH_VEC( (*adjVector), bit )
				{
					TerrorNavArea *adjArea = (TerrorNavArea *)(*adjVector)[ bit ].area;
					if ( !adjArea->HasAttributes( TerrorNavArea::NAV_PLAYERCLIP ) )
						adjAreaVector.AddToTail( &(*adjVector)[ bit ] );
				}
			}
		}
		else
		{
			// collect all INCOMING links into this area (since we're traversing backwards)
			for( int dir=0; dir<NUM_DIRECTIONS; ++dir )
			{
				// gather one-way links
				const NavConnectVector *adjVector = area->GetIncomingConnections( (NavDirType)dir );
				FOR_EACH_VEC( (*adjVector), oit )
				{
					TerrorNavArea *adjArea = (TerrorNavArea *)(*adjVector)[ oit ].area;
					if ( !adjArea->HasAttributes( TerrorNavArea::NAV_PLAYERCLIP ) )
						adjAreaVector.AddToTail( &(*adjVector)[ oit ] );
				}

				// gather bidirectional links
				adjVector = area->GetAdjacentAreas( (NavDirType)dir );
				FOR_EACH_VEC( (*adjVector), bit )
				{
					TerrorNavArea *adjArea = (TerrorNavArea *)(*adjVector)[ bit ].area;
					if ( adjArea->IsConnected( area, NUM_DIRECTIONS ) && !adjArea->HasAttributes( TerrorNavArea::NAV_PLAYERCLIP ) )
						adjAreaVector.AddToTail( &(*adjVector)[ bit ] );
				}
			}
		}

 		float flAreaHighestZ = area->GetHighestZ();
 		float flAreaLowestZ = area->GetLowestZ();

		FOR_EACH_VEC( adjAreaVector, vit )
		{
			const NavConnect *pConnect = adjAreaVector[ vit ];
			TerrorNavArea *adjArea = (TerrorNavArea *)pConnect->area;

			// check for extreme vertical discontinuities that Survivors cannot cross
			// do NOT limit vertical discontinuities for AWAY_FROM_START flow, since Infected use it
			if ( type == TerrorNavArea::INCREASING_TOWARD_GOAL )
			{
 				float flAdjAreaHighestZ = adjArea->GetHighestZ();
 				float flAdjAreaLowestZ = adjArea->GetLowestZ();

				if ( ( ( flAreaHighestZ - flAdjAreaLowestZ ) > flMaxSurvivorClimbHeight ) || ( ( flAdjAreaHighestZ - flAreaLowestZ ) > flMaxSurvivorDropHeight ) )
				{
					// Not guaranteed to be able to climb or drop down to here, try a conservative test to see if it's impossible to jump/drop to the area

					if ( ( flAreaLowestZ - flAdjAreaHighestZ ) > flMaxSurvivorClimbHeight )
					{
						// too high to jump
						continue;
					}

					if ( ( flAdjAreaLowestZ - flAreaHighestZ ) > flMaxSurvivorDropHeight )
					{
						// too far down to drop
						continue;
					}

					// Got past the conservative tests, get the actual z-delta and compare
					float flDeltaZ = adjArea->GetZDeltaAtEdgeToArea( *area );

					if ( flDeltaZ > flMaxSurvivorClimbHeight )
					{
						// too high to jump
						continue;
					}
					else if ( -flDeltaZ > flMaxSurvivorDropHeight )
					{
						// too far down to drop
						continue;
					}
				}
			}

			// compute flow
			// Order of operations here is tuned to limit 360 penalties [7/3/2008 tom]
			Assert( pConnect->length > 0 );
			float between = pConnect->length;
			float adjacentFlow = adjArea->GetFlowDistance( type );
			float newFlow = area->GetFlowDistance( type ) + between;

			if ( adjacentFlow < 0.0f || adjacentFlow > newFlow   )
			{
				adjArea->SetFlowDistance( newFlow, type );
				adjArea->Mark();

				if ( !adjArea->IsOpen() )
				{
					// Since we're doing a breadth-first search, this area will end up at the end of the list.
					// Adding it to the tail explicitly saves us a bunch of list traversals.
					adjArea->AddToOpenListTail();
				}
			}
		}

		// collect areas linked by ladders		
		const int maxLadderLinks = 16;
		TerrorNavArea *ladderLink[ maxLadderLinks ];
		int ladderLinkCount = 0;

		// check up ladders
		const NavLadderConnectVector *ladders = area->GetLadders( CNavLadder::LADDER_UP );
		if ( ladders )
		{
			FOR_EACH_VEC( (*ladders), it )
			{
				const CNavLadder *ladder = (*ladders)[ it ].ladder;
				if ( !ladder->IsUsableByTeam( TEAM_SURVIVOR ) )
					continue;

				// do not use BEHIND connection, as its very hard to get to when going up a ladder
				if ( ladder->m_topForwardArea && ladderLinkCount < maxLadderLinks )
				{
					ladderLink[ ladderLinkCount++ ] = (TerrorNavArea *)ladder->m_topForwardArea;
				}

				if ( ladder->m_topLeftArea && ladderLinkCount < maxLadderLinks )
				{
					ladderLink[ ladderLinkCount++ ] = (TerrorNavArea *)ladder->m_topLeftArea;
				}

				if ( ladder->m_topRightArea && ladderLinkCount < maxLadderLinks )
				{
					ladderLink[ ladderLinkCount++ ] = (TerrorNavArea *)ladder->m_topRightArea;
				}
			}
		}

		// check down ladders
		ladders = area->GetLadders( CNavLadder::LADDER_DOWN );
		if ( ladders )
		{
			FOR_EACH_VEC( (*ladders), it )
			{
				const CNavLadder *ladder = (*ladders)[ it ].ladder;
				if ( !ladder->IsUsableByTeam( TEAM_SURVIVOR ) )
					continue;

				if ( ladder->m_bottomArea && ladderLinkCount < maxLadderLinks )
				{
					ladderLink[ ladderLinkCount++ ] = (TerrorNavArea *)ladder->m_bottomArea;
				}
			}
		}

		// check elevators
		FOR_EACH_VEC( area->GetElevatorAreas(), eit )
		{
			CNavArea *elevatorArea = area->GetElevatorAreas()[ eit ].area;

			// you can ride a func_elevator up from start to get here (end)
			if ( elevatorArea && ladderLinkCount < maxLadderLinks )
			{
				ladderLink[ ladderLinkCount++ ] = (TerrorNavArea *)elevatorArea;
			}
		}

		// check collected ladder/elevator areas
		for( int i=0; i<ladderLinkCount; ++i )
		{
			float between = ( ladderLink[i]->GetCenter() - area->GetCenter() ).Length();
			float newFlow = area->GetFlowDistance( type ) + between;

			if ( newFlow < ladderLink[i]->GetFlowDistance( type ) || ladderLink[i]->GetFlowDistance( type ) < 0.0f )
			{
				ladderLink[i]->SetFlowDistance( newFlow, type );
				ladderLink[i]->Mark();

				if ( !ladderLink[i]->IsOpen() )
				{
					// Since we're doing a breadth-first search, this area will end up at the end of the list.
					// Adding it to the tail explicitly saves us a bunch of list traversals.
					ladderLink[i]->AddToOpenListTail();
				}
			}		
		}
	}

	if ( !reachedGoal )
	{
		ZombieDebugPrint( 1, "Flow Error: Goal not reached...\n" );
	
		// flow did not reach all the way through the environment
		if ( type == TerrorNavArea::INCREASING_AWAY_FROM_START )
		{
			ZombieDebugPrint( 2, "Started at start..." );
		}
		else
		{
			ZombieDebugPrint( 2, "Started at goal..." );
		}

		ZombieDebugPrint( 2, "Start %d(%f %f %f), End %d(%f %f %f)\n", startArea->GetID(), startArea->GetCenter().x, startArea->GetCenter().y, startArea->GetCenter().z,
			endArea->GetID(), endArea->GetCenter().x, endArea->GetCenter().y, endArea->GetCenter().z );

		return false;
	}

	if ( type == TerrorNavArea::INCREASING_TOWARD_GOAL )
	{
		//
		// Now, go through and "invert" the flow distances to be zero at the starting checkpoint
		// and increase towards the goal area.
		//
		FOR_EACH_VEC( TheNavAreas, fit )
		{
			TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ fit ];

			if ( !area->IsMarked() )
			{
				// this area is not reachable
				area->SetFlowDistance( INVALID_FLOW, type );
				continue;
			}

			// invert the flow distance
			area->SetFlowDistance( endSearchAreaFlow - area->GetFlowDistance( type ), type );

			// keep track of farthest flow distance
			float flow = area->GetFlowDistance( type );
			if ( flow > m_maxFlowDistance )
			{
				m_maxFlowDistance = flow;
			}

			if ( flow > m_maxNonCheckpointFlowDistance && !area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
			{
				m_maxNonCheckpointFlowDistance = flow;
			}
		}
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return an area at the end of this map (checkpoint or finale)
 */
TerrorNavArea *TerrorNavMesh::FindGoalArea( void ) const
{
	TerrorNavArea *endArea = NULL;

	CBaseEntity *pFlowTarget = gEntList.FindEntityByName( NULL, "nav_flow_target");
	if ( pFlowTarget )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(GetNearestNavArea( pFlowTarget, 0, 200.0f ));
		if ( area )
		{
			ZombieDebugPrint( 1, "Goal area set by a nav_flow_target!\n" );
			return area;
		}
	}

	if ( endArea == NULL )
	{
		const Checkpoint *checkpoint = GetLastCheckpoint();
		endArea = ( checkpoint ) ? checkpoint->GetLargestArea() : NULL;
		if ( endArea )
		{
			ZombieDebugPrint( 1, "Goal area set by checkpoint!\n" );
		}
	}

	if ( endArea == NULL )
	{
		// no outward facing checkpoint - look for finale region

		CBaseEntity *radio = gEntList.FindEntityByClassname( NULL, "trigger_finale" );
		if ( radio )
		{
			TerrorNavArea *area = static_cast< TerrorNavArea * >(GetNearestNavArea( radio, 0, 200.0f ));
			if ( area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) )
			{
				ZombieDebugPrint( 1, "Goal area set by finale attribute and radio!\n" );
				return area;
			}
		}

		CBaseEntity *healthCabinet = NULL;
		while ( (healthCabinet = gEntList.FindEntityByClassname( healthCabinet, "prop_health_cabinet" )) != NULL )
		{
			TerrorNavArea *area = static_cast< TerrorNavArea * >(GetNearestNavArea( healthCabinet, 0, 200.0f ));
			if ( area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) )
			{
				ZombieDebugPrint( 1, "Goal area set by finale attribute and health cabinet!\n" );
				return area;
			}
		}

		// we have to choose a FINALE area that is also walkable/reachable by the Survivors
		// so, we are going to look for FINALE + RESCUE_CLOSET areas
		FOR_EACH_VEC( TheNavAreas, nit )
		{
			TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ nit ];

			if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) &&
				 area->HasSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_CLOSET ) )
			{
				ZombieDebugPrint( 1, "Goal area set by finale and rescue closet attributes, ie. the finale is reachable.\n" );
				return area;
			}
		}

		// no RESCUE_VEHICLE area - choose a FINALE area in the center of the finale region
		Extent finaleBounds;
		finaleBounds.lo.x = 999999999.9f;
		finaleBounds.lo.y = 999999999.9f;
		finaleBounds.lo.z = 999999999.9f;
		finaleBounds.hi.x = -999999999.9f;
		finaleBounds.hi.y = -999999999.9f;
		finaleBounds.hi.z = -999999999.9f;

		FOR_EACH_VEC( TheNavAreas, it )
		{
			TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];

			if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) )
			{
				Extent areaExtent;
				area->GetExtent( &areaExtent );
				finaleBounds.Encompass( areaExtent );	
			}
		}

		Vector centroid = ( finaleBounds.lo + finaleBounds.hi ) / 2.0f;

		// find finale area nearest the centroid of the finale region
		float closeRangeSq = 999999999.9f;

		FOR_EACH_VEC( TheNavAreas, it )
		{
			TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];

			if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) )
			{
				float rangeSq = ( area->GetCenter() - centroid ).LengthSqr();
				if ( rangeSq < closeRangeSq )
				{
					closeRangeSq = rangeSq;
					endArea = area;
				}
			}
		}

		if ( endArea )
		{
			ZombieDebugPrint( 1, "Goal area set by finale attribute at center of area, note the quality is questionable - ie. may not be reachable.\n" );
		}

		if ( NavDebugFinaleArea.GetBool() )
		{
			if ( endArea )
			{
				endArea->DrawFilled( 255, 255, 0, 255, 99999.9f );
			}

			NDebugOverlay::Box( vec3_origin, finaleBounds.lo, finaleBounds.hi, 255, 255, 0, 255, 9999999.9f );
		}
	}

	if ( endArea == NULL )
	{
		CBaseEntity *pFlowTarget = gEntList.FindEntityByName( NULL, "nav_cordon_flow_target");
		if ( pFlowTarget )
		{
			TerrorNavArea *area = static_cast< TerrorNavArea * >(GetNearestNavArea( pFlowTarget, 0, 200.0f ));
			pFlowTarget = gEntList.FindEntityByName( pFlowTarget, "nav_cordon_flow_target");
			if ( pFlowTarget )
			{
				ZombieDebugPrint( 1, "Flow Warning: Found multiple nav_cordon_flow_target(s).\n" );
			}
			if ( area )
			{
				ZombieDebugPrint( 1, "Goal area set by nav_cordon_flow_target.\n" );
				return area;
			}
		}
	}

	return endArea;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Count the number of areas ("depth") we must traverse to 
 * leave the RESCUE_VEHICLE region
 */
class RescueVehicleAreaDepth
{
public:
	RescueVehicleAreaDepth( void )
	{
		m_depth = 0;
	}

	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;

		if ( !area->HasSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_VEHICLE ) )
		{
			// we've left the vehicle - follow parent pointers to count how "deep" this is from starting area
			const int maxDepth = 16;
			int depth = 0;
			for( CNavArea *deep = area->GetParent(); deep && depth < maxDepth; deep = deep->GetParent() )
			{
				++depth;
			}

			// track the deepest
			if ( depth > m_depth )
			{
				m_depth = depth;
			}
			
			return false;
		}

		return true;
	}

	int m_depth;
};


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void TerrorNavMesh::SpewUnconnectedAreas()
{
	if ( !z_spew_areas.GetBool() )
		return;

	ZombieDebugPrint( 1, "Unconnected Area(s):\n" );

	FOR_EACH_VEC( TheNavAreas, iArea )
	{
		TerrorNavArea *pArea = static_cast<TerrorNavArea*>( TheNavAreas[iArea] );
		if ( !pArea )
			continue;

		if ( pArea->GetFlowDistance() == INVALID_FLOW )
		{
			ZombieDebugPrint( 2, "Area %d(%f %f %f)\n", pArea->GetID(), pArea->GetCenter().x, pArea->GetCenter().y, pArea->GetCenter().z );			
		}
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Low-level computation of flow 
 */
TerrorNavArea *TerrorNavMesh::ComputeFlowDistances( void )
{
	return s_TerrorNavMesh_ComputeFlowDistances.Invoke( [&]() -> TerrorNavArea *
	{
	VPROF_BUDGET( "TerrorNavMesh::ComputeFlowDistances", "ZOMBIE" );

	// make sure Tank and Zombie wall flags are set
	ProcessBreakables();

	Vector vWorldMins, vWorldMaxs;
	GetWorldEntity()->GetWorldBounds( vWorldMins, vWorldMaxs );

	CUtlVector< TerrorNavArea * > battlestationVector;
	CUtlVector< TerrorNavArea * > rescueVehicleVector;

	// invalidate all flow distances
	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];

		Vector vCorner;
		if ( !area->IsBlocked( TEAM_ANY, true ) )
		{
			if ( area->m_attributeFlags & NAV_MESH_OUTSIDE_WORLD )
			{
				area->MarkAsBlocked( TEAM_ANY, GetWorldEntity(), false );
			}
			else
			{
				for ( int i = 0; i < NUM_CORNERS; i++ )
				{
					vCorner = area->GetCorner( (NavCornerType)i );
					if ( !IsPointInBox( vCorner, vWorldMins, vWorldMaxs ) )
					{
						area->MarkAsBlocked( TEAM_ANY, GetWorldEntity(), false );
						break;
					}
				}
			}
		}

		area->SetFlowDistance( INVALID_FLOW, TerrorNavArea::INCREASING_AWAY_FROM_START );
		area->SetFlowDistance( INVALID_FLOW, TerrorNavArea::INCREASING_TOWARD_GOAL );
		area->RemoveSpawnAttributes( TerrorNavArea::SPAWN_ESCAPE_ROUTE );

		// collect all battlestations
		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_BATTLESTATION ) )
		{
			battlestationVector.AddToTail( area );
		}

		// collect all rescue vehicle areas
		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_VEHICLE ) )
		{
			rescueVehicleVector.AddToTail( area );
		}
	}
	m_maxFlowDistance = 0.0f;
	m_maxNonCheckpointFlowDistance = 0.0f;

	// Spew all battle station and vehicle areas.
	if ( ZombieDebug.GetBool() && z_spew_areas.GetBool() )
	{
		int nBattleStationCount = battlestationVector.Count();
		ZombieDebugPrint( 1, "Battle Stations = %d:\n", nBattleStationCount );
		for ( int iStation = 0; iStation < nBattleStationCount; ++iStation )
		{
			TerrorNavArea *pArea = battlestationVector[iStation];
			if ( !pArea )
				continue;

			ZombieDebugPrint( 2, "Station: %d(%f %f %f)\n", pArea->GetID(), pArea->GetCenter().x, pArea->GetCenter().y, pArea->GetCenter().z );
		}

		int nRescueCount = rescueVehicleVector.Count();
		ZombieDebugPrint( 1, "Rescue Vehicles = %d:\n", nRescueCount );
		for ( int iRescue = 0; iRescue < nRescueCount; ++iRescue )
		{
			TerrorNavArea *pArea = rescueVehicleVector[iRescue];
			if ( !pArea )
				continue;

			ZombieDebugPrint( 2, "Vehicle: %d(%f %f %f)\n", pArea->GetID(), pArea->GetCenter().x, pArea->GetCenter().y, pArea->GetCenter().z );
		}
	}

	Vector startSpot;
	TerrorNavArea *startArea = NULL;
	if ( !GetPlayerSpawnPosition( INVALID_SURVIVOR_CHARACTER, &startSpot, NULL, &startArea ) || startArea == NULL )
	{
		if ( startArea == NULL )
		{
			ZombieDebugPrint( 1, "Flow Error: Failed to spawn player at (%f %f %f), NO starting area!\n", startSpot.x, startSpot.y, startSpot.z );
		}
		else
		{
			ZombieDebugPrint( 1, "Flow Error: Failed to spawn player at (%f %f %f), in area %d(%f %f %f)!\n", startSpot.x, startSpot.y, startSpot.z,
				startArea->GetID(), startArea->GetCenter().x, startArea->GetCenter().y, startArea->GetCenter().z );
		}
		return NULL;
	}
	else
	{
		ZombieDebugPrint( 1, "Player starting area = %d(%f %f %f)\n", startArea->GetID(), startArea->GetCenter().x, startArea->GetCenter().y, startArea->GetCenter().z );
	}

	m_goalArea = FindGoalArea();
	if ( m_goalArea == NULL )
	{
		ZombieDebugPrint( 1, "Flow Error: No goal area found!\n" );
		return NULL;
	}
	else if ( m_goalArea->IsBlocked( TEAM_ANY ) )
	{
		ZombieDebugPrint( 1, "Flow Error: Goal area is blocked!\n" );
		return NULL;
	}
	else
	{
		ZombieDebugPrint( 1, "Goal area = %d(%f %f %f)\n", m_goalArea->GetID(), m_goalArea->GetCenter().x, m_goalArea->GetCenter().y, m_goalArea->GetCenter().z );
	}

	// compute actual flow values
	if ( !ComputeDirectedFlowDistances( TerrorNavArea::INCREASING_TOWARD_GOAL, startArea, m_goalArea ) )
	{
		SpewUnconnectedAreas();
		return NULL;
	}

	if ( !ComputeDirectedFlowDistances( TerrorNavArea::INCREASING_AWAY_FROM_START, startArea, m_goalArea ) )
	{
		SpewUnconnectedAreas();
		return NULL;
	}

	SpewUnconnectedAreas();

	// compute battlefield threshold
	m_battlefieldFlowThreshold = FLT_MAX;

	FOR_EACH_VEC( battlestationVector, bit )
	{
		if ( battlestationVector[ bit ]->GetFlowDistance() < m_battlefieldFlowThreshold )
		{
			m_battlefieldFlowThreshold = battlestationVector[ bit ]->GetFlowDistance();
		}
	}

	// find the "deepest" rescue vehicle area, which should be the 
	// area that is most "inside" the vehicle
	m_rescueVehicleArea = NULL;
	int maxDepth = -1;

	FOR_EACH_VEC( rescueVehicleVector, vit )
	{
		RescueVehicleAreaDepth depth;
		SearchSurroundingAreas( rescueVehicleVector[ vit ], rescueVehicleVector[ vit ]->GetCenter(), depth, -1.0f, INCLUDE_INCOMING_CONNECTIONS | INCLUDE_BLOCKED_AREAS );

		if ( depth.m_depth > maxDepth )
		{
			maxDepth = depth.m_depth;
			m_rescueVehicleArea = rescueVehicleVector[ vit ];
		}
	}

	return startArea;
	}, this );
}


//--------------------------------------------------------------------------------------------------------
void SpawnBackgroundZombies( int spawnCount, bool inPlainSight )
{
	float totalArea = 0.0f;
	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];
		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_EMPTY | TerrorNavArea::SPAWN_CHECKPOINT ) == inPlainSight )
		{
			totalArea += area->GetSizeX() * area->GetSizeY();
		}
	}

	while ( spawnCount && TheDirector->GetTacticalServices()->GetCommonInfectedCount() < ZombieBackgroundLimit.GetInt() )
	{
		float randomArea = RandomFloat( 0, totalArea );
		TerrorNavArea *area = NULL;

		FOR_EACH_VEC( TheNavAreas, it )
		{
			area = (TerrorNavArea *)TheNavAreas[ it ];
			if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_EMPTY | TerrorNavArea::SPAWN_CHECKPOINT ) != inPlainSight )
				continue;

			randomArea -= area->GetSizeX() * area->GetSizeY();
			if ( randomArea <= 0.0f )
				break;
		}

		if ( randomArea > 0.0f || area == NULL )
		{
			break;
		}

		const Vector &spot = area->FindRandomSpot();
		CBaseCombatCharacter *zombie = TheZombieManager->SpawnCommonZombie( area, spot, ZombieManager::DIRECTIVE_NONE );

		if ( zombie )
		{
			--spawnCount;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
class RescueVehicleBlocker
{
public:
	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(baseArea);
		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_VEHICLE ) )
		{
			area->MarkAsBlocked( TEAM_ANY, NULL );
		}
		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when a game round restarts
 */
void TerrorNavMesh::OnRoundRestart( void )
{
	VPROF_BUDGET( "TerrorNavMesh::OnRoundRestart", "ZOMBIE" );

	// extend
	CNavMesh::OnRoundRestart();

	if ( !IsAnalyzed() )
	{
		Warning( "The nav mesh needs a full nav_analyze\n" );
	}

	// do this before InitializeFlowDistance() so initial populations can be computed
	m_populationTimer.Invalidate();
	m_fullPopulationTimer.Invalidate();

	// compute flow distances - always do this even if map hasn't changed since this
	// invoked OnFlowDistancesRecomputed() which populates the world
	InitializeFlowDistances();

	// Compute checkpoint zones, and associate doors/breakables with them
	CheckpointRoundRestart();

	CollectBoundaryAreas();
	m_boundarySpreadTimer.Invalidate();

	m_debugTimer.Invalidate();
	m_flowRecomputeTimer.Invalidate();

	RescueVehicleBlocker blocker;
	TheNavMesh->ForAllAreas( blocker );

	// fire global game event
	IGameEvent * event = gameeventmanager->CreateEvent( "round_start_post_nav" );
	if ( event )
	{
		gameeventmanager->FireEvent( event );
	}

	if ( TheDirector->IsBackgroundMap() )
	{
		int spawnCount = ZombieBackgroundLimit.GetInt();
		SpawnBackgroundZombies( spawnCount, true );
	}
}


//--------------------------------------------------------------------------------------------------------
class DoorSetter
{
	CBaseEntity *m_door;
public:
	DoorSetter( CBaseEntity *door )
	{
		m_door = door;
		m_count = 0;
	}

	bool operator()( CNavArea *area )
	{
		TerrorNavArea *doorArea = static_cast< TerrorNavArea * >(area);
		doorArea->OnDoorCreated( m_door );
		++m_count;
		return true;
	}

	int m_count;
};


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when a door is created
 */
void TerrorNavMesh::OnDoorCreated( CBaseEntity *door )
{
	Extent doorExtent;

	CBaseDoor *funcDoor = dynamic_cast< CBaseDoor * >(door);
	if ( funcDoor )
	{
		QAngle savedAngles = funcDoor->GetLocalAngles();
		Vector savedOrigin = funcDoor->GetLocalOrigin();
		TOGGLE_STATE savedToggleState = funcDoor->m_toggle_state;

		// Closed extent
		funcDoor->SetToggleState( DOOR_CLOSED );
		door->CollisionProp()->WorldSpaceAABB( &doorExtent.lo, &doorExtent.hi );

		funcDoor->SetToggleState( savedToggleState );
		funcDoor->SetLocalOrigin( savedOrigin );
		funcDoor->SetLocalAngles( savedAngles );
	}
	else
	{
		CBasePropDoor *propDoor = dynamic_cast< CBasePropDoor * >(door);
		if ( propDoor )
		{
			propDoor->ComputeDoorExtent( &doorExtent, CBasePropDoor::DOOR_EXTENT_CLOSED );
			doorExtent.Encompass( doorExtent );
		}
		else
		{
			Assert( false );
			return;
		}
	}

	doorExtent.hi.z -= StepHeight;
	doorExtent.lo.z -= StepHeight;	// in case the areas are sitting *just* below the door
	DoorSetter setter( door );
	ForAllAreasOverlappingExtent( setter, doorExtent );
}


//--------------------------------------------------------------------------------------------------------
// Nav mesh gets loaded after entities are created - look up entities we care about
void TerrorNavMesh::PostLoadEntityScan( void )
{
	ZombieDebugPrint( 0, "Flow Debug...\n" );
	CBaseEntity *door = NULL;
	while ( (door = gEntList.FindEntityByClassname( door, "prop_door*" )) != NULL )
	{
		OnDoorCreated( door );
		if ( !V_stricmp( "checkpoint_exit", door->GetEntityName().ToCStr() ) || !V_stricmp( "checkpoint_entrance", door->GetEntityName().ToCStr() ) )
		{
			ZombieDebugPrint( 1, "Door(prop): %s (%f %f %f)\n", door->GetEntityName().ToCStr(), door->GetAbsOrigin().x, door->GetAbsOrigin().y, door->GetAbsOrigin().z );
		}
	}

	while ( (door = gEntList.FindEntityByClassname( door, "func_door*" )) != NULL )
	{
		OnDoorCreated( door );
		if ( !V_stricmp( "checkpoint_exit", door->GetEntityName().ToCStr() ) || !V_stricmp( "checkpoint_entrance", door->GetEntityName().ToCStr() ) )
		{
			ZombieDebugPrint( 1, "Door(func): %s (%f %f %f)\n", door->GetEntityName().ToCStr(), door->GetAbsOrigin().x, door->GetAbsOrigin().y, door->GetAbsOrigin().z );
		}
	}

	CBaseEntity *breakable = NULL;
	while ( (breakable = gEntList.FindEntityByClassname( breakable, "prop_physics" )) != NULL )
	{
		if ( breakable->m_iHealth == 0 )
			continue;

		if ( (breakable->GetSpawnFlags() & (SF_BREAK_MOB_ONLY|SF_BREAK_HULK_ONLY)) == 0 )
			continue;

		OnBreakableCreated( breakable );
	}

	while ( (breakable = gEntList.FindEntityByClassname( breakable, "func_breakable" )) != NULL )
	{
		if ( breakable->m_iHealth == 0 )
			continue;

		if ( (breakable->GetSpawnFlags() & (SF_BREAK_MOB_ONLY|SF_BREAK_HULK_ONLY)) == 0 )
			continue;

		OnBreakableCreated( breakable );
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when a breakable is created
 */
void TerrorNavMesh::OnBreakableCreated( CBaseEntity *breakable )
{
	m_newBreakables.AddToTail( breakable );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when a breakable is broken
 */
void TerrorNavMesh::OnBreakableBroken( CBaseEntity *broken )
{
	m_newBreakables.FindAndRemove( broken );

	Extent extent;
	broken->CollisionProp()->WorldSpaceSurroundingBounds( &extent.lo, &extent.hi );
	extent.lo.z -= HumanCrouchHeight; // if it's less than this high over an area, it blocks it

	m_oldBreakables.AddToTail( extent );

	if ( ZombieDebug.GetBool() )
	{
		NDebugOverlay::Box( vec3_origin, extent.lo, extent.hi, 0, 255, 0, 64, 5.0f );
	}
}

extern ConVar nav_recompute_flow_optimization;

//--------------------------------------------------------------------------------------------------------
void TerrorNavMesh::ProcessBreakables( void )
{
	// Build a list of nav areas to check for breakables:
	NavAreaCollector collector( true );
	int changedAreaCount = 0;

	// 1. areas covered by new breakables
	for ( int i=0; i<m_newBreakables.Count(); ++i )
	{
		CBaseEntity *breakable = m_newBreakables[i];
		if ( !breakable )
			continue;

		Extent extent;
		breakable->CollisionProp()->WorldSpaceSurroundingBounds( &extent.lo, &extent.hi );
		extent.lo.z -= HumanCrouchHeight; // if it's less than this high over an area, it blocks it

		ForAllAreasOverlappingExtent( collector, extent );
	}

	// 2. areas previously covered by old breakables
	for ( int i=0; i<m_oldBreakables.Count(); ++i )
	{
		ForAllAreasOverlappingExtent( collector, m_oldBreakables[i] );
	}

	for ( int i=0; i<collector.m_area.Count(); ++i )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(collector.m_area[i]);
		//AddToSelectedSet( area );

		// Normalize areaExtent (z can be inverted)
		Extent areaExtent;
		area->GetExtent( &areaExtent );
		areaExtent.hi.z += HumanCrouchHeight;

		bool blockedByMobWall = false;
		bool blockedByTankWall = false;

		FindBreakables( areaExtent, &blockedByTankWall, &blockedByMobWall );

		if ( area->HasAttributes( TerrorNavArea::NAV_TANK_ONLY ) && !blockedByTankWall )
		{
			++changedAreaCount;
			area->RemoveAttributes( TerrorNavArea::NAV_TANK_ONLY );
			ZombieDebugPrint( 1, "Area %d(%f %f %f) is not NAV_TANK_ONLY\n", area->GetID(), area->GetCenter().x, area->GetCenter().y, area->GetCenter().z );
			UTIL_LogPrintf( "Area %d is not NAV_TANK_ONLY\n", area->GetID() );
		}
		else if ( !area->HasAttributes( TerrorNavArea::NAV_TANK_ONLY ) && blockedByTankWall )
		{
			++changedAreaCount;
			area->SetAttributes( TerrorNavArea::NAV_TANK_ONLY );
			ZombieDebugPrint( 1, "Area %d(%f %f %f) is NAV_TANK_ONLY\n", area->GetID(), area->GetCenter().x, area->GetCenter().y, area->GetCenter().z );
			UTIL_LogPrintf( "Area %d is NAV_TANK_ONLY\n", area->GetID() );
		}

		if ( area->HasAttributes( TerrorNavArea::NAV_MOB_ONLY ) && !blockedByMobWall )
		{
			++changedAreaCount;
			area->RemoveAttributes( TerrorNavArea::NAV_MOB_ONLY );
			ZombieDebugPrint( 1, "Area %d(%f %f %f) is not NAV_MOB_ONLY\n", area->GetID(), area->GetCenter().x, area->GetCenter().y, area->GetCenter().z );
			UTIL_LogPrintf( "Area %d is not NAV_MOB_ONLY\n", area->GetID() );
		}
		else if ( !area->HasAttributes( TerrorNavArea::NAV_MOB_ONLY ) && blockedByMobWall )
		{
			++changedAreaCount;
			area->SetAttributes( TerrorNavArea::NAV_MOB_ONLY );
			ZombieDebugPrint( 1, "Area %d(%f %f %f) is NAV_MOB_ONLY\n", area->GetID(), area->GetCenter().x, area->GetCenter().y, area->GetCenter().z );
			UTIL_LogPrintf( "Area %d is NAV_MOB_ONLY\n", area->GetID() );
		}
	}

	m_newBreakables.RemoveAll();
	m_oldBreakables.RemoveAll();

	// Breakables no longer affect map flow in L4D2.
	//
	// L4D2 doesn't have any cases where breakables meaningfully affect flow.
	// If this assumption changes, this must be fixed.
	//
	// Only func_nav_blocker entities with affectsFlow set to 'yes' will cause flow recomputation when toggled
	if ( changedAreaCount > 0 && !nav_recompute_flow_optimization.GetBool() )
	{
		if ( !m_flowRecomputeTimer.HasStarted() )
		{
			m_flowRecomputeTimer.Start( 3.0f );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
/**
* Determines if there is a tank wall or mob wall within specified extent
*/
void TerrorNavMesh::FindBreakables( Extent &areaExtent, bool *pbTankWall, bool *pbMobWall )
{
	*pbTankWall = false;
	*pbMobWall = false;
	CBaseEntity *entity = NULL;
	while ( (entity = gEntList.FindEntityByClassnameWithin( entity, "prop_physics", areaExtent.lo, areaExtent.hi )) != NULL )
	{
		CPhysicsProp *prop = dynamic_cast< CPhysicsProp * >(entity);
		if ( !prop )
			continue;

		if ( prop->m_iHealth == 0 )
			continue;

		*pbMobWall |= ((prop->GetSpawnFlags() & SF_BREAK_MOB_ONLY) != 0);
		*pbTankWall |= ((prop->GetSpawnFlags() & SF_BREAK_HULK_ONLY) != 0);

		//DevMsg( "prop_physics %d: SF_BREAK_HULK_ONLY:%d SF_BREAK_MOB_ONLY: %d\n", prop->entindex(), *pbTankWall, *pbMobWall );
	}

	while ( (entity = gEntList.FindEntityByClassnameWithin( entity, "func_breakable", areaExtent.lo, areaExtent.hi )) != NULL )
	{
		CBreakable *breakable = dynamic_cast< CBreakable * >(entity);
		if ( !breakable )
			continue;

		if ( breakable->m_iHealth == 0 )
			continue;

		*pbMobWall |= ((breakable->GetSpawnFlags() & SF_BREAK_MOB_ONLY) != 0);
		*pbTankWall |= ((breakable->GetSpawnFlags() & SF_BREAK_HULK_ONLY) != 0);

		//DevMsg( "func_breakable %d: SF_BREAK_HULK_ONLY:%d SF_BREAK_MOB_ONLY: %d\n", breakable->entindex(), *pbTankWall, *pbMobWall );
	}
}

//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when the area becomes blocked
 */
void TerrorNavMesh::OnAreaBlocked( CNavArea *area, bool bRecomputeFlow )
{
	CNavMesh::OnAreaBlocked( area, bRecomputeFlow );

	if ( !bRecomputeFlow && nav_recompute_flow_optimization.GetBool() ) 
	{
		return;
	}

#if 0 // We used this to help designers find bad nav areas in levels that constantly recompute flow
	Vector v = area->GetCenter();
	Msg("Blocked area forcing recomputation of flow: %f %f %f\n", v.x,v.y,v.z );
#endif

	if ( !m_flowRecomputeTimer.HasStarted() )
	{
		m_flowRecomputeTimer.Start( 3.0f );
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when the area becomes un-blocked
 */
void TerrorNavMesh::OnAreaUnblocked( CNavArea *area, bool bRecomputeFlow )
{
	CNavMesh::OnAreaUnblocked( area, bRecomputeFlow );

	if ( !bRecomputeFlow && nav_recompute_flow_optimization.GetBool() ) 
	{
		return;
	}

	if ( !m_flowRecomputeTimer.HasStarted() )
	{
		m_flowRecomputeTimer.Start( 3.0f );
	}
}


//--------------------------------------------------------------------------------------------------------
class DrawActiveAreaSet
{
public:
	bool operator() ( CTerrorPlayer *survivor )
	{
		if ( survivor && survivor->IsAlive() )
		{
			const NavAreaVector &activeAreaSet = survivor->GetActiveAreaSet();
			FOR_EACH_VEC( activeAreaSet, it )
			{
				TerrorNavArea *area = (TerrorNavArea *)activeAreaSet[ it ];

				if ( !area->IsTerrorMarked() )
				{
					area->DrawSpawn();
					area->TerrorMark();
				}
			}
		}
		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
class DrawSpawnSet
{
public:
	bool operator() ( CNavArea *area )
	{
		TerrorNavArea *terrorArea = static_cast< TerrorNavArea * >(area);
		terrorArea->DrawSpawn();
		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked on each game frame
 */
void TerrorNavMesh::Update( void )
{
	VPROF_BUDGET( "TerrorNavMesh::Update", "ZOMBIE" );

	CNavMesh::Update();

	UpdateCheckpoints();
	UpdateBoundarySpread();

	if ( m_flowRecomputeTimer.HasStarted() && m_flowRecomputeTimer.IsElapsed() )
	{
		m_flowRecomputeTimer.Invalidate();

		// walkable geometry has changed and requires flow to be recomputed
		RecomputeFlowDistances();
	}


	// debug
	if ( ZombieDebug.GetBool() )
	{
		if ( FindActiveNavArea() )
		{
			m_editArea = (TerrorNavArea *)GetSelectedArea();
		}
		else
		{
			m_editArea = NULL; // can't hang onto areas, unless we handle them being deleted!
		}

		// highlight selected area	
		if ( m_editArea && ZombieDebug.GetInt() == 1 )
		{
			int c = 255;
			const float deltaT = NDEBUG_PERSIST_TILL_NEXT_SERVER;

			Vector nw = m_editArea->GetCorner( NORTH_WEST );
			Vector ne = m_editArea->GetCorner( NORTH_EAST );
			Vector sw = m_editArea->GetCorner( SOUTH_WEST );
			Vector se = m_editArea->GetCorner( SOUTH_EAST );			

			char str[80];
			Q_snprintf( str, sizeof(str), "ID(%d)%s", m_editArea->GetID(), m_editArea->HasSpawnAttributes( TerrorNavArea::SPAWN_STOP_SCAN ) ? ", STOP_SCAN" : "" );
			NDebugOverlay::Text( nw, str, false, deltaT );

			NDebugOverlay::Line( nw, ne, c, c, c, true, deltaT );
			NDebugOverlay::Line( nw, sw, c, c, c, true, deltaT );
			NDebugOverlay::Line( sw, se, c, c, c, true, deltaT );
			NDebugOverlay::Line( se, ne, c, c, c, true, deltaT );

			m_editArea->DrawSpawn();
		}

		if ( ZombieDebugSpawnSet.GetInt() >= 0 )
		{
			// collect the spawn set we're debugging
			TheZombieManager->CollectSpawnAreas( (ZombieManager::MobLocationType)ZombieDebugSpawnSet.GetInt(), NUM_ZOMBIE_CLASSES );

			// and draw it
			DrawSpawnSet draw;
			ForAllSelectedAreas( draw );
		}
		else
		{
			// show active area set
			TerrorNavArea::MakeNewTerrorMarker();
			DrawActiveAreaSet draw;
			ForEachSurvivor( draw );
		}

		CFuncElevator *mover = NULL;
		while( ( mover = (CFuncElevator *)gEntList.FindEntityByClassname( mover, "func_elevator" ) ) != NULL )
		{
			NDebugOverlay::VertArrow( mover->m_vecPosition1, mover->m_vecPosition2, 10.0f, 255, 0, 0, 255, true, NDEBUG_PERSIST_TILL_NEXT_SERVER );
		}
	}

	ProcessBreakables();
}


//--------------------------------------------------------------------------------------------------------
/**
 * Populate the Active Area Set of all Survivors with wandering Infected
 */
class PopulateActiveAreaSet
{
public:
	PopulateActiveAreaSet()
	{
		memset( m_pActiveSets, 0, sizeof( m_pActiveSets ) );
	}
	bool operator() ( CTerrorPlayer *survivor )
	{
		if ( !survivor || !survivor->IsAlive() )
		{
			m_pActiveSets[survivor->GetCharacter()] = NULL;
		}
		else
		{
			m_pActiveSets[survivor->GetCharacter()] = &survivor->GetActiveAreaSet();
		}
		return true;
	}

	const NavAreaVector *m_pActiveSets[4];

};


//--------------------------------------------------------------------------------------------------------
void TerrorNavMesh::StripNavigationAreas( void )
{
	TerrorNavArea::gm_wanderingPopulationRequests.RemoveAll();
	CNavMesh::StripNavigationAreas();
}

//--------------------------------------------------------------------------------------------------------
/**
 * Update population of wandering infected in active area set (AAS)
 */
void TerrorNavMesh::MaintainWanderingPopulation( bool bForce )
{
	bool bNoWanderersAllowed = ( TheDirector->IsFinale() || !TheDirector->AreWanderersAllowed() || CTerrorGameRules::IsSurvivalMode() );
	if ( bNoWanderersAllowed )
	{
		TerrorNavArea::gm_wanderingPopulationRequests.RemoveAll();
		return;
	}

	CDirectorTacticalServices *pTacticalServices = TheDirector->GetTacticalServices();
	int commonLimit = TheDirector->GetCommonInfectedLimit();
	if ( bForce || 
		( pTacticalServices->GetCommonInfectedCount() < commonLimit &&
		  ( ( TerrorNavArea::gm_wanderingPopulationRequests.Count() && m_populationTimer.IsElapsed() ) || m_fullPopulationTimer.IsElapsed() ) ) )
	{
		VPROF_BUDGET( "TerrorNavMesh::MaintainWanderingPopulation", "ZombieSpiky" );

		const NavAreaVector *pWorkingActiveSet = NULL;
		static int iNextForcedSurvivor;
		int i;

		if ( bForce || m_fullPopulationTimer.IsElapsed() )
		{
			PopulateActiveAreaSet fill;
			ForEachSurvivor( fill );
			for ( i = 0; i < 4; i++ )
			{
				int iCurForcedSurvivor = iNextForcedSurvivor;
				iNextForcedSurvivor = ( iNextForcedSurvivor + 1 ) % 4;
				if ( fill.m_pActiveSets[iCurForcedSurvivor] )
				{
					pWorkingActiveSet = fill.m_pActiveSets[iCurForcedSurvivor];
					break;
				}
			}
		}
		else
		{
			if ( TerrorNavArea::gm_wanderingPopulationRequests.Count() )
			{
				pWorkingActiveSet = &TerrorNavArea::gm_wanderingPopulationRequests;
			}
		}

		m_populationTimer.Start( TICKS_TO_TIME( 3 ) );
		m_fullPopulationTimer.Start( 1.0f );

		if ( pWorkingActiveSet )
		{
			TerrorNavArea::MakeNewTerrorMarker();

			const int MAX_VISITS = 100;
			int iVisits = 0;

			for ( i = 0; i < pWorkingActiveSet->Count() && pTacticalServices->GetCommonInfectedCount() < commonLimit && iVisits < MAX_VISITS; i++ )
			{
				TerrorNavArea *pArea = (TerrorNavArea *)pWorkingActiveSet->Element(i);
				if ( pArea->m_spawnCount && !pArea->IsTerrorMarked() && !pArea->IsPotentiallyVisibleToSurvivorTeam() && pArea->IsInActiveSet() )
				{
					// only populate if a Survivor cannot potentially see this area
					pArea->MaintainWanderingPopulation();
					iVisits++;
					pArea->TerrorMark();
				}
			}

			if ( pWorkingActiveSet == &TerrorNavArea::gm_wanderingPopulationRequests )
			{
				TerrorNavArea::gm_wanderingPopulationRequests.RemoveAll();
			}
		}
	}
	else if ( m_populationTimer.HasStarted() && m_populationTimer.GetRemainingTime() < -20.f )
	{
		// Stalling, due to no zombies dying?
		TerrorNavArea::gm_wanderingPopulationRequests.RemoveAll();
	}

	if ( TheDirector->IsBackgroundMap() )
	{
		int spawnCount = ZombieBackgroundLimit.GetInt() - TheDirector->GetTacticalServices()->GetCommonInfectedCount();
		if ( spawnCount > 0 )
		{
			SpawnBackgroundZombies( spawnCount, false );
		}

		if ( ZombieDebug.GetInt() > 1 )
		{
			FOR_EACH_VEC( TheNavAreas, it )
			{
				TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];
				area->DrawSpawn();
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Clear the Active Area Set of all wandering Infected
 */
class ClearActiveAreaSet
{
public:
	bool operator() ( CTerrorPlayer *survivor )
	{
		if ( !survivor || !survivor->IsAlive() )
		{
			return true;
		}

		const NavAreaVector &activeAreaSet = survivor->GetActiveAreaSet();
		FOR_EACH_VEC( activeAreaSet, it )
		{
			TerrorNavArea *area = (TerrorNavArea *)activeAreaSet[ it ];

			area->ClearSpawnCount();
		}

		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
/**
 * Remove all yet-to-spawn wanderers in the AAS
 */
void TerrorNavMesh::RemoveWanderersInActiveAreaSet( void )
{
	ClearActiveAreaSet clear;
	ForEachSurvivor( clear );
}




//--------------------------------------------------------------------------------------------------------
void TerrorNavMesh::BeginCustomAnalysis( bool bIncremental )
{
	if ( !g_pTerrorNavVisPairHash )
	{
		g_pTerrorNavVisPairHash = new CUtlHash<TerrorNavVisPair_t, CVisPairHashFuncs, CVisPairHashFuncs>( 16*1024 );
	}
	else
	{
		g_pTerrorNavVisPairHash->RemoveAll();
	}
	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];
		area->ResetPotentiallyVisibleAreas();
	}
}

//--------------------------------------------------------------------------------------------------------
void TerrorNavMesh::EndCustomAnalysis()
{
	g_pTerrorNavVisPairHash->RemoveAll();
}


//--------------------------------------------------------------------------------------------------------
class CheckpointSetter
{
public:
	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;
		if ( area->HasNodes() )
		{
			area->SetSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT );
		}

		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when custom analysis step is complete
 */

#ifdef VIS_ZONES_WIP
int VisibleAreasSort(CNavArea *const *ppLhs, CNavArea *const *ppRhs)
{
	TerrorNavArea *pArea1 = (TerrorNavArea *)*ppLhs;
	TerrorNavArea *pArea2 = (TerrorNavArea *)*ppRhs;
	return pArea2->GetPotentiallyVisibleSetSize() - pArea1->GetPotentiallyVisibleSetSize();
}

TerrorNavArea *pSortArea;
int BindingsSort( const TerrorNavArea::AreaBindInfo *pBind1, const TerrorNavArea::AreaBindInfo *pBind2 )
{
	TerrorNavArea *pArea1 = pBind1->GetArea();
	TerrorNavArea *pArea2 = pBind2->GetArea();
	float distSq1 = ( pSortArea->GetCenter() - pArea1->GetCenter() ).LengthSqr();
	float distSq2 = ( pSortArea->GetCenter() - pArea2->GetCenter() ).LengthSqr();

	if ( distSq1 > distSq2 )
	{
		return 1;
	}
	else if ( distSq1 < distSq2 )
	{
		return -1;
	}
	return 0;
}

int ZoneSort( const CUtlVector<TerrorNavArea *> *pLhs, const CUtlVector<TerrorNavArea *> *pRhs )
{
	return pRhs->Count() - pLhs->Count();
}

void RemoveRedundancies( CUtlVector< CUtlVector<TerrorNavArea *> > &zones )
{
	for ( int i = 0; i < zones.Count(); i++ )
	{
		for ( int j = 0; j < zones[i].Count(); j++ )
		{
			for ( int k = i + 1; k < zones.Count(); k++ )
			{
				zones[k].FindAndFastRemove( zones[i][j] );
			}
		}
	}
}

#endif

void TerrorNavMesh::PostCustomAnalysis( void )
{
	CNavMesh::PostCustomAnalysis();

	int avgVisLength = 0;
	int maxVisLength = 0;
	int minVisLength = 999999999;

#ifdef VIS_ZONES_WIP
	// Identify visibility zones
	int i;
	CUtlVector<CNavArea *> areas;
	areas.AddVectorToTail( TheNavAreas );
	areas.Sort( &VisibleAreasSort );

	CUtlVector<TerrorNavArea *> largestCompletelyZone;
	CUtlVector<TerrorNavArea *> curCompletelyZone;

	CUtlVector<TerrorNavArea *> largestPotentiallyZone;
	CUtlVector<TerrorNavArea *> curPotentiallyZone;

	CUtlVector< CUtlVector<TerrorNavArea *> > completelyZones;
	CUtlVector< CUtlVector<TerrorNavArea *> > potentiallyZones;

	FOR_EACH_VEC( areas, iArea )
	{
		TerrorNavArea *pArea = pSortArea = (TerrorNavArea *)areas[iArea];
		CUtlVector<TerrorNavArea::AreaBindInfo> bindings;
		bindings.AddMultipleToTail( pArea->m_potentiallyVisibleAreas.Count(), pArea->m_potentiallyVisibleAreas.Base() );
		bindings.Sort( &BindingsSort );

		while ( bindings.Count() )
		{
			for ( int j = bindings.Count() - 1; j >= 0; j-- )
			{
				TerrorNavArea *pTestArea =bindings[j].GetArea();
				if ( pTestArea == pArea )
				{
					bindings.FastRemove( j );
				}
				else if ( ( bindings[j].GetVisibilityType() & TerrorNavArea::COMPLETELY_VISIBLE ) )
				{
					if ( pTestArea->IsCompletelyVisible( pArea ) )
					{
						int k;
						bool bInSet = true;
						for ( k = 0; k < curCompletelyZone.Count(); k++ )
						{
							if ( !curCompletelyZone[k]->IsCompletelyVisible( pTestArea ) || !pTestArea->IsCompletelyVisible( curCompletelyZone[k] ) )
							{
								bInSet = false;
								break;
							}
						}
						if ( bInSet )
						{
							curCompletelyZone.AddToTail( pTestArea );
							bindings.FastRemove( j );
						}
					}
				}
				else if ( bindings[j].GetVisibilityType() != TerrorNavArea::NOT_VISIBLE )
				{
					if ( pTestArea->IsPotentiallyVisible( pArea ) )
					{
						int k;
						bool bInSet = true;
						for ( k = 0; k < curPotentiallyZone.Count(); k++ )
						{
							if ( !curPotentiallyZone[k]->IsPotentiallyVisible( pTestArea, true ) || !pTestArea->IsPotentiallyVisible( curPotentiallyZone[k], true ) )
							{
								bInSet = false;
								break;
							}
						}
						if ( bInSet )
						{
							curPotentiallyZone.AddToTail( pTestArea );
							bindings.FastRemove( j );
						}
					}
				}
			}

			if ( !curCompletelyZone.Count() && !curPotentiallyZone.Count() )
			{
				break;
			}
			if ( curCompletelyZone.Count() > largestCompletelyZone.Count() )
			{
				largestCompletelyZone = curCompletelyZone;
			}
			if ( curPotentiallyZone.Count() > largestPotentiallyZone.Count() )
			{
				largestPotentiallyZone = curPotentiallyZone;
			}
			curCompletelyZone.RemoveAll();
			curPotentiallyZone.RemoveAll();
		}
		if ( largestCompletelyZone.Count() )
		{
			completelyZones[completelyZones.AddToTail()] = largestCompletelyZone;
		}
		if ( largestPotentiallyZone.Count() )
		{
			potentiallyZones[potentiallyZones.AddToTail()] = largestPotentiallyZone ;
		}

		largestCompletelyZone.RemoveAll();
		largestPotentiallyZone.RemoveAll();
	}

	qsort( completelyZones.Base(), completelyZones.Count(), sizeof( CUtlVector<TerrorNavArea *> ), (int (*)(const void *, const void *))&ZoneSort );
	qsort( potentiallyZones.Base(), potentiallyZones.Count(), sizeof( CUtlVector<TerrorNavArea *> ), (int (*)(const void *, const void *))&ZoneSort );

	RemoveRedundancies( completelyZones );
	RemoveRedundancies( potentiallyZones );

	qsort( completelyZones.Base(), completelyZones.Count(), sizeof( CUtlVector<TerrorNavArea *> ), (int (*)(const void *, const void *))&ZoneSort );
	qsort( potentiallyZones.Base(), potentiallyZones.Count(), sizeof( CUtlVector<TerrorNavArea *> ), (int (*)(const void *, const void *))&ZoneSort );

	Msg( "COMPLETE\n");
	for ( i = 0; i < completelyZones.Count(); i++ )
	{
		Msg("%8d : %8d\n", i, completelyZones[i].Count() );
	}

	Msg( "POTENTIAL\n");
	for ( i = 0; i < potentiallyZones.Count(); i++ )
	{
		Msg("%8d : %8d\n", i, potentiallyZones[i].Count() );
	}
#endif

	// Optimize visibility storage of nav mesh by doing a kind of run-length encoding.
	// Pick an "anchor" area and compare adjacent areas visibility lists to it. If the delta is
	// small, point back to the anchor and just store the delta.
	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];

		int visLength = area->m_potentiallyVisibleAreas.Count();
		avgVisLength += visLength;
		if ( visLength < minVisLength )
		{
			minVisLength = visLength;
		}
		if ( visLength > maxVisLength )
		{
			maxVisLength = visLength;
		}

		if ( area->m_isInheritedFrom )
		{
			// another area is inheriting from our vis data, we can't inherit
			continue;
		}

		// find adjacent area with the smallest change from our visibility list
		TerrorNavArea::CAreaBindInfoArray bestDelta;
		TerrorNavArea *anchor = NULL;

		for( int dir = NORTH; dir < NUM_DIRECTIONS; ++dir )
		{
			int count = area->GetAdjacentCount( (NavDirType)dir );
			for( int i=0; i<count; ++i )
			{
				TerrorNavArea *adjArea = (TerrorNavArea *)area->GetAdjacentArea( (NavDirType)dir, i );

				// do not inherit from an area that is inheriting - use its ultimate source
				if ( adjArea->m_pInheritVisibilityFrom != NULL )
				{
					adjArea = adjArea->m_pInheritVisibilityFrom;
					if ( adjArea == area )
						continue;	// don't try to inherit visibility from ourselves
				}

				const TerrorNavArea::CAreaBindInfoArray &delta = area->ComputeVisibilityDelta( adjArea );

				// keep the smallest delta
				if ( !anchor || ( anchor && delta.Count() < bestDelta.Count() ) )
				{
					bestDelta = delta;
					anchor = adjArea;
					Assert( anchor != area );
				}
			}
		}

		// if best delta is small enough, inherit our data from this anchor
		if ( anchor && bestDelta.Count() <= NavMaxVisDeltaListLength.GetInt() && anchor != area )
		{
			// inherit from anchor area's visibility list
			area->m_pInheritVisibilityFrom = anchor;
			area->m_potentiallyVisibleAreas = bestDelta;

			// mark inherited-from area so it doesn't later try to inherit
			anchor->m_isInheritedFrom = true;
		}
		else
		{
			// retain full list of visible areas
			area->m_pInheritVisibilityFrom = NULL;
		}
	}

	if ( TheNavAreas.Count() )
	{
		avgVisLength /= TheNavAreas.Count();
	}

	Msg( "NavMesh Visibility List Lengths:  min = %d, avg = %d, max = %d\n", minVisLength, avgVisLength, maxVisLength );

	// Paint spawn attributes from any func_nav_attribute_region entities in the map
	CBaseEntity *attributeRegionEntity = NULL;
	while ( ( attributeRegionEntity = gEntList.FindEntityByClassname( attributeRegionEntity, "func_nav_attribute_region" ) ) != NULL )
	{
		variant_t emptyVariant;
		attributeRegionEntity->AcceptInput( "ApplyNavAttributes", NULL, NULL, emptyVariant, 0 );
	}
	attributeRegionEntity = NULL;
	while ( ( attributeRegionEntity = gEntList.FindEntityByClassname( attributeRegionEntity, "point_nav_attribute_region" ) ) != NULL )
	{
		variant_t emptyVariant;
		attributeRegionEntity->AcceptInput( "ApplyNavAttributes", NULL, NULL, emptyVariant, 0 );
	}

	// Update SPAWN_RESCUE_CLOSET from entities (we need it at round start for population calcs, but the info_survivor_rescue ents
	// aren't ready by then, so we save the flag instead).
	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];
		area->RemoveSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_CLOSET );
	}

	CBaseEntity *rescueEntity = NULL;
	while ( ( rescueEntity = gEntList.FindEntityByClassname( rescueEntity, "info_survivor_rescue" ) ) != NULL )
	{
		RescueAreaCollector collector;
		TerrorNavArea *area = static_cast< CSurvivorRescue * >(rescueEntity)->GetRescueNavArea();
		SearchSurroundingAreas( area, area->GetCenter(), collector, 300.0f );

		for ( int i=0; i<collector.m_rescueAreas.Count(); ++i )
		{
			TerrorNavArea *area = collector.m_rescueAreas[i];
			area->SetSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_CLOSET );
		}
	}

	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];
		if ( area->HasNodes() )
		{
			area->RemoveSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_CLOSET );
		}
		area->m_potentiallyVisibleAreas.Sort( &AreaSortFunc );
	}

	// Update SPAWN_CHECKPOINT from info_changelevel entities
	CBaseEntity *checkpointEntity = NULL;
	while ( ( checkpointEntity = gEntList.FindEntityByClassname( checkpointEntity, "info_changelevel" ) ) != NULL )
	{
		CheckpointSetter checkpointSetter;
		Extent extent;
		checkpointEntity->CollisionProp()->WorldSpaceAABB( &extent.lo, &extent.hi );
		ForAllAreasOverlappingExtent( checkpointSetter, extent );
	}
}


//--------------------------------------------------------------------------------------------------------
TerrorNavArea *TerrorNavMesh::GetEditArea( void ) const
{
	return m_editArea;
}


//--------------------------------------------------------------------------------------------------------
void TerrorEditRecomputeFlow( const CCommand &args )
{
	if ( args.ArgC() < 2 )
		TheTerrorNavMesh()->InitializeFlowDistances();
	else
		TheTerrorNavMesh()->RecomputeFlowDistances();
}
static ConCommand nav_recompute_flow( "nav_recompute_flow", TerrorEditRecomputeFlow, "Recomputes flow distance", FCVAR_GAMEDLL | FCVAR_CHEAT );

void TerrorFixPlayerclips( const CCommand &args )
{
	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);

		// Trace upward a bit from our center point just colliding wtih PLAYERCLIP to see if we're in one, if we are, mark us as accordingly.
		trace_t trace;
		Vector start = area->GetCenter() + Vector(0.0f, 0.0f, 16.0f );
		Vector end = area->GetCenter() + Vector(0.0f, 0.0f, 32.0f );
		UTIL_TraceHull( start, end, Vector(0,0,0), Vector(0,0,0), CONTENTS_PLAYERCLIP, NULL, &trace);

		// Refresh the NAV_PLAYERCLIP attribute on nav areas
		if ( trace.fraction < 1.0 && !trace.DidHitNonWorldEntity() )
		{
			area->SetAttributes( area->GetAttributes() | TerrorNavArea::NAV_PLAYERCLIP );
		}
		else
		{
			area->SetAttributes( area->GetAttributes() & ~TerrorNavArea::NAV_PLAYERCLIP );
		}
	}
}
static ConCommand nav_fix_playerclips( "nav_fix_playerclips", TerrorFixPlayerclips, "Fixup nodes marked with NAV_PLAYERCLIP.", FCVAR_GAMEDLL | FCVAR_CHEAT );



//--------------------------------------------------------------------------------------------------------
bool TerrorNavMesh::GetFogParams( Place fogPlace, fogparams_t *fog, bool *changed ) const
{
	return false;
	// Removed mission manager:
	// return TheMissionManager->GetFogParams( FogPlaceToName( fogPlace ), fog, changed );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Given a place, return its name.
 * Reserve zero as invalid.
 */
const char *TerrorNavMesh::FogPlaceToName( Place place ) const
{
	if ( place >= 1 && place <= (unsigned int)m_fogPlaceNames.Count() )
		return m_fogPlaceNames[ (int)place - 1 ];

	return NULL;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Given a place name, return a place ID or zero if no place is defined
 * Reserve zero as invalid.
 */
Place TerrorNavMesh::NameToFogPlace( const char *name ) const
{
	for( unsigned int i=0; i<(unsigned int)m_fogPlaceNames.Count(); ++i )
	{
		if (FStrEq( m_fogPlaceNames[i], name ))
			return i+1;
	}

	return UNDEFINED_PLACE;
}


//--------------------------------------------------------------------------------------------------------
int TerrorNavMesh::GetFogPlaceCount( void ) const
{
	return m_fogPlaceNames.Count();
}


//--------------------------------------------------------------------------------------------------------
bool TerrorNavMesh::SetFogParams( Place fogPlace, fogparams_t *fog )
{
	if ( fogPlace >= (Place)m_fogPlaceNames.Count() )
	{
		return false;
	}

	return false;
	// Removed mission manager:
	// return TheMissionManager->SetFogParams( FogPlaceToName( fogPlace ), fog );
}


//--------------------------------------------------------------------------------------------------------
void TerrorNavMesh::RevertFogParams( Place fogPlace )
{
	// Removed mission manager:
	// TheMissionManager->RevertFogParams( FogPlaceToName( fogPlace ) );
}


//--------------------------------------------------------------------------------------------------------
void TerrorNavMesh::LoadFogPlaceDatabase( void )
{
	for ( int i=0; i<m_fogPlaceNames.Count(); ++i )
	{
		delete[] m_fogPlaceNames[i];
	}
	m_fogPlaceNames.RemoveAll();

	// Removed mission manager:
// 	int numParams = TheMissionManager->GetNumFogParams();
// 	for ( int i=0; i<numParams; ++i )
// 	{
// 		const char *str = TheMissionManager->GetFogName( i );
// 		m_fogPlaceNames.AddToTail( CloneString( str ) );
// 	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Given a partial fog name, fill in possible fog names for ConCommand autocomplete
 */
static int FogNameAutocompleteCallback( char const *partial, char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ] )
{
	return TheTerrorNavMesh()->FogPlaceNameAutocomplete( partial, commands );
}


//--------------------------------------------------------------------------------------------------------------
/**
 * Given a partial place name, fill in possible place names for ConCommand autocomplete
 */
int TerrorNavMesh::FogPlaceNameAutocomplete( char const *partial, char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ] )
{
	int numMatches = 0;
	partial += Q_strlen( "nav_fog_set " );
	int partialLength = Q_strlen( partial );

	for( int i=0; i<m_fogPlaceNames.Count(); ++i )
	{
		if ( !Q_strnicmp( m_fogPlaceNames[i], partial, partialLength ) )
		{
			// Add the place name to the autocomplete array
			Q_snprintf( commands[ numMatches++ ], COMMAND_COMPLETION_ITEM_LENGTH, "nav_fog_set %s", m_fogPlaceNames[i] );

			// Make sure we don't try to return too many place names
			if ( numMatches == COMMAND_COMPLETION_MAXITEMS )
				return numMatches;
		}
	}

	return numMatches;
}


//--------------------------------------------------------------------------------------------------------
void PrintFog( const char *name )
{
	Msg( "No nav fog.\n" );
	// Removed mission manager:
	// 
// 	Msg( "Using %s\n", name );
// 
// 	fogparams_t fog;
// 	if ( TheMissionManager->GetFogParams( name, &fog, NULL ) )
// 	{
// 		Msg( "enabled: %d\n", fog.enable.Get() );
// 		Msg( "blend: %d\n", fog.blend.Get() );
// 		Msg( "color: %d %d %d\n", fog.colorPrimary.Get().r, fog.colorPrimary.Get().g, fog.colorPrimary.Get().b );
// 		if ( fog.blend.Get() )
// 		{
// 			Msg( "color2: %d %d %d\n", fog.colorSecondary.Get().r, fog.colorSecondary.Get().g, fog.colorSecondary.Get().b );
// 			Msg( "dir: %f %f %f\n", fog.dirPrimary.Get()[0], fog.dirPrimary.Get()[1], fog.dirPrimary.Get()[2] );
// 		}
// 		Msg( "start: %f\n", fog.start.Get() );
// 		Msg( "end: %f\n", fog.end.Get() );
// 		Msg( "farZ: %f\n", fog.farz.Get() );
// 	}
}


//--------------------------------------------------------------------------------------------------------
typedef const char * SortStringType;
static int StringSort (const SortStringType *s1, const SortStringType *s2)
{
	return strcmp( *s1, *s2 );
}


//--------------------------------------------------------------------------------------------------------
void TerrorNavMesh::TerrorEditUseFog( const CCommand &args )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	if (args.ArgC() == 1)
	{
		// no arguments = list all available fog values
		int i;
		CUtlVector< SortStringType > placeNames;
		for ( i=0; i<m_fogPlaceNames.Count(); ++i )
		{
			placeNames.AddToTail( m_fogPlaceNames[i] );
		}
		placeNames.Sort( StringSort );

		for( i=0; i<placeNames.Count(); ++i )
		{
			if (NameToFogPlace( placeNames[i] ) == m_editFogPlace)
				Msg( "--> %-26s", placeNames[i] );
			else
				Msg( "%-30s", placeNames[i] );

			if ((i+1) % 3 == 0)
				Msg( "\n" );
		}
		Msg( "\n" );
	}
	else
	{
		// single argument = set current place
		fogparams_t fog;
		const char *name = args[1];
		Place fogPlace = NameToFogPlace( name );
		m_editFogPlace = fogPlace;
		if ( fogPlace != UNDEFINED_PLACE )
		{
			PrintFog( name );
		}
		else
		{
			Msg( "Fog unselected\n" );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void TerrorEditUseFog( const CCommand &args )
{
	TheTerrorNavMesh()->TerrorEditUseFog( args );
}
static ConCommand nav_fog_set( "nav_fog_set", TerrorEditUseFog, "If used without arguments, all available Fog values will be listed. If a Fog argument is given, the current Fog is set.", FCVAR_GAMEDLL | FCVAR_CHEAT, FogNameAutocompleteCallback );


//--------------------------------------------------------------------------------------------------------
class SetFog
{
public:
	SetFog( Place fogPlace )
	{
		m_fogPlace = fogPlace;
	}

	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;

		area->SetFogPlace( m_fogPlace );

		return true;
	}

	Place m_fogPlace;
};


//--------------------------------------------------------------------------------------------------------
void TerrorEditSetFog( void )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	SetFog fog( TheTerrorNavMesh()->GetEditFogPlace() );	
	TheNavMesh->ForAllSelectedAreas( fog );
	TheNavMesh->ClearSelectedSet();
}
static ConCommand nav_fog_mark( "nav_fog_mark", TerrorEditSetFog, "Sets fog value for selected areas.", FCVAR_CHEAT );


//--------------------------------------------------------------------------------------------------------
FloodSelectCollector::FloodSelectCollector( TerrorNavArea *start, unsigned int neededSpawnAttributes, unsigned int ignoredSpawnAttributes, Place fogPlace, float minLight, float maxLight, float maxRadius )
{
	m_start = start;
	m_neededSpawnAttributes = neededSpawnAttributes;
	m_ignoredSpawnAttributes = ignoredSpawnAttributes;
	m_fogPlace = fogPlace;
	m_count = 0;
	m_minLight = minLight;
	m_maxLight = maxLight;
	m_maxRadius = maxRadius;
}


//--------------------------------------------------------------------------------------------------------
bool FloodSelectCollector::operator() ( CNavArea *baseArea )
{
	TerrorNavArea *area = (TerrorNavArea *)baseArea;

	// already selected areas terminate flood select
#ifndef SWDS
	if ( TheNavMesh->IsInSelectedSet( area ) )
		return false;		
#endif

	if ( m_fogPlace != ANY_PLACE && area->GetFogPlace() != m_fogPlace )
		return false;

	if ( m_neededSpawnAttributes != TerrorNavArea::SPAWN_INVALID_ATTRIBUTE && !area->HasSpawnAttributes( m_neededSpawnAttributes ) )
		return false;

	if ( m_ignoredSpawnAttributes != TerrorNavArea::SPAWN_INVALID_ATTRIBUTE && area->HasSpawnAttributes( m_ignoredSpawnAttributes ) )
		return false;

	if ( m_maxRadius > 0.0f && ( m_start->GetCenter() - area->GetCenter() ).IsLengthGreaterThan( m_maxRadius ) )
	{
		return false;
	}

	int nTolerance = nav_flood_select_tolerance.GetInt();
	if ( nTolerance > 0 )
	{
		int zMin = m_start->GetCenter().z - nTolerance;
		int zMax = m_start->GetCenter().z + nTolerance;
		int zPos = area->GetCenter().z;

		if ( zPos < zMin || zPos > zMax )
			return false;
	}

	for ( int i=0; i<NUM_CORNERS; ++i )
	{
		const Vector &pos = area->GetCorner( (NavCornerType)i );
		float lightIntensity = area->GetLightIntensity( pos );
		if ( lightIntensity < m_minLight || lightIntensity > m_maxLight )
		{
			return false;
		}
	}

	TheNavMesh->AddToSelectedSet( area );
	++m_count;

	return true;
}


//--------------------------------------------------------------------------------------------------------------
/**
 * Select the current nav area and all recursively connected areas
 */
void TerrorNavMesh::CommandNavFloodSelect( const CCommand &args )
{
	CBasePlayer *player = UTIL_GetListenServerHost();
	if (player == NULL)
		return;

	if ( !IsEditMode( NORMAL ) && !IsEditMode( PLACE_PAINTING ) )
		return;

	FindActiveNavArea();

	TerrorNavArea *start = (TerrorNavArea *)GetSelectedArea();
	if ( start )
	{
		player->EmitSound( "EDIT_DELETE" );

		Place fogPlace = ANY_PLACE;
		unsigned int neededSpawnAttributes = TerrorNavArea::SPAWN_INVALID_ATTRIBUTE;
		unsigned int ignoredSpawnAttributes = TerrorNavArea::SPAWN_INVALID_ATTRIBUTE;
		float minLight = 0.0f;
		float maxLight = 1.0f;
		float maxRadius = -1.0f;

		int connections = INCLUDE_BLOCKED_AREAS | INCLUDE_INCOMING_CONNECTIONS;
		for ( int i=1; i<args.ArgC(); ++i )
		{
			const char *arg = args[i];
			if ( FStrEq( "out", arg ) )
			{
				connections = INCLUDE_BLOCKED_AREAS;
			}
			else if ( FStrEq( "in", arg ) )
			{
				connections = INCLUDE_BLOCKED_AREAS | INCLUDE_INCOMING_CONNECTIONS | EXCLUDE_OUTGOING_CONNECTIONS;
			}
			else if ( FStrEq( "fog", arg ) )
			{
				fogPlace = start->GetFogPlace();
			}
			else if ( TerrorNavArea::SpawnAttributeFromString( arg ) != TerrorNavArea::SPAWN_INVALID_ATTRIBUTE )
			{
				if ( start->HasSpawnAttributes( TerrorNavArea::SpawnAttributeFromString( arg ) ) )
				{
					neededSpawnAttributes |= TerrorNavArea::SpawnAttributeFromString( arg );
				}
				else
				{
					ignoredSpawnAttributes |= TerrorNavArea::SpawnAttributeFromString( arg );
				}
			}
			else if ( FStrEq( "minlight", arg ) && i + 1 < args.ArgC() )
			{
				++i;
				const char *arg = args[i];
				minLight = atof( arg );
				minLight = clamp( minLight, 0.0f, 1.0f );
				if ( maxLight < minLight )
				{
					maxLight = minLight;
				}
			}
			else if ( FStrEq( "maxlight", arg ) && i + 1 < args.ArgC() )
			{
				++i;
				const char *arg = args[i];
				maxLight = atof( arg );
				maxLight = clamp( maxLight, 0.0f, 1.0f );
				if ( maxLight < minLight )
				{
					minLight = maxLight;
				}
			}
			else if ( FStrEq( "radius", arg ) && i + 1 < args.ArgC() )
			{
				++i;
				const char *arg = args[i];
				maxRadius = atof( arg );
			}
		}

		// collect all areas connected to this area
		FloodSelectCollector collector( start, neededSpawnAttributes, ignoredSpawnAttributes, fogPlace, minLight, maxLight, maxRadius );
		SearchSurroundingAreas( start, start->GetCenter(), collector, -1, connections );

		Msg( "Selected %d areas.\n", collector.m_count );
	}

	SetMarkedArea( NULL );			// unmark the mark area
}


//--------------------------------------------------------------------------------------------------------
void TerrorNavMesh::OnAreaCleared( TerrorNavArea *area )
{
	VPROF_BUDGET( "TerrorNavMesh::OnAreaCleared", "ZOMBIE" );

	if ( !ZombieBoundaryClearType.GetBool() )
		return;

	if ( area->GetDistanceFromBoundary() > 0 )
	{
		if ( !area->HasSpawnAttributes( TerrorNavArea::SPAWN_NOT_CLEARABLE ) )
		{
			m_boundaryNotClearedAreas.FindAndFastRemove( area );
			if ( ZombieShowClear.GetBool() )
			{
				area->DrawFilled( 100, 255, 0, 255, 1.0f );
			}

			for( int dir=0; dir<NUM_DIRECTIONS; ++dir )
			{
				int adjCount = area->GetAdjacentCount( (NavDirType)dir );
				for( int adjIndex=0; adjIndex<adjCount; ++adjIndex )
				{
					TerrorNavArea *adjArea = (TerrorNavArea *)area->GetAdjacentArea( (NavDirType)dir, adjIndex );
					if ( !adjArea->IsCleared( NULL ) )
					{
						if ( !m_boundaryNotClearedAreas.HasElement( adjArea ) )
						{
							m_boundaryNotClearedAreas.AddToTail( adjArea );
							if ( ZombieShowClear.GetBool() )
							{
								adjArea->DrawFilled( 0, 0, 255, 128, 1.0f );
							}
						}
					}
				}
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------------
class BoundaryDistanceScan
{
public:
	BoundaryDistanceScan()
	{
	}

	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;

		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
		{
			return false;
		}

		// "cost" is travel distance from area that began the search (the boundary area)
		float spreadDistance = area->GetCostSoFar();

		// Track the lowest distance from a NOT_CLEARABLE area
		if ( spreadDistance < area->GetDistanceFromBoundary() || area->GetDistanceFromBoundary() < 0 )
		{
			area->SetDistanceFromBoundary( spreadDistance );
		}

		return true;
	}
};


//--------------------------------------------------------------------------------------------------------------
void TerrorNavMesh::CollectBoundaryAreas( void )
{
	m_boundaryAreas.RemoveAll();
	m_boundaryAreaUpdateIndex = 0;
	m_boundaryNotClearedAreas.RemoveAll();

	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];
		area->SetDistanceFromBoundary( -1 );

		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_NOT_CLEARABLE ) )
		{
			m_boundaryAreas.AddToTail( area );
			m_boundaryNotClearedAreas.AddToTail( area );
		}
	}

	BoundaryDistanceScan spreader;
	for ( int i=0; i<m_boundaryAreas.Count(); ++i )
	{
		TerrorNavArea *area = (TerrorNavArea *)m_boundaryAreas[ i ];
		SearchSurroundingAreas( area, area->GetCenter(), spreader, ZombieBoundaryMaxRange.GetFloat() );
	}
}


//--------------------------------------------------------------------------------------------------------------
class BoundarySpreadScan
{
public:
	BoundarySpreadScan( TerrorNavArea *source )
	{
		m_source = source;
	}

	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;

		if ( area->IsCleared() )
		{
			// "cost" is travel distance from area that began the search (the boundary area)
			float spreadTime = area->GetCostSoFar() / ZombieBoundarySpreadSpeed.GetFloat();

			if ( area->GetTimeSinceCleared() > spreadTime )
			{
				// a mob could have reached this cleared area from the boundary since this was cleared
				area->MarkAreaNotCleared();

				if ( ZombieShowClear.GetBool() )
				{
					area->DrawFilled( 255, 100, 0, 255, 1.0f );
					NDebugOverlay::Line( m_source->GetCenter(), area->GetCenter(), 255, 255, 0, true, 1.0f );
				}
			}
			else
			{
				// can't cross this cleared area
				return false;
			}
		}

		return true;
	}

	TerrorNavArea *m_source;
};


//--------------------------------------------------------------------------------------------------------------
/**
 * Un-clear areas that are within reach of NOT_CLEARABLE areas
 */
void TerrorNavMesh::UpdateBoundarySpread( void )
{
	VPROF_BUDGET( "TerrorNavMesh::UpdateBoundarySpread", "ZOMBIE" );

	if ( nav_edit.GetBool() )
	{
		m_boundaryAreas.RemoveAll();
		m_boundaryNotClearedAreas.RemoveAll();
		return;
	}

	if ( !m_boundarySpreadTimer.IsElapsed() || m_boundaryAreas.Count() == 0 )
	{
		return;
	}

	if ( !ZombieBoundaryClearType.GetBool() )
	{
		// update each boundary area at given frequency
		const float updateInterval = 2.0f;
		m_boundarySpreadTimer.Start( updateInterval / (float)m_boundaryAreas.Count() );

		// update next boundary area
		TerrorNavArea *area = (TerrorNavArea *)m_boundaryAreas[ m_boundaryAreaUpdateIndex ];

		if ( ZombieShowClear.GetBool() )
		{
			area->DrawFilled( 255, 0, 255, 255, 1.0f );
		}

		BoundarySpreadScan spreader( area );
		SearchSurroundingAreas( area, area->GetCenter(), spreader, ZombieBoundaryMaxRange.GetFloat() );

		if ( ++m_boundaryAreaUpdateIndex >= m_boundaryAreas.Count() )
		{
			m_boundaryAreaUpdateIndex = 0;
		}
	}
	else
	{
		if ( ZombieShowClear.GetBool() )
		{
			engine->Con_NPrintf( 10, "%d cleared areas", m_boundaryNotClearedAreas.Count() );
		}

		int notClearedCount = m_boundaryNotClearedAreas.Count();
		for ( int notClearedIndex=notClearedCount-1; notClearedIndex>=0; --notClearedIndex )
		{
			bool hasClearedNeighbor = false;

			TerrorNavArea *notClearedArea = m_boundaryNotClearedAreas[notClearedIndex];
			if ( ZombieShowClear.GetBool() )
			{
				notClearedArea->DrawFilled( 0, 255, 0, 100, 0.5f );
			}

			for( int dir=0; dir<NUM_DIRECTIONS; ++dir )
			{
				int adjCount = notClearedArea->GetAdjacentCount( (NavDirType)dir );
				for( int adjIndex=0; adjIndex<adjCount; ++adjIndex )
				{
					TerrorNavArea *adjArea = (TerrorNavArea *)notClearedArea->GetAdjacentArea( (NavDirType)dir, adjIndex );
					if ( adjArea->IsCleared( NULL ) )
					{
						hasClearedNeighbor = true;

						// don't unclear an area out from underneath a survivor
						if ( adjArea->GetTimeSinceCleared() < 2.0f )
						{
							continue;
						}

						// only clear outwards from NOT_CLEARABLE boundaries.  This breaks down when two NOT_CLEARABLE
						// areas have overlapping radii - only the near NOT_CLEARABLE area can unclear an area.  In
						// practice, this doesn't seem to be a problem.  If it turns into a problem, we could either
						// 1) allow any uncleared area to unclear neighbors, or 2) track distance from each NOT_CLEARABLE
						// area separately.
						if ( adjArea->GetDistanceFromBoundary() >= notClearedArea->GetDistanceFromBoundary() )
						{
							float distance = adjArea->GetCenter().DistTo( notClearedArea->GetCenter() );
							float travelTime = distance / ZombieBoundarySpreadSpeed.GetFloat();

							// If both the uncleared area and the neighbor have been hidden long enough to creep between them, unclear it.
							if ( adjArea->m_notClearedTimer.GetElapsedTime() > travelTime && notClearedArea->m_notClearedTimer.GetElapsedTime() > travelTime )
							{
								// creep outward!
								adjArea->MarkAreaNotCleared();
								m_boundaryNotClearedAreas.AddToTail( adjArea );
								if ( ZombieShowClear.GetBool() )
								{
									adjArea->DrawFilled( 255, 100, 0, 255, 5.0f );
								}
							}
						}
					}
				}
			}

			// If an area is uncleared, and all it's neighbors are uncleared, remove it from the set - it can't unclear anything.
			// When a neighbor is cleared, it'll be re-added to the set.
			if ( !hasClearedNeighbor && !notClearedArea->HasSpawnAttributes( TerrorNavArea::SPAWN_NOT_CLEARABLE ) )
			{
				if ( ZombieShowClear.GetBool() )
				{
					notClearedArea->DrawFilled( 0, 100, 255, 255, 0.5f );
				}
				m_boundaryNotClearedAreas.FastRemove(notClearedIndex);
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
class DeadAreaNotify
{
public:
	DeadAreaNotify( CNavArea *deadArea )
	{
		m_deadArea = deadArea;
	}

	bool operator() ( CTerrorPlayer *survivor )
	{
		survivor->OnEditDestroyNotify( m_deadArea );
		return true;
	}

	CNavArea *m_deadArea;
};


//--------------------------------------------------------------------------------------------------------
void TerrorNavMesh::OnEditDestroyNotify( CNavArea *deadArea )
{
	m_boundaryAreas.FindAndRemove( (TerrorNavArea *)deadArea );
	m_boundaryNotClearedAreas.FindAndFastRemove( (TerrorNavArea *)deadArea );

	DeadAreaNotify notifyScan( deadArea );
	ForEachSurvivor( notifyScan );

	CEscapeRoute *route = static_cast< CEscapeRoute * >(gEntList.FindEntityByClassname( NULL, "escape_route" ));
	if ( route )
	{
		route->OnEditDestroyNotify( deadArea );
	}

	if ( m_zeroFlowArea == deadArea )
	{
		m_zeroFlowArea = NULL;
	}

	if ( m_rescueVehicleArea == deadArea )
	{
		m_rescueVehicleArea = NULL;
	}

	if ( m_goalArea == deadArea )
	{
		m_goalArea = NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
/**
* Called when a node is added to the nav mesh during generation
*/
void TerrorNavMesh::OnNodeAdded( CNavNode *node )
{
	Extent extent;
	extent.lo = *node->GetPosition();
	extent.hi = extent.lo + Vector( GenerationStepSize, GenerationStepSize, 0 );

	bool bMobWall = false,bTankWall = false;
	// TODO - speed up finding breakables -- this does a brute force search through entity list for each node.  Cache the small # of breakables and
	//		search that list instead.
	FindBreakables( extent, &bTankWall, &bMobWall );
	if ( bMobWall )
	{
		node->SetAttributes( node->GetAttributes() | TerrorNavArea::NAV_MOB_ONLY );
	}
	if ( bTankWall )
	{
		node->SetAttributes( node->GetAttributes() | TerrorNavArea::NAV_MOB_ONLY );
	}
}


//--------------------------------------------------------------------------------------------------------
// adds walkable positions for any/all positions a mod specifies
void TerrorNavMesh::AddWalkableSeeds( void )
{
	const char *EntityClassNames[] = {
		"weapon_ammo_spawn",	// spawns and checkpoints usually have these
		"info_landmark",		// checkpoints should always have these
	};

	ZombieDebugPrint( 1, "Flow: Walkable seeds...\n" );

	for ( int i=0; i<ARRAYSIZE(EntityClassNames); ++i )
	{
		CBaseEntity *spawn = gEntList.FindEntityByClassname( NULL, EntityClassNames[i] );
		while ( spawn )
		{
			// snap it to the sampling grid
			Vector pos = spawn->GetAbsOrigin();
			pos.x = TheNavMesh->SnapToGrid( pos.x );
			pos.y = TheNavMesh->SnapToGrid( pos.y );

			Vector normal;
			if ( FindGroundForNode( &pos, &normal ) )
			{
				AddWalkableSeed( pos, normal );
			}

			ZombieDebugPrint( 2, "%s(%f %f %f)\n", spawn->GetEntityName().ToCStr(), spawn->GetAbsOrigin().x, spawn->GetAbsOrigin().y, spawn->GetAbsOrigin().z );

			spawn = gEntList.FindEntityByClassname( spawn, EntityClassNames[i] );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CommandNavFogPick( void )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	TerrorNavArea *area = (TerrorNavArea *)TheNavMesh->GetSelectedArea();
	if ( area )
	{
		if ( UTIL_GetListenServerHost() )
		{
			UTIL_GetListenServerHost()->EmitSound( "EDIT_PLACE_PICK" );
		}
		TheTerrorNavMesh()->SetFogPlace( area->GetFogPlace() );
	}

	TheNavMesh->SetMarkedArea( NULL );			// unmark the mark area
}
static ConCommand nav_fog_pick( "nav_fog_pick", CommandNavFogPick, "Sets fog value for selected areas.", FCVAR_CHEAT );


//--------------------------------------------------------------------------------------------------------
void CommandNavTestVisibility( void )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	TerrorNavArea *area = (TerrorNavArea *)TheNavMesh->GetMarkedArea();
	if ( area )
	{
		TerrorNavArea *targetArea = (TerrorNavArea *)TheNavMesh->GetSelectedArea();
		if ( targetArea )
		{
			if ( UTIL_GetListenServerHost() )
			{
				UTIL_GetListenServerHost()->EmitSound( "EDIT_PLACE_PICK" );
			}

			TerrorNavArea::VisibilityType visibility = area->ComputeVisibility( targetArea, false );
			DevMsg( "Visibility from %d to %d is %d\n", area->GetID(), targetArea->GetID(), visibility );
		}
	}
}
static ConCommand nav_test_visibility( "nav_test_visibility", CommandNavTestVisibility, "Tests visibility from the selected area to the one under the cursor.", FCVAR_CHEAT );


//--------------------------------------------------------------------------------------------------------
void CommandNavSelectCompletelyVisible( void )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	TerrorNavArea *area = (TerrorNavArea *)TheNavMesh->GetMarkedArea();
	if ( area )
	{
		TheNavMesh->ClearSelectedSet();

		if ( UTIL_GetListenServerHost() )
		{
			UTIL_GetListenServerHost()->EmitSound( "EDIT_PLACE_PICK" );
		}

		NavAreaCollector collector;
		area->ForAllCompletelyVisibleAreas( collector );

		for ( int i=0; i<collector.m_area.Count(); ++i )
		{
			TheNavMesh->AddToSelectedSet( collector.m_area[i] );
		}
	}
}
static ConCommand nav_select_completely_visible( "nav_select_completely_visible", CommandNavSelectCompletelyVisible, "Selects all areas completely visible to the selected area.", FCVAR_CHEAT );


//--------------------------------------------------------------------------------------------------------
void CommandNavSelectParitallyVisible( void )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	TerrorNavArea *area = (TerrorNavArea *)TheNavMesh->GetMarkedArea();
	if ( area )
	{
		TheNavMesh->ClearSelectedSet();

		if ( UTIL_GetListenServerHost() )
		{
			UTIL_GetListenServerHost()->EmitSound( "EDIT_PLACE_PICK" );
		}

		NavAreaCollector collector;
		area->ForAllVisibleAreas( collector );

		for ( int i=0; i<collector.m_area.Count(); ++i )
		{
			TheNavMesh->AddToSelectedSet( collector.m_area[i] );
		}
	}
}
static ConCommand nav_select_partially_visible( "nav_select_partially_visible", CommandNavSelectParitallyVisible, "Selects all areas at least partially visible to the selected area.", FCVAR_CHEAT );


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( nav_select_view_distance, "Selects all areas within nav_max_view_distance.", FCVAR_CHEAT )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	CBasePlayer *player = UTIL_GetCommandClient();
	if ( !player )
		return;

	TheNavMesh->ClearSelectedSet();

	player->EmitSound( "EDIT_PLACE_PICK" );

	float range = NavMaxViewDistance.GetFloat();

	NavAreaCollector collector;
	collector.m_area.EnsureCapacity( 1000 );
	TheNavMesh->ForAllAreasInRadius( collector, player->GetAbsOrigin(), range );

	FOR_EACH_VEC( collector.m_area, it )
	{
		TheNavMesh->AddToSelectedSet( collector.m_area[ it ] );
	}

	Msg( "%d areas selected\n", TheNavMesh->GetSelecteSetSize() );
}

//--------------------------------------------------------------------------------------------------------
void CommandNavSelectThreat( void )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	TheNavMesh->ClearSelectedSet();

	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = (TerrorNavArea *) TheNavAreas[ it ];

		if ( area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_THREAT ) )
		{
			TheNavMesh->AddToSelectedSet( area );
		}
	}

	Msg( "Selected %d areas.\n", TheNavMesh->GetSelecteSetSize() );
}
static ConCommand nav_select_threat( "nav_select_threat", CommandNavSelectThreat, "Selects all threat areas", FCVAR_CHEAT );


//--------------------------------------------------------------------------------------------------------
int TerrorNavArea::GetPotentiallyVisibleSetSize( bool bIncludeInherited ) const
{
	int setSize = 0;

	// normal visibility check
	for ( int i=0; i<m_potentiallyVisibleAreas.Count(); ++i )
	{
		if ( m_potentiallyVisibleAreas[i].GetVisibilityType() != NOT_VISIBLE )
		{
			++setSize;
		}
	}

	if ( bIncludeInherited )
	{
		// check inherited set
		if ( m_pInheritVisibilityFrom )
		{
			CAreaBindInfoArray &inherited = m_pInheritVisibilityFrom->m_potentiallyVisibleAreas;

			for ( int i=0; i<inherited.Count(); ++i )
			{
				if ( inherited[i].GetVisibilityType() != NOT_VISIBLE )
				{
					++setSize;
				}
			}
		}
	}

	return setSize;
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( nav_select_visible_set_size, "Selects all areas with visible sets this size or greater.", FCVAR_CHEAT )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	CBasePlayer *player = UTIL_GetCommandClient();
	if ( !player )
		return;

	TheNavMesh->ClearSelectedSet();

	player->EmitSound( "EDIT_PLACE_PICK" );

	if ( args.ArgC() == 1 )
		return;

	const int MinSetSize = atoi( args[1] );

	int avgVisLength = 0;
	int maxVisLength = 0;
	int minVisLength = 999999999;

	FOR_EACH_VEC( TheNavAreas, i )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[i]);
		
		int setSize = area->GetPotentiallyVisibleSetSize();
		if ( setSize >= MinSetSize )
		{
			TheNavMesh->AddToSelectedSet( area );
		}

		avgVisLength += setSize;
		minVisLength = MIN( minVisLength, setSize );
		maxVisLength = MAX( maxVisLength, setSize );
	}

	avgVisLength /= TheNavAreas.Count();

	Msg( "%d areas selected\n", TheNavMesh->GetSelecteSetSize() );
	Msg( "NavMesh Visibility List Lengths:  min = %d, avg = %d, max = %d\n", minVisLength, avgVisLength, maxVisLength );
}

CON_COMMAND_F( nav_print_visible_set_counts, "Outputs the sizes of the visible sets", FCVAR_CHEAT )
{
	FOR_EACH_VEC( TheNavAreas, i )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[i]);
		Msg("%8d %8d %8d %8d\n", i, area->GetID(), area->GetPotentiallyVisibleSetSize( false ), area->GetPotentiallyVisibleSetSize() );
	}
}


//--------------------------------------------------------------------------------------------------------
class NavMaxVisibilityRange
{
public:
	CNavArea *m_area;
	CNavArea *m_targetArea;
	float m_rangeSq;

	NavMaxVisibilityRange( CNavArea *area ) : m_area( area ), m_rangeSq( 0.0f ), m_targetArea( NULL )
	{
	}

	bool operator()( CNavArea *area )
	{
		float rangeSq = area->GetCenter().DistToSqr( m_area->GetCenter() );
		if ( rangeSq > m_rangeSq )
		{
			m_rangeSq = rangeSq;
			m_targetArea = area;
		}
		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( nav_print_visibility_info, "Dumps some visibility-related data to the console.", FCVAR_CHEAT )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	CBasePlayer *player = UTIL_GetCommandClient();
	if ( !player )
		return;

	int avgVisLength = 0;
	int maxVisLength = 0;
	int minVisLength = 999999999;

	float longestVisDistanceSq = 0.0f;
	CNavArea *sourceArea = NULL;
	CNavArea *targetArea = NULL;

	FOR_EACH_VEC( TheNavAreas, i )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[i]);

		int setSize = area->GetPotentiallyVisibleSetSize();
		avgVisLength += setSize;
		minVisLength = MIN( minVisLength, setSize );
		maxVisLength = MAX( maxVisLength, setSize );

		NavMaxVisibilityRange maxVisibleDistance( area );
		area->ForAllVisibleAreas( maxVisibleDistance );
		if ( maxVisibleDistance.m_targetArea && maxVisibleDistance.m_rangeSq > longestVisDistanceSq )
		{
			sourceArea = area;
			targetArea = maxVisibleDistance.m_targetArea;
			longestVisDistanceSq = maxVisibleDistance.m_rangeSq;
		}
	}

	avgVisLength /= TheNavAreas.Count();
	Msg( "NavMesh Visibility List Lengths:  min = %d, avg = %d, max = %d\n", minVisLength, avgVisLength, maxVisLength );

	if ( sourceArea != NULL && targetArea != NULL )
	{
		float longestVisDistance = sqrt( longestVisDistanceSq );
		Msg( "Longest distance between at-least-partially visible areas: %d sees %d at range %.0f\n",
			sourceArea->GetID(), targetArea->GetID(), longestVisDistance );
	}

	float maxFarZ = 0.0f;
	CFogController *fog = NULL;
	while ( ( fog = (CFogController *)gEntList.FindEntityByClassname( fog, "env_fog_controller" ) ) != NULL )
	{
		Msg( "fog controller %s has start: %.0f end: %.0f density: %.0f fog Z: %.0f\n",
			fog->GetDebugName(), fog->m_fog.start.Get(), fog->m_fog.end.Get(), fog->m_fog.maxdensity.Get(), fog->m_fog.farz.Get() );
		maxFarZ = MAX( maxFarZ, fog->m_fog.farz );
	}

	if ( FogSystem() )
	{
		CFogController *master = FogSystem()->GetMasterFogController();
		if ( master )
		{
			Msg( "master fog controller is %s - start: %.0f end: %.0f density: %.0f fog Z: %.0f\n",
				master->GetDebugName(), master->m_fog.start.Get(), master->m_fog.end.Get(), master->m_fog.maxdensity.Get(), master->m_fog.farz.Get() );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
/**
  * An entity that holds attributes to be applied to regions of nav areas during generation
  */
class CFuncNavAttributeRegion : public CBaseEntity
{
	DECLARE_DATADESC();
	DECLARE_CLASS( CFuncNavAttributeRegion, CBaseEntity );

public:
	void InputApplyNavAttributes( inputdata_t &inputdata );
	virtual int DrawDebugTextOverlays( void );
	virtual void Spawn( void );

	bool m_bPrecise;
	bool m_bCrouch;
	bool m_bStairs;
	bool m_bTankOnly;
	bool m_bMobOnly;
	bool m_bRemoveAttributes;
};


//--------------------------------------------------------------------------------------------------------
BEGIN_DATADESC( CFuncNavAttributeRegion )
	DEFINE_INPUTFUNC( FIELD_VOID, "ApplyNavAttributes", InputApplyNavAttributes ),
	DEFINE_KEYFIELD( m_bPrecise, FIELD_BOOLEAN, "precise" ),
	DEFINE_KEYFIELD( m_bCrouch, FIELD_BOOLEAN, "crouch" ),
	DEFINE_KEYFIELD( m_bStairs, FIELD_BOOLEAN, "stairs" ),
	DEFINE_KEYFIELD( m_bTankOnly, FIELD_BOOLEAN, "tank_only" ),
	DEFINE_KEYFIELD( m_bMobOnly, FIELD_BOOLEAN, "mob_only" ),
	DEFINE_KEYFIELD( m_bRemoveAttributes, FIELD_BOOLEAN, "remove_attributes" ),
END_DATADESC()


LINK_ENTITY_TO_CLASS( func_nav_attribute_region, CFuncNavAttributeRegion );

// The point version of the nav attribute region is functionally identical to the brush version. The benefit of the point
// version is that it can be spawned dynamically through the commentary system in order to "patch" attributes on the nav.
LINK_ENTITY_TO_CLASS( point_nav_attribute_region, CFuncNavAttributeRegion );


//--------------------------------------------------------------------------------------------------------
// Identical to func_nav_attribute_region but doesn't require brushes (useful for spawning from script)
//--------------------------------------------------------------------------------------------------------
class CScriptNavAttributeRegion : public CFuncNavAttributeRegion
{
	DECLARE_DATADESC();
	DECLARE_CLASS( CScriptNavAttributeRegion, CFuncNavAttributeRegion );

public:
	virtual void Spawn( void )
	{
		BaseClass::Spawn();
		SetSolid( SOLID_OBB );
		CollisionProp()->SetCollisionBounds( -m_vExtent, m_vExtent );
		VPhysicsInitShadow( false, false );
	}

private:
	Vector m_vExtent;
};

BEGIN_DATADESC( CScriptNavAttributeRegion )
	DEFINE_KEYFIELD( m_vExtent, FIELD_VECTOR, "extent" ),
END_DATADESC()

LINK_ENTITY_TO_CLASS( script_nav_attribute_region, CScriptNavAttributeRegion );


//--------------------------------------------------------------------------------------------------------
void CFuncNavAttributeRegion::Spawn( void )
{
	// Determine if this is the point or brush version. Non-null pModel indicates brush version, null pModel indicates point version
	const char *szModelName = STRING( GetModelName() );	
	const model_t *pModel = modelinfo->GetModel( modelinfo->GetModelIndex( szModelName ) );

	if ( pModel ) // brush version
	{
		SetSolid( SOLID_BSP );
		SetModel( szModelName );    // set size and link into world
	}
	else // point version
	{
		SetSolid( SOLID_BBOX );
	}
	
	AddSolidFlags( FSOLID_NOT_SOLID );
	SetMoveType( MOVETYPE_NONE );
	AddEffects( EF_NODRAW );

	if ( TheNavMesh->IsLoaded() )
	{
		// We spawned after the nav mesh was loaded, so apply our attributes manually
		inputdata_t nulldata;
		InputApplyNavAttributes( nulldata );

		// Zombie manager may need to do some processing after this attribute change.
		TheZombieManager->MarkNavAttributesChanged();
	}
}


//--------------------------------------------------------------------------------------------------------
void CFuncNavAttributeRegion::InputApplyNavAttributes( inputdata_t &inputdata )
{
	Extent regionExtent;
	Extent areaExtent;

	regionExtent.Init( this );

	int attributes = 0;
	if ( m_bPrecise )
	{
		attributes |= NAV_MESH_PRECISE;
	}
	if ( m_bCrouch )
	{
		attributes |= NAV_MESH_CROUCH;
	}
	if ( m_bStairs )
	{
		attributes |= NAV_MESH_STAIRS;
	}
	if ( m_bTankOnly )
	{
		attributes |= TerrorNavArea::NAV_TANK_ONLY;
	}
	if ( m_bMobOnly )
	{
		attributes |= TerrorNavArea::NAV_MOB_ONLY;
	}

	RemoveSolidFlags( FSOLID_NOT_SOLID );

	// Iterate over all areas and set (or remove) attributes for the ones overlapping the region.
	// NOTE: DO NOT USE TheNavMesh->ForAllAreasOverlappingExtent, since we want to add a fudge
	// factor to accommodate regions that are flush with the ground (and areas).
	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);

		area->GetExtent( &areaExtent );
		areaExtent.hi.z += 1.0f; // add a little fudge so areas flush on the ground will intersect attribute regions that also are flush on the ground
		if ( regionExtent.IsOverlapping( areaExtent ) )
		{
			Ray_t ray;
			trace_t tr;

			ray.Init( vec3_origin, vec3_origin, areaExtent.lo, areaExtent.hi );
			enginetrace->ClipRayToEntity( ray, MASK_ALL, this, &tr );
			if ( tr.startsolid )
			{
				if ( m_bRemoveAttributes )
				{
					area->RemoveSpawnAttributes( m_spawnflags );
					area->RemoveAttributes( attributes );
				}
				else
				{
					area->SetSpawnAttributes( area->GetSpawnAttributes() | m_spawnflags );
					area->SetAttributes( area->GetAttributes() | attributes );
				}
			}
		}
	}

	AddSolidFlags( FSOLID_NOT_SOLID );
}


//--------------------------------------------------------------------------------------------------------
int CFuncNavAttributeRegion::DrawDebugTextOverlays( void )
{
	int offset = BaseClass::DrawDebugTextOverlays();

	if ( m_debugOverlays & OVERLAY_TEXT_BIT )
	{
		for ( unsigned int i = 1; i < TerrorNavArea::SPAWN_DEBUG; i = (i << 1) )
		{
			if ( m_spawnflags & i )
			{
				const char *attributeName = SpawnAttributeToName( (TerrorNavArea::SpawnAttributeType)i );
				if ( attributeName )
				{
					EntityText( offset++, attributeName, NDEBUG_PERSIST_TILL_NEXT_SERVER );
				}
			}
		}
	}

	return offset;
}


//--------------------------------------------------------------------------------------------------------
// Script access
//--------------------------------------------------------------------------------------------------------
template <> ScriptClassDesc_t *GetScriptDesc<TerrorNavArea>( TerrorNavArea * );
template <> ScriptClassDesc_t *GetScriptDesc<CNavLadder>( CNavLadder * );

static TerrorNavArea *ToNavArea( HSCRIPT hArea )
{
	return hArea ? (TerrorNavArea *)g_pScriptVM->GetInstanceValue( hArea, GetScriptDescForClass( TerrorNavArea ) ) : NULL;
}

static CNavLadder *ToNavLadder( HSCRIPT hLadder )
{
	return hLadder ? (CNavLadder *)g_pScriptVM->GetInstanceValue( hLadder, GetScriptDescForClass( CNavLadder ) ) : NULL;
}

static HSCRIPT ToHScript( CNavArea *area )
{
	return area ? static_cast< TerrorNavArea * >( area )->GetScriptInstance() : NULL;
}

static HSCRIPT ToHScript( CNavLadder *ladder )
{
	return ladder ? ladder->GetScriptInstance() : NULL;
}

// Adds a value to a script table under "<prefix><index>", the keys retail uses ("area0", "ladder3", ...).
static void AddToTable( HSCRIPT hTable, const char *pszPrefix, int index, HSCRIPT hValue )
{
	char szKey[32];
	V_snprintf( szKey, sizeof( szKey ), "%s%d", pszPrefix, index );
	g_pScriptVM->SetValue( hTable, szKey, hValue );
}

class CScriptAreaTableFiller
{
public:
	CScriptAreaTableFiller( HSCRIPT hTable ) : m_hTable( hTable ), m_count( 0 ) {}

	bool operator()( CNavArea *area )
	{
		AddToTable( m_hTable, "area", m_count++, ToHScript( area ) );
		return true;
	}

private:
	HSCRIPT m_hTable;
	int m_count;
};

static bool IsValidDirection( int dir )
{
	return dir >= 0 && dir < NUM_DIRECTIONS;
}

HSCRIPT TerrorNavArea::GetScriptInstance( void )
{
	if ( !m_hScriptInstance )
	{
		m_hScriptInstance = g_pScriptVM->RegisterInstance( this );
	}
	return m_hScriptInstance;
}

void TerrorNavArea::ReleaseScriptInstance( void )
{
	if ( m_hScriptInstance )
	{
		g_pScriptVM->RemoveInstance( m_hScriptInstance );
		m_hScriptInstance = NULL;
	}
}

Vector TerrorNavArea::ScriptGetCorner( int corner ) const
{
	return ( corner >= 0 && corner < NUM_CORNERS ) ? GetCorner( (NavCornerType)corner ) : vec3_origin;
}

bool TerrorNavArea::ScriptContains( HSCRIPT hArea ) const
{
	TerrorNavArea *area = ToNavArea( hArea );
	return area && Contains( area );
}

bool TerrorNavArea::ScriptIsOverlapping( HSCRIPT hArea ) const
{
	TerrorNavArea *area = ToNavArea( hArea );
	return area && IsOverlapping( area );
}

bool TerrorNavArea::ScriptIsCoplanar( HSCRIPT hArea ) const
{
	TerrorNavArea *area = ToNavArea( hArea );
	return area && IsCoplanar( area );
}

bool TerrorNavArea::ScriptIsEdge( int dir ) const
{
	return IsValidDirection( dir ) && IsEdge( (NavDirType)dir );
}

int TerrorNavArea::ScriptGetAdjacentCount( int dir ) const
{
	return IsValidDirection( dir ) ? GetAdjacentCount( (NavDirType)dir ) : 0;
}

HSCRIPT TerrorNavArea::ScriptGetAdjacentArea( int dir, int n ) const
{
	if ( !IsValidDirection( dir ) || n < 0 || n >= GetAdjacentCount( (NavDirType)dir ) )
		return NULL;
	return ToHScript( GetAdjacentArea( (NavDirType)dir, n ) );
}

HSCRIPT TerrorNavArea::ScriptGetRandomAdjacentArea( int dir ) const
{
	return IsValidDirection( dir ) ? ToHScript( GetRandomAdjacentArea( (NavDirType)dir ) ) : NULL;
}

void TerrorNavArea::ScriptGetAdjacentAreas( int dir, HSCRIPT hTable ) const
{
	if ( !IsValidDirection( dir ) )
		return;

	for ( int i = 0; i < GetAdjacentCount( (NavDirType)dir ); ++i )
	{
		AddToTable( hTable, "area", i, ToHScript( GetAdjacentArea( (NavDirType)dir, i ) ) );
	}
}

bool TerrorNavArea::ScriptIsConnected( HSCRIPT hArea, int dir ) const
{
	TerrorNavArea *area = ToNavArea( hArea );
	// NUM_DIRECTIONS asks for a connection in any direction
	return area && dir >= 0 && dir <= NUM_DIRECTIONS && IsConnected( area, (NavDirType)dir );
}

int TerrorNavArea::ScriptComputeDirection( const Vector &point ) const
{
	Vector pos = point;
	return ComputeDirection( &pos );
}

void TerrorNavArea::ScriptConnectTo( HSCRIPT hArea, int dir )
{
	TerrorNavArea *area = ToNavArea( hArea );
	if ( area && IsValidDirection( dir ) )
	{
		ConnectTo( area, (NavDirType)dir );
	}
}

void TerrorNavArea::ScriptDisconnect( HSCRIPT hArea )
{
	TerrorNavArea *area = ToNavArea( hArea );
	if ( area )
	{
		Disconnect( area );
	}
}

void TerrorNavArea::ScriptRemoveOrthogonalConnections( int dir )
{
	if ( IsValidDirection( dir ) )
	{
		RemoveOrthogonalConnections( (NavDirType)dir );
	}
}

void TerrorNavArea::ScriptGetIncomingConnections( int dir, HSCRIPT hTable ) const
{
	if ( !IsValidDirection( dir ) )
		return;

	const NavConnectVector *pIncoming = GetIncomingConnections( (NavDirType)dir );
	FOR_EACH_VEC( *pIncoming, it )
	{
		AddToTable( hTable, "area", it, ToHScript( pIncoming->Element( it ).area ) );
	}
}

void TerrorNavArea::ScriptAddIncomingConnection( HSCRIPT hArea, int dir )
{
	TerrorNavArea *area = ToNavArea( hArea );
	if ( area && IsValidDirection( dir ) )
	{
		AddIncomingConnection( area, (NavDirType)dir );
	}
}

HSCRIPT TerrorNavArea::ScriptGetParent( void ) const
{
	return ToHScript( GetParent() );
}

const char *TerrorNavArea::ScriptGetPlaceName( void ) const
{
	const char *pszName = TheNavMesh->PlaceToName( GetPlace() );
	return pszName ? pszName : "";
}

void TerrorNavArea::ScriptSetPlaceName( const char *pszName )
{
	SetPlace( TheNavMesh->NameToPlace( pszName ) );
}

// A null player marks the area cleared for the whole team.
void TerrorNavArea::ScriptMarkAreaCleared( HSCRIPT hPlayer )
{
	MarkAreaCleared( ToTerrorPlayer( ToEnt( hPlayer ) ) );
}

// A null player asks whether any Survivor cleared the area.
bool TerrorNavArea::ScriptIsCleared( HSCRIPT hPlayer ) const
{
	return IsCleared( ToTerrorPlayer( ToEnt( hPlayer ) ) );
}

void TerrorNavArea::ScriptConnectToLadder( HSCRIPT hLadder )
{
	CNavLadder *ladder = ToNavLadder( hLadder );
	if ( ladder )
	{
		ConnectTo( ladder );
	}
}

void TerrorNavArea::ScriptDisconnectLadder( HSCRIPT hLadder )
{
	CNavLadder *ladder = ToNavLadder( hLadder );
	if ( ladder )
	{
		Disconnect( ladder );
	}
}

bool TerrorNavArea::ScriptIsConnectedLadder( HSCRIPT hLadder, int dir ) const
{
	CNavLadder *ladder = ToNavLadder( hLadder );
	return ladder && dir >= 0 && dir < CNavLadder::NUM_LADDER_DIRECTIONS && IsConnected( ladder, (CNavLadder::LadderDirectionType)dir );
}

void TerrorNavArea::ScriptGetLadders( int dir, HSCRIPT hTable ) const
{
	if ( dir < 0 || dir >= CNavLadder::NUM_LADDER_DIRECTIONS || !hTable )
		return;

	const NavLadderConnectVector *pLadders = GetLadders( (CNavLadder::LadderDirectionType)dir );
	FOR_EACH_VEC( *pLadders, it )
	{
		AddToTable( hTable, "ladder", it, ToHScript( pLadders->Element( it ).ladder ) );
	}
}

HSCRIPT TerrorNavArea::ScriptGetElevator( void ) const
{
	return ToHScript( GetElevator() );
}

void TerrorNavArea::ScriptGetElevatorAreas( HSCRIPT hTable ) const
{
	if ( !hTable )
		return;

	const NavConnectVector &areas = GetElevatorAreas();
	FOR_EACH_VEC( areas, it )
	{
		AddToTable( hTable, "area", it, ToHScript( areas[ it ].area ) );
	}
}

BEGIN_SCRIPTDESC_ROOT( TerrorNavArea, "Navigation areas class" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetID, "GetID", "Get area ID." )
	DEFINE_SCRIPTFUNC( GetAttributes, "Get area attribute bits" )
	DEFINE_SCRIPTFUNC( SetAttributes, "Set area attribute bits" )
	DEFINE_SCRIPTFUNC( HasAttributes, "Has area attribute bits" )
	DEFINE_SCRIPTFUNC( RemoveAttributes, "Removes area attribute bits" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetSpawnAttributes, "GetSpawnAttributes", "Get spawn attribute bits" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptHasSpawnAttributes, "HasSpawnAttributes", "( attributes ) - Has spawn attribute bits" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptSetSpawnAttributes, "SetSpawnAttributes", "( attributes ) - Set spawn attribute bits" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptRemoveSpawnAttributes, "RemoveSpawnAttributes", "( attributes ) - Remove spawn attribute bits" )
	DEFINE_SCRIPTFUNC( GetCenter, "Get center origin of area" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetCorner, "GetCorner", "( corner ) - Get corner origin of area" )
	DEFINE_SCRIPTFUNC( FindRandomSpot, "Get random origin within extent of area" )
	DEFINE_SCRIPTFUNC( GetSizeX, "Return the area size along the X axis" )
	DEFINE_SCRIPTFUNC( GetSizeY, "Return the area size along the Y axis" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetZ, "GetZ", "( pos ) - Return Z of area at (x,y) of 'pos'" )
	DEFINE_SCRIPTFUNC( GetDistanceSquaredToPoint, "( pos ) - Return shortest distance between point and this area" )
	DEFINE_SCRIPTFUNC( IsFlat, "Return true if this area is approximately flat" )
	DEFINE_SCRIPTFUNC( IsRoughlySquare, "Return true if this area is approximately square" )
	DEFINE_SCRIPTFUNC( IsDegenerate, "Return true if this area is badly formed" )
	DEFINE_SCRIPTFUNC( IsUnderwater, "Return true if area is underwater" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptIsBlocked, "IsBlocked", "( team ) - Return true if team is blocked in this area" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptMarkAsBlocked, "MarkAsBlocked", "( team ) - Mark this area as blocked for team" )
	DEFINE_SCRIPTFUNC( UnblockArea, "Unblocks this area" )
	DEFINE_SCRIPTFUNC( IsDamaging, "Return true if continuous damage (ie: fire) is in this area" )
	DEFINE_SCRIPTFUNC( MarkAsDamaging, "( duration ) - Mark this area is damaging for the next 'duration' seconds" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptContainsOrigin, "ContainsOrigin", "( point ) - Return true if given point is on or above this area, but no others" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptContains, "Contains", "( area ) - Return true if other area is on or above this area, but no others" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptIsOverlappingOrigin, "IsOverlappingOrigin", "( pos, tolerance ) - Return true if 'pos' is within 2D extents of area" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptIsOverlapping, "IsOverlapping", "( area ) - Return true if 'area' overlaps our 2D extents" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptIsCoplanar, "IsCoplanar", "( area ) - Return true if this area and given area are approximately co-planar" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptIsEdge, "IsEdge", "( dir ) - Return true if there are no bi-directional links on the given side" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetAdjacentCount, "GetAdjacentCount", "( dir ) - Get the number of adjacent areas in the given direction" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetAdjacentArea, "GetAdjacentArea", "( dir, n ) - Return the i'th adjacent area in the given direction" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetRandomAdjacentArea, "GetRandomAdjacentArea", "( dir ) - Return a random adjacent area in the given direction" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetAdjacentAreas, "GetAdjacentAreas", "( dir, table ) - Fills a passed in table with all adjacent areas in the given direction" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptIsConnected, "IsConnected", "( area, dir ) - Return true if given area is connected in given direction" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptComputeDirection, "ComputeDirection", "( point ) - Return direction from this area to the given point" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetPlayerCount, "GetPlayerCount", "( team ) - Return number of players of given team currently within this area (team of zero means any/all)" )
	DEFINE_SCRIPTFUNC( IsPotentiallyVisibleToTeam, "( team ) - Return true if any portion of this area is visible to anyone on the given team" )
	DEFINE_SCRIPTFUNC( IsCompletelyVisibleToTeam, "( team ) - Return true if given area is completely visible from somewhere in this area by someone on the team" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptHasAvoidanceObstacle, "HasAvoidanceObstacle", "( maxheight ) - Returns true if there's a large, immobile object obstructing this area" )
	DEFINE_SCRIPTFUNC( GetAvoidanceObstacleHeight, "Returns the maximum height of the obstruction above the ground" )
	DEFINE_SCRIPTFUNC( MarkObstacleToAvoid, "( height ) - Marks the obstructed status of the nav area" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptDrawFilled, "DebugDrawFilled", "Draw area as a filled rect of the given color" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetDoor, "GetDoor", "Returns the door entity above the area" )
	DEFINE_SCRIPTFUNC( IsSpawningAllowed, "Returns true if spawning is allowed" )
	DEFINE_SCRIPTFUNC( IsBottleneck, "Returns true if area is a bottleneck" )
	DEFINE_SCRIPTFUNC( IsValidForWanderingPopulation, "Returns true if area is valid for wandering population" )
	DEFINE_SCRIPTFUNC( GetTimeSinceCleared, "Returns the time since the area was cleared" )
	DEFINE_SCRIPTFUNC( MarkAreaNotCleared, "Mark this area as not cleared" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptMarkAreaCleared, "MarkAreaCleared", "( player ) - Mark this area as cleared for the player" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptIsCleared, "IsCleared", "( player ) - Returns true if this area has been cleared for the player" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptConnectTo, "ConnectTo", "( area, dir ) - Connect this area to given area in given direction" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptDisconnect, "Disconnect", "( area ) - Disconnect this area from given area" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptRemoveOrthogonalConnections, "RemoveOrthogonalConnections", "( dir ) - Removes all connections in directions to left and right of specified direction" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetIncomingConnections, "GetIncomingConnections", "( dir, table ) - Fills a passed in table with areas connected TO this area by a ONE-WAY link (ie: we have no connection back to them)" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptAddIncomingConnection, "AddIncomingConnection", "( area, dir ) - Add areas that connect TO this area by a ONE-WAY link" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetParent, "GetParent", "Returns the area just prior to this one in the search path" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetParentHow, "GetParentHow", "Returns how we get from parent to us" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptIsVisible, "IsVisible", "( point ) - Return true if area is visible from the given eyepoint" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetPlaceName, "GetPlaceName", "Get place name" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptSetPlaceName, "SetPlaceName", "( name ) - Set place name" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptConnectToLadder, "ConnectToLadder", "( ladder, dir ) - Connect this area to given ladder" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptDisconnectLadder, "DisconnectLadder", "( ladder ) - Disconnect this area from given ladder" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptIsConnectedLadder, "IsConnectedLadder", "( ladder, dir ) - Return true if given area is connected to ladder in given direction" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetLadders, "GetLadders", "( table ) - Fills a passed in table of ladders in direction" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetElevator, "GetElevator", "Returns the elevator if in an elevator's path" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetElevatorAreas, "GetElevatorAreas", "( table ) - Fills table with a collection of areas reachable via elevator from this area" )
END_SCRIPTDESC();


//--------------------------------------------------------------------------------------------------------
HSCRIPT CNavLadder::GetScriptInstance( void )
{
	if ( !m_hScriptInstance )
	{
		m_hScriptInstance = g_pScriptVM->RegisterInstance( this );
	}
	return m_hScriptInstance;
}

void CNavLadder::ReleaseScriptInstance( void )
{
	if ( m_hScriptInstance )
	{
		g_pScriptVM->RemoveInstance( m_hScriptInstance );
		m_hScriptInstance = NULL;
	}
}

void CNavLadder::ScriptConnectTo( HSCRIPT hArea )
{
	TerrorNavArea *area = ToNavArea( hArea );
	if ( area )
	{
		ConnectTo( area );
	}
}

void CNavLadder::ScriptDisconnect( HSCRIPT hArea )
{
	TerrorNavArea *area = ToNavArea( hArea );
	if ( area )
	{
		Disconnect( area );
	}
}

bool CNavLadder::ScriptIsConnected( HSCRIPT hArea, int dir ) const
{
	TerrorNavArea *area = ToNavArea( hArea );
	return area && dir >= 0 && dir < NUM_LADDER_DIRECTIONS && IsConnected( area, (LadderDirectionType)dir );
}

HSCRIPT CNavLadder::ScriptGetBottomArea( void ) const
{
	return ToHScript( m_bottomArea );
}

HSCRIPT CNavLadder::ScriptGetTopArea( void ) const
{
	return ToHScript( m_topForwardArea );
}

HSCRIPT CNavLadder::ScriptGetLadderEntity( void ) const
{
	return ToHScript( GetLadderEntity() );
}

bool CNavLadder::ScriptIsInUse( HSCRIPT hIgnore ) const
{
	return IsInUse( ToBasePlayer( ToEnt( hIgnore ) ) );
}

class CNavLadderScriptInstanceHelper : public IScriptInstanceHelper
{
	bool ToString( void *p, char *pBuf, int bufSize )
	{
		V_snprintf( pBuf, bufSize, "([%u] Ladder)", static_cast< CNavLadder * >( p )->GetID() );
		return true;
	}
};

static CNavLadderScriptInstanceHelper g_NavLadderScriptInstanceHelper;

BEGIN_SCRIPTDESC_ROOT( CNavLadder, "Navigation ladders class" )
	DEFINE_SCRIPT_INSTANCE_HELPER( &g_NavLadderScriptInstanceHelper )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetID, "GetID", "Get ladder ID." )
	DEFINE_SCRIPTFUNC_NAMED( ScriptConnectTo, "ConnectTo", "Connect this ladder to given area" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptDisconnect, "Disconnect", "Disconnect this ladder from given area" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptIsConnected, "IsConnected", "Return true if given ladder is connected in given direction" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetBottomOrigin, "GetBottomOrigin", "World coords of the bottom of the ladder" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetTopOrigin, "GetTopOrigin", "World coords of the top of the ladder" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetBottomArea, "GetBottomArea", "Area of the bottom of the ladder" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetTopArea, "GetTopArea", "Area of the top of the ladder" )
	DEFINE_SCRIPTFUNC( IsUsableByTeam, "Returns true if ladder is usable for team" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetLadderEntity, "GetLadderEntity", "Returns the ladder entity" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptIsInUse, "IsInUse", "Return true if someone is on this ladder (other than 'ignore')" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetLength, "GetLength", "Return the length of the ladder" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetWidth, "GetWidth", "Return the width of the ladder" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetDir, "GetDir", "Return the way the ladder faces (ie: surface normal of climbable side)" )
	DEFINE_SCRIPTFUNC( GetPosAtHeight, "Return x,y coordinate of the ladder at a given height" )
END_SCRIPTDESC();


//--------------------------------------------------------------------------------------------------------
void TerrorNavMesh::ReleaseScriptInstances( void )
{
	FOR_EACH_VEC( TheNavAreas, it )
	{
		static_cast< TerrorNavArea * >( TheNavAreas[ it ] )->ReleaseScriptInstance();
	}
	FOR_EACH_VEC( GetLadders(), it )
	{
		GetLadders()[ it ]->ReleaseScriptInstance();
	}
}

HSCRIPT TerrorNavMesh::ScriptGetNavAreaByID( int id ) const
{
	return ToHScript( GetNavAreaByID( id ) );
}

HSCRIPT TerrorNavMesh::ScriptGetNavArea( const Vector &pos, float beneathLimit ) const
{
	return ToHScript( GetNavArea( pos, beneathLimit ) );
}

HSCRIPT TerrorNavMesh::ScriptGetNearestNavArea( const Vector &pos, float maxDist, bool checkLOS, bool checkGround ) const
{
	return ToHScript( GetNearestNavArea( pos, false, maxDist, checkLOS, checkGround ) );
}

void TerrorNavMesh::ScriptGetAllAreas( HSCRIPT hTable ) const
{
	FOR_EACH_VEC( TheNavAreas, it )
	{
		AddToTable( hTable, "area", it, ToHScript( TheNavAreas[ it ] ) );
	}
}

void TerrorNavMesh::ScriptGetNavAreasInRadius( const Vector &pos, float radius, HSCRIPT hTable )
{
	CScriptAreaTableFiller filler( hTable );
	ForAllAreasInRadius( filler, pos, radius );
}

void TerrorNavMesh::ScriptGetAreasWithAttributes( int bits, HSCRIPT hTable ) const
{
	FOR_EACH_VEC( TheNavAreas, it )
	{
		if ( TheNavAreas[ it ]->HasAttributes( bits ) )
		{
			AddToTable( hTable, "area", it, ToHScript( TheNavAreas[ it ] ) );
		}
	}
}

HSCRIPT TerrorNavMesh::ScriptGetLadderByID( int id ) const
{
	return ToHScript( GetLadderByID( id ) );
}

HSCRIPT TerrorNavMesh::ScriptFindNavAreaAlongRay( const Vector &start, const Vector &end, HSCRIPT hIgnoreArea )
{
	CNavArea *area;
	CNavLadder *ladder;
	return FindNavAreaOrLadderAlongRay( start, end, &area, &ladder, ToNavArea( hIgnoreArea ) ) ? ToHScript( area ) : NULL;
}

HSCRIPT TerrorNavMesh::ScriptFindLadderAlongRay( const Vector &start, const Vector &end, HSCRIPT hIgnoreArea )
{
	CNavArea *area;
	CNavLadder *ladder;
	return FindNavAreaOrLadderAlongRay( start, end, &area, &ladder, ToNavArea( hIgnoreArea ) ) ? ToHScript( ladder ) : NULL;
}

void TerrorNavMesh::ScriptGetObstructingEntities( HSCRIPT hTable ) const
{
	if ( !hTable )
		return;

	const CUtlVector< INavAvoidanceObstacle * > &obstacles = GetObstructions();
	FOR_EACH_VEC( obstacles, it )
	{
		CBaseEntity *entity = obstacles[ it ]->GetObstructingEntity();
		if ( entity )
		{
			AddToTable( hTable, "obstruction", it, ToHScript( entity ) );
		}
	}
}

// A zero goal position means "path to the goal area's center".
bool TerrorNavMesh::ScriptNavAreaBuildPath( HSCRIPT hStartArea, HSCRIPT hGoalArea, const Vector &goalPos, float maxPathLength, int teamID, bool ignoreNavBlockers ) const
{
	ShortestPathCost cost;
	return NavAreaBuildPath( ToNavArea( hStartArea ), ToNavArea( hGoalArea ), NULL, goalPos == vec3_origin ? NULL : &goalPos, cost, NULL, maxPathLength, teamID, ignoreNavBlockers );
}

float TerrorNavMesh::ScriptNavAreaTravelDistance( HSCRIPT hStartArea, HSCRIPT hEndArea, float maxPathLength ) const
{
	ShortestPathCost cost;
	return NavAreaTravelDistance( ToNavArea( hStartArea ), ToNavArea( hEndArea ), cost, maxPathLength );
}

void TerrorNavMesh::ScriptGetAllLadders( HSCRIPT hTable )
{
	if ( !hTable )
		return;

	FOR_EACH_VEC( GetLadders(), it )
	{
		AddToTable( hTable, "ladder", it, ToHScript( GetLadders()[ it ] ) );
	}
}

// Fills the table with the path's areas from the goal (or the area closest to goalPos) back to, but not including,
// the start area.
bool TerrorNavMesh::ScriptGetNavAreasFromBuildPath( HSCRIPT hStartArea, HSCRIPT hGoalArea, const Vector &goalPos, float maxPathLength, int teamID, bool ignoreNavBlockers, HSCRIPT hTable ) const
{
	CNavArea *startArea = ToNavArea( hStartArea );
	CNavArea *goalArea = ToNavArea( hGoalArea );
	bool hasGoalPos = goalPos != vec3_origin;
	if ( !startArea || ( !goalArea && !hasGoalPos ) || !hTable )
		return false;

	ShortestPathCost cost;
	CNavArea *closestArea = NULL;
	if ( !NavAreaBuildPath( startArea, goalArea, NULL, hasGoalPos ? &goalPos : NULL, cost, &closestArea, maxPathLength, teamID, ignoreNavBlockers ) )
		return false;

	int count = 0;
	for ( CNavArea *area = goalArea ? goalArea : closestArea; area && area->GetParent(); area = area->GetParent() )
	{
		AddToTable( hTable, "area", count++, ToHScript( area ) );
	}
	return true;
}

void TerrorNavMesh::ScriptRegisterAvoidanceObstacle( HSCRIPT hEntity )
{
	INavAvoidanceObstacle *obstacle = dynamic_cast< INavAvoidanceObstacle * >( ToEnt( hEntity ) );
	if ( obstacle )
	{
		RegisterAvoidanceObstacle( obstacle );
	}
}

void TerrorNavMesh::ScriptUnregisterAvoidanceObstacle( HSCRIPT hEntity )
{
	INavAvoidanceObstacle *obstacle = dynamic_cast< INavAvoidanceObstacle * >( ToEnt( hEntity ) );
	if ( obstacle )
	{
		UnregisterAvoidanceObstacle( obstacle );
	}
}

void TerrorNavMesh::ScriptGetNavAreasOverlappingEntityExtent( HSCRIPT hEntity, HSCRIPT hTable )
{
	CBaseEntity *entity = ToEnt( hEntity );
	if ( !entity || !hTable )
		return;

	Extent extent;
	extent.Init( entity );
	// Physics props and hurt triggers float above the areas they stand on or cover; reach down a player's height.
	if ( FClassnameIs( entity, "prop_physics" ) || FClassnameIs( entity, "trigger_hurt" ) )
	{
		extent.lo.z -= 71.0f;
	}

	CScriptAreaTableFiller filler( hTable );
	ForAllAreasOverlappingExtent( filler, extent );
}

BEGIN_SCRIPTDESC( TerrorNavMesh, CNavMesh, "The nav mesh" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetNavAreaByID, "GetNavAreaByID", "Arguments: ( areaID ) - get nav area by ID" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetNavArea, "GetNavArea", "Arguments: ( origin, flBeneath ) - given a position in the world, return the nav area that is closest to or below that height." )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetNearestNavArea, "GetNearestNavArea", "Arguments: ( origin, maxDist, checkLOS, checkGround ) - given a position in the world, return the nav area that is closest to or below that height." )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetNavAreaCount, "GetNavAreaCount", "return total number of nav areas" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetAllAreas, "GetAllAreas", "Arguments: ( table ) - fills a passed in table of all nav areas" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetNavAreasInRadius, "GetNavAreasInRadius", "Arguments: ( origin, radius, table ) - fills a passed in table of nav areas within radius" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetAreasWithAttributes, "GetAreasWithAttributes", "Arguments: ( bits, table ) - fills a passed in table of all nav areas that have the specified attributes" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetLadderByID, "GetLadderByID", "Arguments: ( ladderID ) - get nav ladder by ID" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptFindNavAreaAlongRay, "FindNavAreaAlongRay", "Arguments: ( startpos, endpos, ignoreAreaID ) - get nav area from ray" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetObstructingEntities, "GetObstructingEntities", "Arguments: ( table ) - fills a passed in table of all obstructing entities" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptNavAreaBuildPath, "NavAreaBuildPath", "Arguments: ( area, area, goalPos, flMaxPathLength, teamID, ignoreNavBlockers ) - returns true if a path exists" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptNavAreaTravelDistance, "NavAreaTravelDistance", "Arguments: ( area, area, flMaxPathLength ) - compute distance between two areas. Return -1 if can't reach 'endArea' from 'startArea'" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetLadderCount, "GetLadderCount", "return total number of nav ladders" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetAllLadders, "GetAllLadders", "Arguments: ( table ) - fills a passed in table of all nav ladders" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptFindLadderAlongRay, "FindLadderAlongRay", "Arguments: ( startpos, endpos, ignoreArea ) - get nav ladder from ray" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetNavAreasFromBuildPath, "GetNavAreasFromBuildPath", "Arguments: ( table ) - Fills the table with areas from a path. Returns whether a path was found" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptRegisterAvoidanceObstacle, "RegisterAvoidanceObstacle", "Arguments: ( entity ) - registers avoidance obstacle" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptUnregisterAvoidanceObstacle, "UnregisterAvoidanceObstacle", "Arguments: ( entity ) - unregisters avoidance obstacle" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetNavAreasOverlappingEntityExtent, "GetNavAreasOverlappingEntityExtent", "Arguments: ( entity, table ) - fills passed in table with areas overlapping entity's extent" )
END_SCRIPTDESC();
