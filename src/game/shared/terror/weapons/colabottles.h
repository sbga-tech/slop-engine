//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef WEAPON_COLABOTTLES_H
#define WEAPON_COLABOTTLES_H

#include "carriedpropweapon.h"

#ifdef CLIENT_DLL

#define CColaBottles C_ColaBottles

#endif

class CColaBottles : public CCarriedPropWeapon 
{
public:
	DECLARE_CLASS( CColaBottles, CCarriedProp);
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
	DECLARE_ACTTABLE();

	CColaBottles() {}

	virtual void Precache( void );

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_COLA_BOTTLES; }

	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetDeployActivity( void );

	virtual float GetActionDuration( void );

	virtual bool ShouldHideWeapon( void ) const { return false; }

protected:
	virtual bool ShouldStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target );
	virtual bool StartAction( BackpackItemActionType actionType, BackpackItemActionTrigger triggerType );
	virtual void OnStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target, float flActionDuration );
	virtual CBaseEntity *GetTargetEntity( CTerrorPlayer *pOwner, BackpackItemActionType actionType );

#ifdef GAME_DLL
public:
	DECLARE_DATADESC();

	virtual TerrorPlayerUseAction GetUseAction( void ) const;

protected:
	virtual const char *GetPropName( void ) const;

	virtual void OnStopAction( CTerrorPlayer *player );
	virtual void OnActionComplete( CTerrorPlayer *player, CBaseEntity *target );

#endif
};


#endif // WEAPON_COLABOTTLES_H
