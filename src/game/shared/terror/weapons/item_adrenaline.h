//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Adrenaline, it makes you go
//
// $NoKeywords: $
//=====================================================================================//

#ifndef _ITEM_ADRENALINE_H_
#define _ITEM_ADRENALINE_H_

#ifdef _WIN32
#pragma once
#endif

#include "weapons/basebeltitem.h"
#include "util_shared.h"

#if defined( CLIENT_DLL )
#define CItem_Adrenaline C_Item_Adrenaline
#endif

//-----------------------------------------------------------------------------------------------------------
/**
* Adrenaline. When used, give the player speed boost for a short amount of time
*/
class CItem_Adrenaline : public CBaseBeltItem
{
public:
	DECLARE_CLASS( CItem_Adrenaline, CBaseBeltItem );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();
	DECLARE_ACTTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CItem_Adrenaline() 	{}

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_ADRENALINE; }

	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual Activity CalcViewmodelLayerActivity( Activity vmActivity ) const;
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );

	// CBaseBeltItem
	virtual void OnStartUse( CTerrorPlayer *pPlayer );
	virtual float GetUseTimerDuration( void );

#ifndef CLIENT_DLL
	virtual void CompleteUse( CTerrorPlayer *pPlayer );
#endif

private:
	CItem_Adrenaline( const CItem_Adrenaline & ) {}
};

#endif // _ITEM_ADRENALINE_H_
