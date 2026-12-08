//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: pump shotgun alternate weapon, Chrome shotgun
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "weapons/shotgun_chrome.h"
#include "terrorgamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_ALIASED( Shotgun_Chrome, DT_Shotgun_Chrome )

BEGIN_NETWORK_TABLE( CShotgun_Chrome, DT_Shotgun_Chrome )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CShotgun_Chrome )
END_PREDICTION_DATA()
#else
BEGIN_DATADESC( CShotgun_Chrome )
END_DATADESC()
#endif

LINK_ENTITY_TO_CLASS( weapon_shotgun_chrome, CShotgun_Chrome );
PRECACHE_WEAPON_REGISTER_CONDITIONAL( weapon_shotgun_chrome );
