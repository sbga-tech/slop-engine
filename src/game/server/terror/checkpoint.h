// Checkpoint.h
// Handle Player respawn logic
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#ifndef CHECKPOINT_H
#define CHECKPOINT_H

#include "terror.h"
#include "terrornav.h"

class CBaseDoor;
class CBreakable;
class CBasePropDoor;

//-----------------------------------------------------------------------------------------------------------------------------
/**
* A Checkpoint is a collection of contiguously connected TerrorNavAreas flagged with SPAWN_CHECKPOINT
*/
class Checkpoint
{
public:
	Checkpoint( void );
	~Checkpoint();

	void Update( void );					// called every game frame
	void AddArea( TerrorNavArea *area );	// include given area in zone
	void AddSpawnArea( TerrorNavArea *area );	// include given area in zone

	void OnRoundRestart( void );			// builds a list of doors and breakables nearby
	void OnCheckpointLeft( void );			// The survivors have left the initial checkpoint
	void OnNavAreaRemoved( CNavArea *area );

	const Extent &GetExtent( void ) const;	// return the total extent of the checkpoint
	bool ContainsArea( TerrorNavArea *area ) const;	// returns true if the area is contained by this checkpoint
	bool GetSpawnPosition( Vector *pos, QAngle *angles, TerrorNavArea **spawnArea = NULL ) const;	// return a spawn point

	bool AreAllDoorsClosed( void ) const;
	void LockAllDoors( void ) const;

	bool IsOutwardFacing( void ) const;
	bool IsLocked( void ) const;			// return true if any checkpoint door is locked

	float GetFlowDistance( void ) const;	// returns the flow distance of the checkpoint (based on one of the contained areas)

	void RespawnSurvivors( void ) const;

	TerrorNavArea *GetLargestArea( void ) const;	// return largest nav area contained within the checkpoint
	TerrorNavArea *GetAreaFarthestFrom( const Vector &pos ) const;	// return nav area farthest away from given point within the checkpoint

	CBasePropDoor *GetOpenDoor( void ) const;		// return a checkpoint door that is open

private:
	TerrorNavAreaVector m_areas;			// list of nav areas in this checkpoint
	float m_totalArea;						// total surface area of the areas in the list
	Extent m_extent;

	TerrorNavAreaVector m_spawnAreas;		// list of nav areas in this checkpoint that are valid for spawning
	float m_totalSpawnArea;					// total surface area of the areas in the spawnable list

	Vector FindInterestingLookAtTarget( const Vector &origin ) const;	// from a spawn point, find something interesting to look at
	bool IsInDoorSweep( const Vector &spot ) const;	// true if a checkpoint door swings through the spot

	CUtlVector< CHandle< CBasePropDoor > > m_propDoors;

	mutable bool m_respawnedSurvivors;
	bool m_disablingDoors;
	bool m_allSurvivorsInside;
	bool m_outwardFacing;						// true if the checkpoint has a valid info_changelevel
};

extern const Checkpoint *g_RespawningCheckpoint;	// The 'active' checkpoint, in that it is respawning survivors

inline bool Checkpoint::IsOutwardFacing( void ) const
{
	return m_outwardFacing;
}


//-----------------------------------------------------------------------------------------------------------------------------
class CheckpointSurvivorCount
{
public:
	CheckpointSurvivorCount( const Checkpoint *checkpoint )
	{
		m_checkpoint = checkpoint;
		m_count = 0;
	}

	bool operator()( CBasePlayer *player )
	{
		if ( !player->IsAlive() )
			return true;

		if ( player->GetTeamNumber() != TEAM_SURVIVOR )
			return true;

		TerrorNavArea *lastArea = (TerrorNavArea *)player->GetLastKnownArea();
		if ( !lastArea )
			return true;

		if ( !lastArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
			return true;

		if ( m_checkpoint->ContainsArea( lastArea ) )
		{
			++m_count;
		}

		return true;
	}

	const Checkpoint *m_checkpoint;
	int m_count;
};


#endif // CHECKPOINT_H
