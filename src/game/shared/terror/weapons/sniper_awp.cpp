//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "sniper_awp.h"
#include "terrorgamerules.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------

IMPLEMENT_NETWORKCLASS_ALIASED( Sniper_AWP, DT_Sniper_AWP )

BEGIN_NETWORK_TABLE( CSniper_AWP, DT_Sniper_AWP )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CSniper_AWP )
END_PREDICTION_DATA()
#else
BEGIN_DATADESC( CSniper_AWP )
END_DATADESC()
#endif

LINK_ENTITY_TO_CLASS( weapon_sniper_awp, CSniper_AWP );
PRECACHE_WEAPON_REGISTER_CONDITIONAL( weapon_sniper_awp );

//--------------------------------------------------------------------------------------------------------
Activity CSniper_AWP::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch( vmActivity )
	{
	case ACT_VM_RELOAD:
		return ACT_VM_RELOAD_LAYER;
	case ACT_VM_DEPLOY:
		return ACT_VM_DEPLOY_LAYER;
	case ACT_VM_PRIMARYATTACK:
		return ACT_VM_PRIMARYATTACK_LAYER;
	}

	// Skip base sniper rifle
	return CTerrorGun::TranslateViewmodelActivity( vmActivity );
}
