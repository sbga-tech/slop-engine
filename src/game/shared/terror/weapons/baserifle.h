//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: base assault rifle
//
// $NoKeywords: $
//=====================================================================================//

#ifndef BASERIFLE_H
#define BASERIFLE_H

#ifdef _WIN32
#pragma once
#endif

#include "terrorgun.h"

#if defined( CLIENT_DLL )
#define CBaseRifle C_BaseRifle
#endif

class CBaseRifle : public CTerrorGun
{
public:
	DECLARE_CLASS( CBaseRifle, CTerrorGun );
	DECLARE_NETWORKCLASS();
	DECLARE_ACTTABLE();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
};

#endif // BASERIFLE_H
