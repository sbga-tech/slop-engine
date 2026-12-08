//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Base mounted weapon class with common interface 
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"	// must be  first

#include "mountedweaponclient.h"

#include "tier0/memdbgon.h" //  must be the last

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT(C_BaseMountedWeapon, DT_BaseMountedWeapon, CBaseMountedWeapon)
	RecvPropQAngles( RECVINFO(m_initialAngles) ),
	RecvPropEHandle( RECVINFO(m_owner) ),
	RecvPropFloat( RECVINFO(m_maxYaw) ),
	RecvPropFloat( RECVINFO(m_maxPitch) ),
	RecvPropFloat( RECVINFO(m_minPitch) ),
	RecvPropBool( RECVINFO(m_firing) ),
	RecvPropBool( RECVINFO(m_overheated) ),
	RecvPropFloat( RECVINFO(m_heat) ),
END_RECV_TABLE()

