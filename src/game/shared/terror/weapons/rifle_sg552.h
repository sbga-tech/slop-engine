//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: l4d2 new sniper rifle
//
// $NoKeywords: $
//=====================================================================================//

#ifndef RIFLE_SG552_H
#define RIFLE_SG552_H

#ifdef _WIN32
#pragma once
#endif

#include "basesniperrifle.h"

#if defined( CLIENT_DLL )
#define CRifle_SG552 C_Rifle_SG552
#endif

class CRifle_SG552 : public CBaseSniperRifle
{
public:
	DECLARE_CLASS( CRifle_SG552, CTerrorGun );
	DECLARE_NETWORKCLASS();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_RIFLE_SG552; }
	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual bool IsFullyAutomatic( void ) const;

	virtual float GetRateOfFire( void ) const;
	virtual int GetZoomLevel( void ) const { return 55; }
	virtual bool HideViewModelWhenZoomed( void ) { return false; }
};

//--------------------------------------------------------------------------------------------------------


#endif // RIFLE_SG552_H
