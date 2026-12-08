//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: AssaultRifle alternate weapon, AK47
//
// $NoKeywords: $
//=====================================================================================//

#ifndef RIFLE_AK47_H
#define RIFLE_AK47_H

#ifdef _WIN32
#pragma once
#endif

#include "baserifle.h"

#if defined( CLIENT_DLL )
#define CRifle_AK47 C_Rifle_AK47
#endif

class CRifle_AK47 : public CBaseRifle
{
public:
	DECLARE_CLASS( CRifle_AK47, CBaseRifle );
	DECLARE_NETWORKCLASS();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_RIFLE_AK47; }
};

#endif // RIFLE_AK47_H
