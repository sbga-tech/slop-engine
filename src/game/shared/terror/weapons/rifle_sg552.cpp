//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "rifle_sg552.h"
#include "terrorgamerules.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------

IMPLEMENT_NETWORKCLASS_ALIASED( Rifle_SG552, DT_Rifle_SG552 )

BEGIN_NETWORK_TABLE( CRifle_SG552, DT_Rifle_SG552 )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CRifle_SG552 )
END_PREDICTION_DATA()
#else
BEGIN_DATADESC( CRifle_SG552 )
END_DATADESC()
#endif

LINK_ENTITY_TO_CLASS( weapon_rifle_sg552, CRifle_SG552 );
PRECACHE_WEAPON_REGISTER_CONDITIONAL( weapon_rifle_sg552 );

//--------------------------------------------------------------------------------------------------------
Activity CRifle_SG552::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch( vmActivity )
	{
	case ACT_VM_PRIMARYATTACK:
		return ACT_VM_PRIMARYATTACK_LAYER;
	}

	// Skip base sniper rifle
	return CTerrorGun::TranslateViewmodelActivity( vmActivity );
}

bool CRifle_SG552::IsFullyAutomatic( void ) const
{
	return true;
}

float CRifle_SG552::GetRateOfFire( void ) const
{
	if ( IsOwnerZoomed() )
	{
		return 0.135f;
	}

	return BaseClass::GetRateOfFire();
}

// slower fire rate when zoomed