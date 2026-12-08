// SmokerClaw.h
// Definition of player zombie Claws for Terror, Smoker style
// Copyright (c) 2006, Turtle Rock Studios, Inc.

#ifndef SMOKER_CLAW_H
#define SMOKER_CLAW_H

#ifdef _WIN32
#pragma once
#endif

#include "weapons/claw.h"
#include "util_shared.h"

#if defined( CLIENT_DLL )
	#define CSmokerClaw C_SmokerClaw
#endif

struct animevent_t;


//-----------------------------------------------------------------------------------------------------------
/**
 * The claw...
 */
class CSmokerClaw : public CClaw
{
public:
	DECLARE_CLASS( CSmokerClaw, CClaw );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CSmokerClaw() {}

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_SMOKER_CLAW; }

protected:

#ifdef GAME_DLL
	virtual float GetPlayerDamage( CTerrorPlayer *struck ) const;
#endif

private:
	CSmokerClaw( const CSmokerClaw & ) {}
};


#endif // SMOKER_CLAW_H
