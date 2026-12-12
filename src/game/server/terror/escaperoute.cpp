/**
 * EscapeRoute.cpp
 * Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved
 */

#include "cbase.h"
#include "zoneswitches.h"
#include "escaperoute.h"
#include "engine/ienginesound.h"
#include "soundemittersystem/isoundemittersystembase.h"
#include <coordsize.h>
#include "tier0/vprof.h"
#include "terrorshared.h"
#include "zombiebot/infected/infected.h"
#include "nav_mesh.h"
#include "nav_area.h"
#include "terrornav.h"
#include "zombiemanager.h"
#include "terrorfunctorutils.h"
#include "nav_pathfind.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


extern ConVar ZombieGhostAheadFlow;
extern CEscapeRoute *g_spawnPath;

BEGIN_DATADESC( CEscapeRoute )
END_DATADESC()


LINK_ENTITY_TO_CLASS( escape_route, CEscapeRoute );
PRECACHE_REGISTER( escape_route );


//--------------------------------------------------------------------------------------------------------
CEscapeRoute::CEscapeRoute()
{
	g_spawnPath = this;
}


//--------------------------------------------------------------------------------------------------------
void CEscapeRoute::Precache( void )
{
	BaseClass::Precache();
}


//--------------------------------------------------------------------------------------------------------
void CEscapeRoute::Spawn( void )
{
}


//--------------------------------------------------------------------------------------------------------
void CEscapeRoute::ResetPath( void )
{
	m_prevArea = NULL;
	m_posCount = 0;
	m_pluginCount = 0;
	m_totalDistance = 0.0f;
}


//--------------------------------------------------------------------------------------------------------
void CEscapeRoute::AddArea( TerrorNavArea *area )
{
	if ( m_posCount >= MAX_PATH_NODES )
	{
		Warning( "Survivor main path is too long to transmit" );
		return;
	}

	m_areas[ m_posCount ] = area;
	area->SetSpawnAttributes( TerrorNavArea::SPAWN_ESCAPE_ROUTE );

	if ( !m_prevArea )
	{
		AddNode( area->GetCenter(), area );
		m_prevArea = area;
		return;
	}

	Vector close;
	m_prevArea->GetClosestPointOnArea( area->GetCenter(), &close );
	m_totalDistance += close.DistTo( GetPosition( m_posCount - 1 ) );
	AddNode( close, area );
	m_prevArea = area;
}


//--------------------------------------------------------------------------------------------------------
void CEscapeRoute::FinishPath( void )
{
	if ( m_posCount >= MAX_PATH_NODES )
	{
		Warning( "Survivor main path is too long to transmit" );
		return;
	}

	if ( m_prevArea )
	{
		m_areas[ m_posCount ] = m_prevArea;
		AddNode( m_prevArea->GetCenter(), m_prevArea );
	}
}


//--------------------------------------------------------------------------------------------------------
void CEscapeRoute::AddNode( const Vector &pos, TerrorNavArea *area )
{
	if ( m_posCount >= MAX_PATH_NODES )
	{
		Warning( "Survivor main path is too long to transmit" );
		return;
	}

	//DevMsg( "Pos %d == (%0.0f,%0.0f,%0.0f)\n", m_posCount, pos.x, pos.y, pos.z );
	if ( m_posCount > 0 && pos.DistTo( GetPosition( m_posCount-1 ) ) < 10.0f )
	{
		return;
	}

	m_pos[m_posCount] = pos;

	if ( m_prevArea == area || !m_prevArea )
	{
		m_flow[m_posCount][TerrorNavArea::INCREASING_TOWARD_GOAL] = area->GetFlowDistance( TerrorNavArea::INCREASING_TOWARD_GOAL );
		m_flow[m_posCount][TerrorNavArea::INCREASING_AWAY_FROM_START] = area->GetFlowDistance( TerrorNavArea::INCREASING_AWAY_FROM_START );
	}
	else
	{
		Vector prevPos = m_prevArea->GetCenter();
		float prevFlow[TerrorNavArea::NUM_FLOW_TYPES];
		prevFlow[TerrorNavArea::INCREASING_TOWARD_GOAL] = m_prevArea->GetFlowDistance( TerrorNavArea::INCREASING_TOWARD_GOAL );
		prevFlow[TerrorNavArea::INCREASING_AWAY_FROM_START] = m_prevArea->GetFlowDistance( TerrorNavArea::INCREASING_AWAY_FROM_START );

		Vector curPos = area->GetCenter();
		float curFlow[TerrorNavArea::NUM_FLOW_TYPES];
		curFlow[TerrorNavArea::INCREASING_TOWARD_GOAL] = area->GetFlowDistance( TerrorNavArea::INCREASING_TOWARD_GOAL );
		curFlow[TerrorNavArea::INCREASING_AWAY_FROM_START] = area->GetFlowDistance( TerrorNavArea::INCREASING_AWAY_FROM_START );

		float distToPrev = pos.DistTo( prevPos );
		float distToCur = pos.DistTo( curPos );

		if ( distToCur == 0.0f && distToPrev == 0.0f )
		{
			m_flow[m_posCount][TerrorNavArea::INCREASING_TOWARD_GOAL] = curFlow[TerrorNavArea::INCREASING_TOWARD_GOAL];
			m_flow[m_posCount][TerrorNavArea::INCREASING_AWAY_FROM_START] = curFlow[TerrorNavArea::INCREASING_AWAY_FROM_START];
		}
		else
		{
			float percent = distToCur / (distToCur + distToPrev);
			m_flow[m_posCount][TerrorNavArea::INCREASING_TOWARD_GOAL] = prevFlow[TerrorNavArea::INCREASING_TOWARD_GOAL] * percent + curFlow[TerrorNavArea::INCREASING_TOWARD_GOAL] * (1-percent);
			m_flow[m_posCount][TerrorNavArea::INCREASING_AWAY_FROM_START] = prevFlow[TerrorNavArea::INCREASING_AWAY_FROM_START] * percent + curFlow[TerrorNavArea::INCREASING_AWAY_FROM_START] * (1-percent);
		}
	}

	if ( g_Zone.EncodeAddress )
	{
		m_pluginAreas[m_posCount] = g_Zone.EncodeAddress( area );
		m_pluginCount = m_posCount + 1;
	}
	++m_posCount;
}


//--------------------------------------------------------------------------------------------------------
float CEscapeRoute::GetPositionFromFlow( float flow, bool interpolate, Vector *position, TerrorNavArea::FlowType flowType ) const
{
	if ( !m_posCount )
	{
		position->Init();
		return 0.0f;
	}

	if ( flow <= 0 )
	{
		*position = GetPosition( m_posCount - 1 );
		return 0.0f;
	}

	if ( flow >= m_flow[0][flowType] )
	{
		*position = GetPosition( 0 );
		return m_flow[0][flowType];
	}

	for ( int i=m_posCount-1; i>0; --i )
	{
		float startFlow = m_flow[i][flowType];
		float endFlow = m_flow[i-1][flowType];

		Vector start( GetPosition( i ) );
		Vector end( GetPosition( i - 1 ) );

		if ( flow <= endFlow )
		{
			if ( !interpolate )
			{
				*position = start;
				return startFlow;
			}

			float flowDelta = endFlow - startFlow;
			if ( flowDelta == 0.0f )
			{
				*position = start;
				return endFlow;
			}

			float percent = (flow - startFlow) / flowDelta;

			Vector dir = end - start;
			*position = start + percent * dir;
			return startFlow + percent * flowDelta;
		}
	}

	*position = vec3_origin;
	return 0.0f;
}


//--------------------------------------------------------------------------------------------------------
TerrorNavArea *CEscapeRoute::GetAreaFromFlow( float flow, TerrorNavArea::FlowType flowType ) const
{
	if ( !m_posCount )
	{
		return NULL;
	}

	if ( flow <= 0 )
	{
		return m_areas[ m_posCount - 1 ];
	}

	if ( flow >= m_flow[0][flowType] )
	{
		return m_areas[ 0 ];
	}

	for ( int i=m_posCount-1; i>0; --i )
	{
		float endFlow = m_flow[i-1][flowType];

		if ( flow <= endFlow )
		{
			return m_areas[i];
		}
	}

	return NULL;
}


//--------------------------------------------------------------------------------------------------------
int CEscapeRoute::GetPathIndexFromFlow( float flow, TerrorNavArea::FlowType flowType ) const
{
	if ( !m_posCount )
	{
		return -1;
	}

	if ( flow <= 0 )
	{
		return m_posCount - 1;
	}

	if ( flow >= m_flow[0][flowType] )
	{
		return 0;
	}

	for ( int i=m_posCount-1; i>0; --i )
	{
		float testFlow = m_flow[i][flowType];
		if ( flow <= testFlow )
		{
			return i;
		}
	}

	return -1;
}


//--------------------------------------------------------------------------------------------------------
float CEscapeRoute::GetFlowFromPathIndex( int index, TerrorNavArea::FlowType flowType ) const
{
	if ( index < 0 || index >= m_posCount )
		return -1.0f;

	return m_flow[index][flowType];
}


//--------------------------------------------------------------------------------------------------------
void CEscapeRoute::OnEditDestroyNotify( CNavArea *deadArea )
{
	for ( int i=m_posCount-1; i>=0; --i )
	{
		CNavArea *area = m_areas[i];
		if ( area == deadArea )
		{
			m_areas[i] = NULL;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
TerrorNavArea *CEscapeRoute::GetNavArea( int pos ) const
{
	return m_areas[ pos ];
}


//--------------------------------------------------------------------------------------------------------
float CEscapeRoute::GetPathPercent( int index ) const
{
	if ( !m_totalDistance )
		return 0.0f;

	float distance = 0.0f;
	for ( int i=m_posCount-1; i>index; --i )
	{
		Vector start( GetPosition( i ) );
		Vector end( GetPosition( i - 1 ) );

		distance += start.DistTo( end );
	}

	return distance / m_totalDistance;
}


//--------------------------------------------------------------------------------------------------------
class CClientPath : public CBaseEntity
{
public:
	DECLARE_CLASS( CClientPath, CBaseEntity );

	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CClientPath();
	virtual ~CClientPath();

	int GetNumPositions( void ) const;
	Vector GetPosition( int num ) const;

	virtual void Spawn( void );

	void InputPlayer( inputdata_t &inputdata );

	virtual int UpdateTransmitState( void )
	{
		// always call ShouldTransmit() for players
		return SetTransmitState( FL_EDICT_FULLCHECK );
	}
	virtual int ShouldTransmit( const CCheckTransmitInfo *pInfo );

	void VisibilityThink( void );
	void OnEditDestroyNotify( CNavArea *deadArea );
	void ResetPath( void );
	void AddArea( TerrorNavArea *area );
	void FinishPath( void );
	void AddNode( const Vector &pos, TerrorNavArea *area );

	enum { MAX_PATH_NODES = 256 };
	CNetworkArray( int, m_posX, MAX_PATH_NODES );
	CNetworkArray( int, m_posY, MAX_PATH_NODES );
	CNetworkArray( int, m_posZ, MAX_PATH_NODES );
	CNetworkVar( int, m_posCount );
	TerrorNavArea *m_prevArea; // valid only while building a path

	CNavArea *m_startArea;
	CNavArea *m_goalArea;

	EHANDLE m_owner;
	bool m_validPath;
};


//--------------------------------------------------------------------------------------------------------
inline int CClientPath::GetNumPositions( void ) const
{
	return m_posCount;
}


//--------------------------------------------------------------------------------------------------------
inline Vector CClientPath::GetPosition( int num ) const
{
	return Vector( m_posX[num], m_posY[num], m_posZ[num] );
}


//--------------------------------------------------------------------------------------------------------
IMPLEMENT_SERVERCLASS_ST_NOBASE( CClientPath, DT_ClientPath )
	SendPropArray3( SENDINFO_ARRAY3(m_posX), SendPropInt( SENDINFO_ARRAY(m_posX), COORD_INTEGER_BITS+1, 0 ) ),
	SendPropArray3( SENDINFO_ARRAY3(m_posY), SendPropInt( SENDINFO_ARRAY(m_posY), COORD_INTEGER_BITS+1, 0 ) ),
	SendPropArray3( SENDINFO_ARRAY3(m_posZ), SendPropInt( SENDINFO_ARRAY(m_posZ), COORD_INTEGER_BITS+1, 0 ) ),
	SendPropInt( SENDINFO(m_posCount), 10, SPROP_UNSIGNED ),
END_SEND_TABLE()


//--------------------------------------------------------------------------------------------------------
BEGIN_DATADESC( CClientPath )
	DEFINE_THINKFUNC( VisibilityThink ),
	DEFINE_INPUTFUNC( FIELD_EHANDLE, "Player", InputPlayer ),
END_DATADESC()


//--------------------------------------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( client_path, CClientPath );


//--------------------------------------------------------------------------------------------------------
CClientPath::CClientPath()
{
	m_owner = NULL;
	m_validPath = false;

	m_startArea = m_goalArea = NULL;
}


//--------------------------------------------------------------------------------------------------------
CClientPath::~CClientPath()
{
}


//-----------------------------------------------------------------------------------------------------------
int CClientPath::ShouldTransmit( const CCheckTransmitInfo *pInfo )
{
	if ( !m_owner.Get() || !m_validPath )
	{
		return FL_EDICT_DONTSEND;
	}

	if ( pInfo->m_pClientEnt == m_owner.Get()->edict() ) 	
	{
		return FL_EDICT_ALWAYS;
	}

	CTerrorPlayer *owner = ToTerrorPlayer( m_owner.Get() );
	if ( owner && owner->IsSplitScreenUserOnEdict( pInfo->m_pClientEnt ) )  // If we're using the other guys network connection in split screen, then also force transmit
	{
		return FL_EDICT_ALWAYS;
	}

	return FL_EDICT_DONTSEND;
}


//--------------------------------------------------------------------------------------------------------
void CClientPath::Spawn( void )
{
	SetThink( &CClientPath::VisibilityThink );
	SetNextThink( gpGlobals->curtime );
}


//--------------------------------------------------------------------------------------------------------
void CClientPath::InputPlayer( inputdata_t &inputdata )
{
	m_owner = inputdata.value.Entity();
}


//--------------------------------------------------------------------------------------------------------
void CClientPath::VisibilityThink( void )
{
	CTerrorPlayer *owner = ToTerrorPlayer( m_owner.Get() );
	if ( !owner || !owner->IsAlive() || owner->GetTeamNumber() != TEAM_ZOMBIE )
	{
		m_validPath = false;
		SetNextThink( gpGlobals->curtime + 1.0f );
		return;
	}

	ClosestSurvivorScan closest( GetAbsOrigin(), owner, true );
	ForEachSurvivor( closest );
	CTerrorPlayer *targetPlayer = closest.GetPlayer();
	if ( !targetPlayer )
	{
		SetNextThink( gpGlobals->curtime + 1.0f );
		return;
	}

	SetNextThink( gpGlobals->curtime + 0.25f );

	CNavArea *startArea = owner->GetLastKnownArea();
	CNavArea *goalArea = targetPlayer->GetLastKnownArea();

	if ( m_startArea == startArea && m_goalArea == goalArea )
	{
		return;
	}
	
	m_startArea = startArea;
	m_goalArea = goalArea;

	Vector goalPos = targetPlayer->GetAbsOrigin();
	Vector startPos = owner->GetAbsOrigin();
	ShortestPathCost cost;
	m_validPath = NavAreaBuildPath( startArea, goalArea, &startPos, &goalPos, cost, NULL, 0.0f, TEAM_ZOMBIE );
	if ( !m_validPath )
	{
		return;
	}

	ResetPath();

	TerrorNavArea *area;
	for( area = (TerrorNavArea *)goalArea; area; area = (TerrorNavArea *)area->GetParent() )
	{
		AddArea( area );
	}

	FinishPath();
}


//--------------------------------------------------------------------------------------------------------
void CClientPath::ResetPath( void )
{
	m_prevArea = NULL;
	m_posCount = 0;
}


//--------------------------------------------------------------------------------------------------------
void CClientPath::AddArea( TerrorNavArea *area )
{
	if ( m_posCount >= MAX_PATH_NODES )
	{
		Warning( "path is too long to transmit" );
		return;
	}

	if ( !m_prevArea )
	{
		AddNode( area->GetCenter(), area );
		m_prevArea = area;
		return;
	}

	Vector close;
	m_prevArea->GetClosestPointOnArea( area->GetCenter(), &close );
	AddNode( close, area );
	m_prevArea = area;
}


//--------------------------------------------------------------------------------------------------------
void CClientPath::FinishPath( void )
{
	if ( m_posCount >= MAX_PATH_NODES )
	{
		Warning( "path is too long to transmit" );
		return;
	}

	if ( m_prevArea )
	{
		AddNode( m_prevArea->GetCenter(), m_prevArea );
	}
}


//--------------------------------------------------------------------------------------------------------
void CClientPath::AddNode( const Vector &pos, TerrorNavArea *area )
{
	if ( m_posCount >= MAX_PATH_NODES )
	{
		Warning( "path is too long to transmit" );
		return;
	}

	if ( m_posCount > 0 && pos.DistTo( GetPosition( m_posCount-1 ) ) < 10.0f )
	{
		return;
	}

	m_posX.Set( m_posCount, pos.x );
	m_posY.Set( m_posCount, pos.y );
	m_posZ.Set( m_posCount, pos.z );

	++m_posCount;
}


//--------------------------------------------------------------------------------------------------------
void CClientPath::OnEditDestroyNotify( CNavArea *deadArea )
{
	if ( deadArea == m_prevArea )
	{
		m_prevArea = NULL;
	}

	if ( deadArea == m_startArea )
	{
		m_startArea = NULL;
	}

	if ( deadArea == m_goalArea )
	{
		m_goalArea = NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
