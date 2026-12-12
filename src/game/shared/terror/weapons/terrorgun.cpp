// TerrorGun.cpp
// Base weapon gun for Terror
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#ifdef GAME_DLL
#include "serverhooks.h"
static ServerHooks::CNamedPoint s_CTerrorGun_Reload( "CTerrorGun::Reload",
	ServerHooks::Type::Entity, ServerHooks::Type::Bool );
#endif
#include "weapons/terrorgun.h"
#include "cs_gamerules.h"
#include "terrorshared.h"
#include "effect_dispatch_data.h"
#include "in_buttons.h"
#include "tier0/vprof.h"
#include "fx_cs_shared.h"
#include "terrorplayeranimstate.h"
#include "datacache/imdlcache.h"
#include "bullet.h"
#include "terrorammodef.h"
#include "eventlist.h"
#include "activitylist.h"
#include "fmtstr.h"
#include "rumble_shared.h"

#ifdef CLIENT_DLL
	#include "prediction.h"
	#include "c_rumble.h"
#else
	#include "te_effect_dispatch.h"
#endif

// NOTE: This has to be the last file included!
#ifdef GAME_DLL
#include "entitypoints.h"
#endif
#include "tier0/memdbgon.h"


extern ConVar SurvivorIncapacitatedCycleTime;
extern ConVar SurvivorIncapacitatedAccuracyPenalty;
extern ConVar TongueVictimAccuracyPenalty;
ConVar ZombieGunKick( "z_gun_kick", "0", FCVAR_REPLICATED | FCVAR_CHEAT, "Firing a gun can knock the player's view this amount of the current spread" );
ConVar ZombieGunHorizPunch( "z_gun_horiz_punch", "0", FCVAR_REPLICATED | FCVAR_CHEAT, "Toggles horizontal punchangles for guns" );
ConVar ZombieGunVerticalPunch( "z_gun_vertical_punch", "1", FCVAR_REPLICATED | FCVAR_CHEAT, "Toggles vertical punchangles for guns" );
ConVar GunDebugPlayerIndex( "z_gun_debug_player_index", "0", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar SurvivorAccuracyUpgradeFactor( "survivor_accuracy_upgrade_factor", "0.5", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar upgrade_laser_sight_spread_factor( "upgrade_laser_sight_spread_factor", "0.4", FCVAR_REPLICATED | FCVAR_CHEAT );

//--------------------------------------------------------------------------------------------------------

IMPLEMENT_NETWORKCLASS_ALIASED( TerrorGun, DT_TerrorGun )

BEGIN_NETWORK_TABLE( CTerrorGun, DT_TerrorGun )
#ifdef CLIENT_DLL
	RecvPropBool( RECVINFO( m_isDualWielding ) ),
	RecvPropBool( RECVINFO( m_hasDualWeapons ) ),
	RecvPropInt( RECVINFO( m_upgradeBitVec ) ),
	RecvPropBool( RECVINFO( m_reloadFromEmpty ) ),
	RecvPropBool( RECVINFO( m_inInitialPickup ) ),
	RecvPropInt( RECVINFO( m_partialReloadStage ) ),
#else
	SendPropBool( SENDINFO( m_isDualWielding ) ),
	SendPropBool( SENDINFO( m_hasDualWeapons ) ),
	SendPropInt( SENDINFO( m_upgradeBitVec ) ),
	SendPropBool( SENDINFO( m_reloadFromEmpty ) ),
	SendPropBool( SENDINFO( m_inInitialPickup ) ),
	SendPropInt( SENDINFO( m_partialReloadStage ), 3, SPROP_UNSIGNED ),
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
	BEGIN_PREDICTION_DATA( CTerrorGun )
		DEFINE_PRED_FIELD( m_isDualWielding, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
		DEFINE_PRED_FIELD( m_hasDualWeapons, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
		DEFINE_PRED_FIELD( m_reloadFromEmpty, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
		DEFINE_PRED_FIELD( m_inInitialPickup, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
		DEFINE_PRED_FIELD( m_partialReloadStage, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	END_PREDICTION_DATA()
#else
	BEGIN_DATADESC( CTerrorGun )
	END_DATADESC()
#endif


//--------------------------------------------------------------------------------------------------------
CTerrorGun::CTerrorGun()
{
	m_bReloadsSingly = false;
	m_inInitialPickup = false;
}

//--------------------------------------------------------------------------------------------------------
CTerrorGun::~CTerrorGun()
{
}

#ifdef CLIENT_DLL
//-----------------------------------------------------------------------------
// Purpose: Detect when we pick up a second weapon
//-----------------------------------------------------------------------------
void CTerrorGun::PreDataUpdate( DataUpdateType_t updateType )
{
	m_bOldDualWielding = m_isDualWielding;

	BaseClass::PreDataUpdate( updateType );
}

static int g_WeaponPickupEvent = 0;
void CTerrorGun::PostDataUpdate( DataUpdateType_t updateType )
{
	if ( m_bOldDualWielding != m_isDualWielding && m_isDualWielding == true )
	{
		C_BasePlayer *pPlayer = GetPlayerOwner();

		if ( pPlayer && C_BasePlayer::IsLocalPlayer( pPlayer ) )
		{
			ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( pPlayer );

			IGameEvent *event = gameeventmanager->CreateEvent( "weapon_pickup", false, &g_WeaponPickupEvent );
			if ( event )
			{
				event->SetInt( "context", engine->GetActiveSplitScreenPlayerSlot() );
				event->SetInt( "weaponid", GetWeaponID() );
				event->SetInt( "weaponslot", GetSlot() );
				event->SetInt( "dropped_by_infected", GetDroppedByInfectedGender() );
				SetDroppedByInfected( false );
				gameeventmanager->FireEventClientSide( event );
			}
		}		
	}

	BaseClass::PostDataUpdate( updateType );
}
#endif

//--------------------------------------------------------------------------------------------------------
CTerrorGun *CTerrorGun::GetTerrorGun()
{ 
	return this; 
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGun::Spawn( void )
{
	m_isDualWielding = false;
	m_hasDualWeapons = false;
	m_bReloadsSingly = IsSingleReload();
	m_currentSpread = 0.0f;
	m_partialReloadStage = PARTIAL_RELOAD_NOT_STARTED;
	m_reloadFromEmpty = false;
#ifdef GAME_DLL
	m_holsteredAmmo = 0;
#endif

	BaseClass::Spawn();

	if ( m_inInitialPickup )
	{
		m_iClip1 = 0;
	}

	m_upgradeBitVec.GetForModify().ClearAll();
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorGun::Deploy( void )
{
	if ( !CanDeploy() )
		return false;

	m_currentSpread = 0.0f;
	CTerrorPlayer *owner = GetPlayerOwner();
	if ( !owner )
	{
		return false;
	}

#ifdef GAME_DLL
	if ( m_hasDualWeapons )
	{
		m_isDualWielding = owner->CanDualWield();

		if ( m_iClip1 > GetMaxClip1() )
		{
			m_holsteredAmmo = m_iClip1 / 2;
			m_iClip1 -= m_holsteredAmmo;
		}
		else if ( m_holsteredAmmo > 0 && m_iClip1 + m_holsteredAmmo <= GetMaxClip1() )
		{
			m_iClip1 += m_holsteredAmmo;
			m_holsteredAmmo = 0;
		}
	}
#endif

	if ( BaseClass::Deploy() )
	{
		if ( m_inInitialPickup && m_partialReloadStage == PARTIAL_RELOAD_NOT_STARTED )
		{
#ifdef GAME_DLL
			owner->GiveAmmo( GetMaxClip1(), GetPrimaryAmmoType() );
#endif
			MDLCACHE_CRITICAL_SECTION();
			Reload();
		}
		return true;
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorGun::Holster( CBaseCombatWeapon *pSwitchingTo )
{
#ifdef GAME_DLL
	if ( m_hasDualWeapons )
	{
		m_isDualWielding = true;
	}
#endif

#ifdef CLIENT_DLL
	// Since we might switch from a gun to the medkit, e.g., wipe this timer since otherwise we'll try and 
	// use the attachment pt index from the gun to lookup on the medkit for the muzzle flash smoke and cause an assert
	m_timeSinceLastMuzzleFlash.Invalidate();

	// Destroy particle systems - world and view model.
	if ( ParticleProp() )
	{
		ParticleProp()->StopEmissionAndDestroyImmediately();
	}

	if ( GetPlayerOwner() )
	{
		C_BaseViewModel *pViewModel = GetPlayerOwner()->GetViewModel( m_nViewModelIndex );
		if ( pViewModel && pViewModel->ParticleProp() )
		{
			pViewModel->ParticleProp()->StopEmissionAndDestroyImmediately();
		}
	}
#endif

	return BaseClass::Holster( pSwitchingTo );
}



//--------------------------------------------------------------------------------------------------------
float CTerrorGun::GetRateOfFire( void ) const
{
	CTerrorPlayer *player = GetPlayerOwner();
	if ( player && player->IsIncapacitated() )
	{
		return SurvivorIncapacitatedCycleTime.GetFloat();
	}

	// If it's the last bullet, delay the reload for a little bit so the anim can finish
	return (m_iClip1 > 0) ? GetCSWpnData().m_flCycleTime : GetCSWpnData().m_flCycleTime * 1.5f;
}


//--------------------------------------------------------------------------------------------------------
void DebugFireFailure( CTerrorPlayer *player, const char *msg )
{
	if ( GunDebugPlayerIndex.GetInt() == player->entindex() )
	{
		// Edge-triggered
		if ( !(player->m_afButtonPressed & IN_ATTACK) )
		{
			return;
		}

		CFmtStrN< 128 > str;

		str.sprintf( "%s can't attack - %s\n", player->GetDLLType(), msg );
		UTIL_MessageText( player, str.Access() );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGun::PrimaryAttack( void )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
		return;

	if ( !player->CanAttack() )
	{
		DebugFireFailure( player, "!player->CanAttack()" );
		return;
	}

	// holstered weapon...
	if ( !IsWeaponVisible() )
	{
		DebugFireFailure( player, "!IsWeaponVisible()" );
		return;
	}

	if ( HelpingHandPrimaryAttack() )
	{
		return;
	}

	FireBullet();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGun::SetNextAttackTimes( float delay )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if ( player )
	{
		player->m_flNextAttack = gpGlobals->curtime + delay;
	}
	m_flNextPrimaryAttack = gpGlobals->curtime + delay;
	m_flNextSecondaryAttack = gpGlobals->curtime + delay;
	SetWeaponIdleTime( gpGlobals->curtime + delay );
}


//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
void CTerrorGun::UpdateDualWield( void )
{
	if ( !HasDualWeapons() )
		return;

	if ( m_bInReload || m_flNextPrimaryAttack > gpGlobals->curtime )
		return;

	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
		return;

	if ( player->GetActiveWeapon() != this )
		return;

	if ( IsDualWielding() && !player->CanDualWield() )
	{
		// Holster one weapon
		m_isDualWielding = false;

		if ( m_iClip1 > GetMaxClip1() )
		{
			m_holsteredAmmo = m_iClip1 / 2;
			m_iClip1 -= m_holsteredAmmo;
		}
	}
	else if ( !IsDualWielding() && player->CanDualWield() )
	{
		// Unholster the second weapon
		m_isDualWielding = true;

		if ( m_holsteredAmmo > 0 && m_iClip1 + m_holsteredAmmo <= GetMaxClip1() )
		{
			m_iClip1 += m_holsteredAmmo;
			m_holsteredAmmo = 0;
		}
	}
	else
	{
		return;	// no change
	}

	SetViewModel();
	SetModel( GetViewModel() );
	SendWeaponAnim( GetDeployActivity() );	// redeploy to the correct number of guns
}
#endif


//--------------------------------------------------------------------------------------------------------
#ifndef CLIENT_DLL
bool CTerrorGun::EquipSecondWeapon( void )
{
	if ( HasDualWeapons() )
		return false;

	if ( m_bInReload )
		return false;

	m_isDualWielding = true;
	m_hasDualWeapons = true;

	CTerrorPlayer *player = GetPlayerOwner();
	if ( player && player->GetActiveWeapon() == this )
	{
		SetViewModel();
	}

	SetModel( GetViewModel() );

	m_inInitialPickup = false;
	m_iClip1 = GetMaxClip1();


	if ( player )
	{
		if ( player->GetActiveWeapon() == this )
		{
			if ( m_inInitialPickup )
			{
				Reload();
			}
		}
		else
		{
			if ( player->GetActiveWeapon() )
			{
				player->GetActiveWeapon()->Holster();
			}
			player->SetActiveWeapon( this );
			Deploy();
		}

		// Play the pickup sound for 1st-person observers
		CSingleUserRecipientFilter filter( player );
		for ( int i=0; i<gpGlobals->maxClients; ++i )
		{
			CBasePlayer *observingPlayer = UTIL_PlayerByIndex(i+1);
			if ( observingPlayer && !observingPlayer->IsAlive() && observingPlayer->GetObserverMode() == OBS_MODE_IN_EYE && observingPlayer->GetObserverTarget() == player )
			{
				filter.AddRecipient( observingPlayer );
			}
		}
		if ( filter.GetRecipientCount() )
		{
			CBaseEntity::EmitSound( filter, player->entindex(), "Player.PickupWeapon" );
		}
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorGun::RemoveSecondWeapon( void )
{
	if ( !HasDualWeapons() )
		return false;

	if ( m_bInReload || m_flNextPrimaryAttack > gpGlobals->curtime )
		return false;

	m_isDualWielding = false;
	m_hasDualWeapons = false;
	SetViewModel();
	SetModel( GetViewModel() );
	SendWeaponAnim( GetDrawActivity() );	// redeploy to the correct number of guns

	const float delay = 1.0f;
	SetNextAttackTimes( delay );

	m_iClip1 = m_iClip1 / 2;

	return true;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGun::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
#ifdef GAME_DLL
	auto original = [&]() -> void
	{
#endif
	CTerrorPlayer *player = ToTerrorPlayer( pActivator );

	if ( !player )
		return;

	if ( !player->Weapon_CanUse( this ) )
		return;

	if ( CanBeDualWielded() )
	{
		CTerrorGun *heldGun = ToTerrorGun( player->GetCSWeapon( GetWeaponID() ) );
		if ( heldGun && !heldGun->HasDualWeapons() )
		{
			if ( heldGun->EquipSecondWeapon() )
			{
				// Gun was equipped, remove it
				UTIL_Remove( this );
			}
			return;
		}
	}

	player->Weapon_Equip( this );

	int iExtraAmmo = GetExtraAmmoCount();

	if( iExtraAmmo )
	{
		//Find out the index of the ammo
		int iAmmoIndex = GetPrimaryAmmoType();

		if( iAmmoIndex != -1 )
		{
			//Remove the extra ammo from the weapon
			SetExtraAmmoCount(0);

			//Give it to the player
			int maxAmmo = GetAmmoDef()->MaxCarry( GetPrimaryAmmoType(), player ) + GetMaxClip1() - m_iClip1;
			if ( maxAmmo >= 0 )
			{
				int playerAmmo = player->GetAmmoCount( GetPrimaryAmmoType() );
				player->SetAmmoCount( MIN( maxAmmo, playerAmmo + iExtraAmmo ), iAmmoIndex );
			}
		}
	}
#ifdef GAME_DLL
	};
	ServerHooks::EntityCall( g_ServerGamePoints.m_Entities.m_Use, { this, pActivator, pCaller, useType, 0, value }, original );
#endif
}
#endif


//--------------------------------------------------------------------------------------------------------
int CTerrorGun::GetMaxClip1( void ) const
{
	int maxClip1 = BaseClass::GetMaxClip1();

	if ( m_isDualWielding )
	{
		maxClip1 *= 2;
	}

	/*
	if ( HasUpgrade( UPGRADE_WEAPON_AMMO_CAPACITY ) )
	{
		maxClip1 = (int)( (float)maxClip1 * 1.25f );
	}*/	

	return maxClip1;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorGun::CanZoom( void ) const
{
	return false;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGun::ItemPostFrame( void )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if ( player )
	{
		if ( CanZoom() && (player->m_afButtonPressed & IN_ZOOM) != 0 )
		{
			if ( !player->GetUseEntity() )
			{
				CycleZoom();
			}
		}

		UpdateSpread();
	}

	BaseClass::ItemPostFrame();

#ifdef GAME_DLL
	if ( ShouldUnzoom() )
	{
		UnZoom();
	}

	UpdateDualWield();
#endif
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGun::ItemBusyFrame( void )
{
	UpdateSpread();

	BaseClass::ItemBusyFrame();

	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if (!pOwner)
		return;

#ifdef GAME_DLL
	if ( ShouldUnzoom() )
	{
		UnZoom();
	}

	UpdateDualWield();
#endif
}

#define TERROR_ZOOM_LEVEL 30

//--------------------------------------------------------------------------------------------------------
// Only called from guns that reload entire clips - shotguns have a separate Reload
bool CTerrorGun::Reload( void )
{
#ifdef GAME_DLL
	return s_CTerrorGun_Reload.Invoke( [&]() -> bool
	{
#endif
#ifdef GAME_DLL
	auto original = [&]() -> bool
	{
#endif
	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
		return false;

	const float QueuedReloadDuration = 1.0f;
	if ( player->IsRevivingSomeone() || player->IsPerformingAction() )
	{
		m_reloadQueuedStartTime = gpGlobals->curtime + QueuedReloadDuration;
		return false;
	}

	if ( m_flNextPrimaryAttack > gpGlobals->curtime && !m_inInitialPickup )
	{
		m_reloadQueuedStartTime = gpGlobals->curtime + QueuedReloadDuration;
		return false;
	}

	bool ret = BaseClass::Reload();
	m_flNextSecondaryAttack = gpGlobals->curtime;
	m_flReloadCancelTime = gpGlobals->curtime;
	if ( ret )
	{
		m_reloadQueuedStartTime = 0.0f;

#ifndef CLIENT_DLL
		// Setting FOV to zero means to go back to the default client-side FOV.
		if ( player->GetFOV() == GetZoomLevel() )
		{
			player->SetFOV( player, 0, 0.1f );
		}
#endif

		// Move m_iClip1 into player->GetAmmoCount( m_iPrimaryAmmoType ) first,
		// so we always have to finish a reload before firing again
		int curCount = player->GetAmmoCount( m_iPrimaryAmmoType );
		if ( curCount != 999 )
		{
			player->SetAmmoCount( curCount + m_iClip1, m_iPrimaryAmmoType );
			m_iClip1 = 0;
		}

#ifndef CLIENT_DLL
		player->OnReloadStart( m_bReloadsSingly, m_iClip1, m_partialReloadStage != PARTIAL_RELOAD_NOT_STARTED );
		SendReloadEvents();
#endif
	}
	else
	{
		m_reloadQueuedStartTime = gpGlobals->curtime + QueuedReloadDuration;
		return false;
	}

	return ret;
#ifdef GAME_DLL
	};
	ServerHooks::CEntityEvent event{ this };
	return g_ServerGamePoints.m_Entities.m_Reload.Invoke( original, event ) != 0;
#endif
#ifdef GAME_DLL
	}, this );
#endif
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGun::FinishReload( void )
{
	BaseClass::FinishReload();

	m_partialReloadStage = PARTIAL_RELOAD_NOT_STARTED;
	m_inInitialPickup = false;
	m_reloadFromEmpty = false;

#ifndef CLIENT_DLL
	CTerrorPlayer *player = GetPlayerOwner();
	if ( player )
	{
		player->OnReloadEnd();
	}
#endif
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGun::AbortReload( void )
{
	BaseClass::AbortReload();

	SendWeaponAnim( ACT_VM_IDLE );
	CTerrorPlayer *player = GetPlayerOwner();
	if ( player )
	{
		player->DoAnimationEvent( PLAYERANIMEVENT_RELOAD_END );
	}
}


//--------------------------------------------------------------------------------------------------------
void PlayReloadSoundEffects( CTerrorPlayer *owner, int iActivity, CTerrorGun *gun, WeaponSound_t sound )
{
#ifdef GAME_DLL
	// Send a message to any clients that have this entity to play the reload.
	CPASFilter filter( owner->GetAbsOrigin() );
	filter.RemoveRecipient( owner );

	// Only send to non-in-eye specs!
	for( int i=1; i <= gpGlobals->maxClients; ++i )
	{
		CBasePlayer *observer = UTIL_PlayerByIndex( i );
		if ( !observer || observer == owner )
			continue;

		if( observer->GetObserverTarget() != owner )
			continue;

		if ( observer->GetObserverMode() == OBS_MODE_IN_EYE )
		{
			filter.RemoveRecipient( observer );
		}
	}

	//DevMsg( "%f: Reload sound for activity %s\n", gpGlobals->curtime, ActivityList_NameForIndex( iActivity ) );
	gun->EmitSound( filter, gun->entindex(), gun->GetCSWpnData().aShootSounds[sound] );
#endif
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorGun::SendWeaponAnim( int iActivity )
{
	Activity originalActivity = (Activity)iActivity;
	iActivity = TranslateViewmodelActivity( (Activity)iActivity );

	CTerrorPlayer *player = GetPlayerOwner();
	if ( player )
	{
		switch ( originalActivity )
		{
		case ACT_VM_DEPLOY:
			if ( m_inInitialPickup )
			{
				switch ( m_partialReloadStage )
				{
				case PARTIAL_RELOAD_CLIPIN:
				case PARTIAL_RELOAD_CHARGING:
				case PARTIAL_RELOAD_FASSIST:
					// deploy will play first, and then we'll finish our partial reload.
					break;
				default:
					player->DoAnimationEvent( PLAYERANIMEVENT_RELOAD );
					iActivity = TranslateViewmodelActivity( ACT_VM_PICKUP );
					PlayReloadSoundEffects( player, iActivity, this, IsDualWielding() ? RELOAD_DUAL : RELOAD );
					break;
				}
			}
			break;
		case ACT_VM_RELOAD:
			if ( m_bReloadsSingly )
			{
				// The shotgun handles this individually now, and we really don't want to be doing a loop
				// anim anyways because we may stomp over a start event.
				//player->DoAnimationEvent( PLAYERANIMEVENT_RELOAD_LOOP );
			}
			else
			{
				player->DoAnimationEvent( PLAYERANIMEVENT_RELOAD );
				iActivity = TranslateViewmodelActivity( ACT_VM_RELOAD );
				PlayReloadSoundEffects( player, iActivity, this, IsDualWielding() ? RELOAD_DUAL : RELOAD );
			}
			break;
		}

		if ( iActivity != ACT_VM_IDLE && GunDebugPlayerIndex.GetInt() == player->entindex() )
		{
			const char *activityName = ActivityList_NameForIndex( iActivity );
			int sequence = SelectWeightedSequence( (Activity)iActivity );
			if ( sequence < 0 )
			{
				if ( !V_stristr( activityName, "holster" ) )
				{
					DevWarning( "%s %s %s SendWeaponAnim(missing %s) @ %f!\n", GetDLLType(), player->GetPlayerName(), WeaponIDToAlias( GetWeaponID() ), activityName, gpGlobals->curtime );
				}
			}
			else
			{
				if ( !V_stristr( activityName, "idle" ) )
				{
					DevMsg( "%s %s %s SendWeaponAnim(%s) @ %f\n", GetDLLType(), player->GetPlayerName(), WeaponIDToAlias( GetWeaponID() ), activityName, gpGlobals->curtime );
				}
			}
		}
	}

	return BaseClass::SendWeaponAnim( iActivity );
}


//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
void CTerrorGun::Operator_HandleAnimEvent( animevent_t *pEvent, CBaseCombatCharacter *pOperator )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if (!player)
	{
		return;
	}

	BaseClass::Operator_HandleAnimEvent( pEvent, pOperator );
}

static int g_WeaponFireEvent = 0;
static int g_WeaponFireOnEmptyEvent = 0;
static int g_WeaponFireAt40Event = 0;
#endif


//--------------------------------------------------------------------------------------------------------
void CTerrorGun::FireBullet( void )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
		return;

	if ( IsHoldingFireButton() && !IsFullyAutomatic() )
	{
		DebugFireFailure( player, "IsHoldingFireButton() && !IsFullyAutomatic()" );
		return;
	}

	if ( IsFirePreventedUntilButtonRelease() )
	{
		DebugFireFailure( player, "IsFirePreventedUntilButtonRelease()" );
		return;
	}

	SuppressHelpingHands();

	MDLCACHE_CRITICAL_SECTION();

	MarkAsHoldingFireButton();

	player->m_iShotsFired++;

#ifdef GAME_DLL
	const CTerrorWeaponInfo &info = GetTerrorWeaponData();

	IGameEvent *event = NULL;
	if ( m_iClip1 > 0 )
	{
		event = gameeventmanager->CreateEvent( "weapon_fire", false, &g_WeaponFireEvent );
	}
	else
	{
		event = gameeventmanager->CreateEvent( "weapon_fire_on_empty", false, &g_WeaponFireOnEmptyEvent );
	}
	if( event )
	{
		const char *weaponName = STRING( m_iClassname );
		if ( strncmp( weaponName, "weapon_", 7 ) == 0 )
		{
			weaponName += 7;
		}

		event->SetInt( "userid", player->GetUserID() );
		event->SetString( "weapon", weaponName );
		event->SetInt( "weaponid", GetWeaponID() );
		event->SetInt( "count", info.m_iBullets );
		gameeventmanager->FireEvent( event );
	}
#endif

	if (m_iClip1 <= 0)
	{
		if (m_bFireOnEmpty)
		{
			PlayEmptySound();
			m_flNextPrimaryAttack = gpGlobals->curtime + 0.2;
		}

		DebugFireFailure( player, "m_iClip1 <= 0" );
		return;
	}

#ifdef GAME_DLL
	int beforeAttackAmmo = Clip1();
#endif // GAME_DLL

	// negative infinite ammo doesn't deplete clip
	extern ConVar sv_infinite_ammo;
	extern ConVar sv_infinite_primary_ammo;
	bool bInfiniteClip = ( sv_infinite_ammo.GetInt() < 0 ) || ( GetSlot() == WEAPON_SLOT_PRIMARY && sv_infinite_primary_ammo.GetInt() < 0 );
	if ( !bInfiniteClip )
	{
		m_iClip1--;
	}

#ifdef GAME_DLL
	int postAttackAmmo = Clip1();

	float beforefClip1Percentage = 100.0f * ( static_cast<float>( beforeAttackAmmo ) / static_cast<float>( GetMaxClip1() ) );
	float postfClip1Percentage = 100.0f * ( static_cast<float>( postAttackAmmo ) / static_cast<float>( GetMaxClip1() ) );

	if ( beforefClip1Percentage > 40.0f && postfClip1Percentage <= 40.0f ) // passed the 40% mark in ammo, special message for game instructior
	{
		IGameEvent * event = gameeventmanager->CreateEvent( "weapon_fire_at_40", false, &g_WeaponFireAt40Event );
		if( event )
		{
			const char *weaponName = STRING( m_iClassname );
			if ( strncmp( weaponName, "weapon_", 7 ) == 0 )
			{
				weaponName += 7;
			}

			event->SetInt( "userid", player->GetUserID() );
			event->SetString( "weapon", weaponName );
			event->SetInt( "weaponid", GetWeaponID() );
			gameeventmanager->FireEvent( event );
		}
	}
#endif // GAME_DLL

	player->DoMuzzleFlash();

	SendWeaponAnim( GetPrimaryAttackActivity() );

#ifndef CLIENT_DLL
	player->CreateNoise(info.m_flNoiseFactor);
#endif

	float flSpread = GetCurrentSpread();
	float horizSpread = SharedRandomFloat( "CTerrorGun::FireBullet HorizSpread", -flSpread, flSpread );
	float vertSpread = SharedRandomFloat( "CTerrorGun::FireBullet VertSpread", -flSpread, flSpread );
	QAngle angles = player->EyeAngles();

#ifndef CLIENT_DLL 
	// only auto aim on server
	if ( player->ShouldAutoaim() )
	{
		AimResults aimResults;
		Vector aimVector = player->GetAutoaimVector( WeaponAutoAimScale(), GetMaxAutoAimRange(), GetMaxAutoAimDeflection(), &aimResults );
		VectorAngles( aimVector, angles );
	}
#endif

#ifdef CLIENT_DLL
	if ( ZombieGunKick.GetFloat() > 0.0f )
	{
		angles.x += horizSpread * ZombieGunKick.GetFloat();
		angles.y += vertSpread * ZombieGunKick.GetFloat();
		engine->SetViewAngles( angles );
		angles = player->EyeAngles();
	}
#endif
	angles.x += horizSpread;
	angles.y += vertSpread;
	angles += player->GetPunchAngle();

#ifdef CLIENT_DLL
	// server's is called in FireTerrorBullets
	player->OnWeaponFired();

	int rumbleEffect = GetRumbleEffect();
	if( rumbleEffect != RUMBLE_INVALID )
	{
		RumbleEffect( XBX_GetActiveUserId(), rumbleEffect, 0, RUMBLE_FLAG_RESTART );
	}
#endif

	int iBulletsToFire = 0;
	WeaponSound_t soundType = SINGLE;

	if ( IsDualWielding() && IsFiringOnRightSide() )
	{
		soundType = WPN_DOUBLE;
	}
	else if ( HasUpgrade( UPGRADE_WEAPON_INCENDIARY_AMMO ) )
	{
		soundType = SHOOT_INCENDIARY;
	}

	if ( !IsFullyAutomatic() || ( GetCSWpnData().GetWeaponType() == WEAPONTYPE_SHOTGUN && GetCSWpnData().GetWeaponTier() == WEAPON_TIER_TWO ) )
	{
		iBulletsToFire = 1;
		m_flNextPrimaryAttack = gpGlobals->curtime + GetRateOfFire();

		FireTerrorBullets(
			player->entindex(),
			player->Weapon_ShootPosition(),
			angles,
			GetWeaponID(),
			IsFiringOnRightSide()?Primary_Mode:Secondary_Mode,
			CBaseEntity::GetPredictionRandomSeed(),
			gpGlobals->curtime );	// bullets

		if ( !m_bReloadsSingly || player->IsZoomed() )
		{
			WeaponSound( soundType, gpGlobals->curtime );	// Shotguns use a slightly different sound emitter that helps firing out of a reload from empty
		}
	}
	else
	{
		float fireRate = GetRateOfFire();

		if ( gpGlobals->curtime - m_flNextPrimaryAttack > gpGlobals->frametime )
		{
			m_flNextPrimaryAttack = gpGlobals->curtime - gpGlobals->frametime;
		}

		// MUST call sound before removing a round from the clip of a CHLMachineGun
		while ( m_flNextPrimaryAttack <= gpGlobals->curtime && iBulletsToFire <= m_iClip1 )
		{
			FireTerrorBullets(
				player->entindex(),
				player->Weapon_ShootPosition(),
				angles,
				GetWeaponID(),
				IsFiringOnRightSide()?Primary_Mode:Secondary_Mode,
				CBaseEntity::GetPredictionRandomSeed(),
				m_flNextPrimaryAttack );	// bullets

			WeaponSound( soundType, m_flNextPrimaryAttack );
			m_flNextPrimaryAttack = m_flNextPrimaryAttack + fireRate;
			if ( iBulletsToFire )
			{
				m_iClip1--;
			}
			iBulletsToFire++;
		}
	}

#ifdef GAME_DLL
	if ( !bInfiniteClip )
	{
		if( HasUpgrade( UPGRADE_WEAPON_INCENDIARY_AMMO ) ||  HasUpgrade( UPGRADE_WEAPON_EXPLOSIVE_AMMO ) )
		{
			if( GetUpgradedPrimaryAmmoCount() > 0 )
			{
				SetUpgradedPrimaryAmmoCount( GetUpgradedPrimaryAmmoCount() - 1 );
			}
			if( GetUpgradedPrimaryAmmoCount() < 1 )
			{
				RemoveUpgrade( UPGRADE_WEAPON_INCENDIARY_AMMO );
				RemoveUpgrade( UPGRADE_WEAPON_EXPLOSIVE_AMMO );
			}
		}
	}
#endif//GAME_DLL

	if ( !m_iClip1 && player->GetAmmoCount( GetPrimaryAmmoType() ) <= 0 )
	{
		// HEV suit - indicate out of ammo condition
		player->SetSuitUpdate("!HEV_AMO0", false, 0);
	}

	SetWeaponIdleTime( gpGlobals->curtime + 1.8 );

	DoViewPunch( player );

	AddFireBulletSpread();

	if ( m_iClip1 == 0 )
	{
		m_reloadFromEmpty = true;
	}
}

//--------------------------------------------------------------------------------------------------------
Activity CTerrorGun::GetPrimaryAttackActivity( void ) const
{
	return ACT_VM_PRIMARYATTACK;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGun::DoViewPunch( CTerrorPlayer *player )
{
	const CTerrorWeaponInfo &info = GetTerrorWeaponData();

	bool inAir = !FBitSet( player->GetFlags(), FL_ONGROUND );
	bool still = player->GetAbsVelocity().Length2D() <= 5;
	bool ducked = FBitSet( player->GetFlags(), FL_DUCKING ) ? true : false;

	float verticalKick = info.GetVerticalPunch();
	float horizontalKick = info.GetHorizontalPunch();
	if ( !ZombieGunHorizPunch.GetBool() )
	{
		horizontalKick = 0.0f;
	}
	if ( !ZombieGunVerticalPunch.GetBool() )
	{
		verticalKick = 0.0f;
	}

	if ( inAir )
	{
		verticalKick *= 2.0f;
		horizontalKick *= 2.0f;
	}
	else if ( ducked && still )
	{
		verticalKick *= 0.5f;
		horizontalKick *= 0.5f;
	}
	else if ( ducked )
	{
		verticalKick *= 0.9f;
		horizontalKick *= 0.9f;
	}
	else if ( !still )
	{
		verticalKick *= 1.25f;
		horizontalKick *= 1.25f;
	}

	if ( player->m_iDirection )
	{
		horizontalKick = -horizontalKick;
	}

	if ( SharedRandomInt( "HorizKickDir", 0, 100 ) < info.GetHorizontalPunchDirChance() )
	{
		player->m_iDirection = (player->m_iDirection == 0) ? 1 : 0;
	}

	QAngle angle = player->GetPunchAngle();
	angle.x -= verticalKick;
	angle.y -= horizontalKick;
	player->SetPunchAngle( angle );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGun::OnSwingStart( void )
{
	BaseClass::OnSwingStart();

	const CTerrorWeaponInfo &info = GetTerrorWeaponData();
	m_currentSpread = MIN( m_currentSpread + GetMinInAirSpread(), info.GetMaxSpread() );

#if defined( CLIENT_DLL )
	RumbleEffect( XBX_GetActiveUserId(), RUMBLE_CROWBAR_SWING, 0, RUMBLE_FLAG_RESTART );
#endif//GAME_DLL
}

float CTerrorGun::GetMaxAutoAimDeflection()
{
	const CTerrorWeaponInfo &info = GetTerrorWeaponData();
	return info.GetMaxAutoAimDeflection();
}

float CTerrorGun::GetMaxAutoAimRange()
{
	const CTerrorWeaponInfo &info = GetTerrorWeaponData();
	return info.GetMaxAutoAimRange();
}

float CTerrorGun::WeaponAutoAimScale()
{
	const CTerrorWeaponInfo &info = GetTerrorWeaponData();
	return info.WeaponAutoAimScale();
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGun::AddFireBulletSpread( void )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
		return;

	const CTerrorWeaponInfo &info = GetTerrorWeaponData();
	float additionalSpread = info.GetSpreadPerShot() * player->GetFOV() / player->GetDefaultFOV();

	if ( HasUpgrade( UPGRADE_WEAPON_LASER_SIGHT ) )
	{
		additionalSpread *= upgrade_laser_sight_spread_factor.GetFloat();
	}

	m_currentSpread = MIN( m_currentSpread + additionalSpread, info.GetMaxSpread() );
}

//--------------------------------------------------------------------------------------------------------
int CTerrorGun::GetZoomLevel( void ) const
{
	return TERROR_ZOOM_LEVEL;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGun::CycleZoom( void )
{
	CTerrorPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	if ( pPlayer->GetFOV() == pPlayer->GetDefaultFOV() )
	{
		if ( ShouldUnzoom() )
			return;

		pPlayer->SetFOV( pPlayer, GetZoomLevel(), 0.3f );
	}
	else if ( pPlayer->GetFOV() == GetZoomLevel() )
	{
		// Setting FOV to zero means to go back to the default client-side FOV.
		pPlayer->SetFOV( pPlayer, 0, 0.1f );
	}

#ifndef CLIENT_DLL
	pPlayer->ResetMaxSpeed();

	// If this isn't guarded, the sound will be emitted twice, once by the server and once by the client.
	// Let the server play it since if only the client plays it, it's liable to get played twice cause of
	// a prediction error. joy.
	EmitSound( "Default.Zoom" ); // zoom sound.

	// let the bots hear the rifle zoom
	IGameEvent * event = gameeventmanager->CreateEvent( "weapon_zoom" );
	if( event )
	{
		event->SetInt( "userid", pPlayer->GetUserID() );
		gameeventmanager->FireEvent( event );
	}
#endif
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGun::UnZoom( void )
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	if ( pPlayer->GetFOV() == pPlayer->GetDefaultFOV() )
		return;

	// CycleZoom can unzoom when moving fast etc
	CycleZoom();
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorGun::ShouldUnzoom( void ) const
{
	const CTerrorPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return false;

	if ( pPlayer->GetGroundEntity() == NULL )
		return true;

	if ( pPlayer->IsTongueVictim() )
		return true;

	if ( pPlayer->IsPounceVictim() )
		return true;

	if ( pPlayer->IsJockeyVictim() )
		return true;

	if ( pPlayer->IsIncapacitated() )
		return true;

	if ( m_bInReload )
		return true;

	return false;
}

static CUtlVector<float> m_spreadHistory;
ConVar z_gun_debug_spread( "z_gun_debug_spread", "0", FCVAR_CHEAT | FCVAR_GAMEDLL | FCVAR_REPLICATED );

//--------------------------------------------------------------------------------------------------------
void CTerrorGun::UpdateSpread( void )
{
	const CTerrorWeaponInfo &info = GetTerrorWeaponData();
	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
	{
		m_currentSpread = GetMinStandingSpread();
		return;
	}

	// find current minimum spread
	const float MaxSpeed = SURVIVOR_RUN_SPEED;
	float speed = MaxSpeed;
	if ( (player->GetFlags() & FL_ONGROUND) != 0 )
	{
		speed = player->GetAbsVelocity().Length();

		// sanity
		speed = clamp( speed, 0.0f, MaxSpeed );

		// best aim when crouching
		speed *= (player->GetFlags() & FL_DUCKING) ? 0.5f : 0.75f;
	}

	float minAngle = GetMinInAirSpread();
	const float maxAngle = GetMaxMovementSpread();
	if ( (player->GetFlags() & FL_ONGROUND) != 0 )
	{
		if ( ( player->GetFlags() & FL_DUCKING ) && !player->IsIncapacitated() )
		{
			minAngle = GetMinDuckingSpread();
		}
		else
		{
			minAngle = GetMinStandingSpread();
		}
	}

	float minSpread = minAngle + (maxAngle - minAngle) * (speed/MaxSpeed);

	if ( player->IsIncapacitated() && GetWeaponID() != WEAPON_PISTOL_MAGNUM )
	{
		// The magnum doesn't take an accuracy penalty when you are down.
		minSpread += SurvivorIncapacitatedAccuracyPenalty.GetFloat() * 10.0f; // increased to xform to angles
	}
	if ( player->IsTongueVictim() )
	{
		minSpread += TongueVictimAccuracyPenalty.GetFloat() * 10.0f; // increased to xform to angles
	}

	if ( HasUpgrade( UPGRADE_WEAPON_LASER_SIGHT ) )
	{
		minSpread *= upgrade_laser_sight_spread_factor.GetFloat();
	}

	minSpread *= player->GetFOV() / player->GetDefaultFOV();

	// decay current spread toward the minimum
	const float spreadDecayThisFrame = info.GetSpreadDecay() * gpGlobals->frametime;
	float delta = m_currentSpread - minSpread;
	delta *= spreadDecayThisFrame;
	m_currentSpread = clamp( m_currentSpread - delta, 0, 90 );

	if ( z_gun_debug_spread.GetInt() == player->entindex() )
	{
		if ( m_spreadHistory.Count() >= 30 )
		{
			m_spreadHistory.RemoveMultipleFromTail( 1 );
		}
		m_spreadHistory.AddToHead( m_currentSpread );

		float flAvgSpread = 0.0f;
		float flSpreadSum = 0.0f;
		float flMaxSpread = 0.0f;

		for ( int i=0;i<m_spreadHistory.Count();i++ )
		{
			float flVal = m_spreadHistory.Element(i);

			flSpreadSum += flVal;

			if ( flVal > flMaxSpread )
				flMaxSpread = flVal;
		}

		if ( m_spreadHistory.Count() > 0 )
		{
			flAvgSpread = flSpreadSum / m_spreadHistory.Count();
		}
		else
			flAvgSpread = m_currentSpread;

		Msg( "(%.1f) spread %.1f ( avg %.1f ) ( max %.1f )\n", gpGlobals->curtime, m_currentSpread, flAvgSpread, flMaxSpread );
	}	
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGun::AddUpgrade( SurvivorUpgradeType upgrade )
{
#ifdef GAME_DLL
	const UpgradeInfo *info = GetUpgradeInfo( upgrade );
	if ( !info )
		return false;

	if( info->CanHaveThisUpgrade != NULL )
	{
		if( !info->CanHaveThisUpgrade( this ) )
		{
			return false;
		}
	}

	if ( HasUpgrade( upgrade ) )
	{
		if ( info->m_bCanReplenish )
		{
			// Remove this upgrade (silently) so that this weapon can
			// acquire it again to replenish the supply.
			RemoveUpgrade( upgrade );

			if ( info->OnRemoved )
			{
				info->OnRemoved( this );
			}
		}
		else
		{
			return false;
		}
	}

	// check if this upgrade is mutually exclusive to one we have, if so remove old one
	if ( info->m_mutexGroupID != UPGRADE_MUTEX_NONE )
	{
		for( int i=0; i<NUM_SURVIVOR_UPGRADES; ++i )
		{
			const UpgradeInfo *old = &UpgradeDatabase[i];

			if ( old->m_upgrade == info->m_upgrade )
			{
				continue;
			}

			if ( HasUpgrade( old->m_upgrade ) )
			{
				if ( old->m_mutexGroupID == info->m_mutexGroupID )
				{
					// remove old mutually exclusive upgrade
					RemoveUpgrade( old->m_upgrade );

					if ( old->OnRemoved )
					{
						old->OnRemoved( this );
					}
				}
			}
		}
	}

	// invoke callback 
	if ( info->OnStart )
	{
		info->OnStart( this );
	}

	if ( !m_upgradeBitVec.Get().IsBitSet( upgrade ) )
	{
		m_upgradeBitVec.GetForModify().Set( upgrade );
	}

	
#endif	// GAME_DLL

	return true;
}

//--------------------------------------------------------------------------------------------------------
/**
* Remove the upgrade from the gun
*/
void CTerrorGun::RemoveUpgrade( SurvivorUpgradeType upgrade )
{
	if ( m_upgradeBitVec.Get().IsBitSet( upgrade ) )
	{
		m_upgradeBitVec.GetForModify().Clear( upgrade );
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGun::RemoveAllUpgrades( void )
{
	m_upgradeBitVec.GetForModify().ClearAll();
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorGun::HasUpgrade( SurvivorUpgradeType upgrade ) const
{
	return ( m_upgradeBitVec.Get().IsBitSet( upgrade ) );
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGun::IsWeaponUpgraded( void )
{
	return ( !m_upgradeBitVec.Get().IsAllClear() );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGun::GetUpgradeBitVec( CBitVec< NUM_SURVIVOR_UPGRADES > *vecUpgradesOut )
{
	if ( vecUpgradesOut )
	{
		vecUpgradesOut->Copy( m_upgradeBitVec.m_Value );
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGun::SetUpgradeBitVec( CBitVec< NUM_SURVIVOR_UPGRADES > *vecUpgradesIn )
{
	if ( vecUpgradesIn )
	{
		m_upgradeBitVec.m_Value.Copy( *vecUpgradesIn );
	}
}

//--------------------------------------------------------------------------------------------------------
int CTerrorGun::GetTracerAttachmentIndex( void )
{ 
#ifdef CLIENT_DLL
	C_TerrorPlayer *player = GetPlayerOwner();
	if ( C_TerrorPlayer::IsLocalOrInEyeTerrorPlayer( player ) )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( player );
		return GetViewmodelTracerAttachmentIndex();
	}
#endif

	if( IsDualWielding() && IsFiringOnRightSide() )
		return 2;

	return 1;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGun::IsOwnerZoomed( void ) const
{
	CTerrorPlayer *owner = GetPlayerOwner();

	if ( !owner )
		return false;

	return owner->IsZoomed();
}
