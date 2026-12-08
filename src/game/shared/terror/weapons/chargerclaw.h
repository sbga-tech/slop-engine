//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
//
// $NoKeywords: $
//=====================================================================================//

#ifndef _CHARGER_CLAW_H_
#define _CHARGER_CLAW_H_

#ifdef _WIN32
#pragma once
#endif

#include "weapons/claw.h"
#include "util_shared.h"

#if defined( CLIENT_DLL )
	#define CChargerClaw C_ChargerClaw
#endif


//-----------------------------------------------------------------------------------------------------------
/**
 * The claw...
 */
class CChargerClaw : public CClaw
{
public:
	DECLARE_CLASS( CChargerClaw, CClaw );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CChargerClaw() {}


	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_CHARGER_CLAW; }

#ifdef GAME_DLL
	virtual float GetPlayerDamage( CTerrorPlayer *struck ) const;
#endif 

private:
	CChargerClaw( const CChargerClaw & ) {}
};

#endif // _CHARGER_CLAW_H_
