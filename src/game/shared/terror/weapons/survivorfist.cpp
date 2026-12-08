// SurvivorFist.cpp
// Copyright (c) 2008 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "weapons/survivorfist.h"
#include "cs_gamerules.h"
#include "terror/terrorshared.h"
#include "effect_dispatch_data.h"
#include "abilities/baseability.h"
#include "in_buttons.h"
#include "terroractivities.h"

#if defined( CLIENT_DLL )

	#include "c_cs_player.h"
	
#else

	#include "cs_player.h"
	#include "ilagcompensationmanager.h"

	#include "terror/director.h"
	#include "doors.h"
	#include "basepropdoor.h"

#endif // CLIENT_DLL

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


IMPLEMENT_NETWORKCLASS_ALIASED( SurvivorFist, DT_SurvivorFist )

BEGIN_NETWORK_TABLE( CSurvivorFist, DT_SurvivorFist )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CSurvivorFist )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_survivorfist, CSurvivorFist );
PRECACHE_WEAPON_REGISTER( weapon_survivorfist );

#ifndef CLIENT_DLL
	BEGIN_DATADESC( CSurvivorFist )
	END_DATADESC()
#endif


//--------------------------------------------------------------------------------------------------
CSurvivorFist::CSurvivorFist()
{
}


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL
bool CSurvivorFist::ShouldDraw( void )
{
	return false;
}
#endif


//--------------------------------------------------------------------------------------------------
void CSurvivorFist::Spawn( void )
{
	Precache();

	m_iClip1 = -1;
	BaseClass::Spawn();
}


//--------------------------------------------------------------------------------------------------------
bool CSurvivorFist::Deploy( void )
{
	return BaseClass::Deploy();
}


//--------------------------------------------------------------------------------------------------------
bool CSurvivorFist::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	return BaseClass::Holster( pSwitchingTo );
}


//--------------------------------------------------------------------------------------------------------
bool CSurvivorFist::CanFidget( void )
{
	return false;
}


//--------------------------------------------------------------------------------------------------------
void CSurvivorFist::SecondaryAttack( void )
{
	BaseClass::SecondaryAttack();
}


//--------------------------------------------------------------------------------------------------------
void CSurvivorFist::PrimaryAttack( void )
{
	CTerrorPlayer *player = ToTerrorPlayer( GetPlayerOwner() );
	if (player == NULL)
		return;

	if ( HelpingHandPrimaryAttack() )
	{
		return;
	}

	SecondaryAttack();
}


//--------------------------------------------------------------------------------------------------
void CSurvivorFist::WeaponIdle( void )
{
}


//--------------------------------------------------------------------------------------------------------
bool CSurvivorFist::SendWeaponAnim( int iActivity )
{
	iActivity = TranslateViewmodelActivity( (Activity)iActivity );
	return BaseClass::SendWeaponAnim( iActivity );
}


//--------------------------------------------------------------------------------------------------------
Activity CSurvivorFist::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_IDLE:
		return ACT_VM_IDLE_BAREHAND;

	case ACT_VM_DEPLOY:
		return ACT_VM_DEPLOY_BAREHAND;
	case ACT_VM_DEPLOY_BAREHAND:
		return ACT_VM_DEPLOY_BAREHAND_LAYER;

	case ACT_VM_MELEE:
		return ACT_VM_MELEE_BAREHAND;
	case ACT_VM_MELEE_BAREHAND:
		return ACT_VM_MELEE_BAREHAND_LAYER;

	case ACT_VM_PRIMARYATTACK:
		return ACT_VM_PULLPIN_MOLOTOV;
	case ACT_VM_PULLPIN_MOLOTOV:
		return ACT_VM_PULLPIN_MOLOTOV_LAYER;

	case ACT_VM_HELPINGHAND_EXTEND:
		return ACT_VM_HELPINGHAND_EXTEND_BAREHAND;
	case ACT_VM_HELPINGHAND_EXTEND_BAREHAND:
		return ACT_VM_HELPINGHAND_EXTEND_BAREHAND_LAYER;
	case ACT_VM_HELPINGHAND_LOOP:
		return ACT_VM_HELPINGHAND_LOOP_BAREHAND;
	case ACT_VM_HELPINGHAND_LOOP_BAREHAND:
		return ACT_VM_HELPINGHAND_LOOP_BAREHAND_LAYER;
	case ACT_VM_HELPINGHAND_RETRACT:
		return ACT_VM_HELPINGHAND_RETRACT_BAREHAND;
	case ACT_VM_HELPINGHAND_RETRACT_BAREHAND:
		return ACT_VM_HELPINGHAND_RETRACT_BAREHAND_LAYER;

	case ACT_VM_ITEMPICKUP_EXTEND:
		return ACT_VM_ITEMPICKUP_EXTEND_BAREHAND;
	case ACT_VM_ITEMPICKUP_EXTEND_BAREHAND:
		return ACT_VM_ITEMPICKUP_EXTEND_BAREHAND_LAYER;
	case ACT_VM_ITEMPICKUP_LOOP:
		return ACT_VM_ITEMPICKUP_LOOP_BAREHAND;
	case ACT_VM_ITEMPICKUP_LOOP_BAREHAND:
		return ACT_VM_ITEMPICKUP_LOOP_BAREHAND_LAYER;
	case ACT_VM_ITEMPICKUP_RETRACT:
		return ACT_VM_ITEMPICKUP_RETRACT_BAREHAND;
	case ACT_VM_ITEMPICKUP_RETRACT_BAREHAND:
		return ACT_VM_ITEMPICKUP_RETRACT_BAREHAND_LAYER;
	}

	return BaseClass::TranslateViewmodelActivity( vmActivity );
}


//--------------------------------------------------------------------------------------------------------
Activity CSurvivorFist::WeaponTranslateMainActivity( Activity actDesired )
{
	switch( actDesired )
	{
	case ACT_IDLE:
		return ACT_IDLE_GREN;
	case ACT_WALK:
		return ACT_WALK_GREN;
	case ACT_RUN:
		return ACT_RUN_GREN;
	case ACT_CROUCHIDLE:
		return ACT_CROUCHIDLE_GREN;
	case ACT_RUN_CROUCH:
		return ACT_RUN_CROUCH_GREN;
	case ACT_IDLE_INJURED:
		return ACT_IDLE_INJURED_GREN;
	case ACT_WALK_INJURED:
		return ACT_WALK_INJURED_GREN;
	case ACT_RUN_INJURED:
		return ACT_RUN_INJURED_GREN;
	case ACT_IDLE_CALM:
		return ACT_IDLE_GREN;
	case ACT_WALK_CALM:
		return ACT_WALK_GREN;
	case ACT_RUN_CALM:
		return ACT_RUN_GREN;
	case ACT_RUN_PULLED:
		return ACT_TERROR_PULLED_RUN_RIFLE;
	case ACT_JUMP:
		return ACT_JUMP_ITEM;
	}

	return actDesired;
}


//--------------------------------------------------------------------------------------------------------
Activity CSurvivorFist::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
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
Activity CSurvivorFist::GetViewmodelMeleeActivity( void )
{
	return ACT_VM_MELEE;
}


//--------------------------------------------------------------------------------------------------------
Activity CSurvivorFist::GetDeployActivity( void )
{
	return ACT_VM_DEPLOY;
}


//--------------------------------------------------------------------------------------------------------
