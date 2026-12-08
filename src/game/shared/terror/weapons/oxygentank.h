// OxygenTank.h
// Copyright (c) 2008 Valve Corporation.

#ifndef WEAPON_OXYGENTANK_H
#define WEAPON_OXYGENTANK_H

#include "carriedprop.h"

#ifdef CLIENT_DLL

#define COxygenTank C_OxygenTank

#endif

class COxygenTank : public CCarriedProp 
{
public:
	DECLARE_CLASS( COxygenTank, CCarriedProp);
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
	DECLARE_ACTTABLE();

	COxygenTank() {}

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_OXYGENTANK; }

	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual Activity GetDeployActivity( void );

#ifdef GAME_DLL
	DECLARE_DATADESC();

protected:
	virtual const char *GetPropName( void ) const;
#endif
};


#endif // WEAPON_OXYGENTANK_H
