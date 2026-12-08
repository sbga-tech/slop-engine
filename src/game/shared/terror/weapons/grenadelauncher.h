//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: l4d2 chainsaw
//
// $NoKeywords: $
//=====================================================================================//

#ifndef _WEAPON_GRENADELAUNCHER_H_
#define _WEAPON_GRENADELAUNCHER_H_

#ifdef _WIN32
#pragma once
#endif

#include "weapons/baseshotgun.h"
#include "util_shared.h"

#if defined( CLIENT_DLL )
#define CGrenadeLauncher C_GrenadeLauncher
#endif

class CGrenadeLauncher : public CTerrorGun
{
public:
	DECLARE_CLASS( CGrenadeLauncher, CTerrorGun );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();
	DECLARE_ACTTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CGrenadeLauncher();

	virtual void PrimaryAttack( void );					// do "+ATTACK"

#if defined( GAME_DLL )
	void LaunchGrenade( CTerrorPlayer *pPlayer );
#endif

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_GRENADE_LAUNCHER; }

	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity ){ return ACT_RELOAD_GRENADE_LAUNCHER; }
	virtual Activity GetWeaponDeployActivity( PlayerAnimEvent_t animEvent, Activity mainActivity ){ return ACT_DEPLOY_SHOTGUN; }
	virtual Activity CalcViewmodelLayerActivity( Activity vmActivity ) const;
	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;

	virtual bool CanWeaponBeAbsorbedBySpawn( void ) const { return false; }

private:
	CGrenadeLauncher( const CGrenadeLauncher & ) {}
};


#endif // _WEAPON_GRENADELAUNCHER_H_
