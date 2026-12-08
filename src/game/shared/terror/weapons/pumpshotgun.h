// PumpShotgun.h
// PumpShotgun for Terror
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef PUMP_SHOTGUN_H
#define PUMP_SHOTGUN_H

#ifdef _WIN32
#pragma once
#endif

#include "baseshotgun.h"

#if defined( CLIENT_DLL )
	#define CPumpShotgun C_PumpShotgun
#endif

//--------------------------------------------------------------------------------------------------------
/**
 * The PumpShotgun class for Terror
 */
class CPumpShotgun : public CBaseShotgun
{
public:
	DECLARE_CLASS( CPumpShotgun, CBaseShotgun );
	DECLARE_NETWORKCLASS();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_PUMPSHOTGUN; }
	virtual float GetRateOfFire( void ) const			{ return 0.875f; }
};

//--------------------------------------------------------------------------------------------------------


#endif // PUMP_SHOTGUN_H
