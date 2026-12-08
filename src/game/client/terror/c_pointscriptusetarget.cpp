//========= Copyright © Valve Corporation, All rights reserved. ====
//
//=============================================================================

#include "cbase.h"
#include "c_pointscriptusetarget.h"

IMPLEMENT_CLIENTCLASS_DT( C_PointScriptUseTarget, DT_PointScriptUseTarget, CPointScriptUseTarget )
	RecvPropString( RECVINFO( m_sUseString ) ),
	RecvPropString( RECVINFO( m_sUseSubString ) ),
	RecvPropFloat( RECVINFO( m_flPreviousProgressPercent ) ),
	RecvPropBool( RECVINFO( m_bCanShowBuildPanel ) ),
END_RECV_TABLE()

C_PointScriptUseTarget::C_PointScriptUseTarget()
{
	V_memset(m_sUseString, 0, sizeof(m_sUseString) );
	V_memset(m_sUseSubString, 0, sizeof(m_sUseSubString) );
	m_flPreviousProgressPercent = 0.f;
}
