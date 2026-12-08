// PropaneTank.h
// Copyright (c) 2008 Valve Corporation.

#ifndef WEAPON_PROPANETANK_H
#define WEAPON_PROPANETANK_H

#include "carriedprop.h"

#ifdef CLIENT_DLL

#define CPropaneTank C_PropaneTank

#endif

class CPropaneTank : public CCarriedProp 
{
public:
	DECLARE_CLASS( CPropaneTank, CCarriedProp);
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
	DECLARE_ACTTABLE();

	CPropaneTank() {}

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_PROPANETANK; }

	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual Activity GetDeployActivity( void );

#ifdef GAME_DLL
	DECLARE_DATADESC();

protected:
	virtual const char *GetPropName( void ) const;
#endif
};


#endif // WEAPON_PROPANETANK_H
