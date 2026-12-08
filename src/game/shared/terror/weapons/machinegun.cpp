// MachineGun.cpp
// MachineGun for Terror
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#include "weapons/machinegun.h"
#include "cs_gamerules.h"
#include "terrorshared.h"
#include "effect_dispatch_data.h"
#include "in_buttons.h"
#include "weaponactivities.h"
#include "tier0/vprof.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------

IMPLEMENT_NETWORKCLASS_ALIASED( MachineGun, DT_MachineGun )

BEGIN_NETWORK_TABLE( CMachineGun, DT_MachineGun )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
	BEGIN_PREDICTION_DATA( CMachineGun )
	END_PREDICTION_DATA()
#else
	BEGIN_DATADESC( CMachineGun )
	END_DATADESC()
#endif

LINK_ENTITY_TO_CLASS( weapon_machinegun, CMachineGun );
PRECACHE_WEAPON_REGISTER( weapon_machinegun );


//--------------------------------------------------------------------------------------------------------
Activity CMachineGun::WeaponTranslateMainActivity( Activity actDesired )
{
	switch( actDesired )
	{
	case ACT_IDLE:
		return ACT_IDLE_SHOTGUN;
	case ACT_WALK:
		return ACT_WALK_SHOTGUN;
	case ACT_RUN:
		return ACT_RUN_SHOTGUN;
	case ACT_CROUCHIDLE:
		return ACT_CROUCHIDLE_SHOTGUN;
	case ACT_RUN_CROUCH:
		return ACT_RUN_CROUCH_SHOTGUN;
	case ACT_IDLE_INJURED:
		return ACT_IDLE_INJURED_RIFLE;
	case ACT_WALK_INJURED:
		return ACT_WALK_INJURED_RIFLE;
	case ACT_RUN_INJURED:
		return ACT_RUN_INJURED_RIFLE;
	case ACT_IDLE_CALM:
		return ACT_IDLE_CALM_RIFLE;
	case ACT_WALK_CALM:
		return ACT_WALK_CALM_RIFLE;
	case ACT_RUN_CALM:
		return ACT_RUN_CALM_RIFLE;
	case ACT_RUN_PULLED:
		return ACT_TERROR_PULLED_RUN_RIFLE;
	}

	return actDesired;
}


//--------------------------------------------------------------------------------------------------------
Activity CMachineGun::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
		return BaseClass::GetWeaponFireActivity( animEvent, mainActivity );

	default:
		return ACT_PRIMARYATTACK_RIFLE;
	}
}


//--------------------------------------------------------------------------------------------------------
Activity CMachineGun::GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	return ACT_RELOAD_RIFLE;
}


//--------------------------------------------------------------------------------------------------------
