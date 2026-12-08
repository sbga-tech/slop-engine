//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: upgrade pack that deploys incendiary ammo
//
// $NoKeywords: $
//=====================================================================================//
#ifndef _ITEM_UPGRADE_PACK_INCENDIARY_H_
#define _ITEM_UPGRADE_PACK_INCENDIARY_H_

#ifdef _WIN32
#pragma once
#endif

#include "weapons/item_baseupgradepack.h"

#if defined( CLIENT_DLL )
#define CItemUpgradePackIncendiary C_ItemUpgradePackIncendiary
#include "clientterrorplayer.h"
#else
#include "terrorplayer.h"
#endif

//-----------------------------------------------------------------------------------------------------------
/**
* base ammo upgrade pack
*/
class CItemUpgradePackIncendiary : public CItemBaseUpgradePack
{
public:
	DECLARE_CLASS( CItemUpgradePackIncendiary, CItemBaseUpgradePack );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CItemUpgradePackIncendiary() {}

	virtual TerrorPlayerUseAction GetUseAction( void ) const { return USE_ACTION_OPEN_UPGRADEPACK_INCENDIARY; }
	virtual CSWeaponID GetWeaponID( void ) const { return WEAPON_UPGRADEPACK_INCENDIARY; }

	virtual const char *GetEntityClassnameToCreate( void ) const { return "upgrade_ammo_incendiary"; }

private:
	CItemUpgradePackIncendiary( const CItemUpgradePackIncendiary & ) {}
};

#endif // _ITEM_UPGRADE_PACK_INCENDIARY_H_
