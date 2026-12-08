// SubMachinegun.h
// SubMachinegun for Terror
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef SUBMACHINEGUN_H
#define SUBMACHINEGUN_H

#ifdef _WIN32
#pragma once
#endif

#include "terrorgun.h"

#if defined( CLIENT_DLL )
	#define CSubMachinegun C_SubMachinegun
#endif

//--------------------------------------------------------------------------------------------------------
/**
 * The SubMachinegun class for Terror
 */
class CSubMachinegun : public CTerrorGun
{
public:
	DECLARE_CLASS( CSubMachinegun, CTerrorGun );
	DECLARE_NETWORKCLASS();
	DECLARE_ACTTABLE();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_SMG; }
	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
};


//--------------------------------------------------------------------------------------------------------


#endif // SUBMACHINEGUN_H
