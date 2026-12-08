//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose:		A non-brush based entity for clipping areas.
//				Configurable to different class types.  
//				Allows clip based entities to be added in a lump or dynamically
//				without altering the BSP.
//
//=============================================================================//

#include "cbase.h"
#include "collisionutils.h"
#include "env_blocker.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------

LINK_ENTITY_TO_CLASS(env_player_blocker, CEnv_Blocker);

BEGIN_DATADESC( CEnv_Blocker )

DEFINE_KEYFIELD( m_bBlocked, FIELD_BOOLEAN, "InitialState" ),
DEFINE_KEYFIELD( m_nBlockType, FIELD_INTEGER, "BlockType" ),

DEFINE_INPUTFUNC( FIELD_VOID, "Enable", InputTurnOn ),
DEFINE_INPUTFUNC( FIELD_VOID, "Disable", InputTurnOff ),

END_DATADESC()



//-----------------------------------------------------------------------------
// Purpose: Called after keyvalues are parsed.
//-----------------------------------------------------------------------------
void CEnv_Blocker::Spawn( void )
{
	SetMoveType( MOVETYPE_NONE );

	SetBlocksLOS( false );

	SetCollisionGroup( COLLISION_GROUP_PLAYER_MOVEMENT );

	SetBlockState();
}


void CEnv_Blocker::SetBlockState( void )
{
	if ( m_bBlocked )
	{
		SetSolid( SOLID_BBOX );
	}
	else
	{
		SetSolid( SOLID_NONE );
	}
}

void CEnv_Blocker::InputTurnOn( inputdata_t &inputdata )
{
	m_bBlocked = true;
	SetBlockState();
}

void CEnv_Blocker::InputTurnOff( inputdata_t &inputdata )
{
	m_bBlocked = false;
	SetBlockState();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CEnv_Blocker::ShouldCollide( int collisionGroup, int contentsMask ) const
{
	if ( collisionGroup == COLLISION_GROUP_PLAYER_MOVEMENT )
	{
		switch( m_nBlockType )
		{
		case 0:
			if ( contentsMask & ( CONTENTS_PZ | CONTENTS_SURVIVOR | CONTENTS_ZOMBIE ) )
				return true;
			break;
		case 1:
			if ( contentsMask & CONTENTS_SURVIVOR )
				return true;
			break;
		case 2:
			if ( contentsMask & CONTENTS_PZ )
				return true;
			break;
		case 3:
			if ( contentsMask & ( CONTENTS_ZOMBIE | CONTENTS_PZ ) )
				return true;
			break;
		default:
			if ( contentsMask & ( CONTENTS_PZ | CONTENTS_SURVIVOR | CONTENTS_ZOMBIE ) )
				return true;
			break;
		}

		return false;
	}

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: Draw any debug text overlays.
// Output : Returns the new text offset from the top.
//-----------------------------------------------------------------------------
int CEnv_Blocker::DrawDebugTextOverlays(void)
{
	int text_offset = BaseClass::DrawDebugTextOverlays();

	if ( m_debugOverlays & OVERLAY_TEXT_BIT ) 
	{
		static char *pszBlocks[] =
		{
			"Everyone",
			"Survivors",
			"Player Infected",
			"All Special Infected (Player and AI)",
			"<UNKNOWN>",
		};

		int nBlockType = m_nBlockType;
		if ( ( nBlockType < 0 ) || ( nBlockType > 3 ) )
		{
			nBlockType = 4;
		}

		// Print state
		char tempstr[512];
		Q_snprintf( tempstr, sizeof(tempstr), "Initial State: %s", (m_bBlocked ? "Enabled" : "Disabled") );
		EntityText( text_offset, tempstr, 0 );
		text_offset++;

		Q_snprintf( tempstr, sizeof(tempstr), "BlockType: %s", pszBlocks[nBlockType] );
		EntityText( text_offset, tempstr, 0 );
		text_offset++;
	}

	int alpha = m_bBlocked ? 20 : 0;
	debugoverlay->AddBoxOverlay( GetAbsOrigin(), CollisionProp()->OBBMins(), CollisionProp()->OBBMaxs(), GetAbsAngles(), 0, 255, 0, alpha, NDEBUG_PERSIST_TILL_NEXT_SERVER );

	return text_offset;
}



LINK_ENTITY_TO_CLASS(env_physics_blocker, CEnvPhysicsBlocker);

BEGIN_DATADESC( CEnvPhysicsBlocker )

DEFINE_KEYFIELD( m_bBlocked, FIELD_BOOLEAN, "InitialState" ),
DEFINE_KEYFIELD( m_vMins, FIELD_VECTOR, "boxmins" ),
DEFINE_KEYFIELD( m_vMaxs, FIELD_VECTOR, "boxmaxs" ),
DEFINE_KEYFIELD( m_nBlockType, FIELD_INTEGER, "BlockType" ),

DEFINE_INPUTFUNC( FIELD_VOID, "Enable", InputTurnOn ),
DEFINE_INPUTFUNC( FIELD_VOID, "Disable", InputTurnOff ),

END_DATADESC()


IMPLEMENT_SERVERCLASS_ST(CEnvPhysicsBlocker, DT_PhysicsBlocker)
SendPropVector( SENDINFO( m_vMins ) ),
SendPropVector( SENDINFO( m_vMaxs ) ),
SendPropBool( SENDINFO( m_bBlocked ) ),
SendPropInt( SENDINFO( m_nBlockType ), ENV_BLOCKER_BLOCKTYPE_BITS, SPROP_UNSIGNED ),
END_SEND_TABLE()

//-----------------------------------------------------------------------------
// Purpose: Called after keyvalues are parsed.
//-----------------------------------------------------------------------------
void CEnvPhysicsBlocker::Spawn( void )
{
	SetBlocksLOS( false );
	if ( m_nBlockType == 4 || GetAbsAngles() != vec3_angle )
	{
		SetMoveType( MOVETYPE_VPHYSICS );
		CollisionProp()->SetCollisionBounds( m_vMins, m_vMaxs );
		SetSolid( SOLID_OBB );
		VPhysicsInitStatic();
		SetSolid( SOLID_VPHYSICS );
	}
	else
	{
		SetMoveType( MOVETYPE_NONE );
		SetCollisionGroup( COLLISION_GROUP_PLAYER_MOVEMENT );
		SetSolid( SOLID_BBOX );
	}

	SetBlocksLOS( false );
	SetBlockState();
}


void CEnvPhysicsBlocker::SetBlockState( void )
{
	if ( m_bBlocked )
	{
		RemoveSolidFlags( FSOLID_NOT_SOLID );
	}
	else
	{
		AddSolidFlags( FSOLID_NOT_SOLID );
	}
}


void CEnvPhysicsBlocker::InputTurnOn( inputdata_t &inputdata )
{
	m_bBlocked = true;
	SetBlockState();
}

void CEnvPhysicsBlocker::InputTurnOff( inputdata_t &inputdata )
{
	m_bBlocked = false;
	SetBlockState();
}

bool CEnvPhysicsBlocker::ShouldCollide( int collisionGroup, int contentsMask ) const
{
	if ( collisionGroup == COLLISION_GROUP_PLAYER_MOVEMENT )
	{
		switch( m_nBlockType )
		{
		case 0:
			if ( contentsMask & ( CONTENTS_PZ | CONTENTS_SURVIVOR | CONTENTS_ZOMBIE ) )
				return true;
			break;
		case 1:
			if ( contentsMask & CONTENTS_SURVIVOR )
				return true;
			break;
		case 2:
			if ( contentsMask & CONTENTS_PZ )
				return true;
			break;
		case 3:
			if ( contentsMask & ( CONTENTS_ZOMBIE | CONTENTS_PZ ) )
				return true;
			break;
		default:
			if ( contentsMask & ( CONTENTS_PZ | CONTENTS_SURVIVOR | CONTENTS_ZOMBIE ) )
				return true;
			break;
		}

		return false;
	}

	return false;
}
