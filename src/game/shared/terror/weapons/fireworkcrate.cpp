// fireworkcrate.cpp
// Copyright (c) 2008 Valve Corporation.

#include "cbase.h"
#include "weapons/fireworkcrate.h"

#ifdef GAME_DLL
#include "effects/inferno.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_ALIASED( FireworkCrate, DT_FireworkCrate )

BEGIN_NETWORK_TABLE( CFireworkCrate, DT_FireworkCrate )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CFireworkCrate )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_fireworkcrate, CFireworkCrate );
PRECACHE_WEAPON_REGISTER( weapon_fireworkcrate );

acttable_t CFireworkCrate::m_acttable[] = 
{
	{ ACT_IDLE,								ACT_IDLE_GASCAN,					false },
	{ ACT_CROUCHIDLE,						ACT_CROUCHIDLE_GASCAN,				false },
	{ ACT_RUN_CROUCH,						ACT_RUN_CROUCH_GASCAN,				false },
	{ ACT_WALK,								ACT_WALK_GASCAN,					false },
	{ ACT_RUN,								ACT_RUN_GASCAN,						false },
	{ ACT_IDLE_INJURED,						ACT_IDLE_INJURED_GASCAN,			false },
	{ ACT_WALK_INJURED,						ACT_WALK_GASCAN,					false },
	{ ACT_RUN_INJURED,						ACT_RUN_INJURED_GASCAN,				false },
	{ ACT_IDLE_CALM,						ACT_IDLE_CALM_GASCAN,				false },
	{ ACT_WALK_CALM,						ACT_WALK_GASCAN,					false },
	{ ACT_RUN_CALM,							ACT_RUN_GASCAN,						false },
	{ ACT_JUMP,								ACT_JUMP_GASCAN,					false },
};

IMPLEMENT_ACTTABLE( CFireworkCrate );

#ifdef GAME_DLL

BEGIN_DATADESC( CFireworkCrate )
END_DATADESC()


//--------------------------------------------------------------------------------------------------------
const char *CFireworkCrate::GetPropName( void ) const
{
	return "models/props_junk/explosive_box001.mdl";
}
#endif

//--------------------------------------------------------------------------------------------------------
Activity CFireworkCrate::TranslateViewmodelActivity( Activity vmActivity ) const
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
Activity CFireworkCrate::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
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
Activity CFireworkCrate::GetDeployActivity( void )
{
	return ACT_VM_DEPLOY_GASCAN;
}


//--------------------------------------------------------------------------------------------------------
