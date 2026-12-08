//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: AssaultRifle
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "weapons/assaultrifle.h"
#include "terrorgamerules.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------

IMPLEMENT_NETWORKCLASS_ALIASED( AssaultRifle, DT_AssaultRifle )

BEGIN_NETWORK_TABLE( CAssaultRifle, DT_AssaultRifle )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
	BEGIN_PREDICTION_DATA( CAssaultRifle )
	END_PREDICTION_DATA()
#else
	BEGIN_DATADESC( CAssaultRifle )
	END_DATADESC()
#endif

LINK_ENTITY_TO_CLASS( weapon_rifle, CAssaultRifle );
PRECACHE_WEAPON_REGISTER_CONDITIONAL( weapon_rifle );