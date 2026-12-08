//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: SMG alternate weapon, Micro UZI
//
// $NoKeywords: $
//=====================================================================================//


#ifndef SMG_SILENCED_H
#define SMG_SILENCED_H

#ifdef _WIN32
#pragma once
#endif

#include "terrorgun.h"

#if defined( CLIENT_DLL )
#define CSMG_Silenced C_SMG_Silenced
#endif

class CSMG_Silenced : public CTerrorGun
{
public:
	DECLARE_CLASS( CSMG_Silenced, CTerrorGun );
	DECLARE_NETWORKCLASS();
	DECLARE_ACTTABLE();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_SMG_SILENCED; }
	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual int		 GetLayerForViewmodelActivity( Activity vmActivity ) const;
};


//--------------------------------------------------------------------------------------------------------


#endif // SMG_SILENCED_H
