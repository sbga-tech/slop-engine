//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: upgrade pack that deploys explosive ammo
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "weapons/item_upgradepack_explosive.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_NETWORKCLASS_ALIASED( ItemUpgradePackExplosive, DT_ItemUpgradePackExplosive )

BEGIN_NETWORK_TABLE( CItemUpgradePackExplosive, DT_ItemUpgradePackExplosive )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CItemUpgradePackExplosive )
END_PREDICTION_DATA()
#endif

LINK_ENTITY_TO_CLASS( weapon_upgradepack_explosive, CItemUpgradePackExplosive );
PRECACHE_WEAPON_REGISTER( weapon_upgradepack_explosive );

#ifndef CLIENT_DLL
BEGIN_DATADESC( CItemUpgradePackExplosive )
END_DATADESC()
#endif