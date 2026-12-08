//========= Copyright © 1996-2010, Valve Corporation, All rights reserved. ============//
//
// Purpose: M60 Machine gun
//
// $NoKeywords: $
//=====================================================================================//

#ifndef RIFLE_M60_H
#define RIFLE_M60_H

#ifdef _WIN32
#pragma once
#endif

#include "baserifle.h"

#if defined( CLIENT_DLL )
#define CRifle_M60 C_Rifle_M60
#endif

class CRifle_M60 : public CBaseRifle
{
public:
	DECLARE_CLASS( CRifle_M60, CBaseRifle );
	DECLARE_NETWORKCLASS();
	DECLARE_ACTTABLE();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	CRifle_M60();

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_RIFLE_M60; }

	virtual void PrimaryAttack( void );
	virtual void WeaponIdle( void );
	virtual int	ObjectCaps( void );

	virtual bool CanWeaponBeAbsorbedBySpawn( void ) const { return false; }

private:
#ifdef GAME_DLL
	CountdownTimer m_SpeakMGLineTimer;
#else 
	bool m_bHoldingTrigger;
#endif
};

#endif // RIFLE_M60_H
