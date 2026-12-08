//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: pump shotgun alternate weapon, Chrome shotgun
//
// $NoKeywords: $
//=====================================================================================//

#ifndef SHOTGUN_CHROME_H
#define SHOTGUN_CHROME_H

#ifdef _WIN32
#pragma once
#endif

#include "baseshotgun.h"

#if defined( CLIENT_DLL )
#define CShotgun_Chrome C_Shotgun_Chrome
#endif

//--------------------------------------------------------------------------------------------------------
/**
* The Shotgun_Chrome class for Terror
*/
class CShotgun_Chrome : public CBaseShotgun
{
public:
	DECLARE_CLASS( CShotgun_Chrome, CBaseShotgun );
	DECLARE_NETWORKCLASS();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_SHOTGUN_CHROME; }
	virtual float GetRateOfFire( void ) const { return 0.875f; }
};

#endif // SHOTGUN_CHROME_H
