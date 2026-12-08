//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: "magnum" pistol weapon (Desert Eagle)
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "weapons/pistol_magnum.h"
#include "cs_gamerules.h"
#include "terrorshared.h"
#include "effect_dispatch_data.h"
#include "in_buttons.h"
#include "weaponactivities.h"
#include "tier0/vprof.h"
#include "ammodef.h"
#include "rumble_shared.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------

IMPLEMENT_NETWORKCLASS_ALIASED( MagnumPistol, DT_MagnumPistol )

BEGIN_NETWORK_TABLE( CMagnumPistol, DT_MagnumPistol )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
	BEGIN_PREDICTION_DATA( CMagnumPistol )
	END_PREDICTION_DATA()
#else
	BEGIN_DATADESC( CMagnumPistol )
	END_DATADESC()
#endif

LINK_ENTITY_TO_CLASS( weapon_pistol_magnum, CMagnumPistol );
PRECACHE_WEAPON_REGISTER( weapon_pistol_magnum );

acttable_t CMagnumPistol::m_acttable[] = 
{
	{ ACT_IDLE,								ACT_IDLE_PISTOL,				false },
	{ ACT_CROUCHIDLE,						ACT_CROUCHIDLE_PISTOL,			false },
	{ ACT_RUN_CROUCH,						ACT_RUN_CROUCH_PISTOL,			false },
	{ ACT_WALK,								ACT_WALK_PISTOL,				false },
	{ ACT_RUN,								ACT_RUN_PISTOL,					false },
	{ ACT_IDLE_INJURED,						ACT_IDLE_INJURED_PISTOL,		false },
	{ ACT_WALK_INJURED,						ACT_WALK_INJURED_PISTOL,		false },
	{ ACT_RUN_INJURED,						ACT_RUN_INJURED_PISTOL,			false },
	{ ACT_IDLE_CALM,						ACT_IDLE_CALM_PISTOL,			false },
	{ ACT_WALK_CALM,						ACT_WALK_CALM_PISTOL,			false },
	{ ACT_RUN_CALM,							ACT_RUN_CALM_PISTOL,			false },
	{ ACT_JUMP,								ACT_JUMP_PISTOL,				false },
};

IMPLEMENT_ACTTABLE( CMagnumPistol );

//--------------------------------------------------------------------------------------------------------
CMagnumPistol::CMagnumPistol() : BaseClass()
{
	m_inInitialPickup = false;
}

//--------------------------------------------------------------------------------------------------------
void CMagnumPistol::Precache( void )
{
	BaseClass::Precache();
	// TERROR: lock string tables to avoid an engine warning
#ifdef GAME_DLL
	bool oldLock = engine->LockNetworkStringTables( false );
#endif
	m_singleModelIndex = PrecacheModel( GetTerrorWeaponData().szWorldModel );
#ifdef GAME_DLL
	engine->LockNetworkStringTables( oldLock );
#endif
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CMagnumPistol::Deploy( )
{
	MDLCACHE_CRITICAL_SECTION();

	// ask for a different player model
	return DefaultDeploy( (char*)GetViewModel(), (char *)GetPlayerModel(), GetDrawActivity(), (char*)GetAnimPrefix() );
}


//--------------------------------------------------------------------------------------------------------
const char *CMagnumPistol::GetWorldModel( void ) const
{
	return GetTerrorWeaponData().szWorldModel;
}

//--------------------------------------------------------------------------------------------------------
const char *CMagnumPistol::GetPlayerModel( void ) const
{
	return GetTerrorWeaponData().szWorldModel;
}


#ifdef CLIENT_DLL
//--------------------------------------------------------------------------------------------------------
int CMagnumPistol::GetViewmodelTracerAttachmentIndex( void )
{
	CBasePlayer *pOwner = GetPlayerOwner();
	if ( !pOwner )
		return 1;

	CBaseViewModel *pViewModel = pOwner->GetViewModel( 0 );
	if ( pViewModel )
	{
		return pViewModel->GetMuzzleAttachment( IsDualWielding(), IsFiringOnRightSide() );
	}

	return 1;
}


//--------------------------------------------------------------------------------------------------------
int CMagnumPistol::GetWorldModelIndex( void )
{
	return m_singleModelIndex;
}
#endif

//--------------------------------------------------------------------------------------------------------
Activity CMagnumPistol::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_PRIMARYATTACK:
		return ACT_VM_PRIMARYATTACK_LAYER;
	}

	return BaseClass::TranslateViewmodelActivity( vmActivity );
}


//--------------------------------------------------------------------------------------------------------
Activity CMagnumPistol::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
		return BaseClass::GetWeaponFireActivity( animEvent, mainActivity );

	default:
		break;
	}

	return ACT_PRIMARYATTACK_PISTOL;
}

//--------------------------------------------------------------------------------------------------------
Activity CMagnumPistol::GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	return ACT_RELOAD_PISTOL;
}


//--------------------------------------------------------------------------------------------------------
Activity CMagnumPistol::GetWeaponDeployActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	return ACT_DEPLOY_PISTOL;
}

//--------------------------------------------------------------------------------------------------------
int CMagnumPistol::GetLayerForViewmodelActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_MELEE_LAYER:
		return VIEWMODEL_MELEE_LAYER;

	default:
		return VIEWMODEL_FIRE_LAYER;
	}
}


//--------------------------------------------------------------------------------------------------------
int CMagnumPistol::GetRumbleEffect() const
{
	if( IsDualWielding() && IsFiringOnRightSide() == false )
		return RUMBLE_L4D_PISTOL_LEFT;

	return BaseClass::GetRumbleEffect();
}

//--------------------------------------------------------------------------------------------------------
Activity CMagnumPistol::GetPrimaryAttackActivity( void ) const
{
	if ( Clip1() == 0 )
		return ACT_VM_DRYFIRE;
	else
		return ACT_VM_PRIMARYATTACK;
}


//--------------------------------------------------------------------------------------------------------
Activity CMagnumPistol::GetReloadActivity( void ) const
{
	if ( ( IsDualWielding() && Clip1() <= 1 ) || Clip1() == 0 )
	{
		return ACT_VM_RELOAD_EMPTY;
	}

	return BaseClass::GetReloadActivity();
}

//--------------------------------------------------------------------------------------------------------
void CMagnumPistol::WeaponIdle()
{
	if ( !HasWeaponIdleTimeElapsed() )
		return;

	SetWeaponIdleTime( gpGlobals->curtime + GetCSWpnData().m_flIdleInterval );

	SendWeaponAnim( ACT_VM_IDLE );
}