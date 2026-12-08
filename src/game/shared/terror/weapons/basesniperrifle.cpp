//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: l4d2 base sniper rifle
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "basesniperrifle.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------

IMPLEMENT_NETWORKCLASS_ALIASED( BaseSniperRifle, DT_BaseSniperRifle )

BEGIN_NETWORK_TABLE( CBaseSniperRifle, DT_BaseSniperRifle )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CBaseSniperRifle )
END_PREDICTION_DATA()
#else
BEGIN_DATADESC( CBaseSniperRifle )
END_DATADESC()
#endif


acttable_t CBaseSniperRifle::m_acttable[] = 
{
	{ ACT_IDLE,								ACT_IDLE_SNIPER,				false },
	{ ACT_CROUCHIDLE,						ACT_CROUCHIDLE_SNIPER,			false },
	{ ACT_RUN,								ACT_RUN_SNIPER,					false },
	{ ACT_IDLE_INJURED,						ACT_IDLE_INJURED_SNIPER,		false },
	{ ACT_RUN_CROUCH,						ACT_RUN_CROUCH_SNIPER,			false },
	{ ACT_WALK,								ACT_WALK_SNIPER,				false },
	{ ACT_WALK_INJURED,						ACT_WALK_INJURED_SNIPER,		false },
	{ ACT_RUN_INJURED,						ACT_RUN_INJURED_SNIPER,			false },
	{ ACT_IDLE_CALM,						ACT_IDLE_CALM_SNIPER,			false },
	{ ACT_WALK_CALM,						ACT_WALK_CALM_SNIPER,			false },
	{ ACT_RUN_CALM,							ACT_RUN_CALM_SNIPER,			false },
	{ ACT_JUMP,								ACT_JUMP_RIFLE,					false },
};

IMPLEMENT_ACTTABLE( CBaseSniperRifle );

//--------------------------------------------------------------------------------------------------------
float CBaseSniperRifle::GetMaxMovementSpread ( void ) const
{
	if ( IsOwnerZoomed() )
		return 0.0f;

	return BaseClass::GetMaxMovementSpread();
}


//--------------------------------------------------------------------------------------------------------
float CBaseSniperRifle::GetMinStandingSpread ( void ) const
{
	if ( IsOwnerZoomed() )
		return 0.0f;

	return BaseClass::GetMinStandingSpread();
}


//--------------------------------------------------------------------------------------------------------
float CBaseSniperRifle::GetMinDuckingSpread ( void ) const
{
	if ( IsOwnerZoomed() )
		return 0.0f;

	return BaseClass::GetMinDuckingSpread();
}


//--------------------------------------------------------------------------------------------------------
Activity CBaseSniperRifle::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_IDLE:
		return ACT_VM_IDLE_SNIPER;

	case ACT_VM_DEPLOY:
		return ACT_VM_DEPLOY_SNIPER;
	case ACT_VM_DEPLOY_SNIPER:
		return ACT_VM_DEPLOY_SNIPER_LAYER;

	case ACT_VM_PRIMARYATTACK:
		return ACT_VM_PRIMARYATTACK_SNIPER;
	case ACT_VM_PRIMARYATTACK_SNIPER:
		return ACT_VM_SHOOT_SNIPER_LAYER;

	case ACT_VM_RELOAD:
		return ACT_VM_RELOAD_SNIPER;
	case ACT_VM_RELOAD_SNIPER:
		return ACT_VM_RELOAD_SNIPER_LAYER;

	case ACT_VM_RELOAD_CLIPOUT:
		return ACT_VM_RELOAD_CLIPOUT_SNIPER;
	case ACT_VM_RELOAD_CLIPOUT_SNIPER:
		return ACT_VM_RELOAD_CLIPOUT_SNIPER_LAYER;

	case ACT_VM_PICKUP:
		return ACT_VM_PICKUP_SNIPER;
	case ACT_VM_PICKUP_SNIPER:
		return ACT_VM_PICKUP_SNIPER_LAYER;

	case ACT_VM_PICKUP_CLIPIN:
		return ACT_VM_PICKUP_CLIPIN_SNIPER;
	case ACT_VM_PICKUP_CLIPIN_SNIPER:
		return ACT_VM_PICKUP_CLIPIN_SNIPER_LAYER;

	case ACT_VM_PICKUP_CHARGING:
		return ACT_VM_PICKUP_CHARGING_SNIPER;
	case ACT_VM_PICKUP_CHARGING_SNIPER:
		return ACT_VM_PICKUP_CHARGING_SNIPER_LAYER;

	case ACT_VM_RELOAD_EMPTY:
		return ACT_VM_RELOAD_EMPTY_SNIPER;
	case ACT_VM_RELOAD_EMPTY_SNIPER:
		return ACT_VM_RELOAD_EMPTY_SNIPER_LAYER;

	case ACT_VM_RELOAD_EMPTY_CLIPOUT:
		return ACT_VM_RELOAD_EMPTY_CLIPOUT_SNIPER;
	case ACT_VM_RELOAD_EMPTY_CLIPOUT_SNIPER:
		return ACT_VM_RELOAD_EMPTY_CLIPOUT_SNIPER_LAYER;

	case ACT_VM_RELOAD_EMPTY_CLIPIN:
		return ACT_VM_RELOAD_EMPTY_CLIPIN_SNIPER;
	case ACT_VM_RELOAD_EMPTY_CLIPIN_SNIPER:
		return ACT_VM_RELOAD_EMPTY_CLIPIN_SNIPER_LAYER;

	case ACT_VM_MELEE:
		return ACT_VM_MELEE_SNIPER;
	case ACT_VM_MELEE_SNIPER:
		return ACT_VM_MELEE_SNIPER_LAYER;

	case ACT_VM_HELPINGHAND_EXTEND:
		return ACT_VM_HELPINGHAND_EXTEND_SNIPER;
	case ACT_VM_HELPINGHAND_EXTEND_SNIPER:
		return ACT_VM_HELPINGHAND_EXTEND_SNIPER_LAYER;
	case ACT_VM_HELPINGHAND_LOOP:
		return ACT_VM_HELPINGHAND_LOOP_SNIPER;
	case ACT_VM_HELPINGHAND_LOOP_SNIPER:
		return ACT_VM_HELPINGHAND_LOOP_SNIPER_LAYER;
	case ACT_VM_HELPINGHAND_RETRACT:
		return ACT_VM_HELPINGHAND_RETRACT_SNIPER;
	case ACT_VM_HELPINGHAND_RETRACT_SNIPER:
		return ACT_VM_HELPINGHAND_RETRACT_SNIPER_LAYER;

	case ACT_VM_ITEMPICKUP_EXTEND:
		return ACT_VM_ITEMPICKUP_EXTEND_SNIPER;
	case ACT_VM_ITEMPICKUP_EXTEND_SNIPER:
		return ACT_VM_ITEMPICKUP_EXTEND_SNIPER_LAYER;
	case ACT_VM_ITEMPICKUP_LOOP:
		return ACT_VM_ITEMPICKUP_LOOP_SNIPER;
	case ACT_VM_ITEMPICKUP_LOOP_SNIPER:
		return ACT_VM_ITEMPICKUP_LOOP_SNIPER_LAYER;
	case ACT_VM_ITEMPICKUP_RETRACT:
		return ACT_VM_ITEMPICKUP_RETRACT_SNIPER;
	case ACT_VM_ITEMPICKUP_RETRACT_SNIPER:
		return ACT_VM_ITEMPICKUP_RETRACT_SNIPER_LAYER;

	case ACT_VM_FIDGET_LAYER:
		return ACT_VM_FIDGET_SNIPER_LAYER;
	}

	return BaseClass::TranslateViewmodelActivity( vmActivity );
}


//--------------------------------------------------------------------------------------------------------
Activity CBaseSniperRifle::WeaponTranslateMainActivity( Activity actDesired )
{
	if ( IsOwnerZoomed() )
	{
		switch( actDesired )
		{
		case ACT_IDLE:
			return ACT_IDLE_SNIPER_ZOOMED;
		case ACT_RUN:
			return ACT_WALK_SNIPER;
		case ACT_CROUCHIDLE:
			return ACT_CROUCHIDLE_SNIPER_ZOOMED;
		case ACT_IDLE_INJURED:
			return ACT_IDLE_INJURED_SNIPER_ZOOMED;
		}
	}

	return BaseClass::WeaponTranslateMainActivity( actDesired );
}

//--------------------------------------------------------------------------------------------------------
Activity CBaseSniperRifle::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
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
Activity CBaseSniperRifle::GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	return ACT_RELOAD_RIFLE;
}

//--------------------------------------------------------------------------------------------------------
int CBaseSniperRifle::GetLayerForViewmodelActivity( Activity vmActivity ) const
{
	if ( vmActivity == ACT_VM_MELEE_LAYER )
	{
		return VIEWMODEL_MELEE_LAYER;
	}
	return VIEWMODEL_FIRE_LAYER;
}


//--------------------------------------------------------------------------------------------------------
bool CBaseSniperRifle::CanFidget( void )
{
	if ( IsOwnerZoomed() )
		return false;

	return BaseClass::CanFidget();
}

//--------------------------------------------------------------------------------------------------------
float CBaseSniperRifle::GetMaxAutoAimDeflection()
{
	if( IsOwnerZoomed() )
		return 0.9999f;

	return BaseClass::GetMaxAutoAimDeflection();
}