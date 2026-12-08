// CarriedPropWeapon.h
// Copyright (c) 2008 Valve Corporation.

#ifndef CARRIED_PROP_WEAPON_H
#define CARRIED_PROP_WEAPON_H

#include "carriedprop.h"

#ifdef CLIENT_DLL

#define CCarriedProp C_CarriedProp

#endif

class CCarriedPropWeapon : public CCarriedProp 
{
public:
	DECLARE_CLASS( CCarriedPropWeapon, CCarriedProp );

	CCarriedPropWeapon() {}
	virtual void Equip( CBaseCombatCharacter *pOwner );

#ifdef GAME_DLL

protected:
	virtual bool DropCarriedProp( bool bThrow );

private:
	int m_iGlowState;
#endif
};


#endif // CARRIED_PROP_WEAPON_H
