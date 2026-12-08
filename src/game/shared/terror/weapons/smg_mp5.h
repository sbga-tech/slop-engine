//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
// $NoKeywords: $
//=====================================================================================//


#ifndef SMG_MP5_H
#define SMG_MP5_H

#ifdef _WIN32
#pragma once
#endif

#include "terrorgun.h"

#if defined( CLIENT_DLL )
#define CSMG_MP5 C_SMG_MP5
#endif

class CSMG_MP5 : public CTerrorGun
{
public:
	DECLARE_CLASS( CSMG_MP5, CTerrorGun );
	DECLARE_NETWORKCLASS();
	DECLARE_ACTTABLE();

#ifdef CLIENT_DLL
	DECLARE_PREDICTABLE();
#else
	DECLARE_DATADESC();
#endif

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_SMG_MP5; }
	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual int		 GetLayerForViewmodelActivity( Activity vmActivity ) const;
};


//--------------------------------------------------------------------------------------------------------


#endif // SMG_MP5_H
