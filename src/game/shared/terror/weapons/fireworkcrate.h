// fireworkcrate.h
// Copyright (c) 2008 Valve Corporation.

#ifndef WEAPON_FIREWORKCRATE_H
#define WEAPON_FIREWORKCRATE_H

#include "carriedprop.h"

#ifdef CLIENT_DLL

#define CFireworkCrate C_FireworkCrate

#endif

class CFireworkCrate : public CCarriedProp
{
public:
	DECLARE_CLASS( CFireworkCrate, CCarriedProp);
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
	DECLARE_ACTTABLE();

	CFireworkCrate() {}

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_FIREWORKCRATE; }

	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual Activity GetDeployActivity( void );

#ifdef GAME_DLL
	DECLARE_DATADESC();
protected:
	virtual const char *GetPropName( void ) const;
#endif
};


#endif // WEAPON_FIREWORKCRATE_H
