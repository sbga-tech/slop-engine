// OxygenTank.cpp
// Copyright (c) 2008 Valve Corporation.

#include "cbase.h"
#include "weapons/oxygentank.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_ALIASED( OxygenTank, DT_OxygenTank )

BEGIN_NETWORK_TABLE( COxygenTank, DT_OxygenTank )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( COxygenTank )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_oxygentank, COxygenTank );
PRECACHE_WEAPON_REGISTER( weapon_oxygentank );

acttable_t COxygenTank::m_acttable[] = 
{
	{ ACT_IDLE,								ACT_IDLE_O2,					false },
	{ ACT_CROUCHIDLE,						ACT_CROUCHIDLE_O2,				false },
	{ ACT_RUN_CROUCH,						ACT_RUN_CROUCH_O2,				false },
	{ ACT_WALK,								ACT_WALK_O2,					false },
	{ ACT_RUN,								ACT_RUN_O2,						false },
	{ ACT_IDLE_INJURED,						ACT_IDLE_INJURED_O2,			false },
	{ ACT_WALK_INJURED,						ACT_WALK_O2,					false },
	{ ACT_RUN_INJURED,						ACT_RUN_INJURED_O2,				false },
	{ ACT_IDLE_CALM,						ACT_IDLE_CALM_O2,				false },
	{ ACT_WALK_CALM,						ACT_WALK_O2,					false },
	{ ACT_RUN_CALM,							ACT_RUN_O2,						false },
	{ ACT_JUMP,								ACT_JUMP_O2,					false },
};

IMPLEMENT_ACTTABLE( COxygenTank );

#ifdef GAME_DLL

BEGIN_DATADESC( COxygenTank )
END_DATADESC()


//--------------------------------------------------------------------------------------------------------
const char *COxygenTank::GetPropName( void ) const
{
	return "models/props_equipment/oxygentank01.mdl";
}

#endif

//--------------------------------------------------------------------------------------------------------
Activity COxygenTank::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_IDLE:
		return ACT_VM_IDLE_GASCAN;
	case ACT_VM_DEPLOY:
		return ACT_VM_DEPLOY_GASCAN;
	case ACT_VM_PULLPIN:
		return ACT_VM_PULLPIN_GASCAN;
	case ACT_VM_THROW:
		return ACT_VM_THROW_GASCAN;
	case ACT_VM_MELEE:
		return ACT_VM_MELEE_GASCAN;
	}

	return BaseClass::TranslateViewmodelActivity( vmActivity );
}


//--------------------------------------------------------------------------------------------------------
Activity COxygenTank::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
		return ACT_MELEE_SWEEP_O2;

	default:
		return ACT_INVALID;
	}
}

//--------------------------------------------------------------------------------------------------------
Activity COxygenTank::GetDeployActivity( void )
{
	return ACT_VM_DEPLOY_GASCAN;
}


//--------------------------------------------------------------------------------------------------------
