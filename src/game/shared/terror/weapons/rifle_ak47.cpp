//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: AssaultRifle alternate weapon, AK47
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "weapons/rifle_ak47.h"
#include "terrorgamerules.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------

IMPLEMENT_NETWORKCLASS_ALIASED( Rifle_AK47, DT_Rifle_AK47 )

BEGIN_NETWORK_TABLE( CRifle_AK47, DT_Rifle_AK47 )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
	BEGIN_PREDICTION_DATA( CRifle_AK47 )
	END_PREDICTION_DATA()
#else
	BEGIN_DATADESC( CRifle_AK47 )
	END_DATADESC()
#endif

LINK_ENTITY_TO_CLASS( weapon_rifle_ak47, CRifle_AK47 );
PRECACHE_WEAPON_REGISTER_CONDITIONAL( weapon_rifle_ak47 );