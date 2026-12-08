//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: AssaultRifle
//
// $NoKeywords: $
//=====================================================================================//

#ifndef ASSAULT_RIFLE_H
#define ASSAULT_RIFLE_H

#ifdef _WIN32
#pragma once
#endif

#include "baserifle.h"

#if defined( CLIENT_DLL )
#define CAssaultRifle C_AssaultRifle
#endif

class CAssaultRifle : public CBaseRifle
{
public:
	DECLARE_CLASS( CAssaultRifle, CBaseRifle );
	DECLARE_NETWORKCLASS();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_RIFLE; }
};

#endif // ASSAULT_RIFLE_H
