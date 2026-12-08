// MachineGun.h
// MachineGun for Terror
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef MACHINE_GUN_H
#define MACHINE_GUN_H

#ifdef _WIN32
#pragma once
#endif

#include "terrorgun.h"

#if defined( CLIENT_DLL )
	#define CMachineGun C_MachineGun
#endif

//--------------------------------------------------------------------------------------------------------
/**
 * The MachineGun class for Terror
 */
class CMachineGun : public CTerrorGun
{
public:
	DECLARE_CLASS( CMachineGun, CTerrorGun );
	DECLARE_NETWORKCLASS();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_MACHINEGUN; }
	virtual Activity WeaponTranslateMainActivity( Activity actDesired );
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
};


//--------------------------------------------------------------------------------------------------------


#endif // MACHINE_GUN_H
