//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Base mounted weapon class with common interface 
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"	// must be first

#include "mountedweaponserver.h"

#include "tier0/memdbgon.h"	// must be last



//--------------------------------------------------------------------------------------------------------
IMPLEMENT_SERVERCLASS_ST(CBaseMountedWeapon, DT_BaseMountedWeapon)
	SendPropExclude( "DT_BaseAnimating", "m_flPoseParameter" ),
	SendPropQAngles( SENDINFO(m_initialAngles), 10 ),
	SendPropEHandle( SENDINFO(m_owner) ),
	SendPropFloat( SENDINFO(m_maxYaw), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO(m_maxPitch), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO(m_minPitch), 0, SPROP_NOSCALE ),
	SendPropBool( SENDINFO(m_firing) ),
	SendPropBool( SENDINFO(m_overheated) ),
	SendPropFloat( SENDINFO(m_heat), 16, SPROP_CHANGES_OFTEN, 0.0f, 1.0f ),
END_SEND_TABLE()



