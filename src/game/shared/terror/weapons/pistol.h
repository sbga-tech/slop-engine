// Pistol.h
// Pistol for Terror
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef PISTOL_H
#define PISTOL_H

#ifdef _WIN32
#pragma once
#endif

#include "terrorgun.h"
#ifdef GAME_DLL
#include "namedpoints.h"
#endif

#if defined( CLIENT_DLL )
	#define CPistol C_Pistol
#endif

//--------------------------------------------------------------------------------------------------------
/**
 * The basic Pistol class for Terror
 */
class CPistol : public CTerrorGun
{
public:
	DECLARE_CLASS( CPistol, CTerrorGun );
	DECLARE_NETWORKCLASS();
	CPistol();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	DECLARE_ACTTABLE();

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_PISTOL; }

	virtual bool IsFullyAutomatic( void ) const;
	virtual bool CanBeDualWielded( void ) const;
	virtual bool CanFidget( void );

	virtual void Precache( void );

	virtual bool Deploy( void );
	virtual void Drop( const Vector &vecVelocity );

	virtual const char *GetWorldModel( void ) const;
	virtual const char *GetPlayerModel( void ) const;

	virtual void PrimaryAttack( void );
	virtual void WeaponIdle( void );

#ifdef CLIENT_DLL
	virtual int GetWorldModelIndex( void );
	virtual int GetViewmodelTracerAttachmentIndex( void );
#endif

	virtual float GetRateOfFire( void ) const;

	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual Activity WeaponTranslateMainActivity( Activity actDesired );
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponDeployActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual int		 GetLayerForViewmodelActivity( Activity vmActivity ) const;
	virtual int		 GetRumbleEffect() const;
	virtual Activity GetPrimaryAttackActivity( void ) const;
	virtual Activity GetReloadActivity( void ) const;


private:
	int m_dualPlayerModelIndex;
	int m_singleModelIndex;
};


//--------------------------------------------------------------------------------------------------------
inline bool CPistol::IsFullyAutomatic( void ) const
{
#ifdef GAME_DLL
	return Named::CTerrorGun_IsFullyAutomatic.Invoke( [&]() -> bool
	{
#endif
	return false;
#ifdef GAME_DLL
	}, this );
#endif
}

inline bool CPistol::CanBeDualWielded( void ) const
{
	return true;
}


//--------------------------------------------------------------------------------------------------------


#endif // PISTOL_H
