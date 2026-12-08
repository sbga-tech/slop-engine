//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=====================================================================================//

#ifndef SNIPER_SCOUT_H
#define SNIPER_SCOUT_H

#ifdef _WIN32
#pragma once
#endif

#include "basesniperrifle.h"

#if defined( CLIENT_DLL )
#define CSniper_Scout C_Sniper_Scout
#endif

class CSniper_Scout : public CBaseSniperRifle
{
public:
	DECLARE_CLASS( CSniper_Scout, CTerrorGun );
	DECLARE_NETWORKCLASS();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_SNIPER_SCOUT; }
	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual int GetZoomLevel( void ) const { return 40; }
};

//--------------------------------------------------------------------------------------------------------


#endif // SNIPER_SCOUT_H
