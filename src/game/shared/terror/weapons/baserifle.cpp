//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: base assault rifle
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "weapons/baserifle.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------

IMPLEMENT_NETWORKCLASS_ALIASED( BaseRifle, DT_BaseRifle )

BEGIN_NETWORK_TABLE( CBaseRifle, DT_BaseRifle )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CBaseRifle )
END_PREDICTION_DATA()
#else
BEGIN_DATADESC( CBaseRifle )
END_DATADESC()
#endif

acttable_t CBaseRifle::m_acttable[] = 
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

IMPLEMENT_ACTTABLE( CBaseRifle );


//--------------------------------------------------------------------------------------------------------
Activity CBaseRifle::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_PRIMARYATTACK:
		return ACT_VM_PRIMARYATTACK_LAYER;
	}

	return BaseClass::TranslateViewmodelActivity( vmActivity );
}

//--------------------------------------------------------------------------------------------------------
Activity CBaseRifle::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
		return BaseClass::GetWeaponFireActivity( animEvent, mainActivity );

	default:
		return ACT_PRIMARYATTACK_RIFLE;
	}
}


//--------------------------------------------------------------------------------------------------------
Activity CBaseRifle::GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	return ACT_RELOAD_M4;
}