// EscapeRouteClient.cpp
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"
#include "igamesystem.h"
#include "hud_macros.h"
#include "view.h"
#include "enginesprite.h"
#include "iefx.h"
#include "dlight.h"
#include "tier0/vprof.h"
#include "debugoverlay_shared.h"
#include "clientterrorplayer.h"
#include "tier2/renderutils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar ZombieEscapeRouteSegmentFadeInRate( "z_escape_route_segment_fade_in_rate", "150" );
ConVar ZombieEscapeRouteSegmentFadeOutRate( "z_escape_route_segment_fade_out_rate", "150" );
ConVar ZombieEscapeRouteForceVisible( "z_escape_route_force_visible", "0", FCVAR_CHEAT );
ConVar ZombieEscapeRouteAlpha( "z_escape_route_alpha", "25", FCVAR_CHEAT );
ConVar ZombieEscapeRouteFar( "z_escape_route_far", "500", FCVAR_NONE, "Escape route draws segments that are this close to the local player" );
ConVar ZombieEscapeRouteNear( "z_escape_route_near", "200", FCVAR_NONE, "Escape route draws segments that are this far from the local player" );
ConVar ZombieShowPath( "cl_show_path", "1", FCVAR_ARCHIVE );


//--------------------------------------------------------------------------------------------------------
static void RenderEscapeTriangle( const Vector& p1, const Vector& p2, const Vector& p3, const Color &color )
{
	Color nodepthColor( color[0], color[1], color[2], color[3] * 0.25f );

	// Once with depth test, and once without.  This way it draws through walls, but dimly.
	RenderTriangle( p1, p2, p3, nodepthColor, false );
	RenderTriangle( p1, p2, p3, color, true );

	// Render the backside.
	RenderTriangle( p1, p3, p2, nodepthColor, false );
	RenderTriangle( p1, p3, p2, color, true );
}


//--------------------------------------------------------------------------------------------------------
static void DrawSegment( int alpha, const Vector &start, const Vector &end )
{
	Vector forward( end - start ), right, up;
	int length = forward.NormalizeInPlace();

	VectorVectors( forward, right, up );
	right *= 3;

	Vector arrowheadRight = right * 3.0f;

	Color c = Color( 0, 255, 0, alpha );

	const float ArrowSize = 50.0f;
	int numSegments = (int)floor(length / ArrowSize);
	if ( numSegments < 1 )
	{
		numSegments = 1;
	}
	for ( int i=0; i<numSegments; ++i )
	{
		float arrowLength = ArrowSize;
		if ( i == numSegments - 1 )
		{
			arrowLength = length - ArrowSize * ( numSegments - 1 );
		}

		arrowLength *= 0.75f; // leave some space between arrows

		Vector arrowStart = start + forward * ArrowSize * i;
		Vector arrowEnd = arrowStart + forward * arrowLength;
		Vector arrowheadStart = arrowStart + forward * arrowLength * 0.75f;

		RenderEscapeTriangle( arrowStart+right, arrowStart-right, arrowheadStart+right, c );
		RenderEscapeTriangle( arrowStart-right, arrowheadStart-right, arrowheadStart+right, c );
		RenderEscapeTriangle( arrowheadStart+arrowheadRight, arrowheadStart-arrowheadRight, arrowEnd, c );
	}
}


//--------------------------------------------------------------------------------------------------------
class C_ClientPath : public C_BaseEntity
{
public:
	DECLARE_CLASS( C_ClientPath, C_BaseEntity );

	DECLARE_CLIENTCLASS();

	C_ClientPath();
	virtual ~C_ClientPath();

	void DrawPath( void );
	virtual bool ShouldDraw( void )			{ return false; }
	virtual RenderableTranslucencyType_t ComputeTranslucencyType() { return RENDERABLE_IS_TRANSLUCENT; }

	virtual void GetRenderBounds( Vector& mins, Vector& maxs );

	// returns the bounds as an AABB in worldspace
	virtual void GetRenderBoundsWorldspace( Vector& mins, Vector& maxs );

	void SetAlpha( float alpha, bool resetSegments = false );

	enum { MAX_PATH_NODES = 256 };

	float m_alpha;
	float m_segmentAlpha[MAX_PATH_NODES];

	CNetworkArray( int, m_posX, MAX_PATH_NODES );
	CNetworkArray( int, m_posY, MAX_PATH_NODES );
	CNetworkArray( int, m_posZ, MAX_PATH_NODES );
	CNetworkVar( int, m_posCount );
};


//--------------------------------------------------------------------------------------------------------
CUtlVector< C_ClientPath * > s_clientPaths;


//--------------------------------------------------------------------------------------------------------
static ConVar cl_drawescaperoute( "cl_drawescaperoute", "0" );
void DrawClientPaths( void )
{
	if ( !cl_drawescaperoute.GetBool() )
		return;

	for ( int i=0; i<s_clientPaths.Count(); ++i )
	{
		s_clientPaths[i]->DrawPath();
	}
}


//--------------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT_NOBASE( C_ClientPath, DT_ClientPath, CClientPath )
	RecvPropArray3( RECVINFO_ARRAY( m_posX ), RecvPropInt( RECVINFO(m_posX[0] ) ) ),
	RecvPropArray3( RECVINFO_ARRAY( m_posY ), RecvPropInt( RECVINFO(m_posY[0] ) ) ),
	RecvPropArray3( RECVINFO_ARRAY( m_posZ ), RecvPropInt( RECVINFO(m_posZ[0] ) ) ),
	RecvPropInt( RECVINFO( m_posCount ) ),
END_RECV_TABLE()


//--------------------------------------------------------------------------------------------------------
C_ClientPath::C_ClientPath()
{
	s_clientPaths.AddToTail( this );
	SetAlpha( 0.0f, true );
}


//--------------------------------------------------------------------------------------------------------
C_ClientPath::~C_ClientPath()
{
	s_clientPaths.FindAndRemove( this );
}


//--------------------------------------------------------------------------------------------------------
void C_ClientPath::SetAlpha( float alpha, bool resetSegments )
{
	m_alpha = alpha;

	if ( resetSegments )
	{
		for ( int i=0; i<MAX_PATH_NODES; ++i )
		{
			m_segmentAlpha[i] = 0.0f;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void C_ClientPath::DrawPath( void )
{
	if ( IsDormant() )
		return;

	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !player )
		return;

	if ( ZombieEscapeRouteForceVisible.GetBool() )
	{
		SetAlpha( ZombieEscapeRouteAlpha.GetInt() );
	}
	else
	{
		if ( player->GetTeamNumber() != TEAM_ZOMBIE )
		{
			SetAlpha( 0.0f, true );
			return;
		}

		if ( !player->IsAlive() || player->IsGhost() || !ZombieShowPath.GetBool() )
		{
			SetAlpha( 0.0f, true );
			return;
		}

		m_alpha = ZombieEscapeRouteAlpha.GetInt();
	}

	if ( m_alpha <= 0.0f )
	{
		return;
	}

	const float offset = 18.0f;
	for ( int i=m_posCount-1; i>0; --i )
	{
		Vector start( m_posX[i], m_posY[i], m_posZ[i] + offset );
		Vector end( m_posX[i-1], m_posY[i-1], m_posZ[i-1] + offset );

		float distance = (start - player->EyePosition()).Length();
		float targetAlpha = 255.0f;
		if ( distance > ZombieEscapeRouteFar.GetFloat() )
		{
			targetAlpha = 0.0f;
		}
		else if ( distance < ZombieEscapeRouteNear.GetFloat() && ZombieEscapeRouteNear.GetFloat() > 0 )
		{
			targetAlpha = 255 * (distance/ZombieEscapeRouteNear.GetFloat() );
		}

		if ( m_segmentAlpha[i] > targetAlpha )
		{
			m_segmentAlpha[i] -= ZombieEscapeRouteSegmentFadeOutRate.GetFloat() * gpGlobals->frametime;
			if ( m_segmentAlpha[i] < targetAlpha )
			{
				m_segmentAlpha[i] = targetAlpha;
			}
		}
		else
		{
			if ( m_segmentAlpha[i] < targetAlpha )
			{
				m_segmentAlpha[i] += ZombieEscapeRouteSegmentFadeInRate.GetFloat() * gpGlobals->frametime;
				if ( m_segmentAlpha[i] > targetAlpha )
				{
					m_segmentAlpha[i] = targetAlpha;
				}
			}
		}

		if ( m_segmentAlpha[i] <= 0 )
			continue;

		int alpha = (int)(m_alpha*m_segmentAlpha[i]/255.0f);

		float length = start.DistTo( end );
		int numSegments = length / 100;
		if ( numSegments < 1 )
		{
			DrawSegment( alpha, start, end );
		}
		else
		{
			float segmentLength = length / numSegments;
			Vector dir = end - start;
			dir.NormalizeInPlace();

			for ( int segment=0; segment<numSegments; ++segment )
			{
				DrawSegment( alpha, start + dir*segment*segmentLength, start + dir*(1+segment)*segmentLength );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void C_ClientPath::GetRenderBounds( Vector& mins, Vector& maxs )
{
	mins = Vector( -999999.9f, -999999.9f, -999999.9f );
	maxs = Vector( 999999.9f, 999999.9f, 999999.9f );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Returns the bounds as an AABB in worldspace
 */
void C_ClientPath::GetRenderBoundsWorldspace( Vector& mins, Vector& maxs )
{
	mins = Vector( -999999.9f, -999999.9f, -999999.9f );
	maxs = Vector( 999999.9f, 999999.9f, 999999.9f );
}


//--------------------------------------------------------------------------------------------------------
