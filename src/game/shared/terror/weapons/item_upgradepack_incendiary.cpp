//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: upgrade pack that deploys incendiary ammo
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "weapons/item_upgradepack_incendiary.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_NETWORKCLASS_ALIASED( ItemUpgradePackIncendiary, DT_ItemUpgradePackIncendiary )

BEGIN_NETWORK_TABLE( CItemUpgradePackIncendiary, DT_ItemUpgradePackIncendiary )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CItemUpgradePackIncendiary )
END_PREDICTION_DATA()
#endif

LINK_ENTITY_TO_CLASS( weapon_upgradepack_incendiary, CItemUpgradePackIncendiary );
PRECACHE_WEAPON_REGISTER( weapon_upgradepack_incendiary );

#ifndef CLIENT_DLL
BEGIN_DATADESC( CItemUpgradePackIncendiary )
END_DATADESC()
#endif