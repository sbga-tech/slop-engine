// FirstAidKit.h
// Definition of the First Aid Kit for Terror
// Author: Michael Booth, October 2005
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _WEAPON_FIRST_AID_KIT_H_
#define _WEAPON_FIRST_AID_KIT_H_

#ifdef _WIN32
#pragma once
#endif

#include "weapons/basebackpackitem.h"
#include "util_shared.h"

#if defined( CLIENT_DLL )
#define CFirstAidKit C_FirstAidKit
#include "clientterrorplayer.h"
#else
#include "terrorplayer.h"
#endif

//-----------------------------------------------------------------------------------------------------------
/**
* The first aid kit
*/
class CFirstAidKit : public CBaseBackpackItem
{
public:
	DECLARE_CLASS( CFirstAidKit, CBaseBackpackItem );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();
	DECLARE_ACTTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CFirstAidKit() {}

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_FIRST_AID_KIT; }

	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );

	virtual bool ShouldStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target );
	virtual void OnStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target, float flActionDuration );		// returns false if we should not start this action
	virtual float GetActionDuration( void );

#ifndef CLIENT_DLL
	virtual bool ShouldContinueAction( CTerrorPlayer *player, CBaseEntity *target, int iButtonState );
	virtual void OnActionComplete( CTerrorPlayer *player, CBaseEntity *target );

	virtual void OnStopAction( CTerrorPlayer *player );

	float GetProposedHealAmount( CTerrorPlayer *player, CTerrorPlayer *patient );	// Returns the amount of health the kit would heal if used right now

	virtual TerrorPlayerUseAction GetUseAction( void ) const;
#endif

private:
	CFirstAidKit( const CFirstAidKit & ) {}

};

#endif // _WEAPON_FIRST_AID_KIT_H_
