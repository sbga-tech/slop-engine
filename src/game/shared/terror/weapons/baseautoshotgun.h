//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: base autoshotgun
//
// $NoKeywords: $
//=====================================================================================//

#ifndef BASEAUTOSHOTGUN_H
#define BASEAUTOSHOTGUN_H

#ifdef _WIN32
#pragma once
#endif

#include "baseshotgun.h"

#if defined( CLIENT_DLL )
#define CBaseAutoShotgun C_BaseAutoShotgun
#endif

class CBaseAutoShotgun : public CBaseShotgun
{
public:
	DECLARE_CLASS( CBaseAutoShotgun, CBaseShotgun );
	DECLARE_NETWORKCLASS();
	DECLARE_ACTTABLE();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	virtual bool IsFullyAutomatic( void ) const { return true; }
	virtual float GetRateOfFire( void ) const { return 0.25f; }

	virtual void PrimaryAttack( void );

	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
};

#endif // BASEAUTOSHOTGUN_H