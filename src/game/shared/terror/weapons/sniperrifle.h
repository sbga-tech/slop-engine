//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: hunting rifle
//
// $NoKeywords: $
//=====================================================================================//

#ifndef SNIPER_RIFLE_H
#define SNIPER_RIFLE_H

#ifdef _WIN32
#pragma once
#endif

#include "basesniperrifle.h"

#if defined( CLIENT_DLL )
	#define CSniperRifle C_SniperRifle
#endif

//--------------------------------------------------------------------------------------------------------
/**
 * The SniperRifle class for Terror
 */
class CSniperRifle : public CBaseSniperRifle
{
public:
	DECLARE_CLASS( CSniperRifle, CBaseSniperRifle );
	DECLARE_NETWORKCLASS();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_HUNTING_RIFLE; }
	virtual int GetLayerForViewmodelActivity( Activity vmActivity ) const;
};

//--------------------------------------------------------------------------------------------------------


#endif // SNIPER_RIFLE_H
