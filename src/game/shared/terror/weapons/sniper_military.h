//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: l4d2 new sniper rifle
//
// $NoKeywords: $
//=====================================================================================//

#ifndef SNIPER_MILITARY_H
#define SNIPER_MILITARY_H

#ifdef _WIN32
#pragma once
#endif

#include "basesniperrifle.h"

#if defined( CLIENT_DLL )
#define CSniper_Military C_Sniper_Military
#endif

class CSniper_Military : public CBaseSniperRifle
{
public:
	DECLARE_CLASS( CSniper_Military, CTerrorGun );
	DECLARE_NETWORKCLASS();
	DECLARE_ACTTABLE();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_SNIPER_MILITARY; }
	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual Activity WeaponTranslateMainActivity( Activity actDesired );
};

//--------------------------------------------------------------------------------------------------------


#endif // SNIPER_MILITARY_H
