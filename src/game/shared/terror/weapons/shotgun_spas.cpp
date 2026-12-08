//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: SPAS Shotgun, tier 2 shotgun
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "weapons/shotgun_spas.h"
#include "terrorgamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_ALIASED( Shotgun_SPAS, DT_Shotgun_SPAS )

BEGIN_NETWORK_TABLE( CShotgun_SPAS, DT_Shotgun_SPAS )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
	BEGIN_PREDICTION_DATA( CShotgun_SPAS )
	END_PREDICTION_DATA()
#else
	BEGIN_DATADESC( CShotgun_SPAS )
	END_DATADESC()
#endif

//--------------------------------------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( weapon_shotgun_spas, CShotgun_SPAS );
PRECACHE_WEAPON_REGISTER_CONDITIONAL( weapon_shotgun_spas );