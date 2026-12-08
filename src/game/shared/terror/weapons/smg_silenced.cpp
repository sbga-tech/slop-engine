//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: SMG alternate weapon, Micro UZI
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "weapons/smg_silenced.h"
#include "terrorgamerules.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------

IMPLEMENT_NETWORKCLASS_ALIASED( SMG_Silenced, DT_SMG_Silenced )

BEGIN_NETWORK_TABLE( CSMG_Silenced, DT_SMG_Silenced )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CSMG_Silenced )
END_PREDICTION_DATA()
#else
BEGIN_DATADESC( CSMG_Silenced )
END_DATADESC()
#endif

LINK_ENTITY_TO_CLASS( weapon_smg_silenced, CSMG_Silenced );
PRECACHE_WEAPON_REGISTER_CONDITIONAL( weapon_smg_silenced );

acttable_t CSMG_Silenced::m_acttable[] = 
{
	{ ACT_IDLE,								ACT_IDLE_SMG,					false },
	{ ACT_CROUCHIDLE,						ACT_CROUCHIDLE_SMG,				false },
	{ ACT_RUN_CROUCH,						ACT_RUN_CROUCH_SMG,				false },
	{ ACT_WALK,								ACT_WALK_SMG,					false },
	{ ACT_RUN,								ACT_RUN_SMG,					false },
	{ ACT_IDLE_INJURED,						ACT_IDLE_INJURED_SMG,			false },
	{ ACT_WALK_INJURED,						ACT_WALK_INJURED_SMG,			false },
	{ ACT_RUN_INJURED,						ACT_RUN_INJURED_SMG,			false },
	{ ACT_IDLE_CALM,						ACT_IDLE_CALM_SMG,				false },
	{ ACT_WALK_CALM,						ACT_WALK_CALM_SMG,				false },
	{ ACT_RUN_CALM,							ACT_RUN_CALM_SMG,				false },
	{ ACT_JUMP,								ACT_JUMP_SMG,					false },
};

IMPLEMENT_ACTTABLE( CSMG_Silenced );

//--------------------------------------------------------------------------------------------------------
Activity CSMG_Silenced::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_PRIMARYATTACK:
		return ACT_VM_PRIMARYATTACK_LAYER;
	}

	return BaseClass::TranslateViewmodelActivity( vmActivity );
}

//--------------------------------------------------------------------------------------------------------
Activity CSMG_Silenced::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
		return BaseClass::GetWeaponFireActivity( animEvent, mainActivity );

	default:
		return ACT_PRIMARYATTACK_SMG;
	}
}

//--------------------------------------------------------------------------------------------------------
Activity CSMG_Silenced::GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	return ACT_RELOAD_SMG;
}

//--------------------------------------------------------------------------------------------------------
int CSMG_Silenced::GetLayerForViewmodelActivity( Activity vmActivity ) const
{
	if ( vmActivity == ACT_VM_MELEE_LAYER )
	{
		return VIEWMODEL_MELEE_LAYER;
	}
	return VIEWMODEL_FIRE_LAYER;
}