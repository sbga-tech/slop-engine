//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "sniper_scout.h"
#include "terrorgamerules.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------

IMPLEMENT_NETWORKCLASS_ALIASED( Sniper_Scout, DT_Sniper_Scout )

BEGIN_NETWORK_TABLE( CSniper_Scout, DT_Sniper_Scout )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CSniper_Scout )
END_PREDICTION_DATA()
#else
BEGIN_DATADESC( CSniper_Scout )
END_DATADESC()
#endif

LINK_ENTITY_TO_CLASS( weapon_sniper_scout, CSniper_Scout );
PRECACHE_WEAPON_REGISTER_CONDITIONAL( weapon_sniper_scout );

//--------------------------------------------------------------------------------------------------------
Activity CSniper_Scout::TranslateViewmodelActivity( Activity vmActivity ) const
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