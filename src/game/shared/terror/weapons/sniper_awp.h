//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=====================================================================================//

#ifndef SNIPER_AWP_H
#define SNIPER_AWP_H

#ifdef _WIN32
#pragma once
#endif

#include "basesniperrifle.h"

#if defined( CLIENT_DLL )
#define CSniper_AWP C_Sniper_AWP
#endif

class CSniper_AWP : public CBaseSniperRifle
{
public:
	DECLARE_CLASS( CSniper_AWP, CTerrorGun );
	DECLARE_NETWORKCLASS();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_SNIPER_AWP; }
	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual int GetZoomLevel( void ) const { return 40; }
};

//--------------------------------------------------------------------------------------------------------


#endif // SNIPER_AWP_H
