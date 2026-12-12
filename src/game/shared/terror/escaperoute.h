// EscapeRoute.h
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef ESCAPE_ROUTE_H
#define ESCAPE_ROUTE_H

#ifdef GAME_DLL
#include "terrornav.h"
#else
// Used to be networked, now isn't.  This header needs to move into server/.
#error
#endif


//--------------------------------------------------------------------------------------------------------
class CEscapeRoute : public CBaseEntity
{
public:
	DECLARE_CLASS( CEscapeRoute, CBaseEntity );
	DECLARE_DATADESC();

	CEscapeRoute();
	virtual ~CEscapeRoute();

	virtual void Spawn( void );

	virtual void Precache( void );

	virtual int UpdateTransmitState( void )
	{
		return FL_EDICT_DONTSEND;
	}

	void ResetPath( void );
	void AddArea( TerrorNavArea *area );
	void FinishPath( void );
	void OnEditDestroyNotify( CNavArea *deadArea );

	enum SpawnState
	{
		SPAWN_AHEAD_OF_SURVIVORS,
		SPAWN_CLOSE_TO_SURVIVORS,
		SPAWN_BEHIND_SURVIVORS,
	};

	int GetNumPositions( void ) const;
	Vector GetPosition( int num ) const;
	SpawnState GetSpawnState( int pos ) const;
	float GetPathLength( void ) const;
	void GetPositionOnPath( float percent, Vector *position ) const;

	TerrorNavArea *GetNavArea( int num ) const;
	float GetPathPercent( int index ) const;
	float GetPositionFromFlow( float flow, bool interpolate, Vector *position, TerrorNavArea::FlowType flowType ) const;
	TerrorNavArea *GetAreaFromFlow( float flow, TerrorNavArea::FlowType flowType ) const;
	int GetPathIndexFromFlow( float flow, TerrorNavArea::FlowType flowType ) const;
	float GetFlowFromPathIndex( int index, TerrorNavArea::FlowType flowType ) const;

private:

	enum { MAX_PATH_NODES = 512 };

	Vector m_pos[ MAX_PATH_NODES ];
	int m_posCount;
	float m_totalDistance;

	TerrorNavArea *m_areas[ MAX_PATH_NODES ];

	// The plugin view uses 32-bit address tokens, not native 64-bit area pointers.
	int m_pluginCount;
	int m_pluginReserved;
	int m_pluginAreas[MAX_PATH_NODES];
	float m_flow[MAX_PATH_NODES][TerrorNavArea::NUM_FLOW_TYPES];

	void AddNode( const Vector &pos, TerrorNavArea *area );

	TerrorNavArea *m_prevArea; // valid only while building a path
};

//--------------------------------------------------------------------------------------------------------
inline int CEscapeRoute::GetNumPositions( void ) const
{
	return m_posCount;
}


//--------------------------------------------------------------------------------------------------------
inline Vector CEscapeRoute::GetPosition( int num ) const
{
	return m_pos[num];
}


//--------------------------------------------------------------------------------------------------------
inline float CEscapeRoute::GetPathLength( void ) const
{
	return m_totalDistance;
}


extern CEscapeRoute *TheEscapeRoute( void );

#endif // ESCAPE_ROUTE_H
