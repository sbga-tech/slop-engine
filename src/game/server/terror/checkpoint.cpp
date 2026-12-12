// Checkpoint.cpp
// Handle Player respawn logic
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "serverhooks.h"
static ServerHooks::CNamedPoint s_Checkpoint_GetSpawnPosition( "Checkpoint::GetSpawnPosition",
	ServerHooks::Type::Address, ServerHooks::Type::Bool,
	ServerHooks::CParameter{ ServerHooks::Type::Triple, ServerHooks::Pass::Pointer },
	ServerHooks::CParameter{ ServerHooks::Type::Triple, ServerHooks::Pass::Pointer },
	ServerHooks::CParameter{ ServerHooks::Type::Address, ServerHooks::Pass::Pointer } );
#include "checkpoint.h"
#include "nav_pathfind.h"
#include "doors.h"
#include "props.h"
#include "obstacle_pushaway.h"
#include "itemweaponspawn.h"
#include "cs_player.h"
#include "soundemittersystem/isoundemittersystembase.h"
#include "terrorfunctorutils.h"
#include "changelevel.h"
#include "bot_util.h"
#include "datacache/imdlcache.h"
#include "terrorgamerules.h"
#include "director_challenge.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

const Checkpoint *g_RespawningCheckpoint = NULL;
ConVar ZombieCheckpointDebug( "z_checkpoint_debug", "0" );
ConVar ZombieSurvivorRespawnHealth("z_survivor_respawn_health", "50", 0, "How much health does a respawned survivor get?");

//-----------------------------------------------------------------------------------------------------------------------------
Checkpoint::Checkpoint( void )
{
	m_totalArea = 0.0f;

	const float largeVal = 99999.0f;
	m_extent.lo.Init(  largeVal,  largeVal,  largeVal );
	m_extent.hi.Init( -largeVal, -largeVal, -largeVal );
	m_allSurvivorsInside = false;
}


//-----------------------------------------------------------------------------------------------------------------------------
Checkpoint::~Checkpoint()
{
	g_RespawningCheckpoint = NULL;
}


//-----------------------------------------------------------------------------------------------------------------------------
/**
 * Include given area in zone
 */
void Checkpoint::AddArea( TerrorNavArea *area )
{
	m_areas.AddToTail( area );

	m_totalArea += area->GetSizeX() * area->GetSizeY();

	Extent areaExtent;
	area->GetExtent( &areaExtent );
	m_extent.Encompass( areaExtent.lo );
	m_extent.Encompass( areaExtent.hi );
}

//-----------------------------------------------------------------------------------------------------------------------------
void Checkpoint::AddSpawnArea( TerrorNavArea *area )
{
	m_spawnAreas.AddToTail( area );
	m_totalSpawnArea += area->GetSizeX() * area->GetSizeY();
}


//-----------------------------------------------------------------------------------------------------------------------------
void Checkpoint::OnNavAreaRemoved( CNavArea *area )
{
	m_areas.FindAndFastRemove( static_cast<TerrorNavArea *>(area) );
	m_spawnAreas.FindAndFastRemove( static_cast<TerrorNavArea *>(area) );
}


//-----------------------------------------------------------------------------------------------------------------------------
/**
 * Return the total extent of the checkpoint
 */
const Extent& Checkpoint::GetExtent( void ) const
{
	return m_extent;
}


//-----------------------------------------------------------------------------------------------------------------------------
float Checkpoint::GetFlowDistance( void ) const
{
	if ( !m_areas.Count() )
		return -1;

	return m_areas[0]->GetFlowDistance();
}


//-----------------------------------------------------------------------------------------------------------------------------
bool Checkpoint::ContainsArea( TerrorNavArea *area ) const
{
	return ( m_areas.Find( area ) != m_areas.InvalidIndex() );
}


//-----------------------------------------------------------------------------------------------------------------------------
CBaseEntity *UTIL_FindEntityByClassnameNearest( const char *szName, const Vector &vecSrc, float flRadius )
{
	CBaseEntity *pEntity = NULL;

	//
	// Check for matching class names within the search radius.
	//
	float flMaxDist2 = MAX_TRACE_LENGTH * MAX_TRACE_LENGTH;

	CBaseEntity *pSearch = NULL;
	while ((pSearch = gEntList.FindEntityByClassnameWithin( pSearch, szName, vecSrc, flRadius )) != NULL)
	{
		if ( !pSearch->edict() )
			continue;

		float flDist2 = (pSearch->WorldSpaceCenter() - vecSrc).LengthSqr();

		if (flMaxDist2 > flDist2)
		{
			pEntity = pSearch;
			flMaxDist2 = flDist2;
		}
	}

	return pEntity;
}


//-----------------------------------------------------------------------------------------------------------------------------
class SpawnableCheckpointAreaCollector
{
public:
	SpawnableCheckpointAreaCollector( Checkpoint *checkpoint )
	{
		m_checkpoint = checkpoint;
	}

	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;

		// stop if reached non-start area
		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_DOOR ) )
		{
			return false;
		}

		if (area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) && !area->IsDegenerate())
		{
			m_checkpoint->AddSpawnArea( area );
			return true;
		}

		// stop if reached non-start area
		return false;
	}

private:
	Checkpoint *m_checkpoint;
};


//-----------------------------------------------------------------------------------------------------------------------------
void Checkpoint::OnRoundRestart( void )
{
	m_respawnedSurvivors = false;
	m_disablingDoors = true;
	m_allSurvivorsInside = false;

	m_propDoors.RemoveAll();

	float dist = m_extent.hi.DistTo( m_extent.lo );
	InfoChangelevel *info = (InfoChangelevel *)UTIL_FindEntityByClassnameNearest(
		"info_changelevel",
		(m_extent.lo + m_extent.hi)/2,
		dist );

	ZombieDebugPrint( 1, "Flow Warning: Checkpoint failed to locate nearby info_change_level!\n" );

	m_outwardFacing = ( info && info->IsValidChangelevel() );

	int i;
	Ray_t ray;
	const float slop = GenerationStepSize * 2;
	Vector mins( m_extent.lo + Vector( -slop, -slop, -slop ) );
	Vector maxs( m_extent.hi + Vector( slop, slop, HumanHeight ) );
	ray.Init( vec3_origin, vec3_origin, mins, maxs );

	Vector minimumDoorSize = VEC_DUCK_HULL_MAX - VEC_DUCK_HULL_MIN;

	CBaseEntity *doors[16];
	CBotDoorEnumerator doorEnum( doors, ARRAYSIZE( doors ) );
	MDLCACHE_CRITICAL_SECTION();
	partition->EnumerateElementsAlongRay( PARTITION_ENGINE_SOLID_EDICTS, ray, false, &doorEnum );
	for ( i=0; i<doorEnum.m_nAlreadyHit; ++i )
	{
		CBasePropDoor *propDoor = dynamic_cast< CBasePropDoor * >(doors[i]);
		if ( propDoor && propDoor->m_takedamage == DAMAGE_EVENTS_ONLY && propDoor->ClassMatches( "prop_door_rotating_checkpoint" ) )
		{
			m_propDoors.AddToTail( propDoor );
			propDoor->CheckpointDisable( true );
		}
	}

	// Update our list of spawnable areas
	m_spawnAreas.RemoveAll();
	m_totalSpawnArea = 0;
	if ( !m_areas.Count() )
	{
		return;
	}

	TerrorNavArea *startArea = m_areas[0];
	CBaseEntity *ammoSpawn = gEntList.FindEntityByClassnameWithin( NULL, "weapon_ammo_spawn", mins, maxs );
	if ( ammoSpawn )
	{
		float bestDistSq = FLT_MAX;
		for ( int i=0; i<m_areas.Count(); ++i )
		{
			if ( m_areas[i]->HasSpawnAttributes( TerrorNavArea::SPAWN_DOOR ) )
				continue;

			float distSq = m_areas[i]->GetDistanceSquaredToPoint( ammoSpawn->GetAbsOrigin() );
			if ( distSq < bestDistSq )
			{
				bestDistSq = distSq;
				startArea = m_areas[i];
			}
		}
	}
	else
	{
		// no ammo spawn - make sure we don't start with a door area and immediately fail
		for ( int i=0; i<m_areas.Count(); ++i )
		{
			if ( !m_areas[i]->HasSpawnAttributes( TerrorNavArea::SPAWN_DOOR ) )
			{
				startArea = m_areas[i];
				break;
			}
		}
	}

	SpawnableCheckpointAreaCollector collector( this );
	SearchSurroundingAreas( startArea, startArea->GetCenter(), collector );
}


//---------------------------------------------------------------------------------------------------------------------------
void CTerrorPlayer::CheckpointRespawn( const Checkpoint *checkpoint )
{
	UTIL_LogPrintf( "CheckpointRespawn for %s\n", GetPlayerName() );

	g_RespawningCheckpoint = checkpoint;
	State_Transition( STATE_ACTIVE );
	Spawn();

	// Spawn sets us to 100 in CBasePlayer::SharedSpawn, and m_iMaxHealth is set to m_iHealth in CBasePlayer::Spawn.  
	// Now we get what we are supposed to get.
	TerrorNavArea *area = (TerrorNavArea *)GetLastKnownArea();
	if ( !area || !area->HasSpawnAttributes( TerrorNavArea::SPAWN_PLAYER_START ) )
	{
		if ( TheDirector->IsInTransition() && TheDirector->IsTransitionScenarioRestart() )
		{
			m_iHealth = m_iMaxHealth;
		}
		else
		{
			m_iHealth = ZombieSurvivorRespawnHealth.GetInt();
		}

		ApplyHealthModifications();
	}

	g_RespawningCheckpoint = NULL;

	if ( !GetActiveCSWeapon() )
	{
		GiveDefaultItems();
	}

	// CAB: Healing Gnome mutation does a temp health and revive count restore on transitions
	if ( GetTeamNumber() == TEAM_SURVIVOR && TheDirector->GetChallengeMode()->HealingGnome() )
	{
		AddHealthBuffer( 100.f, GetMaxHealth() );
		SetCurrentReviveCount( 0 );
	}
}


//---------------------------------------------------------------------------------------------------------------------------
class CheckpointRespawner
{
public:
	CheckpointRespawner( const Checkpoint *checkpoint )
	{
		m_checkpoint = checkpoint;
	}

	~CheckpointRespawner()
	{
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if (player->GetTeamNumber() == TEAM_SURVIVOR)
		{
			if (!player->IsAlive())
			{
				player->CheckpointRespawn( m_checkpoint );
			}
		}

		return true;
	}

	const Checkpoint *m_checkpoint;
};


//-----------------------------------------------------------------------------------------------------------------------------
/**
 * Return true if any checkpoint door is locked
 */
bool Checkpoint::IsLocked( void ) const
{
	for ( int d=0; d<m_propDoors.Count(); ++d )
	{
		CBasePropDoor *door = m_propDoors[ d ];

		if ( door && door->IsDoorLocked() )
		{
			return true;
		}
	}

	return false;
}


//-----------------------------------------------------------------------------------------------------------------------------
void Checkpoint::RespawnSurvivors( void ) const
{
	if ( !m_respawnedSurvivors )
	{
		m_respawnedSurvivors = true;

		LivePlayerCounter alive( TEAM_SURVIVOR );
		ForEachPlayer( alive );

		DevMsg( "Respawning players at a checkpoint - %d living survivors before\n", alive.GetCount() );

		// a living survivor has reached a respawn zone - respawn dead players	
		CheckpointRespawner spawner( this );
		ForEachTerrorPlayer( spawner ); // This respawns all dead members of the Survivor team

		alive.m_count = 0;
		ForEachPlayer( alive );

		DevMsg( "%d living survivors after\n", alive.GetCount() );

		// tell the Director about it
		TheDirector->OnCheckpointReached();
	}
}


//-----------------------------------------------------------------------------------------------------------------------------
void Checkpoint::Update( void )
{
	if ( ZombieCheckpointDebug.GetBool() )
	{
		for ( int d=0; d<m_propDoors.Count(); ++d )
		{
			CBasePropDoor *door = m_propDoors[d];
			if ( door )
			{
				NDebugOverlay::Cross3D( door->WorldSpaceCenter(), 10, 255, 255, 255, true, 0.1f );
			}
		}

		for ( int i=0; i<m_areas.Count(); ++i )
		{
			TerrorNavArea *area = m_areas[i];
			bool overlapping = false;
			for ( int d=0; d<m_propDoors.Count(); ++d )
			{
				CBasePropDoor *door = m_propDoors[d];
				if ( door )
				{
					if ( area->IsOverlapping( door->WorldSpaceCenter() ) )
					{
						overlapping = true;
						break;
					}
				}
			}

			if ( !overlapping )
			{
				area->Draw();
			}
		}

		char text[64];

		Q_snprintf( text, sizeof( text ), "%s %s",
			m_respawnedSurvivors?"USED":"UNUSED",
			m_disablingDoors?"NO ZOMBIES":"OPEN TO ALL" );

		if ( m_outwardFacing )
		{
			Q_strncat( text, " OUTWARD", sizeof( text ) );
		}

		NDebugOverlay::Text( (m_extent.lo + m_extent.hi)/2 + Vector( 0, 0, 10 ), text, false, 0.1f );

		const float slop = GenerationStepSize;
		NDebugOverlay::Box( vec3_origin, m_extent.lo + Vector( -slop, -slop, -slop ), m_extent.hi + Vector( slop, slop, HumanHeight ), 255, 255, 255, 40, 0.1f );

		for ( int i=0; i<m_propDoors.Count(); ++i )
		{
			CBasePropDoor *door = m_propDoors[i];
			if ( door )
			{
				bool disabled = door->IsDoorClosed();
				NDebugOverlay::EntityBounds( door, (disabled)?255:0, (disabled)?0:255, 0, 50, 0.1f );
				NDebugOverlay::Line( door->WorldSpaceCenter(), (m_extent.lo + m_extent.hi)/2,
					(disabled)?255:0, (disabled)?0:255, 0, true, 0.1f );
			}
		}
	}

	if ( TheDirector->IsInTransition() )
	{
		return;
	}

	if ( m_disablingDoors && !m_outwardFacing )
	{
		CheckpointSurvivorCount survivors( this );
		ForEachPlayer( survivors );

		if ( survivors.m_count && survivors.m_count == UTIL_HumansOnTeam( TEAM_SURVIVOR, IS_ALIVE ) )
		{
			m_allSurvivorsInside = true;
		}

		if ( !survivors.m_count )
		{
			if ( m_allSurvivorsInside )
			{
				TheTerrorNavMesh()->OnCheckpointLeft();
			}
		}
	}
}


//-----------------------------------------------------------------------------------------------------------------------------
void Checkpoint::OnCheckpointLeft( void )
{
	if ( m_disablingDoors && !m_outwardFacing )
	{
		m_disablingDoors = false;

		int i;
		for ( i=0; i<m_propDoors.Count(); ++i )
		{
			CBasePropDoor *door = m_propDoors[i].Get();
			if ( door )
			{
				door->CheckpointDisable( false );
			}
		}
	}
}


//-----------------------------------------------------------------------------------------------------------------------------
Vector Checkpoint::FindInterestingLookAtTarget( const Vector &origin ) const
{
	int i;
	CWeaponSpawn *bestWeaponSpawn = NULL;
	float bestDistance = 10000.0f;
	for ( i=0; i<TheWeaponSpawns.Count(); ++i )
	{
		CWeaponSpawn *weaponSpawn = TheWeaponSpawns[i];
		if ( FStrEq( "weapon_ammo_spawn", weaponSpawn->GetClassname() ) )
			continue;

		if ( weaponSpawn->WorldSpaceCenter().DistToSqr( origin ) < bestDistance * bestDistance )
		{
			bestDistance = weaponSpawn->WorldSpaceCenter().DistTo( origin );
			bestWeaponSpawn = weaponSpawn;
		}
	}

	if ( bestWeaponSpawn )
	{
		return bestWeaponSpawn->WorldSpaceCenter();
	}

	return vec3_origin;
}


//-----------------------------------------------------------------------------------------------------------------------------
/**
* Return a spawn position
*/
bool Checkpoint::GetSpawnPosition( Vector *pos, QAngle *angles, TerrorNavArea **spawnArea ) const
{
	return s_Checkpoint_GetSpawnPosition.Invoke( [&]() -> bool
	{
	if ( !pos )
	{
		return false;
	}

	*pos = vec3_origin;

	if ( angles )
	{
		*angles = vec3_angle;
	}

	float totalArea = 0.0f;
	TerrorNavAreaVector activeAreas;
	for ( int i=0; i<m_spawnAreas.Count(); ++i )
	{
		TerrorNavArea *area = m_spawnAreas[i];
		// as in retail, blocked areas are skipped only in checkpoints that have doors
		if ( !m_propDoors.Count() || !area->IsBlocked( TEAM_ANY ) )
		{
			activeAreas.AddToTail( area );
			totalArea += area->GetSizeX() * area->GetSizeY();
		}
	}

	const int maxRetries = 100;
	for( int retry = 0; retry < maxRetries; ++retry )
	{
		// select a random area, weighted by surface area
		float a = RandomFloat( 0.0f, (totalArea - 0.1f) );

		float sum = 0.0f;
		TerrorNavArea *whichArea = NULL;
		for ( int i=0; i<activeAreas.Count(); ++i )
		{
			TerrorNavArea *area = activeAreas[i];

			sum += area->GetSizeX() * area->GetSizeY();

			if (a < sum)
			{
				whichArea = area;
				break;
			}
		}

		if (whichArea == NULL)
		{
			Warning( "Checkpoint::GetSpawnPosition: Selected NULL area\n" );
			return false;
		}

		// select a random spot within this area
		Vector spot;
		Extent extent;
		whichArea->GetExtent( &extent );

		spot.x = RandomFloat( extent.lo.x, extent.hi.x );
		spot.y = RandomFloat( extent.lo.y, extent.hi.y );
		spot.z = whichArea->GetZ( spot.x, spot.y );

		// check that there is room to put a survivor here, clear of the checkpoint doors
		trace_t trace;
		UTIL_TraceHull( spot, spot, VEC_HULL_MIN, VEC_HULL_MAX, MASK_SURVIVORSOLID, NULL, COLLISION_GROUP_PLAYER_MOVEMENT, &trace );
		if ( !trace.startsolid && trace.fraction >= 1.0f && !IsInDoorSweep( spot ) )
		{
			// found a valid spot
			*pos = spot;

			if ( angles )
			{
				Vector center = spot + Vector( 0, 0, HalfHumanHeight );
				Vector target = FindInterestingLookAtTarget( center );
				VectorAngles( target - center, *angles );
				(*angles)[PITCH] = 0.0f;
			}

			if ( spawnArea )
			{
				*spawnArea = whichArea;
			}

			return true;
		}
	}


	Warning( "Checkpoint::GetSpawnPosition: Failed after many tries\n" );
	return false;
	}, this, pos, angles, spawnArea );
}


//-----------------------------------------------------------------------------------------------------------------------------
/**
 * Return true if a checkpoint door swings through the given spot. A rotating door turns about its origin (the hinge) and
 * its leaf reaches twice as far as its center, so it sweeps a disc that wide whether it is open or closed. Testing spots
 * rather than whole nav areas keeps a saferoom that is a single large area spawnable while its door stands open in it.
 */
bool Checkpoint::IsInDoorSweep( const Vector &spot ) const
{
	for ( int d=0; d<m_propDoors.Count(); ++d )
	{
		CBasePropDoor *door = m_propDoors[d];
		if ( door )
		{
			const Vector &hinge = door->GetAbsOrigin();
			float reach = 2.0f * ( door->WorldSpaceCenter() - hinge ).Length2D() + HalfHumanWidth;
			if ( ( spot - hinge ).Length2DSqr() < reach * reach )
			{
				return true;
			}
		}
	}

	return false;
}


//-----------------------------------------------------------------------------------------------------------------------------
bool Checkpoint::AreAllDoorsClosed( void ) const
{
	if ( !m_propDoors.Count() )
		return false;

	for ( int i=0; i<m_propDoors.Count(); ++i )
	{
		CBasePropDoor *door = m_propDoors[i];
		if ( door )
		{
			if ( !door->IsDoorClosed() )
				return false;
		}
	}

	return true;
}



//-----------------------------------------------------------------------------------------------------------------------------
void Checkpoint::LockAllDoors( void ) const
{
	for ( int i=0; i<m_propDoors.Count(); ++i )
	{
		CBasePropDoor *door = m_propDoors[i];
		if ( door )
		{
			variant_t emptyVariant;
			door->AcceptInput( "Close", NULL, NULL, emptyVariant, 0 );
			door->AcceptInput( "Lock", NULL, NULL, emptyVariant, 0 );
		}
	}
}



//-----------------------------------------------------------------------------------------------------------------------------
/**
 * Return largest nav area contained within the checkpoint
 */
TerrorNavArea *Checkpoint::GetLargestArea( void ) const
{
	TerrorNavArea *big = NULL;
	float bigSize = 0.0f;

	FOR_EACH_VEC( m_spawnAreas, it )
	{
		TerrorNavArea *area = m_spawnAreas[it];
		
		float size = area->GetSizeX() * area->GetSizeY();
		if ( size > bigSize )
		{
			big = area; 
			bigSize = size;
		}
	}

	return big;
}


//-----------------------------------------------------------------------------------------------------------------------------
/**
 * Return nav area farthest away from given point within the checkpoint
 */
TerrorNavArea *Checkpoint::GetAreaFarthestFrom( const Vector &pos ) const
{
	TerrorNavArea *away = NULL;
	float awayRangeSq = 0.0f;

	FOR_EACH_VEC( m_spawnAreas, it )
	{
		TerrorNavArea *area = m_spawnAreas[it];

		float rangeSq = area->GetDistanceSquaredToPoint( pos );
		if ( rangeSq > awayRangeSq )
		{
			away = area;
			awayRangeSq = rangeSq;
		}
	}

	return away;
}


//-----------------------------------------------------------------------------------------------------------------------------
/**
 * Return a checkpoint door that is open
 */
CBasePropDoor *Checkpoint::GetOpenDoor( void ) const
{
	FOR_EACH_VEC( m_propDoors, it )
	{
		CBasePropDoor *door = m_propDoors[ it ];

		if ( door && door->IsDoorOpen() )
		{
			return door;
		}
	}

	return NULL;
}


//-----------------------------------------------------------------------------------------------------------------------------
class CheckpointCollector
{
public:
	CheckpointCollector( TerrorNavAreaVector *collectionVector, Checkpoint *checkpoint )
	{
		m_checkpoint = checkpoint;
		m_collectionSet = collectionVector;
	}

	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;

		if (area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) && !area->IsDegenerate())
		{
			// make sure area is in list
			int i = m_collectionSet->Find( area );
			if (i == m_collectionSet->InvalidIndex())
				return false;

			// remove area from list
			m_collectionSet->Remove( i );

			// collect area into zone
			m_checkpoint->AddArea( area );

			return true;
		}

		// stop if reached non-start area
		return false;
	}

private:
	Checkpoint *m_checkpoint;
	TerrorNavAreaVector *m_collectionSet;
};


//-----------------------------------------------------------------------------------------------------------------------------
/**
 * Collect contiguous areas flagged with SPAWN_CHECKPOINT into checkpoint "zones"
 */
void TerrorNavMesh::InitializeCheckpoints( void )
{
	m_checkpoints.PurgeAndDeleteElements();

	// collect all areas with SPAWN_CHECKPOINT
	TerrorNavAreaVector collectionSet;

	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];
		
		if (area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) && !area->IsDegenerate())
		{
			// !!!! HACK !!!! Intentionally ignore this area for checkpoint purposes on this particular map
			// because it's non-contiguous with the other checkpoint areas nearby.
			if ( ( area->GetID() == 529422 ) && FStrEq( STRING( gpGlobals->mapname ), "c4m4_milltown_b" ) )
				continue;

			collectionSet.AddToTail( area );
		}
	}
	
	// collect continuous areas into zones
	while( collectionSet.Count() > 0 )
	{
		// create a new zone
		Checkpoint *checkpoint = new Checkpoint;
		m_checkpoints.AddToTail( checkpoint );
		
		// collect all contiguous areas into this zone, removing them from the list as we go
		CheckpointCollector collector( &collectionSet, checkpoint );
		if ( collectionSet.Count() > 0 )
		{
			TerrorNavArea *area = collectionSet[0];
			SearchSurroundingAreas( area, area->GetCenter(), collector );
		}

		checkpoint->OnRoundRestart();
	}
}


//-----------------------------------------------------------------------------------------------------------------------------
/**
* Check for doors and breakables near checkpoint areas
*/
void TerrorNavMesh::CheckpointRoundRestart( void )
{
	g_RespawningCheckpoint = NULL;

	for ( int i=0; i<m_checkpoints.Count(); ++i )
	{
		Checkpoint *checkpoint = m_checkpoints[i];
		checkpoint->OnRoundRestart();
	}
}


//-----------------------------------------------------------------------------------------------------------------------------
/**
* Check for player respawning, weapon removal, door enabling
*/
void TerrorNavMesh::UpdateCheckpoints( void )
{
	for ( int i=0; i<m_checkpoints.Count(); ++i )
	{
		Checkpoint *checkpoint = m_checkpoints[i];
		checkpoint->Update();
	}
}


//-----------------------------------------------------------------------------------------------------------------------------
void TerrorNavMesh::OnCheckpointLeft( void )
{
	for ( int i=0; i<m_checkpoints.Count(); ++i )
	{
		Checkpoint *checkpoint = m_checkpoints[i];
		checkpoint->OnCheckpointLeft();
	}
}


//-----------------------------------------------------------------------------------------------------------------------------
/**
 * Returns the checkpoint (if any) closest to the given point
 */
const Checkpoint * TerrorNavMesh::GetCheckpoint( const Vector &pos ) const
{
	for ( float distance = 100.0f; distance <= 1000.0f; distance += 100.0f )
	{
		// checkpoint ought to be at least this close to the point
		Extent search;
		search.lo = pos - Vector( distance, distance, distance );
		search.hi = pos + Vector( distance, distance, distance );

		for ( int i=0; i<m_checkpoints.Count(); ++i )
		{
			Checkpoint *checkpoint = m_checkpoints[i];
			if ( checkpoint->GetExtent().IsOverlapping( search ) )
			{
				return checkpoint;	// assumes only one checkpoint is near the point!
			}
		}
	}

	return NULL;
}


//-----------------------------------------------------------------------------------------------------------------------------
int TerrorNavMesh::GetCheckpointCount( void ) const
{
	return m_checkpoints.Count();
}


//-----------------------------------------------------------------------------------------------------------------------------
const Checkpoint *TerrorNavMesh::GetCheckpoint( int index ) const
{
	if ( index < 0 || index >= m_checkpoints.Count() )
		return NULL;

	return m_checkpoints[index];
}


//-----------------------------------------------------------------------------------------------------------------------------
/**
 * Returns the checkpoint with the highest flow distance, for playtesting purposes
 */
const Checkpoint * TerrorNavMesh::GetLastCheckpoint( void ) const
{
	for ( int i=0; i<m_checkpoints.Count(); ++i )
	{
		if ( m_checkpoints[i]->IsOutwardFacing() )
		{
			return m_checkpoints[i];
		}
	}

	return NULL;
}


//-----------------------------------------------------------------------------------------------------------------------------
/**
 * Returns the checkpoint closest to the transition landmark
 */
const Checkpoint * TerrorNavMesh::GetInitialCheckpoint( void ) const
{
	if ( !TheDirector->IsTransitioned() )
		return NULL;

	Checkpoint *closestCheckpoint = NULL;

	const char *landmarkName = GetTransitionedLandmarkName();
	if ( !landmarkName || !*landmarkName )
		return NULL;

	CBaseEntity *landmark = gEntList.FindEntityByName( NULL, landmarkName, NULL );
	Assert( landmark );

	if( landmark == NULL )
	{
		DevWarning( "************\nMost gross danger! Cannot find Landmark named %s!\n************", landmarkName );
	}

	if ( landmark )
	{
		Vector landmarkCenter = landmark->WorldSpaceCenter();

		float closestDistSqr = 0.0f;
		for ( int i=0; i<m_checkpoints.Count(); ++i )
		{
			Checkpoint *checkpoint = m_checkpoints[i];
			Vector checkpointCenter = (checkpoint->GetExtent().lo + checkpoint->GetExtent().hi) / 2;

			if ( !closestCheckpoint || ( landmarkCenter.DistToSqr( checkpointCenter ) < closestDistSqr && !checkpoint->IsOutwardFacing() ) )
			{
				closestDistSqr = landmarkCenter.DistToSqr( checkpointCenter );
				closestCheckpoint = checkpoint;
			}
		}
	}

	return closestCheckpoint;
}


// Try to determine if the area is in a starting checkpoint, without using landmarks
bool TerrorNavMesh::IsInInitialCheckpoint_NoLandmark( TerrorNavArea *area ) const
{
	int iCount = TheTerrorNavMesh()->GetCheckpointCount();

	bool bFound = false;

	for ( int i=0; i<iCount; i++ )
	{
		const Checkpoint *pCheckpoint = TheTerrorNavMesh()->GetCheckpoint(i);
		if ( !pCheckpoint || pCheckpoint->IsOutwardFacing() )
			continue;

		if ( pCheckpoint->ContainsArea( area ) )
		{
			bFound = true;
			break;
		}
	}

	return bFound;
}

bool TerrorNavMesh::IsInExitCheckpoint_NoLandmark( TerrorNavArea *area ) const
{
	int iCount = TheTerrorNavMesh()->GetCheckpointCount();

	bool bFound = false;

	for ( int i=0; i<iCount; i++ )
	{
		const Checkpoint *pCheckpoint = TheTerrorNavMesh()->GetCheckpoint(i);
		if ( !pCheckpoint || !pCheckpoint->IsOutwardFacing() )
			continue;

		if ( pCheckpoint->ContainsArea( area ) )
		{
			bFound = true;
			break;
		}
	}

	return bFound;
}