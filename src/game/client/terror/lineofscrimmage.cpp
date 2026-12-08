// LineOfScrimmage.cpp
// Client-side line of scrimmage drawing for L4D
// Copyright (c) 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "clientterrorplayer.h"

#include "debugoverlay_shared.h"
#include "tier2/renderutils.h"
#include "vguimatsurface/imatsystemsurface.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
ConVar LineOfScrimmageHeight( "z_scrimmage_height", "50" );
ConVar LineOfScrimmageRed( "z_scrimmage_r", "0" );
ConVar LineOfScrimmageGreen( "z_scrimmage_g", "255" );
ConVar LineOfScrimmageBlue( "z_scrimmage_b", "0" );
ConVar LineOfScrimmageNearAlpha( "z_scrimmage_a_near", "10" );
ConVar LineOfScrimmageFarAlpha( "z_scrimmage_a_far", "255" );
ConVar LineOfScrimmageFar( "z_scrimmage_far", "3000" );

ConVar YardLineHeight( "z_scrimmage_yardline_height", "6" );
ConVar YardLineWidth( "z_scrimmage_yardline_width", "12" );
ConVar YardLineRed( "z_scrimmage_yardline_r", "0" );
ConVar YardLineGreen( "z_scrimmage_yardline_g", "255" );
ConVar YardLineBlue( "z_scrimmage_yardline_b", "0" );
ConVar YardLineNearAlpha( "z_scrimmage_yardline_a_near", "15" );
ConVar YardLineFarAlpha( "z_scrimmage_yardline_a_far", "25" );
ConVar YardLineFar( "z_scrimmage_yardline_far", "500" );

ConVar LineOfScrimageDebug( "z_scrimmage_debug", "0" );
ConVar LineOfScrimageReset( "z_scrimmage_reset", "0" );


//--------------------------------------------------------------------------------------------------------
class CTraceFilterScrimmage : public CTraceFilterNoNPCsOrPlayer
{
public:
	CTraceFilterScrimmage( const IHandleEntity *passentity, int collisionGroup )
		: CTraceFilterNoNPCsOrPlayer( passentity, collisionGroup )
	{
	}

	virtual bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask );
};


//--------------------------------------------------------------------------------------------------------
bool CTraceFilterScrimmage::ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
{
	if ( CTraceFilterNoNPCsOrPlayer::ShouldHitEntity( pHandleEntity, contentsMask ) )
	{
		C_BaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );
		if ( !pEntity )
			return false;

		const char *classname = pEntity->GetClassname();

		// step through doors
		if ( V_stristr( classname, "door" ) )
			return false;

		// step through breakable surfaces
		if ( V_stristr( classname, "break" ) )
			return false;

		return true;
	}
	return false;
}


//--------------------------------------------------------------------------------------------------------
Vector FindLineOfScrimmagePoint( const Vector &center, const Vector &right, float delta )
{
	Vector stepVector( 0, 0, 18.0f );
	Vector start( center + stepVector );
	Vector testPos( start + right * delta );
	Vector goal = testPos;

	trace_t trace;
	trace.endpos.Init();
	CTraceFilterScrimmage filter( NULL, COLLISION_GROUP_NONE );

	while ( (trace.endpos - center).AsVector2D().IsLengthGreaterThan( 1.0f ) )
	{
		UTIL_TraceLine( start, testPos, MASK_ZOMBIESOLID, &filter, &trace );
		if ( trace.fraction == 1.0f )
		{
			break;
		}

		if ( trace.plane.normal.z >= 0.7f )
		{
			UTIL_TraceLine( trace.endpos, trace.endpos + stepVector, MASK_ZOMBIESOLID, &filter, &trace );
			if ( trace.fraction <= 0.0f )
			{
				break;	// can't step up
			}

			testPos.z = trace.endpos.z;
			start = trace.endpos;
		}
		else
		{
			break; // hit a steep slope - stop there
		}
	}

	if ( (trace.endpos - center).AsVector2D().IsLengthGreaterThan( delta * 0.5f ) )
	{
		// Drop to ground
		UTIL_TraceLine( trace.endpos, trace.endpos - Vector( 0, 0, delta * 2 ), MASK_ZOMBIESOLID, &filter, &trace );
		if ( trace.fraction == 1.0f )
		{
			return vec3_origin; // over open air
		}

		return trace.endpos;
	}
	else
	{
		return vec3_origin; // didn't go far enough
	}
}


//--------------------------------------------------------------------------------------------------------
int C_TerrorPlayer::GetYardLineNumber( vgui::Panel *pPanel )
{
	for ( int i=0; i<NUM_YARD_LINES; ++i )
	{
		if ( pPanel == m_yardLinePanelWrapper[i].GetPanel() )
		{
			return i;
		}
	}

	return -1;
}


//--------------------------------------------------------------------------------------------------------
int C_TerrorPlayer::GetYardLineAlpha( vgui::Panel *pPanel )
{
	for ( int i=0; i<NUM_YARD_LINES; ++i )
	{
		if ( pPanel == m_yardLinePanelWrapper[i].GetPanel() )
		{
			return m_yardLineAlpha[i];
		}
	}

	return 0;
}


//--------------------------------------------------------------------------------------------------------
void RenderScrimmageTriangle( const Vector& p1, const Vector& p2, const Vector& p3, Color c )
{
	if ( LineOfScrimageDebug.GetBool() )
	{
		c[3] *= 0.5f;
		RenderTriangle( p1, p2, p3, c, false );
		RenderTriangle( p1, p2, p3, c, true );
	}
	else
	{
		RenderTriangle( p1, p2, p3, c, true );
	}
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::DrawLineOfScrimmage( void )
{
	if ( IsAlive() || GetTeamNumber() != TEAM_ZOMBIE || !IsLocalPlayer( this ) )
		return;

	if ( GetGhostSpawnState() != GHOST_SPAWN_VALID )
		return;

	if ( State_Get() != STATE_OBSERVER_MODE )
		return;

	float r = LineOfScrimmageRed.GetFloat();
	float g = LineOfScrimmageGreen.GetFloat();
	float b = LineOfScrimmageBlue.GetFloat();
	float a = LineOfScrimmageFarAlpha.GetFloat();

	if ( m_scrimmageType == SCRIMMAGE_SPHERE )
	{
		float radius = GetScrimmageSphereRadius();
		Vector center = GetScrimmageSphereCenter();

		int nTheta = 100;
		int nPhi = 100;
		IMaterial *pMaterial = materials->FindMaterial( "effects/spawn_sphere.vmt", 0, 0 );
		RenderSphere( center, radius, nTheta, nPhi, Color( r, g, b, a ), pMaterial );
		RenderSphere( center, radius, nTheta, nPhi, Color( r, g, b, a ), pMaterial, true );
		return;
	}

	/*
	if ( LineOfScrimageDebug.GetBool() )
	{
		NDebugOverlay::Cross3D( m_lineOfScrimmagePos + Vector( 0, 0, LineOfScrimmageHeight.GetFloat() ), 5, 255, 255, 255, true, -1.0f );
		for ( int line=0; line<NUM_YARD_LINES; ++line )
		{
			NDebugOverlay::Cross3D( m_yardLinePos[line], 5, 255, 255, 255, true, -1.0f );
		}
	}
	*/

	if ( m_lineOfScrimmagePoints.Count() > 1 )
	{
		float dist = GetAbsOrigin().DistTo( m_lineOfScrimmagePos );
		for ( int i=0; i<m_lineOfScrimmagePoints.Count()-1; ++i )
		{
			float tmpDist = GetAbsOrigin().DistTo( m_lineOfScrimmagePoints[i] );
			dist = MIN( dist, tmpDist );
		}

		if ( dist > LineOfScrimmageFar.GetFloat() || LineOfScrimmageFar.GetFloat() == 0.0f )
		{
			a = LineOfScrimmageFarAlpha.GetFloat();
		}
		else
		{
			float percent = dist / LineOfScrimmageFar.GetFloat();
			a = (1-percent) * LineOfScrimmageNearAlpha.GetFloat() + percent * LineOfScrimmageFarAlpha.GetFloat();
		}

		for ( int i=0; i<m_lineOfScrimmagePoints.Count()-1; ++i )
		{
			Vector start( m_lineOfScrimmagePoints[i]  );
			Vector end( m_lineOfScrimmagePoints[i+1] );
			Vector startTop( start + Vector( 0, 0, LineOfScrimmageHeight.GetFloat() ) );
			Vector endTop( end + Vector( 0, 0, LineOfScrimmageHeight.GetFloat() ) );

			// Looking ahead
			RenderScrimmageTriangle( start, startTop, endTop, Color( r, g, b, a ) );
			RenderScrimmageTriangle( endTop, end, start, Color( r, g, b, a ) );

			// Looking behind
			RenderScrimmageTriangle( start, endTop, startTop, Color( r, g, b, a ) );
			RenderScrimmageTriangle( endTop, start, end, Color( r, g, b, a ) );
		}

		if ( m_rearLineOfScrimmagePoints.Count() )
		{
			dist = GetAbsOrigin().DistTo( m_rearLineOfScrimmagePos );
			for ( int i=0; i<m_rearLineOfScrimmagePoints.Count()-1; ++i )
			{
				float tmpDist = GetAbsOrigin().DistTo( m_rearLineOfScrimmagePoints[i] );
				dist = MIN( dist, tmpDist );
			}

			if ( dist > LineOfScrimmageFar.GetFloat() || LineOfScrimmageFar.GetFloat() == 0.0f )
			{
				a = LineOfScrimmageFarAlpha.GetFloat();
			}
			else
			{
				float percent = dist / LineOfScrimmageFar.GetFloat();
				a = (1-percent) * LineOfScrimmageNearAlpha.GetFloat() + percent * LineOfScrimmageFarAlpha.GetFloat();
			}

			for ( int i=0; i<m_rearLineOfScrimmagePoints.Count()-1; ++i )
			{
				Vector start( m_rearLineOfScrimmagePoints[i]  );
				Vector end( m_rearLineOfScrimmagePoints[i+1] );
				Vector startTop( start + Vector( 0, 0, LineOfScrimmageHeight.GetFloat() ) );
				Vector endTop( end + Vector( 0, 0, LineOfScrimmageHeight.GetFloat() ) );

				// Looking ahead
				RenderScrimmageTriangle( start, startTop, endTop, Color( r, g, b, a ) );
				RenderScrimmageTriangle( endTop, end, start, Color( r, g, b, a ) );

				// Looking behind
				RenderScrimmageTriangle( start, endTop, startTop, Color( r, g, b, a ) );
				RenderScrimmageTriangle( endTop, start, end, Color( r, g, b, a ) );
			}
		}

		r = YardLineRed.GetFloat();
		g = YardLineGreen.GetFloat();
		b = YardLineBlue.GetFloat();
		a = YardLineFarAlpha.GetFloat();
		for ( int line=0; line<NUM_YARD_LINES; ++line )
		{
			if ( m_yardLinePoints[line].Count() > 1 )
			{
				dist = GetAbsOrigin().DistTo( m_yardLinePos[line] );
				for ( int i=0; i<m_yardLinePoints[line].Count()-1; ++i )
				{
					float tmpDist = GetAbsOrigin().DistTo( m_yardLinePoints[line][i] );
					dist = MIN( dist, tmpDist );
				}

				if ( dist > YardLineFar.GetFloat() || YardLineFar.GetFloat() == 0.0f )
				{
					a = YardLineFarAlpha.GetFloat();
				}
				else
				{
					float percent = dist / YardLineFar.GetFloat();
					a = (1-percent) * YardLineNearAlpha.GetFloat() + percent * YardLineFarAlpha.GetFloat();
				}

				m_yardLineAlpha[line] = a;

				Vector forward, right;
				AngleVectors( m_yardLineAngles[line], &forward, &right, NULL );

				Vector up( 0, 0, YardLineHeight.GetFloat() );
				Vector out( forward * YardLineWidth.GetFloat() * 0.5 );
				for ( int i=0; i<m_yardLinePoints[line].Count()-1; ++i )
				{
					Vector start( m_yardLinePoints[line][i] + up - out );
					Vector end( m_yardLinePoints[line][i+1] + up - out );
					Vector startTop( start + out );
					Vector endTop( end + out );

					// Looking ahead
					RenderScrimmageTriangle( start, startTop, endTop, Color( r, g, b, a ) );
					RenderScrimmageTriangle( endTop, end, start, Color( r, g, b, a ) );

					// Looking behind
					RenderScrimmageTriangle( start, endTop, startTop, Color( r, g, b, a ) );
					RenderScrimmageTriangle( endTop, start, end, Color( r, g, b, a ) );
				}

				float m_flHeight = 25;
				float m_flWidth = 50;
				Vector vecOrigin = m_yardLinePos[line] + up + out * 3 - forward * m_flWidth * 0.5f - right * m_flHeight * 0.5f;

				VMatrix	m_PanelToWorld;
				QAngle angles;
				VectorAngles( forward, angles );
				m_PanelToWorld.SetupMatrixOrgAngles( vecOrigin, angles );

				g_pMatSystemSurface->DrawPanelIn3DSpace( m_yardLinePanelWrapper[line].GetPanel()->GetVPanel(), m_PanelToWorld, 
					m_yardLinePixelWidth[line], m_yardLinePixelHeight[line], m_flWidth, m_flHeight );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void BuildLineOfScrimmage( const Vector &position, const QAngle &angles, CUtlVector< Vector > *points )
{
	if ( position.IsZero() )
		return;

	points->RemoveAll();
	points->AddToTail( position );

	Vector forward, right;
	AngleVectors( angles, &forward, &right, NULL );
	const int NumControlPoints = 60;
	const float PositionDelta = 25.0f;
	for ( int i=1; i<NumControlPoints; ++i )
	{
		Vector start = (*points)[points->Count()-1];
		Vector testPos = FindLineOfScrimmagePoint( start, right, PositionDelta );
		if ( testPos.IsZero() )
			break;

		if ( points->Count() && (*points)[points->Count()-1].DistToSqr(position) > testPos.DistToSqr(position) )
			break; // no backtracking

		points->AddToTail( testPos );
	}

	for ( int i=-1; i>-NumControlPoints; --i )
	{
		Vector start = (*points)[0];
		Vector testPos = FindLineOfScrimmagePoint( start, right * -1, PositionDelta );
		if ( testPos.IsZero() )
			break;

		if ( points->Count() && (*points)[0].DistToSqr(position) > testPos.DistToSqr(position) )
			break; // no backtracking

		points->AddToHead( testPos );
	}

	if ( points->Count() < 2 )
	{
		points->AddToTail( position + right * 10 );
		points->AddToHead( position + right * -10 );
	}
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateLineOfScrimmage( void )
{
	bool shouldRebuild = false;
	if ( m_savedScrimmagePos != m_lineOfScrimmagePos )
	{
		shouldRebuild = true;
	}
	else if ( m_savedRearScrimmagePos != m_rearLineOfScrimmagePos )
	{
		shouldRebuild = true;
	}
	else
	{
		for ( int i=0; i<NUM_YARD_LINES; ++i )
		{
			if ( m_savedYardLinePos[i] != m_yardLinePos[i] )
			{
				shouldRebuild = true;
				break;
			}
		}
	}

	if ( LineOfScrimageReset.GetBool() )
	{
		shouldRebuild = true;

		Msg( "Rebuilding line of scrimmage at (%2.2f %2.2f %2.2f)\n",
			m_lineOfScrimmagePos.Get().x, m_lineOfScrimmagePos.Get().y, m_lineOfScrimmagePos.Get().z );
	}

	if ( !IsLocalPlayer( this ) || GetTeamNumber() != TEAM_ZOMBIE || IsAlive() || m_scrimmageType != SCRIMMAGE_LINE || GetBecomeGhostAt() < gpGlobals->curtime || shouldRebuild )
	{
		m_lineOfScrimmagePoints.RemoveAll();
		m_savedScrimmagePos = m_lineOfScrimmagePos;
		m_rearLineOfScrimmagePoints.RemoveAll();
		m_savedRearScrimmagePos = m_rearLineOfScrimmagePos;
		for ( int i=0; i<NUM_YARD_LINES; ++i )
		{
			m_yardLinePoints[i].RemoveAll();
			m_yardLinePanelWrapper[i].Deactivate();
			m_savedYardLinePos[i] = m_yardLinePos[i];
		}

		if ( m_lineOfScrimmageParticleEffect.IsValid() )
		{
			m_lineOfScrimmageParticleEffect->StopEmission();
		}

		LineOfScrimageReset.SetValue( 0.0f );

		return;
	}

	if ( !m_lineOfScrimmagePoints.Count() )
	{
		BuildLineOfScrimmage( m_lineOfScrimmagePos, m_lineOfScrimmageAngle, &m_lineOfScrimmagePoints );

		if ( m_rearLineOfScrimmagePos.Get() != vec3_origin )
		{
			BuildLineOfScrimmage( m_rearLineOfScrimmagePos, m_rearLineOfScrimmageAngle, &m_rearLineOfScrimmagePoints );
		}

		for ( int line=0; line<NUM_YARD_LINES; ++line )
		{
			BuildLineOfScrimmage( m_yardLinePos[line], m_yardLineAngles[line], &m_yardLinePoints[line] );

			// Create the new screen...
			VGuiScreenInitData_t initData( this );
			m_yardLinePanelWrapper[line].Activate( "yard_line_panel", NULL, 0, &initData );

			// Retrieve the panel dimensions
			vgui::Panel *pPanel = m_yardLinePanelWrapper[line].GetPanel();
			if (pPanel)
			{
				int x, y;
				pPanel->GetBounds( x, y, m_yardLinePixelWidth[line], m_yardLinePixelHeight[line] );
			}
			else
			{
				m_yardLinePixelWidth[line] = m_yardLinePixelHeight[line] = 0;
			}
		}
	}
}


