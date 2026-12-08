//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: l4d2 new sniper rifle
//
// $NoKeywords: $
//=====================================================================================//

#ifndef BASE_SNIPER_RIFLE_H
#define BASE_SNIPER_RIFLE_H

#ifdef _WIN32
#pragma once
#endif

#include "terrorgun.h"

#if defined( CLIENT_DLL )
#define CBaseSniperRifle C_BaseSniperRifle
#endif

//--------------------------------------------------------------------------------------------------------
/**
* The SniperRifle class for Terror
*/
class CBaseSniperRifle : public CTerrorGun
{
public:
	DECLARE_CLASS( CBaseSniperRifle, CTerrorGun );
	DECLARE_NETWORKCLASS();
	DECLARE_ACTTABLE();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	virtual bool ViewMovementAffectsAccuracy( void ) const;
	virtual bool CanZoom( void ) const;
	virtual bool CanFidget( void );
	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual Activity WeaponTranslateMainActivity( Activity actDesired );
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual int	GetLayerForViewmodelActivity( Activity vmActivity ) const;
	virtual float GetMaxMovementSpread( void ) const;
	virtual float GetMinStandingSpread( void ) const;
	virtual float GetMinDuckingSpread( void ) const;
	virtual bool IsFullyAutomatic( void ) const;

	virtual float GetMaxAutoAimDeflection();
};


//--------------------------------------------------------------------------------------------------------
inline bool CBaseSniperRifle::CanZoom( void ) const
{
	return true;
}

inline bool CBaseSniperRifle::ViewMovementAffectsAccuracy( void ) const
{
	return true;
}

inline bool CBaseSniperRifle::IsFullyAutomatic( void ) const
{
	return false;
}

//--------------------------------------------------------------------------------------------------------


#endif // BASE_SNIPER_RIFLE_H
