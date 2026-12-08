//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: hunting rifle
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "weapons/sniperrifle.h"
#include "terrorgamerules.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------

IMPLEMENT_NETWORKCLASS_ALIASED( SniperRifle, DT_SniperRifle )

BEGIN_NETWORK_TABLE( CSniperRifle, DT_SniperRifle )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
	BEGIN_PREDICTION_DATA( CSniperRifle )
	END_PREDICTION_DATA()
#else
	BEGIN_DATADESC( CSniperRifle )
	END_DATADESC()
#endif

LINK_ENTITY_TO_CLASS( weapon_hunting_rifle, CSniperRifle );
PRECACHE_WEAPON_REGISTER_CONDITIONAL( weapon_hunting_rifle );

//--------------------------------------------------------------------------------------------------------
int CSniperRifle::GetLayerForViewmodelActivity( Activity vmActivity ) const
{
	if ( vmActivity == ACT_VM_MELEE_SNIPER )
	{
		return VIEWMODEL_MELEE_LAYER;
	}
	return VIEWMODEL_FIRE_LAYER;
}
