//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: All of the entities that are the world representation of the upgrade items
//
// $NoKeywords: $
//=====================================================================================//
#ifndef UPGRADEITEMS_H
#define UPGRADEITEMS_H

#ifdef _WIN32
#pragma once
#endif

#include "itemweaponspawn.h"

//=============================================================================
// At minimum, derive from this class and give your item a model and specify
// the type of upgrade item that it gives the player if acquired.
//=============================================================================
class CBaseUpgradeItem : public CWeaponSpawn
{
public:
	DECLARE_CLASS( CBaseUpgradeItem, CWeaponSpawn );
	DECLARE_SERVERCLASS();

	CBaseUpgradeItem()
	{
		m_UpgradeType = UPGRADE_NONE;
	};

	virtual void Precache();
	virtual void Spawn();

	virtual void Use( CBaseEntity *activator, CBaseEntity *caller, USE_TYPE useType, float value );
	virtual CSWeaponID GetWeaponID( void ) const { return WEAPON_UPGRADE_ITEM; }

	virtual const char				*GetWeaponModel( void ) const	{ return "models/error.mdl"; }
	virtual SurvivorUpgradeType		GetUpgradeType()				{ return m_UpgradeType; }
	virtual bool OneUsePerSurvivor( void ) const { return true; }
	virtual CBaseEntity::UseType	GetUseType( CBaseEntity *pActivator );

	bool HasBeenUsedBySurvivor( SurvivorCharacterType character ) const;

protected:
	void MarkAsUsedBySurvivor( SurvivorCharacterType character );

private:
	SurvivorUpgradeType		m_UpgradeType;
	CNetworkVar( int, m_iUsedBySurvivorsMask );
};

#endif//UPGRADEITEMS_H
