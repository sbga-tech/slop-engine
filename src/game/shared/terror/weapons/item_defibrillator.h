//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: backpack item, life saving defibrillator!
//
// $NoKeywords: $
//=====================================================================================//
#ifndef _ITEM_DEFIBRILLATOR_H_
#define _ITEM_DEFIBRILLATOR_H_

#ifdef _WIN32
#pragma once
#endif

#include "weapons/basebackpackitem.h"
#include "util_shared.h"

#if defined( CLIENT_DLL )
#define CItemDefibrillator C_ItemDefibrillator
#include "clientterrorplayer.h"
#else
#include "terrorplayer.h"
#endif

//-----------------------------------------------------------------------------------------------------------
/**
* The first aid kit
*/
class CItemDefibrillator : public CBaseBackpackItem
{
public:
	DECLARE_CLASS( CItemDefibrillator, CBaseBackpackItem );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();
	DECLARE_ACTTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CItemDefibrillator() {}

	virtual void Precache( void );
	virtual bool Deploy( void );
	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_DEFIBRILLATOR; }

	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );

	virtual CBaseEntity *GetTargetEntity( CTerrorPlayer *pOwner, BackpackItemActionType actionType );
	virtual bool ShouldStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target );
	virtual void OnStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target, float flActionDuration );		// returns false if we should not start this action
	virtual float GetActionDuration( void );

	virtual const char *GetWorldModel( void ) const;
	virtual const char *GetPlayerModel( void ) const;

	virtual bool ShouldHideWeapon( void ) const;

#ifndef CLIENT_DLL
	virtual bool ShouldContinueAction( CTerrorPlayer *player, CBaseEntity *target, int iButtonState );
	virtual void OnActionComplete( CTerrorPlayer *player, CBaseEntity *target );

	virtual void OnStopAction( CTerrorPlayer *player );

	virtual TerrorPlayerUseAction GetUseAction( void ) const;

	virtual void Operator_HandleAnimEvent( animevent_t *pEvent, CBaseCombatCharacter *pOperator );
#endif

private:
	int m_iPaddlesParticles;
	int m_iPatientParticles;

	float m_fNextFailMessageTime;

private:
	CItemDefibrillator( const CItemDefibrillator & ) {}

};

#endif // _ITEM_DEFIBRILLATOR_H_
