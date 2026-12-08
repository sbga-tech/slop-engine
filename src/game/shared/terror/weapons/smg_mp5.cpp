//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "weapons/smg_mp5.h"
#include "terrorgamerules.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------

IMPLEMENT_NETWORKCLASS_ALIASED( SMG_MP5, DT_SMG_MP5 )

BEGIN_NETWORK_TABLE( CSMG_MP5, DT_SMG_MP5 )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CSMG_MP5 )
END_PREDICTION_DATA()
#else
BEGIN_DATADESC( CSMG_MP5 )
END_DATADESC()
#endif

LINK_ENTITY_TO_CLASS( weapon_smg_mp5, CSMG_MP5 );
PRECACHE_WEAPON_REGISTER_CONDITIONAL( weapon_smg_mp5 );

acttable_t CSMG_MP5::m_acttable[] = 
{
	{ ACT_IDLE,								ACT_IDLE_RIFLE,					false },
	{ ACT_CROUCHIDLE,						ACT_CROUCHIDLE_RIFLE,			false },
	{ ACT_RUN_CROUCH,						ACT_RUN_CROUCH_RIFLE,			false },
	{ ACT_WALK,								ACT_WALK_RIFLE,					false },
	{ ACT_RUN,								ACT_RUN_RIFLE,					false },
	{ ACT_IDLE_INJURED,						ACT_IDLE_INJURED_RIFLE,			false },
	{ ACT_WALK_INJURED,						ACT_WALK_INJURED_RIFLE,			false },
	{ ACT_RUN_INJURED,						ACT_RUN_INJURED_RIFLE,			false },
	{ ACT_IDLE_CALM,						ACT_IDLE_CALM_RIFLE,			false },
	{ ACT_WALK_CALM,						ACT_WALK_CALM_RIFLE,			false },
	{ ACT_RUN_CALM,							ACT_RUN_CALM_RIFLE,				false },
	{ ACT_JUMP,								ACT_JUMP_RIFLE,					false },
};

IMPLEMENT_ACTTABLE( CSMG_MP5 );

//--------------------------------------------------------------------------------------------------------
Activity CSMG_MP5::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_DEPLOY:
		return ACT_VM_DEPLOY_LAYER;

	case ACT_VM_PRIMARYATTACK:
		return ACT_VM_PRIMARYATTACK_LAYER;

	case ACT_VM_RELOAD:
		return ACT_VM_RELOAD_LAYER;

	case ACT_VM_RELOAD_CLIPOUT:
		return ACT_VM_RELOAD_CLIPOUT_SMG_LAYER;

	case ACT_VM_MELEE:
		return ACT_VM_MELEE_LAYER;

	case ACT_VM_HELPINGHAND_EXTEND:
		return ACT_VM_HELPINGHAND_EXTEND_LAYER;

	case ACT_VM_HELPINGHAND_LOOP:
		return ACT_VM_HELPINGHAND_LOOP_LAYER;

	case ACT_VM_HELPINGHAND_RETRACT:
		return ACT_VM_HELPINGHAND_RETRACT_LAYER;

	case ACT_VM_ITEMPICKUP_EXTEND:
		return ACT_VM_ITEMPICKUP_EXTEND_LAYER;

	case ACT_VM_ITEMPICKUP_LOOP:
		return ACT_VM_ITEMPICKUP_LOOP_LAYER;

	case ACT_VM_ITEMPICKUP_RETRACT:
		return ACT_VM_ITEMPICKUP_RETRACT_LAYER;
	}

	return BaseClass::TranslateViewmodelActivity( vmActivity );
}

//--------------------------------------------------------------------------------------------------------
Activity CSMG_MP5::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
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
Activity CSMG_MP5::GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	return ACT_RELOAD_SMG;
}

//--------------------------------------------------------------------------------------------------------
int CSMG_MP5::GetLayerForViewmodelActivity( Activity vmActivity ) const
{
	if ( vmActivity == ACT_VM_MELEE_SMG )
	{
		return VIEWMODEL_MELEE_LAYER;
	}
	return VIEWMODEL_FIRE_LAYER;
}