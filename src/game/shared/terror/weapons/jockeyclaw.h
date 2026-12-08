//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: jockey claw
//
// $NoKeywords: $
//=====================================================================================//

#ifndef JOCKEY_CLAW_H
#define JOCKEY_CLAW_H

#ifdef _WIN32
#pragma once
#endif

#include "weapons/claw.h"
#include "util_shared.h"

#if defined( CLIENT_DLL )
#define CJockeyClaw C_JockeyClaw
#endif


//-----------------------------------------------------------------------------------------------------------
/**
* The claw...
*/
class CJockeyClaw : public CClaw
{
public:
	DECLARE_CLASS( CJockeyClaw, CClaw );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CJockeyClaw() {}

	virtual void TrySwing( float attackInterval, float swingDuration, float range );	// try to start a swing in PrimaryAttack/SecondaryAttack.  returns true if a swing starts.

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_JOCKEY_CLAW; }

protected:

#ifdef GAME_DLL
	virtual float GetPlayerDamage( CTerrorPlayer *struck ) const;
#endif

private:
	CJockeyClaw( const CJockeyClaw & ) {}
};

#endif // JOCKEY_CLAW_H
