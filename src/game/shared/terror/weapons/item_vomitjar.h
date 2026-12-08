//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef _ITEM_VOMITJAR_H_
#define _ITEM_VOMITJAR_H_

#include "weapon_basecsgrenade.h"

#ifdef CLIENT_DLL

#define CItem_VomitJar C_Item_VomitJar

#endif

//---------------------------------------------------------------------------------
/**
* A "jar of vomit"
*/
class CItem_VomitJar : public CBaseCSGrenade
{
public:
	DECLARE_CLASS( CItem_VomitJar, CBaseCSGrenade );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

	CItem_VomitJar()	{}

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_VOMITJAR; }
	virtual void SecondaryAttack( void );				// do "+ATTACK2"
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponDeployActivity( PlayerAnimEvent_t animEvent, Activity mainActivity ){ return ACT_DEPLOY_GREN; }

	virtual bool SendWeaponAnim( int iActivity );
	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual bool CanFidget( void )
	{
		return false;
	}

	virtual bool IsGrenade( void ) const
	{
		return true;
	}

#ifndef CLIENT_DLL
	DECLARE_DATADESC();

	virtual void EmitGrenade( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer );
#endif

private:
	CItem_VomitJar( const CItem_VomitJar & ) {}
};


#endif // _ITEM_VOMITJAR_H_
