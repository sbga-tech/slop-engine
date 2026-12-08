//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: backpack item, ammo pack
//
// $NoKeywords: $
//=====================================================================================//
#ifndef _ITEM_AMMO_PACK_H_
#define _ITEM_AMMO_PACK_H_

#ifdef _WIN32
#pragma once
#endif

#include "weapons/basebackpackitem.h"
#include "util_shared.h"

#if defined( CLIENT_DLL )
#define CItemAmmoPack C_ItemAmmoPack
#include "clientterrorplayer.h"
#else
#include "terrorplayer.h"
#endif

//-----------------------------------------------------------------------------------------------------------
/**
* The first aid kit
*/
class CItemAmmoPack : public CBaseBackpackItem
{
public:
	DECLARE_CLASS( CItemAmmoPack, CBaseBackpackItem );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();
	DECLARE_ACTTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CItemAmmoPack() {}

	virtual void Precache( void );
	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_AMMO_PACK; }

	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;

	virtual bool ShouldStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target );
	virtual void OnStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target, float flActionDuration );		// returns false if we should not start this action
	virtual float GetActionDuration( void );

#ifndef CLIENT_DLL
	virtual bool ShouldContinueAction( CTerrorPlayer *player, CBaseEntity *target, int iButtonState );
	virtual void OnActionComplete( CTerrorPlayer *player, CBaseEntity *target );

	virtual void OnStopAction( CTerrorPlayer *player );

	virtual TerrorPlayerUseAction GetUseAction( void ) const;
#endif

private:
	CItemAmmoPack( const CItemAmmoPack & ) {}

};

#endif // _ITEM_AMMO_PACK_H_
