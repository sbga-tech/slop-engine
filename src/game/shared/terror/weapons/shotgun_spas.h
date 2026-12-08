//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: SPAS Shotgun, tier 2 shotgun
//
// $NoKeywords: $
//=====================================================================================//

#ifndef SHOTGUN_SPAS_H
#define SHOTGUN_SPAS_H

#ifdef _WIN32
#pragma once
#endif

#include "baseautoshotgun.h"

#if defined( CLIENT_DLL )
	#define CShotgun_SPAS C_Shotgun_SPAS
#endif

class CShotgun_SPAS : public CBaseAutoShotgun
{
public:
	DECLARE_CLASS( CShotgun_SPAS, CBaseAutoShotgun );
	DECLARE_NETWORKCLASS();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	virtual CSWeaponID GetWeaponID( void ) const { return WEAPON_SHOTGUN_SPAS; }

};

#endif // SHOTGUN_SPAS_H