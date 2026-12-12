// Pistol.cpp
// Pistol for Terror
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#ifdef GAME_DLL
#include "namedpoints.h"
#endif
#include "weapons/pistol.h"
#include "cs_gamerules.h"
#include "terrorshared.h"
#include "effect_dispatch_data.h"
#include "in_buttons.h"
#include "weaponactivities.h"
#include "tier0/vprof.h"
#include "ammodef.h"
#include "rumble_shared.h"

#ifdef GAME_DLL
#include "itemweaponspawn.h"
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------

IMPLEMENT_NETWORKCLASS_ALIASED( Pistol, DT_Pistol )

BEGIN_NETWORK_TABLE( CPistol, DT_Pistol )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
	BEGIN_PREDICTION_DATA( CPistol )
	END_PREDICTION_DATA()
#else
	BEGIN_DATADESC( CPistol )
	END_DATADESC()
#endif

LINK_ENTITY_TO_CLASS( weapon_pistol, CPistol );
PRECACHE_WEAPON_REGISTER( weapon_pistol );

acttable_t CPistol::m_acttable[] = 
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

IMPLEMENT_ACTTABLE( CPistol );

//--------------------------------------------------------------------------------------------------------
CPistol::CPistol() : BaseClass()
{
	m_inInitialPickup = false;
}


//--------------------------------------------------------------------------------------------------------
float CPistol::GetRateOfFire( void ) const
{
#ifdef GAME_DLL
	return Named::CTerrorGun_GetRateOfFire.Invoke( [&]() -> float
	{
#endif
	if ( IsDualWielding() )
	{
		CTerrorPlayer *player = GetPlayerOwner();
		if ( player && player->IsIncapacitated() )
		{
			return BaseClass::GetRateOfFire();
		}

		return (m_iClip1 > 0) ? 0.075 : 0.2;
	}
	else
	{
		return BaseClass::GetRateOfFire();
	}
#ifdef GAME_DLL
	}, this );
#endif
}


//--------------------------------------------------------------------------------------------------------
void CPistol::Precache( void )
{
	BaseClass::Precache();
	// TERROR: lock string tables to avoid an engine warning
#ifdef GAME_DLL
	bool oldLock = engine->LockNetworkStringTables( false );
#endif
	m_dualPlayerModelIndex = PrecacheModel( GetTerrorWeaponData().GetDualPlayerModel() );
	m_singleModelIndex = PrecacheModel( GetTerrorWeaponData().szWorldModel );
	// TODO: second pistol addon models
	//PrecacheModel( "models/weapons/w_eq_eholster_elite.mdl" );
	//PrecacheModel( "models/weapons/w_eq_eholster.mdl" );
#ifdef GAME_DLL
	engine->LockNetworkStringTables( oldLock );
#endif
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CPistol::Deploy( )
{
	MDLCACHE_CRITICAL_SECTION();

	// ask for a different player model
	return DefaultDeploy( (char*)GetViewModel(), (char *)GetPlayerModel(), GetDrawActivity(), (char*)GetAnimPrefix() );
}


//--------------------------------------------------------------------------------------------------------
const char *CPistol::GetWorldModel( void ) const
{
	return GetTerrorWeaponData().szWorldModel;				// "playermodel"
}

//--------------------------------------------------------------------------------------------------------
const char *CPistol::GetPlayerModel( void ) const
{
	if ( IsDualWielding() )
	{
		return GetTerrorWeaponData().GetDualPlayerModel();	// "playermodel_dual"
	}
	else
	{
		return GetTerrorWeaponData().szWorldModel;			// "playermodel"
	}
}

//--------------------------------------------------------------------------------------------------------
void CPistol::Drop(const Vector &vecVelocity)
{
	if ( IsDualWielding() )
	{
		// Drop another pistol
#ifdef GAME_DLL
		CBaseEntity *pEnt = CreateEntityByName( "weapon_pistol" );
		if ( pEnt )
		{
			pEnt->SetLocalOrigin( EyePosition() );// Use eyes, not origin, or if touch fails the item risks falling through the ground
			pEnt->AddSpawnFlags( SF_NORESPAWN );

#if 0
			// L4D2 shipped this way, but this creates a bug where a bot could
			// lock up when unable to pick up a pistol that they dropped earlier.
			// We need the owner of dropped weapons to be NULL!
			CBasePlayer *pOwner = GetPlayerOwner();
			if ( pOwner )
			{
				pEnt->SetOwnerEntity( pOwner );
			}
#else
			pEnt->SetOwnerEntity( NULL );
#endif
	
			DispatchSpawn( pEnt );

			IPhysicsObject *pObj = pEnt->VPhysicsGetObject();
			if ( pObj != NULL )
			{
				AngularImpulse	angImp( 200, 200, 200 );
				pObj->AddVelocity( &vecVelocity, &angImp );
			}
		}

		// Try to have the pistol absorbed by a pistol spawn
		for ( int i=0; i<TheWeaponSpawns.Count(); ++i )
		{
			CWeaponSpawn *weaponSpawn = TheWeaponSpawns[i];

			const int MaxRangeSq = 200 * 200;
			if ( weaponSpawn->WorldSpaceCenter().DistToSqr( WorldSpaceCenter() ) >= MaxRangeSq )
				continue;

			if ( weaponSpawn->GetWeaponID() != GetWeaponID() )
				continue;

			if ( weaponSpawn->AbsorbWeapon( dynamic_cast< CWeaponCSBase * >( pEnt ) ) )
				break;
		}

		RemoveSecondWeapon();

#endif // GAME_DLL
	}

	return BaseClass::Drop( vecVelocity );
}

#ifdef CLIENT_DLL
//--------------------------------------------------------------------------------------------------------
int CPistol::GetViewmodelTracerAttachmentIndex( void )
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
int CPistol::GetWorldModelIndex( void )
{
	if ( IsDualWielding() && GetPlayerOwner() )
	{
		return m_dualPlayerModelIndex;
	}
	else
	{
		return m_singleModelIndex;
	}
}
#endif

//--------------------------------------------------------------------------------------------------------
Activity CPistol::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_PRIMARYATTACK:
		return ACT_VM_PRIMARYATTACK_LAYER;
	}

	return BaseClass::TranslateViewmodelActivity( vmActivity );
}

//--------------------------------------------------------------------------------------------------------
Activity CPistol::WeaponTranslateMainActivity( Activity actDesired )
{
	if( IsDualWielding() )
	{
		switch( actDesired )
		{
		case ACT_IDLE:
			return ACT_IDLE_ELITES;
		case ACT_WALK:
			return ACT_WALK_ELITES;
		case ACT_RUN:
			return ACT_RUN_ELITES;
		case ACT_CROUCHIDLE:
			return ACT_CROUCHIDLE_ELITES;
		case ACT_RUN_CROUCH:
			return ACT_RUN_CROUCH_ELITES;
		case ACT_IDLE_INJURED:
			return ACT_IDLE_INJURED_ELITES;
		case ACT_WALK_INJURED:
			return ACT_WALK_INJURED_ELITES;
		case ACT_RUN_INJURED:
			return ACT_RUN_INJURED_ELITES;
		case ACT_IDLE_CALM:
			return ACT_IDLE_CALM_ELITES;
		case ACT_WALK_CALM:
			return ACT_WALK_CALM_ELITES;
		case ACT_RUN_CALM:
			return ACT_RUN_CALM_ELITES;
		case ACT_JUMP:
			return ACT_JUMP_DUAL_PISTOL;
		}
	}

	return BaseClass::WeaponTranslateMainActivity( actDesired );
}

//--------------------------------------------------------------------------------------------------------
Activity CPistol::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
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

	if( IsDualWielding() )
	{
		switch ( animEvent )
		{
		case PLAYERANIMEVENT_FIRE_GUN_PRIMARY:
			return ACT_PRIMARYATTACK_ELITES_R;

		default:
			return ACT_PRIMARYATTACK_ELITES_L;
		}
	}

	return ACT_PRIMARYATTACK_PISTOL;
}

//--------------------------------------------------------------------------------------------------------
Activity CPistol::GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	if( IsDualWielding() )
		return ACT_RELOAD_ELITES;

	return ACT_RELOAD_PISTOL;
}


//--------------------------------------------------------------------------------------------------------
Activity CPistol::GetWeaponDeployActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	if( IsDualWielding() )
		return ACT_DEPLOY_ELITES;

	return ACT_DEPLOY_PISTOL;
}

//--------------------------------------------------------------------------------------------------------
int CPistol::GetLayerForViewmodelActivity( Activity vmActivity ) const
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
bool CPistol::CanFidget( void )
{
	if ( IsDualWielding() )
		return false;

	return BaseClass::CanFidget();
}


//--------------------------------------------------------------------------------------------------------
int CPistol::GetRumbleEffect() const
{
	// Swap this over to the other motor so it matches sides
	if( IsDualWielding() && IsFiringOnRightSide() == false )
		return RUMBLE_L4D_PISTOL_LEFT;

	return BaseClass::GetRumbleEffect();
}

//--------------------------------------------------------------------------------------------------------
Activity CPistol::GetPrimaryAttackActivity( void ) const
{
	if ( IsDualWielding() )
	{
		if ( IsFiringOnRightSide() )
		{
			if ( Clip1() == 1 )
				return ACT_VM_DRYFIRE;
			else
				return ACT_VM_PRIMARYATTACK;
		}
		else
		{
			if ( Clip1() == 0 )
				return ACT_VM_DRYFIRE_LEFT;
			else
				return ACT_VM_SECONDARYATTACK;
		}
	}
	else
	{
		if ( Clip1() == 0 )
			return ACT_VM_DRYFIRE;
		else
			return ACT_VM_PRIMARYATTACK;
	}
}

//--------------------------------------------------------------------------------------------------------
void CPistol::PrimaryAttack( void )
{
	BaseClass::PrimaryAttack();

	if ( IsDualWielding() && Clip1() == 1 )
	{
		// play the right pistol slide back idle as soon as we're finished the attack anim
		m_flTimeWeaponIdle = gpGlobals->curtime + SequenceDuration() - 0.35f;	// hacks - start playing the idle before the attack anim blends out!
	}
}

//--------------------------------------------------------------------------------------------------------
Activity CPistol::GetReloadActivity( void ) const
{
	if ( ( IsDualWielding() && Clip1() <= 1 ) || Clip1() == 0 )
	{
		return ACT_VM_RELOAD_EMPTY;
	}

	return BaseClass::GetReloadActivity();
}

//--------------------------------------------------------------------------------------------------------
void CPistol::WeaponIdle()
{
	if ( !HasWeaponIdleTimeElapsed() )
		return;

	SetWeaponIdleTime( gpGlobals->curtime + GetCSWpnData().m_flIdleInterval );

	if ( IsDualWielding() && Clip1() == 1 )
	{
		SendWeaponAnim( ACT_VM_IDLE_LOWERED );
	}
	else
	{
		SendWeaponAnim( ACT_VM_IDLE );
	}
}