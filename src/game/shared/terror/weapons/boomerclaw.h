// BoomerClaw.h
// Definition of player zombie Claws for Terror, Boomer style
// Copyright (c) 2006, Turtle Rock Studios, Inc.

#ifndef BOOMER_CLAW_H
#define BOOMER_CLAW_H

#ifdef _WIN32
#pragma once
#endif

#include "weapons/claw.h"
#include "util_shared.h"

#if defined( CLIENT_DLL )
	#define CBoomerClaw C_BoomerClaw
#endif


//-----------------------------------------------------------------------------------------------------------
/**
 * The claw...
 */
class CBoomerClaw : public CClaw
{
public:
	DECLARE_CLASS( CBoomerClaw, CClaw );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CBoomerClaw() {}

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_BOOMER_CLAW; }

protected:

#ifdef GAME_DLL
	virtual float GetPlayerDamage( CTerrorPlayer *struck ) const;
#endif

private:
	CBoomerClaw( const CBoomerClaw & ) {}
};

#endif // BOOMER_CLAW_H
