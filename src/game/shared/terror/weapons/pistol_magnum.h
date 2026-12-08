//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: "magnum" pistol weapon (Desert Eagle)
//
// $NoKeywords: $
//=====================================================================================//

#ifndef PISTOL_MAGNUM_H
#define PISTOL_MAGNUM_H

#ifdef _WIN32
#pragma once
#endif

#include "terrorgun.h"

#if defined( CLIENT_DLL )
	#define CMagnumPistol C_MagnumPistol
#endif

//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
class CMagnumPistol : public CTerrorGun
{
public:
	DECLARE_CLASS( CMagnumPistol, CTerrorGun );
	DECLARE_NETWORKCLASS();
	CMagnumPistol();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	DECLARE_ACTTABLE();

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_PISTOL_MAGNUM; }

	virtual bool IsFullyAutomatic( void ) const;
	virtual bool CanBeDualWielded( void ) const;

	virtual void Precache( void );

	virtual bool Deploy( void );

	virtual const char *GetWorldModel( void ) const;
	virtual const char *GetPlayerModel( void ) const;

	virtual void WeaponIdle( void );

#ifdef CLIENT_DLL
	virtual int GetWorldModelIndex( void );
	virtual int GetViewmodelTracerAttachmentIndex( void );
#endif

	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponDeployActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual int		 GetLayerForViewmodelActivity( Activity vmActivity ) const;
	virtual int		 GetRumbleEffect() const;
	virtual Activity GetPrimaryAttackActivity( void ) const;
	virtual Activity GetReloadActivity( void ) const;


private:
	int m_singleModelIndex;
};


//--------------------------------------------------------------------------------------------------------
inline bool CMagnumPistol::IsFullyAutomatic( void ) const
{
	return false;
}

inline bool CMagnumPistol::CanBeDualWielded( void ) const
{
	return false;
}


//--------------------------------------------------------------------------------------------------------


#endif // PISTOL_H
