//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: spitter claw
//
// $NoKeywords: $
//=====================================================================================//

#ifndef SPITTER_CLAW_H
#define SPITTER_CLAW_H

#ifdef _WIN32
#pragma once
#endif

#include "weapons/claw.h"
#include "util_shared.h"

#if defined( CLIENT_DLL )
#define CSpitterClaw C_SpitterClaw
#endif


//-----------------------------------------------------------------------------------------------------------
/**
* The claw...
*/
class CSpitterClaw : public CClaw
{
public:
	DECLARE_CLASS( CSpitterClaw, CClaw );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CSpitterClaw() {}

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_SPITTER_CLAW; }

protected:

#ifdef GAME_DLL
	virtual float GetPlayerDamage( CTerrorPlayer *struck ) const;
#endif

private:
	CSpitterClaw( const CSpitterClaw & ) {}
};

#endif // SPITTER_CLAW_H
