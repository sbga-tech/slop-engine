//--------------------------------------------------------------------------------------------------------
// Copyright (c) 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "c_basetoggle.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT( C_BaseToggle, DT_BaseToggle, CBaseToggle )
END_RECV_TABLE()


//--------------------------------------------------------------------------------------------------------
// Returns the velocity imparted to players standing on us.
void C_BaseToggle::GetGroundVelocityToApply( Vector &vecGroundVel )
{
	vecGroundVel = GetLocalVelocity();
	vecGroundVel.z = 0.0f; // don't give upward velocity, or it could predict players into the air.
}


//--------------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT( C_BaseButton, DT_BaseButton, CBaseButton )
	RecvPropEHandle( RECVINFO( m_glowEntity ) ),
	RecvPropBool( RECVINFO( m_usable ) ),
END_RECV_TABLE()


//--------------------------------------------------------------------------------------------------------
bool C_BaseButton::IsPotentiallyUsable( void )
{
	return true;
}


//--------------------------------------------------------------------------------------------------------
int	C_BaseButton::ObjectCaps( void )
{
	if ( GetGlowEntity() != NULL )
	{
		return BaseClass::ObjectCaps() | FCAP_IMPULSE_USE | FCAP_USE_IN_RADIUS;
	}

	return BaseClass::ObjectCaps();
}


//--------------------------------------------------------------------------------------------------------
C_BaseEntity *C_BaseButton::GetGlowEntity( void )
{
	if ( !m_usable )
		return NULL;

	return m_glowEntity.Get();
}

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT( C_ScriptBaseButton, DT_ScriptBaseButton, CScriptBaseButton )
END_RECV_TABLE()



//--------------------------------------------------------------------------------------------------------
//
//	CButtonTimed - func_button_timed
//
//--------------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT( C_ButtonTimed, DT_ButtonTimed, CButtonTimed )
	RecvPropString( RECVINFO( m_sUseString ) ),
	RecvPropString( RECVINFO( m_sUseSubString ) ),
END_RECV_TABLE()



C_ButtonTimed::C_ButtonTimed()
{
	V_memset(m_sUseString, 0, sizeof(m_sUseString) );
	V_memset(m_sUseSubString, 0, sizeof(m_sUseSubString) );
}