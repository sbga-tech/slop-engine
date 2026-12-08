//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: AssaultRifle alternate weapon, Desert Rifle
//
// $NoKeywords: $
//=====================================================================================//

#ifndef RIFLE_DESERT_H
#define RIFLE_DESERT_H

#ifdef _WIN32
#pragma once
#endif

#include "baserifle.h"

#if defined( CLIENT_DLL )
#define CRifle_Desert C_Rifle_Desert
#endif

class CRifle_Desert : public CBaseRifle
{
public:
	DECLARE_CLASS( CRifle_Desert, CBaseRifle );
	DECLARE_NETWORKCLASS();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_RIFLE_DESERT; }

	virtual bool Deploy( void );
	virtual void PrimaryAttack( void );
	virtual void SecondaryAttack( void );
	virtual void ItemPostFrame( void );

private:
	float m_flBurstShot1;
	float m_flBurstShot2;
	float m_flBurstResetTime;
};

#endif // RIFLE_DESERT_H
