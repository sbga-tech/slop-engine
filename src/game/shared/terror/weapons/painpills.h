// PainPills.h
// Definition of Pain Pills for Terror
// Author: Michael Booth, October 2005
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _WEAPON_PAIN_PILLS_H_
#define _WEAPON_PAIN_PILLS_H_

#ifdef _WIN32
#pragma once
#endif

#include "weapons/basebeltitem.h"
#include "util_shared.h"

#if defined( CLIENT_DLL )
#define CPainPills C_PainPills
#endif

extern ConVar PainPillsHealthValue;
extern ConVar PainPillsDecayRate;


//-----------------------------------------------------------------------------------------------------------
/**
* Pain pills.  When taken, adds an amount of "virtual health" to the player that decays over time.
*/
class CPainPills : public CBaseBeltItem
{
public:
	DECLARE_CLASS( CPainPills, CBaseBeltItem );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();
	DECLARE_ACTTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CPainPills() {}

	virtual void Precache( void );
	virtual bool Deploy( void );

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_PAIN_PILLS; }

	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );

	// CBaseBeltItem
	virtual bool CanUseOnSelf( CTerrorPlayer *pPlayer );
	virtual void OnStartUse( CTerrorPlayer *pPlayer );

#ifndef CLIENT_DLL
	virtual void CompleteUse( CTerrorPlayer *pPlayer );
#endif

private:
	CPainPills( const CPainPills & ) {}
};

#endif // _WEAPON_PAIN_PILLS_H_
