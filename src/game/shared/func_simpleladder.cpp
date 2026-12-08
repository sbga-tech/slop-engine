//--------------------------------------------------------------------------------------------------------
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "func_simpleladder.h"
#include "terrorshared.h"
#ifdef CLIENT_DLL
#include "model_types.h"
#else
#include "team.h"
#endif

#include "terrorgamerules.h"

#ifdef GAME_DLL
extern ConVar sv_showladders;
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
CFuncSimpleLadder::CFuncSimpleLadder()
{
}


//--------------------------------------------------------------------------------------------------------
CFuncSimpleLadder::~CFuncSimpleLadder()
{
}


//--------------------------------------------------------------------------------------------------------
void CFuncSimpleLadder::Spawn( void )
{
#ifdef GAME_DLL
	SetClassname( "func_simpleladder" );

	Precache();

	SetSolid( SOLID_BSP );

	SetModel( STRING( GetModelName() ) );
#endif
}


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL
int CFuncSimpleLadder::DrawModel( int flags, const RenderableInstance_t &instance )
{
	if ( !CTerrorGameRules::HasPlayerControlledZombies() )
	{
		return 0;
	}

	if ( flags & STUDIO_RENDER )
	{
		// Don't render into the shadow depth texture.
		if ( flags & STUDIO_SHADOWDEPTHTEXTURE )
		{
			return 0;
		}
	}

	return BaseClass::DrawModel( flags, instance );
}
#endif

//--------------------------------------------------------------------------------------------------------
void CFuncSimpleLadder::Activate( void )
{
	// Chain to base class
	BaseClass::Activate();

#if !defined( CLIENT_DLL )
	// Show debugging UI if it's active
	if ( sv_showladders.GetBool() )
	{
		m_debugOverlays |= OVERLAY_TEXT_BIT;
	}
#endif
}


//--------------------------------------------------------------------------------------------------------
void CFuncSimpleLadder::DrawDebugGeometryOverlays( void )
{
#if !defined( CLIENT_DLL )

	BaseClass::DrawDebugGeometryOverlays();

#endif
}


//--------------------------------------------------------------------------------------------------------
int CFuncSimpleLadder::DrawDebugTextOverlays( void )
{
#if !defined( CLIENT_DLL )

	int line = BaseClass::DrawDebugTextOverlays();

	char tempstr[512];
	Q_snprintf( tempstr, sizeof(tempstr), "Team: %s", GetGlobalTeam( GetTeamNumber() )->GetName() );
	EntityText( line, tempstr, 0 );
	line++;

	return line;

#else

	return 0;

#endif
}


//--------------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
bool CFuncSimpleLadder::KeyValue( const char *szKeyName, const char *szValue )
{
	if ( FStrEq( szKeyName, "normal.x" ) )
	{
		m_climbableNormal.GetForModify().x = atof( szValue );
	}
	else if ( FStrEq( szKeyName, "normal.y" ) )
	{
		m_climbableNormal.GetForModify().y = atof( szValue );
	}
	else if ( FStrEq( szKeyName, "normal.z" ) )
	{
		m_climbableNormal.GetForModify().z = atof( szValue );
	}
	else if ( FStrEq( szKeyName, "team" ) )
	{
		switch ( atoi( szValue ) )
		{
		case 1:
			ChangeTeam( TEAM_SURVIVOR );
			break;

		case 2:
			ChangeTeam( TEAM_ZOMBIE );
			break;

		default:
			ChangeTeam( TEAM_UNASSIGNED );
			break;
		}
	}

	return BaseClass::KeyValue( szKeyName, szValue );
}
#endif


//--------------------------------------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_ALIASED( FuncSimpleLadder, DT_FuncSimpleLadder );

BEGIN_NETWORK_TABLE( CFuncSimpleLadder, DT_FuncSimpleLadder )
#if !defined( CLIENT_DLL )
	SendPropVector( SENDINFO( m_climbableNormal ), SPROP_COORD ),
#else
	RecvPropVector( RECVINFO( m_climbableNormal )),
#endif
END_NETWORK_TABLE()

#ifdef GAME_DLL
LINK_ENTITY_TO_CLASS( func_simpleladder, CFuncSimpleLadder );
LINK_ENTITY_TO_CLASS( info_ladder, CFuncSimpleLadder );
#endif

BEGIN_DATADESC( CFuncSimpleLadder )
	DEFINE_FIELD( m_climbableNormal, FIELD_VECTOR ),
END_DATADESC()


//--------------------------------------------------------------------------------------------------------
