// Changelevel.h
// Handles saving/restoring non-player data across changelevel transitions
// Author: Matthew D. Campbell, Copyright 2005 Turtle Rock Studios, Inc.

#ifndef CHANGELEVEL_H
#define CHANGELEVEL_H

#include "triggers.h"
#include "terrorplayer.h"

class InfoChangelevelPlayerCollector;

//-----------------------------------------------------------------------------------------------------------------------------
/**
 * Controls the saving/restoring of entities across changelevel transitions
 */
class InfoChangelevel : public CBaseTrigger
{
	DECLARE_DATADESC();

public:
	DECLARE_CLASS( InfoChangelevel, CBaseTrigger );

	void Spawn( void );
	void Activate( void );
	bool KeyValue( const char *szKeyName, const char *szValue );
	virtual int	 DrawDebugTextOverlays(void);

	bool IsValidChangelevel( void ) const;	///< Returns true if this info_changelevel points to another map

	const char *GetLandmarkName( void ) const { return m_landmarkName; }

	void OnCheckpointDoorOpened( inputdata_t &inputdata );
	void OnCheckpointDoorClosed( inputdata_t &inputdata );

private:
	void TouchChangeLevel( CBaseEntity *pOther );
	void StartChangeLevel( const Checkpoint *checkpoint );
	void ChangeLevelSpeechDelay( void );
	void ChangeLevelNow( void );

	void SaveEntities();
	bool IsEntitySaveable( CBaseEntity *entity );

	void ChangelevelThink( void );
	void UpdateChangelevel( InfoChangelevelPlayerCollector *touchingActors );

	char m_mapName[MAX_MAP_NAME];		// next map
	char m_landmarkName[MAX_MAP_NAME];	// landmark on next map
	bool m_isActivated;

	bool m_isDoorOpen;
	CountdownTimer m_vocalizeTimer;

#ifdef _DEMO
	CountdownTimer m_demoEndTimer;
#endif


	// Outputs
	COutputEvent m_OnChangeLevel;
};


//-----------------------------------------------------------------------------------------------------------------------------
void RestoreTransitionedEntities( void );
void SetNeedToRestoreTransitionedEntities( bool bNeedRestore );
const char *GetTransitionedLandmarkName( void );
void SetTransitionedLandmark( const char *landmarkName, const Vector &landmarkPosition );
Vector GetTransitionedLandmarkOffset( void );
void HackRotateAroundLandmark( Vector &vec, QAngle &ang );
void ClearTransitionedLandmarkName( void );
void PrecacheTransitionedWeaponSpawnModels( void );
void CreateInfoTransitioningPlayers( void );
void ClearInfoTransitioningPlayers( void );
void ResetTransitionedEntities( void );
void ResetTransitionedSurvivors( void );

#endif // CHANGELEVEL_H
