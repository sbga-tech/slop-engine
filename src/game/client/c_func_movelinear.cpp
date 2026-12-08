//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "c_basedoor.h"
#include "terrorgamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// ------------------------------------------------------------------------
class C_FuncMoveLinear: public C_BaseToggle
{
public:
	DECLARE_CLASS( C_FuncMoveLinear, C_BaseToggle );
	DECLARE_CLIENTCLASS();

	IMPLEMENT_NETWORK_VAR_FOR_DERIVED( m_vecVelocity );
	IMPLEMENT_NETWORK_VAR_FOR_DERIVED( m_fFlags );

	C_FuncMoveLinear();
	virtual void OnDataChanged( DataUpdateType_t type );

	bool m_bUpdateVPhysics;
};


IMPLEMENT_CLIENTCLASS_DT( C_FuncMoveLinear, DT_FuncMoveLinear, CFuncMoveLinear )
	RecvPropVector( RECVINFO(m_vecVelocity), 0, RecvProxy_LocalVelocity ),
	RecvPropInt( RECVINFO( m_fFlags ) ),
END_RECV_TABLE()


C_FuncMoveLinear::C_FuncMoveLinear()
{
	// Brock H. - TRS - 07/28/2010
	// Old maps should default to previous behavior 
	// (c6m2_bedlam has one func_movelinear entity, but it is in a non-playable / navigable portion of the map)
	m_bUpdateVPhysics = !CTerrorGameRules::IsOriginalCampaign();
}

void C_FuncMoveLinear::OnDataChanged( DataUpdateType_t type )
{
	BaseClass::OnDataChanged( type );

	if ( type == DATA_UPDATE_CREATED )
	{
		SetSolid(SOLID_VPHYSICS);
		VPhysicsInitShadow( false, false );
		CollisionRulesChanged();
	}
	else if ( m_bUpdateVPhysics )
	{
		// Brock H. - TRS - 07/28/2010
		// Added this so that client side ragdolls (and other things)
		// properly collide with this when it moves.
		VPhysicsShadowDataChanged(false, this);
	}
}
