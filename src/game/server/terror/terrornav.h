// TerrorNav.h
// Terror nav areas
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#ifndef _TERROR_NAV_H_
#define _TERROR_NAV_H_

#include "nav_mesh.h"
#include "terrorshared.h"

class CTerrorPlayer;
class TerrorNavArea;
class Checkpoint;
struct fogparams_t;

extern ConVar NavObscureRange;
extern ConVar ZombieDebug;

#define INVALID_FLOW (-9999.0f)

//--------------------------------------------------------------------------------------------------------
inline void ZombieDebugPrint( int nLevel, const char *fmt, ... )
{
	// Are we spewing debug?
	if ( !ZombieDebug.GetBool() )
		return;

	// Buffer to write into.
	CUtlBuffer buf( 0, 0, CUtlBuffer::TEXT_BUFFER );
	va_list argptr;
	va_start( argptr, fmt );
	while ( nLevel-- > 0 )
	{
		buf.Printf( "  " );
	}
	buf.VaPrintf( fmt, argptr );
	va_end( argptr );

	// Write to console.
	Msg( "%s", buf.Base() );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Terror-specific nav areas.
 * These nav areas are used to spawn enemies.
 */
class TerrorNavArea : public CNavArea
{
public:
	TerrorNavArea( void );
	virtual ~TerrorNavArea();

	virtual void OnServerActivate( void );						// invoked when map is initially loaded
	virtual void OnRoundRestart( void );						// (EXTEND) invoked when a game round restarts
	virtual void OnRoundRestartPreEntity( void );				// invoked when a game round restarts, but before entities are deleted and recreated
	virtual void OnEnter( CBaseCombatCharacter *who, CNavArea *areaJustLeft );	// invoked when player enters this area 
	virtual void OnExit( CBaseCombatCharacter *who, CNavArea *areaJustEntered );	// invoked when player exits this area 

	virtual void OnDestroyNotify( CNavArea *dead );				// invoked when given area is going away

	virtual void OnEditCreateNotify( CNavArea *newArea );		// invoked when given area has just been added to the mesh in edit mode

	virtual void InheritAttributes( CNavArea *first, CNavArea *second = NULL );

	virtual void OnEnterActiveSet( SurvivorCharacterType who );	// invoked when the area enters the "active set" of the given Survivor
	virtual void OnLeaveActiveSet( SurvivorCharacterType who );	// invoked when the area leaves the "active set" of the given Survivor
	bool IsInActiveSet( SurvivorCharacterType who = INVALID_SURVIVOR_CHARACTER ) const;		// return true if this area is in the currently active set of the given Survivor(s)

	virtual void UpdateBlocked( bool force = false, int teamID = TEAM_ANY );		// Updates the (un)blocked status of the nav area (throttled)

	virtual void Draw( void ) const;							// draw area for debugging & editing
	void DrawSpawn( void ) const;
	virtual void DrawSelectedSet( const Vector &shift ) const;	// draw this area as part of a selected set
	void DrawFog( const Vector &shift, bool asSelectedSet ) const;
	void DrawFlowDelta( void ) const;							// Visualize the derivative of flow through the nav mesh

	TerrorNavArea *GetNextEscapeStep( NavTraverseType *dir = NULL ) const;	// return adjacent area along Survivor escape route

	virtual void Save( CUtlBuffer &fileBuffer, unsigned int version ) const;									// (EXTEND)
	virtual NavErrorType Load( CUtlBuffer &fileBuffer, unsigned int version, unsigned int subVersion );		// (EXTEND)
	virtual NavErrorType PostLoad( void );						// (EXTEND) invoked after all areas have been loaded - for pointer binding, etc

	virtual void SaveToSelectedSet( KeyValues *areaKey ) const;		// (EXTEND) saves attributes for the area to a KeyValues
	virtual void RestoreFromSelectedSet( KeyValues *areaKey );		// (EXTEND) restores attributes from a KeyValues

	virtual void Dump( CUtlBuffer &fileBuffer ) const;	//Dumps content of this nav area to human-readable text file

	virtual void ResetPotentiallyVisibleAreas();
	virtual void CustomAnalysis( bool isIncremental = false );	// for game-specific analysis

	virtual float GetDangerDecayRate( void ) const;				// return danger decay rate per second

	void MaintainWanderingPopulation( void );					// update area population of wandering infected

	Vector FindRandomSpot( void ) const;						// return a random spot in this area

	void OnDoorCreated( CBaseEntity *door );					// invoked when a door is created
	CBaseEntity *GetDoor( void ) const;							// return a door contained in this area

	void AddSpawnCount( int count );
	void ClearSpawnCount( void );
	int GetSpawnCount( void ) const;
	bool IsValidForWanderingPopulation( void ) const;			// return true if wandering Infected should be populated here

	// Script access ("TerrorNavArea" in the VM). The instance lives until the area or the VM goes away.
	HSCRIPT GetScriptInstance( void );
	void ReleaseScriptInstance( void );
	int ScriptGetID( void ) const { return GetID(); }
	int ScriptGetSpawnAttributes( void ) const { return GetSpawnAttributes(); }
	bool ScriptHasSpawnAttributes( int bits ) const { return HasSpawnAttributes( bits ); }
	void ScriptSetSpawnAttributes( int bits ) { SetSpawnAttributes( bits ); }
	void ScriptRemoveSpawnAttributes( int bits ) { RemoveSpawnAttributes( bits ); }
	Vector ScriptGetCorner( int corner ) const;
	float ScriptGetZ( const Vector &pos ) const { return GetZ( pos ); }
	bool ScriptIsBlocked( int team ) const { return IsBlocked( team ); }
	void ScriptMarkAsBlocked( int team ) { MarkAsBlocked( team, NULL ); }
	bool ScriptContainsOrigin( const Vector &pos ) const { return Contains( pos ); }
	bool ScriptContains( HSCRIPT hArea ) const;
	bool ScriptIsOverlappingOrigin( const Vector &pos, float tolerance ) const { return IsOverlapping( pos, tolerance ); }
	bool ScriptIsOverlapping( HSCRIPT hArea ) const;
	bool ScriptIsCoplanar( HSCRIPT hArea ) const;
	bool ScriptIsEdge( int dir ) const;
	int ScriptGetAdjacentCount( int dir ) const;
	HSCRIPT ScriptGetAdjacentArea( int dir, int n ) const;
	HSCRIPT ScriptGetRandomAdjacentArea( int dir ) const;
	void ScriptGetAdjacentAreas( int dir, HSCRIPT hTable ) const;
	bool ScriptIsConnected( HSCRIPT hArea, int dir ) const;
	int ScriptComputeDirection( const Vector &point ) const;
	int ScriptGetPlayerCount( int team ) const { return GetPlayerCount( team ); }
	bool ScriptHasAvoidanceObstacle( float maxHeight ) const { return HasAvoidanceObstacle( maxHeight ); }
	void ScriptDrawFilled( int r, int g, int b, int a, float duration, bool noDepthTest ) const { DrawFilled( r, g, b, a, duration, noDepthTest ); }
	HSCRIPT ScriptGetDoor( void ) const { return ToHScript( GetDoor() ); }
	void ScriptConnectTo( HSCRIPT hArea, int dir );
	void ScriptDisconnect( HSCRIPT hArea );
	void ScriptRemoveOrthogonalConnections( int dir );
	void ScriptGetIncomingConnections( int dir, HSCRIPT hTable ) const;
	void ScriptAddIncomingConnection( HSCRIPT hArea, int dir );
	HSCRIPT ScriptGetParent( void ) const;
	int ScriptGetParentHow( void ) const { return GetParentHow(); }
	bool ScriptIsVisible( const Vector &eye ) const { return IsVisible( eye ); }
	const char *ScriptGetPlaceName( void ) const;
	void ScriptSetPlaceName( const char *pszName );
	void ScriptMarkAreaCleared( HSCRIPT hPlayer );
	bool ScriptIsCleared( HSCRIPT hPlayer ) const;
	void ScriptConnectToLadder( HSCRIPT hLadder );
	void ScriptDisconnectLadder( HSCRIPT hLadder );
	bool ScriptIsConnectedLadder( HSCRIPT hLadder, int dir ) const;
	void ScriptGetLadders( int dir, HSCRIPT hTable ) const;
	HSCRIPT ScriptGetElevator( void ) const;
	void ScriptGetElevatorAreas( HSCRIPT hTable ) const;
	
	enum TerrorNavAttributeType
	{
		NAV_TANK_ONLY			= 0x00010000,	// = NAV_MESH_FIRST_CUSTOM,
		NAV_MOB_ONLY			= 0x00020000,
		NAV_PLAYERCLIP			= 0x00040000,
		NAV_BREAKABLEWALL		= 0x00080000,
	};

	// Spawn attributes
	enum SpawnAttributeType
	{
		SPAWN_INVALID_ATTRIBUTE = 0x00000000,
		// free slot
		SPAWN_EMPTY				= 0x00000002,	// never spawn wandering enemies in this area
		SPAWN_STOP_SCAN			= 0x00000004,	// dont allow spawn scan to pass thru this area

		SPAWN_GENERATOR			= 0x00000008,	// OBSOLETE - exists to allow loading old meshes
		SPAWN_TRIGGER			= 0x00000010,	// OBSOLETE - exists to allow loading old meshes
		
		SPAWN_BATTLESTATION		= 0x00000020,	// this area is a good place to stand during a battlefield/finale (for SurvivorBots)

		SPAWN_FINALE			= 0x00000040,	// used in the finale
		SPAWN_PLAYER_START		= 0x00000080,	// areas where players start at the beginning of the round
		SPAWN_BATTLEFIELD		= 0x00000100,	// hold off on mobs/tanks/etc until survivors trigger the battle
		SPAWN_IGNORE_VISIBILITY	= 0x00000200,	// don't wait until no-one is looking here
		SPAWN_NOT_CLEARABLE		= 0x00000400,	// area can not be "cleared" by survivor
		SPAWN_CHECKPOINT		= 0x00000800,	// checkpoint area that zombies can't enter before survivors
		SPAWN_OBSCURED			= 0x00001000,	// area not visible unless very close
		SPAWN_NO_MOBS			= 0x00002000,	// don't spawn mobs here
		SPAWN_THREAT			= 0x00004000,	// dangerous encounter here
		SPAWN_RESCUE_VEHICLE	= 0x00008000,	// rescue vehicle areas
		SPAWN_RESCUE_CLOSET		= 0x00010000,	// don't allow spawns in areas near rescue spots

		SPAWN_ESCAPE_ROUTE		= 0x00020000,	// areas on the escape route (generated, not saved, and only for visualization)
		SPAWN_DOOR				= 0x00040000,	// areas that have doors (generated, not saved, and only for visualization)

		SPAWN_NOTHREAT			= 0x00080000,	// don't place a dangerous encounter here
		SPAWN_LYINGDOWN			= 0x00100000,	// tend to lie down here

		SPAWN_DIRECTION_INFO    = 0x07000000,   // 0-7 is N/NE/E/SE/S/SW/W/NW relative to origin entity (or 0,0,0)

		// free slots

		SPAWN_DEBUG				= 0x80000000,	// for debugging

		// Spawn attributes that should be written out to disk
		SPAWN_SAVED_ATTRIBUTES	= ( SPAWN_EMPTY | SPAWN_STOP_SCAN | SPAWN_FINALE | SPAWN_BATTLEFIELD | SPAWN_BATTLESTATION | SPAWN_PLAYER_START | 
								  SPAWN_IGNORE_VISIBILITY | SPAWN_NOT_CLEARABLE | SPAWN_CHECKPOINT | SPAWN_OBSCURED |
								  SPAWN_NO_MOBS | SPAWN_THREAT | SPAWN_RESCUE_VEHICLE | SPAWN_RESCUE_CLOSET | SPAWN_NOTHREAT | SPAWN_LYINGDOWN ),
	};
	static SpawnAttributeType SpawnAttributeFromString( const char *str );
	unsigned int GetSpawnAttributes( void ) const;
	bool HasSpawnAttributes( unsigned int attrib ) const;		// return true if this area has the given flag(s)
	void SetSpawnAttributes( unsigned int attrib );				// add attributes to area
	void RemoveSpawnAttributes( unsigned int attrib );			// remove attributes from area

	void MarkAreaCleared( CTerrorPlayer *survivor = NULL );		// a Survivor just "cleared" this area (NULL = whole team)
	bool IsCleared( CTerrorPlayer *survivor = NULL ) const;		// return true if area has been "cleared" by the given Survivor (NULL = any)
	float GetTimeSinceCleared( void ) const;					// return duration since this area has been visually cleared
	void MarkAreaNotCleared( void );							// no longer clear - mobs can spawn here

	float GetDistanceFromBoundary( void ) const
	{
		return m_distanceFromBoundary;
	}
	void SetDistanceFromBoundary( float t )
	{
		m_distanceFromBoundary = t;
	}

	float ComputeOffFlowFactor()
	{
		return MAX( 0.0f, GetFlowDistance( TerrorNavArea::INCREASING_AWAY_FROM_START) - GetFlowDistance(TerrorNavArea::INCREASING_TOWARD_GOAL) );
	}

	bool IsSpawningAllowed( void ) const;						// return true if Infected can spawn in this area

	//
	// The difference here is 'increasing toward goal' means the values were flood-filled out
	// from the goal checkpoint, and 'increasing away from start' were flood-filled out from
	// the starting checkpoint/player start.  Down the mainline of the path, the two are
	// nearly identical, but in side passages, dead-ends, and switchbacks, the values will
	// be very different.
	//
	enum FlowType
	{
		INCREASING_TOWARD_GOAL = 0,		// flow gradient always increases as you move towards the goal checkpoint
		INCREASING_AWAY_FROM_START,		// flow gradient always increases as you move away from the starting checkpoint
		NUM_FLOW_TYPES
	};
	void SetFlowDistance( float distance, FlowType type = INCREASING_TOWARD_GOAL );
	float GetFlowDistance( FlowType type = INCREASING_TOWARD_GOAL ) const;			// return approximate distance from start of map to this area
	bool IsFlowValid( FlowType type = INCREASING_TOWARD_GOAL ) const;				// return true if this area has a valid flow distance (ie: is reachable by a Survivor)

	bool IsBottleneck( void ) const;							// a bottleneck is a small nav area with connections on only two opposing sides (ie: a doorway)

	static void MakeNewTerrorMarker( void );
	static void ResetTerrorMarker( void );
	bool IsTerrorMarked( void ) const;
	void TerrorMark( void );
	
	bool IsEntirelyVisible( const Vector &eye ) const;			// return true if entire area is visible from given eyepoint (CPU intensive)
	bool IsPartiallyVisible( const Vector &eye ) const;			// return true if any portion of the area is visible from given eyepoint (CPU intensive)

	bool IsPotentiallyVisible( const TerrorNavArea *area, bool bIgnoreObscured = false ) const;	// return true if given area is potentially visible from somewhere in this area (very fast)
	bool IsPotentiallyVisibleToTeam( int team ) const;				// return true if any portion of this area is visible to anyone on the given team (very fast)

	bool IsCompletelyVisible( const TerrorNavArea *area ) const;	// return true if given area is completely visible from somewhere in this area (very fast)
	bool IsCompletelyVisibleToTeam( int team ) const;				// return true if given area is completely visible from somewhere in this area by someone on the team (very fast)

	void MarkAsPotentiallyVisibileToSurvivor( SurvivorCharacterType who );
	void ClearSurvivorPotentialVisibility( SurvivorCharacterType who );
	bool IsPotentiallyVisibleToSurvivor( SurvivorCharacterType who ) const;
	bool IsPotentiallyVisibleToSurvivorTeam( void ) const;

	void MarkAsCompletelyVisibileToSurvivor( SurvivorCharacterType who );
	void ClearSurvivorCompleteVisibility( SurvivorCharacterType who );
	bool IsCompletelyVisibleToSurvivor( SurvivorCharacterType who ) const;
	bool IsCompletelyVisibleToSurvivorTeam( void ) const;

	int GetPotentiallyVisibleSetSize( bool bIncludeInherited = true ) const;

	//-------------------------------------------------------------------------------------
	/**
	 * Apply the functor to all navigation areas that are potentially
	 * visible from this area.
	 */
	template < typename Functor >
	bool ForAllVisibleAreas( Functor &func )
	{
		int i;

		++s_nCurrVisTestCounter;

		for ( i=0; i<m_potentiallyVisibleAreas.Count(); ++i )
		{
			TerrorNavArea *area = m_potentiallyVisibleAreas[i].GetArea();
			if ( !area )
				continue;

			// If this assertion triggers, an area is in here twice!
			Assert( area->m_nVisTestCounter != s_nCurrVisTestCounter );
			area->m_nVisTestCounter = s_nCurrVisTestCounter;

			if ( m_potentiallyVisibleAreas[i].GetVisibilityType() == NOT_VISIBLE )
				continue;
			
			if ( func( area ) == false )
				return false;
		}

		// for each inherited area
		if ( !m_pInheritVisibilityFrom )
			return true;

		CAreaBindInfoArray &inherited = m_pInheritVisibilityFrom->m_potentiallyVisibleAreas;

		for ( i=0; i<inherited.Count(); ++i )
		{
			if ( !inherited[i].GetArea() )
				continue;

			// We may have visited this from m_potentiallyVisibleAreas
			if ( inherited[i].GetArea()->m_nVisTestCounter == s_nCurrVisTestCounter )
				continue;

			// Theoretically, this shouldn't matter. But, just in case!
			inherited[i].GetArea()->m_nVisTestCounter = s_nCurrVisTestCounter;

			if ( inherited[i].GetVisibilityType() == NOT_VISIBLE )
				continue;

			if ( func( inherited[i].GetArea() ) == false )
				return false;
		}

		return true;
	}

	//-------------------------------------------------------------------------------------
	/**
	 * Apply the functor to all navigation areas that are
	 * completely visible from somewhere in this area.
	 */
	template < typename Functor >
	bool ForAllCompletelyVisibleAreas( Functor &func )
	{
		int i;

		++s_nCurrVisTestCounter;

		for ( i=0; i<m_potentiallyVisibleAreas.Count(); ++i )
		{
			TerrorNavArea *area = m_potentiallyVisibleAreas[i].GetArea();
			if ( !area )
				continue;

			// If this assertion triggers, an area is in here twice!
			Assert( area->m_nVisTestCounter != s_nCurrVisTestCounter );
			area->m_nVisTestCounter = s_nCurrVisTestCounter;

			if ( ( m_potentiallyVisibleAreas[i].GetVisibilityType() & COMPLETELY_VISIBLE ) == 0 )
				continue;

			if ( func( area ) == false )
				return false;
		}

		if ( !m_pInheritVisibilityFrom )
			return true;

		// for each inherited area
		CAreaBindInfoArray &inherited = m_pInheritVisibilityFrom->m_potentiallyVisibleAreas;

		for ( i=0; i<inherited.Count(); ++i )
		{
			if ( !inherited[i].GetArea() )
				continue;
			
			// We may have visited this from m_potentiallyVisibleAreas
			if ( inherited[i].GetArea()->m_nVisTestCounter == s_nCurrVisTestCounter )
				continue;

			// Theoretically, this shouldn't matter. But, just in case!
			inherited[i].GetArea()->m_nVisTestCounter = s_nCurrVisTestCounter;

			if ( ( inherited[i].GetVisibilityType() & COMPLETELY_VISIBLE ) == 0 )
				continue;

			if ( func( inherited[i].GetArea() ) == false )
				return false;
		}

		return true;
	}

	void SetFogPlace( Place place )		{ m_fogPlace = place; }	// set fog place descriptor
	Place GetFogPlace( void ) const		{ return m_fogPlace; }	// get fog place descriptor

	enum VisibilityType
	{
		NOT_VISIBLE				= 0x00,
		POTENTIALLY_VISIBLE		= 0x01,
		COMPLETELY_VISIBLE		= 0x02,
	};

	VisibilityType ComputeVisibility( const TerrorNavArea *area, bool isPVSValid, bool bCheckPVS = true, bool *pOutsidePVS = NULL ) const;	// do actual line-of-sight traces to determine if any part of given area is visible from this area
	void SetupPVS( void ) const;

	virtual bool IsAbleToMergeWith( CNavArea *other ) const;

	// for pointer loading and binding
	struct AreaBindInfo
	{
		AreaBindInfo()
		{
			data = 0;
		}

		AreaBindInfo( TerrorNavArea *initArea, VisibilityType initAttributes )
		{
			Set( initArea, initAttributes );
		}

		AreaBindInfo( int initAreaId, VisibilityType initAttributes )
		{
			data = ( initAreaId << 2 | initAttributes );
		}

		void Set( TerrorNavArea *initArea, VisibilityType initAttributes )
		{
			if ( (intp) initArea & ATTRIBUTES_MASK )
			{
				Error( "Bad nav area pointer" );
			}
			data = ( ((uint16)initArea->GetIndex() << 2 ) | (uint16)initAttributes );
		}

		void PostLoad()
		{
		}

		bool operator==( const AreaBindInfo &other ) const
		{
			return (GetArea() == other.GetArea());
		}

		TerrorNavArea *GetArea() const
		{
			return (TerrorNavArea *)TheNavAreas[ data >> 2];
		}

		VisibilityType GetVisibilityType() const
		{
			return (VisibilityType)( data & ATTRIBUTES_MASK );
		}

	private:
		enum
		{
			ATTRIBUTES_MASK = 0x3
		};

		uint16 data;
	};

private:
	static void ComputeVisToArea( CNavArea *&pOtherArea );

	friend class TerrorNavMesh;

	static NavAreaVector gm_wanderingPopulationRequests;

	static unsigned int m_masterTerrorMark;
	unsigned int m_terrorMark;									// this area's mark

	int m_spawnCount;											// the number of enemies yet to spawn from this area
	unsigned int m_spawnAttributes;								// bit flag of SpawnAttributeType

#ifndef _X360
	typedef CUtlVectorConservative<AreaBindInfo> CAreaBindInfoArray; // shaves 8 bytes off structure caused by need to support editing
#else
	typedef CUtlVector<AreaBindInfo> CAreaBindInfoArray; // Need to use this on 360 to support external allocation pattern
#endif

	union
	{
		TerrorNavArea *m_pInheritVisibilityFrom;						// if non-NULL, m_potentiallyVisibleAreas becomes a list of additions and deletions (NOT_VISIBLE) to the list of this area
		unsigned int m_idInheritVisibilityFrom;
	};
	CAreaBindInfoArray m_potentiallyVisibleAreas;		// list of areas potentially visible from inside this area (after PostLoad(), use area portion of union)
	bool m_isInheritedFrom;										// latch used during visibility inheritance computation

	const CAreaBindInfoArray &ComputeVisibilityDelta( const TerrorNavArea *other ) const;	// return a list of the delta between our visibility list and the given adjacent area

	unsigned char m_isCleared;									// associated bit set if "cleared" by that survivor
	IntervalTimer m_clearedTimer;

	float m_distanceFromBoundary;								// distance from the nearest NOT_CLEARABLE area, or -1 if no NOT_CLEARABLE area is nearby

	float m_flowDistance[ NUM_FLOW_TYPES ];						// the approximate distance from here to the start of the map
	unsigned int m_isInActiveSet;
	
	Place m_fogPlace;
	CUtlSymbol m_soundscape;
	CUtlSymbol m_colorCorrection;

	IntervalTimer m_notClearedTimer;							// elapsed time since the area has become "not cleared" by round restart or by the "not cleared" boundary creeping outward
	
	uint32 m_nVisTestCounter;

	static uint32 s_nCurrVisTestCounter;

	EHANDLE m_hDoor;
	HSCRIPT m_hScriptInstance;									// owned by g_pScriptVM; NULL until a script asks for this area

#if defined( PLATFORM_64BITS )
	byte m_padToCacheLine[96]; // m_hScriptInstance ends at 544; brings to 640 (5 cache lines)
#elif defined( POSIX )
	byte m_padToCacheLine[2]; // Brings to 384
#else
	byte m_padToCacheLine[10]; // Brings to 384
#endif
};

typedef CUtlVector< TerrorNavArea * > TerrorNavAreaVector;


inline float TerrorNavArea::GetDangerDecayRate( void ) const
{
	return 1.0f / 20.0f;
}


inline bool TerrorNavArea::IsInActiveSet( SurvivorCharacterType who /* = INVALID_SURVIVOR_CHARACTER */ ) const
{
	if ( who == INVALID_SURVIVOR_CHARACTER )
	{
		// is in any Survivor's active set
		return m_isInActiveSet != 0;
	}

	// is in specific Survivor's active set
	return ( m_isInActiveSet & ( 1 << who ) ) ? true : false;
}


inline float TerrorNavArea::GetTimeSinceCleared( void ) const
{
	if ( m_isCleared == 0 || m_potentialSurvivorVisibility != 0 )
	{
		// either not cleared yet, or currently visible (and hence, cleared)
		return 0.0f;
	}
	
	return m_clearedTimer.GetElapsedTime();
}

inline void TerrorNavArea::SetFlowDistance( float distance, FlowType type )
{
	m_flowDistance[ type ] = distance;
}


inline float TerrorNavArea::GetFlowDistance( FlowType type ) const
{
	return m_flowDistance[ type ];
}

inline bool TerrorNavArea::IsFlowValid( FlowType type ) const
{
	return m_flowDistance[ type ] > INVALID_FLOW;
}


inline bool TerrorNavArea::HasSpawnAttributes( unsigned int attrib ) const
{
	return (m_spawnAttributes & attrib) ? true : false;
}


inline unsigned int TerrorNavArea::GetSpawnAttributes( void ) const
{
	return m_spawnAttributes;
}


inline void TerrorNavArea::AddSpawnCount( int count )
{
	m_spawnCount += count;
	
	if (m_spawnCount < 0)
		m_spawnCount = 0;
}

inline void TerrorNavArea::ClearSpawnCount( void )
{
	m_spawnCount = 0;
}

inline int TerrorNavArea::GetSpawnCount( void ) const
{
	return m_spawnCount;
}

inline void TerrorNavArea::MarkAsPotentiallyVisibileToSurvivor( SurvivorCharacterType who )
{
	m_potentialSurvivorVisibility |= ( 1 << who );
}

inline void TerrorNavArea::ClearSurvivorPotentialVisibility( SurvivorCharacterType who )
{
	m_potentialSurvivorVisibility &= ~( 1 << who );
}

inline bool TerrorNavArea::IsPotentiallyVisibleToSurvivor( SurvivorCharacterType who ) const
{
	return ( m_potentialSurvivorVisibility & ( 1 << who ) ) ? true : false;
}

inline bool TerrorNavArea::IsPotentiallyVisibleToSurvivorTeam( void ) const
{
	// can anyone see this area
	return ( m_potentialSurvivorVisibility == 0 ) ? false : true;
}

inline void TerrorNavArea::MarkAsCompletelyVisibileToSurvivor( SurvivorCharacterType who )
{
	m_completeSurvivorVisibility |= ( 1 << who );
}

inline void TerrorNavArea::ClearSurvivorCompleteVisibility( SurvivorCharacterType who )
{
	m_completeSurvivorVisibility &= ~( 1 << who );
}

inline bool TerrorNavArea::IsCompletelyVisibleToSurvivor( SurvivorCharacterType who ) const
{
	return ( m_completeSurvivorVisibility & ( 1 << who ) ) ? true : false;
}

inline bool TerrorNavArea::IsCompletelyVisibleToSurvivorTeam( void ) const
{
	// can anyone see this area
	return ( m_completeSurvivorVisibility == 0 ) ? false : true;
}



//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------

class TerrorNavMesh : public CNavMesh
{
public:
	TerrorNavMesh( void );
	virtual ~TerrorNavMesh() { }

	virtual NavErrorType Load( void );									// load navigation data from a file
	virtual NavErrorType PostLoad( unsigned int version );				// (EXTEND) invoked after all areas have been loaded - for pointer binding, etc

	virtual void StripNavigationAreas( void );

	virtual unsigned int GetSubVersionNumber( void ) const;									// returns sub-version number of data format used by derived classes
	virtual void SaveCustomData( CUtlBuffer &fileBuffer ) const;							// store custom mesh data for derived classes
	virtual void LoadCustomData( CUtlBuffer &fileBuffer, unsigned int subVersion );			// load custom mesh data for derived classes
	virtual void SaveCustomDataPreArea( CUtlBuffer &fileBuffer ) const;						// store custom mesh data for derived classes that needs to be loaded before areas are read in
	virtual void LoadCustomDataPreArea( CUtlBuffer &fileBuffer, unsigned int subVersion );	// load custom mesh data for derived classes that needs to be loaded before areas are read in

	virtual void PreLoadAreas( int nAreas );
	virtual CNavArea *CreateArea( void ) const;							// CNavArea factory
	virtual void DestroyArea( CNavArea * ) const;

	virtual void OnServerActivate( void );								// (EXTEND) invoked when server loads a new map
	virtual void OnRoundRestart( void );								// invoked for each area when the round restarts
	virtual void OnBreakableCreated( CBaseEntity *breakable );			// invoked when a breakable is created
	virtual void OnBreakableBroken( CBaseEntity *broken );				// invoked when a breakable is broken
	virtual void OnAreaBlocked( CNavArea *area, bool bRecomputeFlow );	// invoked when the area becomes blocked
	virtual void OnAreaUnblocked( CNavArea *area, bool bRecomputeFlow );// invoked when the area becomes un-blocked
	void OnAreaCleared( TerrorNavArea *area );
	virtual void RemoveNavArea( CNavArea *area );						// remove an area from the grid
	virtual void OnDoorCreated( CBaseEntity *door );					// invoked when a door is created

	void OnPlayerSpawned( CTerrorPlayer *player ) const;
	
	void WarnIfBadFlow( CTerrorPlayer *player = NULL ) const;			// displays a big, flashy warning message if the flow is currently broken

	virtual void OnEditDestroyNotify( CNavArea *deadArea );				// invoked when given area has just been deleted from the mesh in edit mode
	virtual void OnNodeAdded( CNavNode *node );
	virtual void Update( void );										// invoked on each game frame
	virtual void AddWalkableSeeds( void );								// adds walkable positions for any/all positions a mod specifies

	float GetMaxFlowDistance( void ) const;								// return the farthest distance from the start point
	float GetMaxNonCheckpointFlowDistance( void ) const;				// return the farthest distance from the start point outside of an exit checkpoint
	float GetBattlefieldFlowThreshold( void ) const;					// return the flow distance beyond which we should move to BATTLESTATIONS to defeat a BATTLEFIELD or FINALE
	TerrorNavArea *GetZeroFlowArea( void ) const;						// return the area where we started computing flow from
	TerrorNavArea *GetGoalArea( void ) const;							// return an area at the end of this map (checkpoint or finale)
	TerrorNavArea *GetRescueVehicleArea( void ) const;					// return an area in the rescue vehicle at the end of the finale

	TerrorNavArea *GetEditArea( void ) const;							// return the area the editor is pointing at

	const Checkpoint * GetLastCheckpoint( void ) const;					// returns the checkpoint with the highest flow distance
	const Checkpoint * GetInitialCheckpoint( void ) const;				// returns the checkpoint used after a transition
	const Checkpoint * GetCheckpoint( const Vector &pos ) const;		// returns the checkpoint (if any) closest to the given point
	void OnCheckpointLeft( void );										// Unlocks the remaining doors held shut by checkpoints into the current map

	bool IsInInitialCheckpoint_NoLandmark( TerrorNavArea *area ) const;		// Try to determine if the area is in a starting checkpoint, without using landmarks
	bool IsInExitCheckpoint_NoLandmark( TerrorNavArea *area ) const;

	int GetCheckpointCount( void ) const;
	const Checkpoint *GetCheckpoint( int index ) const;

	void TerrorEditUseFog( const CCommand &args );
	virtual void CommandNavFloodSelect( const CCommand &args );			// select current area and all connected areas, recursively

	bool GetFogParams( Place fogPlace, fogparams_t *fog, bool *changed = NULL ) const;
	bool SetFogParams( Place fogPlace, fogparams_t *fog );
	void RevertFogParams( Place fogPlace );
	const char *FogPlaceToName( Place place ) const;
	Place NameToFogPlace( const char *name ) const;
	int GetFogPlaceCount( void ) const;

	int FogPlaceNameAutocomplete( char const *partial, char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ] );
	Place GetEditFogPlace( void ) const { return m_editFogPlace; }
	void SetFogPlace( Place fogPlace ) { m_editFogPlace = fogPlace; }

	void InitializeFlowDistances( void );								// compute flow when map is first loaded
	void RecomputeFlowDistances( void );								// recompute flow due to map geometry change, such as a breakable wall opening

	bool IsFlowValid( void ) const;										// return true if this nav mesh has valid flow distances

	void CollectBoundaryAreas( void );

	void MaintainWanderingPopulation( bool bForce = false );							// update population of wandering infected in AAS
	void RemoveWanderersInActiveAreaSet( void );						// remove all yet-to-spawn wanderers in the AAS

	void SetRequiresReanalyze() { m_requiresReanalyze = true; }

	// Script access ("NavMesh" in the VM)
	void ReleaseScriptInstances( void );								// the VM is going away
	HSCRIPT ScriptGetNavAreaByID( int id ) const;
	HSCRIPT ScriptGetNavArea( const Vector &pos, float beneathLimit ) const;
	HSCRIPT ScriptGetNearestNavArea( const Vector &pos, float maxDist, bool checkLOS, bool checkGround ) const;
	int ScriptGetNavAreaCount( void ) const { return GetNavAreaCount(); }
	void ScriptGetAllAreas( HSCRIPT hTable ) const;
	void ScriptGetNavAreasInRadius( const Vector &pos, float radius, HSCRIPT hTable );
	void ScriptGetAreasWithAttributes( int bits, HSCRIPT hTable ) const;
	HSCRIPT ScriptGetLadderByID( int id ) const;
	HSCRIPT ScriptFindNavAreaAlongRay( const Vector &start, const Vector &end, HSCRIPT hIgnoreArea );
	void ScriptGetObstructingEntities( HSCRIPT hTable ) const;
	bool ScriptNavAreaBuildPath( HSCRIPT hStartArea, HSCRIPT hGoalArea, const Vector &goalPos, float maxPathLength, int teamID, bool ignoreNavBlockers ) const;
	float ScriptNavAreaTravelDistance( HSCRIPT hStartArea, HSCRIPT hEndArea, float maxPathLength ) const;
	int ScriptGetLadderCount( void ) { return GetLadders().Count(); }
	void ScriptGetAllLadders( HSCRIPT hTable );
	HSCRIPT ScriptFindLadderAlongRay( const Vector &start, const Vector &end, HSCRIPT hIgnoreArea );
	bool ScriptGetNavAreasFromBuildPath( HSCRIPT hStartArea, HSCRIPT hGoalArea, const Vector &goalPos, float maxPathLength, int teamID, bool ignoreNavBlockers, HSCRIPT hTable ) const;
	void ScriptRegisterAvoidanceObstacle( HSCRIPT hEntity );
	void ScriptUnregisterAvoidanceObstacle( HSCRIPT hEntity );
	void ScriptGetNavAreasOverlappingEntityExtent( HSCRIPT hEntity, HSCRIPT hTable );

protected:
	virtual void BeginCustomAnalysis( bool bIncremental );
	virtual void PostCustomAnalysis( void );							// invoked when custom analysis step is complete
	virtual void EndCustomAnalysis();

private:

	// Debug
	void SpewUnconnectedAreas();

private:
	float m_maxFlowDistance;
	float m_maxNonCheckpointFlowDistance;
	float m_battlefieldFlowThreshold;
	TerrorNavArea *m_zeroFlowArea;
	TerrorNavArea *m_rescueVehicleArea;
	TerrorNavArea *m_goalArea;
	bool m_isFlowValid;
	bool m_requiresReanalyze;

	void InitializeCheckpoints( void );
	void CheckpointRoundRestart( void );
	void UpdateCheckpoints( void );
	TerrorNavArea *ComputeFlowDistances( void );					// low-level computation of flow 
	bool ComputeDirectedFlowDistances( TerrorNavArea::FlowType type, TerrorNavArea *startArea, TerrorNavArea *endArea );	// low-level computation of flow 
	TerrorNavArea *FindGoalArea( void ) const;						// return an area at the end of this map (checkpoint or finale)
	void PostLoadEntityScan( void );

	void UpdateBoundarySpread( void );								// un-clear areas that are within reach of NOT_CLEARABLE areas
	CountdownTimer m_boundarySpreadTimer;

	CUtlVector< TerrorNavArea * > m_boundaryAreas;				// set of NOT_CLEARABLE nav areas
	int m_boundaryAreaUpdateIndex;								// index of next boundary area to update

	CUtlVector< TerrorNavArea * > m_boundaryNotClearedAreas;	// set of not cleared areas next to cleared areas + NOT_CLEARABLE areas

	TerrorNavArea *m_editArea;

	//----------------------------------------------------------------------------------
	// Fog directory
	//
	CUtlVector< char * > m_fogPlaceNames;						// master directory of fog names
	void LoadFogPlaceDatabase( void );							// load the fog place names from a file
	Place m_editFogPlace;

	CUtlVector< Checkpoint * > m_checkpoints;

	void ProcessBreakables( void );
	void FindBreakables( Extent &extent, bool *pbTankWall, bool *pbMobWall );
	CUtlVector< EHANDLE > m_newBreakables;						// Track recently-created breakables, so we can block nav areas at a safe time
	CUtlVector< Extent > m_oldBreakables;

	CountdownTimer m_debugTimer;
	CountdownTimer m_populationTimer;
	CountdownTimer m_fullPopulationTimer;
	CountdownTimer m_flowRecomputeTimer;						// if started, recompute flow when it expires to collect sets of changing blockages
};


//--------------------------------------------------------------------------------------------------------
class FloodSelectCollector
{
public:
	FloodSelectCollector( TerrorNavArea *start, unsigned int neededSpawnAttributes, unsigned int ignoredSpawnAttributes, Place fogPlace = ANY_PLACE, float minLight = 0.0f, float maxLight = 1.0f, float maxRadius = -1.0f );
	bool operator() ( CNavArea *baseArea );

	TerrorNavArea *m_start;
	Place m_fogPlace;
	unsigned int m_neededSpawnAttributes;
	unsigned int m_ignoredSpawnAttributes;
	float m_minLight;
	float m_maxLight;
	float m_maxRadius;

	int m_count;
};

inline float TerrorNavMesh::GetMaxFlowDistance( void ) const
{
	return m_maxFlowDistance;
}

inline float TerrorNavMesh::GetMaxNonCheckpointFlowDistance( void ) const
{
	return m_maxNonCheckpointFlowDistance;
}

inline float TerrorNavMesh::GetBattlefieldFlowThreshold( void ) const
{
	return m_battlefieldFlowThreshold;
}

inline TerrorNavArea *TerrorNavMesh::GetZeroFlowArea( void ) const
{
	return m_zeroFlowArea;
}

inline TerrorNavArea *TerrorNavMesh::GetRescueVehicleArea( void ) const
{
	return m_rescueVehicleArea;
}

inline TerrorNavArea *TerrorNavMesh::GetGoalArea( void ) const
{
	return m_goalArea;
}



inline bool TerrorNavMesh::IsFlowValid( void ) const
{
	return m_isFlowValid;
}


inline TerrorNavMesh *TheTerrorNavMesh( void )
{
	return reinterpret_cast< TerrorNavMesh * >( TheNavMesh );
}

#endif // _TERROR_NAV_H_
