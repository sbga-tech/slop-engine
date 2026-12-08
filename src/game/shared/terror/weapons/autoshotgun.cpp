//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: auto shotgun
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "weapons/autoshotgun.h"
#include "terrorgamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_ALIASED( AutoShotgun, DT_AutoShotgun )

BEGIN_NETWORK_TABLE( CAutoShotgun, DT_AutoShotgun )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
	BEGIN_PREDICTION_DATA( CAutoShotgun )
	END_PREDICTION_DATA()
#else
	BEGIN_DATADESC( CAutoShotgun )
	END_DATADESC()
#endif

//--------------------------------------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( weapon_autoshotgun, CAutoShotgun );
PRECACHE_WEAPON_REGISTER_CONDITIONAL( weapon_autoshotgun );