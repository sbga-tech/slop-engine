//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: base class for deploying an ammo upgrade pile on the ground
//			though it could be used for deploying any entity
//
// $NoKeywords: $
//=====================================================================================//
#ifndef _ITEM_BASE_UPGRADE_PACK_H_
#define _ITEM_BASE_UPGRADE_PACK_H_

#ifdef _WIN32
#pragma once
#endif

#include "weapons/basebackpackitem.h"
#include "util_shared.h"

#if defined( CLIENT_DLL )
#define CItemBaseUpgradePack C_ItemBaseUpgradePack
#include "clientterrorplayer.h"
#else
#include "terrorplayer.h"
#endif

//-----------------------------------------------------------------------------------------------------------
/**
* base ammo upgrade pack
*/
class CItemBaseUpgradePack : public CBaseBackpackItem
{
public:
	DECLARE_CLASS( CItemBaseUpgradePack, CBaseBackpackItem );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();
	DECLARE_ACTTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CItemBaseUpgradePack() {}

	virtual void Precache( void );

	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	
	virtual CBaseEntity *GetTargetEntity( CTerrorPlayer *pOwner, BackpackItemActionType actionType );
	virtual void OnStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target, float flActionDuration );		// returns false if we should not start this action
	virtual float GetActionDuration( void );

#ifndef CLIENT_DLL
	virtual void OnActionComplete( CTerrorPlayer *player, CBaseEntity *target );
	virtual void OnStopAction( CTerrorPlayer *player );

	virtual TerrorPlayerUseAction GetUseAction( void ) const { return USE_ACTION_NONE; }
#endif

	virtual const char *GetEntityClassnameToCreate( void ) const { return NULL; }

	virtual bool ShouldHideWeapon( void ) const { return false; }

private:
	CItemBaseUpgradePack( const CItemBaseUpgradePack & ) {}

};

#endif // _ITEM_BASE_UPGRADE_PACK_H_
