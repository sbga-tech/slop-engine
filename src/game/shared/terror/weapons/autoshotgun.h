//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Autoshotgun
//
// $NoKeywords: $
//=====================================================================================//

#ifndef AUTO_SHOTGUN_H
#define AUTO_SHOTGUN_H

#ifdef _WIN32
#pragma once
#endif

#include "baseautoshotgun.h"

#if defined( CLIENT_DLL )
	#define CAutoShotgun C_AutoShotgun
#endif

//--------------------------------------------------------------------------------------------------------
/**
 * The AutoShotgun class for Terror
 */
class CAutoShotgun : public CBaseAutoShotgun
{
public:
	DECLARE_CLASS( CAutoShotgun, CBaseAutoShotgun );
	DECLARE_NETWORKCLASS();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	virtual CSWeaponID GetWeaponID( void ) const { return WEAPON_AUTOSHOTGUN; }
};

#endif // AUTO_SHOTGUN_H
