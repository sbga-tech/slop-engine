//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: base autoshotgun
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "weapons/baseautoshotgun.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_NETWORKCLASS_ALIASED( BaseAutoShotgun, DT_BaseAutoShotgun )

BEGIN_NETWORK_TABLE( CBaseAutoShotgun, DT_BaseAutoShotgun )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CBaseAutoShotgun )
END_PREDICTION_DATA()
#else
BEGIN_DATADESC( CBaseAutoShotgun )
END_DATADESC()
#endif

acttable_t CBaseAutoShotgun::m_acttable[] = 
{
	{ ACT_IDLE,								ACT_IDLE_SHOTGUN,			false },
	{ ACT_CROUCHIDLE,						ACT_CROUCHIDLE_SHOTGUN,		false },
	{ ACT_RUN_CROUCH,						ACT_RUN_CROUCH_SHOTGUN,		false },
	{ ACT_WALK,								ACT_WALK_SHOTGUN,			false },
	{ ACT_RUN,								ACT_RUN_SHOTGUN,			false },
	{ ACT_IDLE_INJURED,						ACT_IDLE_INJURED_PUMPSHOTGUN,	false },
	{ ACT_WALK_INJURED,						ACT_WALK_INJURED_PUMPSHOTGUN,	false },
	{ ACT_RUN_INJURED,						ACT_RUN_INJURED_PUMPSHOTGUN,	false },
	{ ACT_IDLE_CALM,						ACT_IDLE_CALM_SHOTGUN,		false },
	{ ACT_WALK_CALM,						ACT_WALK_CALM_PUMPSHOTGUN,	false },
	{ ACT_RUN_CALM,							ACT_RUN_CALM_PUMPSHOTGUN,	false },
	{ ACT_JUMP,								ACT_JUMP_SHOTGUN,			false },
};

IMPLEMENT_ACTTABLE( CBaseAutoShotgun );

//--------------------------------------------------------------------------------------------------------
/**
* Autoshotguns fire at a slower rate when holding down the fire button than when you mash repeatedly.
* We get that effect by setting m_flNextPrimaryAttack to the button-mashing interval, and bail out
* early here if we're holding down the button and it's not time yet for the larger interval.
*/

void CBaseAutoShotgun::PrimaryAttack( void )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
		return;

	if ( IsHoldingFireButton() )
	{
		float delta = gpGlobals->curtime - m_flNextPrimaryAttack;
		if ( delta < 0.2f )
			return;
	}

	BaseClass::PrimaryAttack();
}

//--------------------------------------------------------------------------------------------------------
Activity CBaseAutoShotgun::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
		return BaseClass::GetWeaponFireActivity( animEvent, mainActivity );

	default:
		return ACT_PRIMARYATTACK_XM1014;
	}
}

//--------------------------------------------------------------------------------------------------------
Activity CBaseAutoShotgun::GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch( animEvent )
	{
	case PLAYERANIMEVENT_RELOAD_START:
		return ACT_RELOAD_SHOTGUN_START;
	case PLAYERANIMEVENT_RELOAD_LOOP:
		return ACT_RELOAD_SHOTGUN_LOOP;
	case PLAYERANIMEVENT_RELOAD_END:
		return ACT_RELOAD_SHOTGUN_END;
	}

	return ACT_RELOAD_SHOTGUN_END;
}