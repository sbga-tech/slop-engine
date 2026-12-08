//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: upgrade pack that deploys explosive ammo
//
// $NoKeywords: $
//=====================================================================================//
#ifndef _ITEM_UPGRADE_PACK_EXPLOSIVE_H_
#define _ITEM_UPGRADE_PACK_EXPLOSIVE_H_

#ifdef _WIN32
#pragma once
#endif

#include "weapons/item_baseupgradepack.h"

#if defined( CLIENT_DLL )
#define CItemUpgradePackExplosive C_ItemUpgradePackExplosive
#include "clientterrorplayer.h"
#else
#include "terrorplayer.h"
#endif

//-----------------------------------------------------------------------------------------------------------
/**
* base ammo upgrade pack
*/
class CItemUpgradePackExplosive : public CItemBaseUpgradePack
{
public:
	DECLARE_CLASS( CItemUpgradePackExplosive, CItemBaseUpgradePack );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CItemUpgradePackExplosive() {}

	virtual TerrorPlayerUseAction GetUseAction( void ) const { return USE_ACTION_OPEN_UPGRADEPACK_EXPLOSIVE; }
	virtual CSWeaponID GetWeaponID( void ) const { return WEAPON_UPGRADEPACK_EXPLOSIVE; }

	virtual const char *GetEntityClassnameToCreate( void ) const { return "upgrade_ammo_explosive"; }

private:
	CItemUpgradePackExplosive( const CItemUpgradePackExplosive & ) {}
};

#endif // _ITEM_UPGRADE_PACK_EXPLOSIVE_H_
