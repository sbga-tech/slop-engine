//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef WEAPON_GNOME_H
#define WEAPON_GNOME_H

#include "carriedprop.h"

#ifdef CLIENT_DLL

#define CGnome C_Gnome

#endif

class CGnome : public CCarriedProp 
{
public:
	DECLARE_CLASS( CGnome, CCarriedProp);
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
	DECLARE_ACTTABLE();

	CGnome() {}

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_GNOME; }

	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual Activity GetDeployActivity( void );

#ifdef GAME_DLL
	DECLARE_DATADESC();

	virtual void	Spawn( void );
	virtual void	Equip( CBaseCombatCharacter *pOwner );

protected:
	virtual const char *GetPropName( void ) const;
	virtual bool DropCarriedProp( bool bThrow );
#endif
};


#endif // WEAPON_GNOME_H
