//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//


#include "cbase.h"

class C_EnvPhysicsBlocker : public C_BaseEntity
{
public:
	DECLARE_CLASS( C_EnvPhysicsBlocker, C_BaseEntity );

	void OnDataChanged( DataUpdateType_t nUpdateType )
	{
		BaseClass::OnDataChanged( nUpdateType );
		if ( GetMoveType() == MOVETYPE_VPHYSICS )
		{
			if ( nUpdateType == DATA_UPDATE_CREATED )
			{
				CollisionProp()->SetCollisionBounds( m_vMins, m_vMaxs );
				SetSolid( SOLID_OBB );
				VPhysicsInitStatic();
				SetSolid( SOLID_VPHYSICS );
			}

			if ( m_bBlocked )
			{
				RemoveSolidFlags( FSOLID_NOT_SOLID );
			}
			else
			{
				AddSolidFlags( FSOLID_NOT_SOLID );
			}
			UpdatePartitionListEntry();
			CollisionProp()->MarkPartitionHandleDirty();
		}
	}

	CollideType_t GetCollideType( void )
	{
		return IsSolid() ? ENTITY_SHOULD_COLLIDE : ENTITY_SHOULD_NOT_COLLIDE;
	}

	bool ShouldCollide( int collisionGroup, int contentsMask ) const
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
	CNetworkVector( m_vMins );
	CNetworkVector( m_vMaxs );
	CNetworkVar( bool, m_bBlocked );
	CNetworkVar( int, m_nBlockType );

	DECLARE_CLIENTCLASS();
};


IMPLEMENT_CLIENTCLASS_DT( C_EnvPhysicsBlocker, DT_PhysicsBlocker, CEnvPhysicsBlocker )
RecvPropVector( RECVINFO( m_vMins ) ),
RecvPropVector( RECVINFO( m_vMaxs ) ),
RecvPropBool( RECVINFO( m_bBlocked ) ),
RecvPropInt( RECVINFO( m_nBlockType ) ),
END_RECV_TABLE()
