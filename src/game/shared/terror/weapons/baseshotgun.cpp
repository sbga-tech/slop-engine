// BaseShotgun.cpp
// Base Shotgun for Left4Dead
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#ifdef GAME_DLL
#include "namedpoints.h"
#endif
#ifdef GAME_DLL
#include "serverhooks.h"
static ServerHooks::CNamedPoint s_CBaseShotgun_Reload( "CBaseShotgun::Reload",
	ServerHooks::Type::Entity, ServerHooks::Type::Bool );
#endif
#include "weapons/baseshotgun.h"
#include "cs_gamerules.h"
#include "terrorshared.h"
#include "effect_dispatch_data.h"
#include "in_buttons.h"
#include "terroractivities.h"
#include "weaponactivities.h"
#include "viewmodelactivities.h"
#include "tier0/vprof.h"
#include "fmtstr.h"
#include "activitylist.h"
#ifdef GAME_DLL
#include "dt_send.h"
#else
#include "c_baseanimatingoverlay.h"
#include "prediction.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar GunDebugPlayerIndex;
ConVar shotgun_reload_cancel_delay( "shotgun_reload_cancel_delay", "0.5", FCVAR_REPLICATED, "On reload from empty, time before a fire command is recognized to cancel the reload." );

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_ALIASED( BaseShotgun, DT_BaseShotgun )

#ifdef GAME_DLL
extern void* SendProxy_SendActiveLocalWeaponDataTable( const SendProp *pProp, const void *pStruct, const void *pVarData, CSendProxyRecipients *pRecipients, int objectID );
#endif

extern void PlayReloadSoundEffects( CTerrorPlayer *owner, int iActivity, CTerrorGun *gun, WeaponSound_t sound );


//--------------------------------------------------------------------------------------------------------
BEGIN_NETWORK_TABLE_NOBASE( CBaseShotgun, DT_LocalActiveShotgunData )
#if !defined( CLIENT_DLL )
	SendPropInt( SENDINFO( m_reloadState ), NUM_SHOTGUN_RELOAD_STATE_BITS, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_reloadAnimState ), NUM_SHOTGUN_RELOAD_ANIM_STATE_BITS, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_reloadNumShells ), 4, SPROP_UNSIGNED ),
	SendPropFloat( SENDINFO( m_reloadStartTime ) ),
	SendPropFloat( SENDINFO( m_reloadStartDuration ) ),
	SendPropFloat( SENDINFO( m_reloadInsertDuration ) ),
	SendPropFloat( SENDINFO( m_reloadEndDuration ) ),
	SendPropInt( SENDINFO( m_shellsInserted ), 4, SPROP_UNSIGNED ),
#else
	RecvPropInt( RECVINFO( m_reloadState ) ),
	RecvPropInt( RECVINFO( m_reloadAnimState ) ),
	RecvPropInt( RECVINFO( m_reloadNumShells ) ),
	RecvPropFloat( RECVINFO( m_reloadStartTime ) ),
	RecvPropFloat( RECVINFO( m_reloadStartDuration ) ),
	RecvPropFloat( RECVINFO( m_reloadInsertDuration ) ),
	RecvPropFloat( RECVINFO( m_reloadEndDuration ) ),
	RecvPropInt( RECVINFO( m_shellsInserted ) ),
#endif
END_NETWORK_TABLE()


//--------------------------------------------------------------------------------------------------------
BEGIN_NETWORK_TABLE( CBaseShotgun, DT_BaseShotgun )
#ifdef GAME_DLL
	SendPropDataTable("LocalShotgunData", 0, &REFERENCE_SEND_TABLE(DT_LocalActiveShotgunData), SendProxy_SendActiveLocalWeaponDataTable ),
#else
	RecvPropDataTable("LocalShotgunData", 0, 0, &REFERENCE_RECV_TABLE(DT_LocalActiveShotgunData)),
#endif
END_NETWORK_TABLE()


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CBaseShotgun )
	DEFINE_PRED_FIELD( m_reloadState, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_reloadAnimState, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_reloadNumShells, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD_TOL( m_reloadStartTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
	DEFINE_PRED_FIELD_TOL( m_reloadStartDuration, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
	DEFINE_PRED_FIELD_TOL( m_reloadInsertDuration, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
	DEFINE_PRED_FIELD_TOL( m_reloadEndDuration, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
	DEFINE_PRED_FIELD( m_shellsInserted, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
END_PREDICTION_DATA()
#else
BEGIN_DATADESC( CBaseShotgun )
END_DATADESC()
#endif

acttable_t CBaseShotgun::m_acttable[] = 
{
	{ ACT_IDLE,								ACT_IDLE_PUMPSHOTGUN,			false },
	{ ACT_CROUCHIDLE,						ACT_CROUCHIDLE_PUMPSHOTGUN,		false },
	{ ACT_RUN_CROUCH,						ACT_RUN_CROUCH_PUMPSHOTGUN,		false },
	{ ACT_WALK,								ACT_WALK_PUMPSHOTGUN,			false },
	{ ACT_RUN,								ACT_RUN_PUMPSHOTGUN,			false },
	{ ACT_IDLE_INJURED,						ACT_IDLE_INJURED_PUMPSHOTGUN,	false },
	{ ACT_WALK_INJURED,						ACT_WALK_INJURED_PUMPSHOTGUN,	false },
	{ ACT_RUN_INJURED,						ACT_RUN_INJURED_PUMPSHOTGUN,	false },
	{ ACT_IDLE_CALM,						ACT_IDLE_CALM_PUMPSHOTGUN,		false },
	{ ACT_WALK_CALM,						ACT_WALK_CALM_PUMPSHOTGUN,		false },
	{ ACT_RUN_CALM,							ACT_RUN_CALM_PUMPSHOTGUN,		false },
	{ ACT_JUMP,								ACT_JUMP_SHOTGUN,				false },
};

IMPLEMENT_ACTTABLE( CBaseShotgun );

//--------------------------------------------------------------------------------------------------------
CBaseShotgun::CBaseShotgun() : BaseClass()
{
	m_reloadState = SHOTGUN_RELOAD_NONE;
	m_reloadNumShells = 0;
	m_reloadStartTime = 0.0f;
	m_reloadAnimState = SHOTGUN_RELOAD_ANIM_NONE;
}


//--------------------------------------------------------------------------------------------------------
float CBaseShotgun::GetReloadDurationModifier( void )
{
#ifdef GAME_DLL
	return Named::CBaseShotgun_GetReloadDurationModifier.Invoke( [&]() -> float
	{
#endif
	CTerrorPlayer *player = GetPlayerOwner();
	if (player == NULL)
		return BaseClass::GetReloadDurationModifier();

	return 1.0f;
#ifdef GAME_DLL
	}, this );
#endif
}


//--------------------------------------------------------------------------------------------------------
void CBaseShotgun::WeaponIdle( void )
{
	// Intentionally blank, don't call base class
}

//--------------------------------------------------------------------------------------------------------
void CBaseShotgun::ItemBusyFrame( void )
{
	BaseClass::ItemBusyFrame();

	CheckReload();
}

//--------------------------------------------------------------------------------------------------------
// SDKCall needs an out-of-line entry even in optimized builds.
#ifdef GAME_DLL
__declspec( noinline )
#endif
void CBaseShotgun::PlayReloadAnim( Activity vmActivity, PlayerAnimEvent_t animEvent, int extraData )
{
	bool bDoEffects = true;
#ifdef CLIENT_DLL
	if ( prediction->InPrediction() && !prediction->IsFirstTimePredicted() )
	{
		bDoEffects = false;
	}
#endif

	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
		return;

	if ( bDoEffects )
	{
		player->DoAnimationEvent( animEvent, extraData );
	}	

	switch ( vmActivity )
	{
	case ACT_VM_RELOAD:
	case ACT_VM_RELOAD_LOOP:
		if ( bDoEffects )
		{
			PlayReloadSoundEffects( player, vmActivity, this, RELOAD );
		}
		break;

	// todo: end pump sound
	case ACT_VM_RELOAD_END:
		if ( bDoEffects )
		{
			PlayReloadSoundEffects( player, vmActivity, this, RELOAD_PUMP );
		}
		break;

	default:
		break;
	}

	SendWeaponAnim( vmActivity );
	m_flPlaybackRate = 1.0f / GetReloadDurationModifier();

	CBaseViewModel *vm = player->GetViewModel( m_nViewModelIndex );
	if ( vm == NULL )
		return;

	CAnimationLayer *layer = vm->GetAnimOverlay( 0 );
	if ( layer )
	{
		layer->SetPlaybackRate( m_flPlaybackRate );
	}
}


//--------------------------------------------------------------------------------------------------------
bool CBaseShotgun::Reload( void )
{
#ifdef GAME_DLL
	return s_CBaseShotgun_Reload.Invoke( [&]() -> bool
	{
#endif
	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
	{
		return false;
	}

	// Keep the player from reloading and firing simultaneously causing animation havoc.
	if ( player->m_nButtons & IN_ATTACK || player->m_nButtons & IN_ATTACK2 )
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

	if ( m_reloadState == SHOTGUN_RELOAD_NONE )
	{
		m_reloadQueuedStartTime = 0.0f;
		m_flReloadCancelTime = gpGlobals->curtime;
		player->m_iShotsFired = 0;

		int playerAmmo = player->GetAmmoCount( m_iPrimaryAmmoType );
		int shellsToReload = GetMaxClip1() - m_iClip1;
		shellsToReload = MIN( shellsToReload, playerAmmo );
		if ( shellsToReload > 0 )
		{
#ifdef GAME_DLL
			player->OnReloadStart( true, m_iClip1, m_iClip1 != 0 );
#endif

			m_reloadState = SHOTGUN_RELOAD_FROM_LOADED;

			Activity vmStartActivity = ACT_VM_RELOAD;
			Activity vmEndActivity = ACT_VM_RELOAD_END;

			m_reloadNumShells = shellsToReload;
			m_reloadStartTime = gpGlobals->curtime;
			m_bInReload = true;

			if ( shellsToReload > 0 )
			{
				m_reloadStartDuration = SequenceDuration( SelectWeightedSequence( TranslateViewmodelActivity( vmStartActivity ) ) ) * GetReloadDurationModifier();
				m_reloadInsertDuration = SequenceDuration( SelectWeightedSequence( ACT_VM_RELOAD_LOOP_LAYER ) ) * GetReloadDurationModifier();
				m_reloadAnimState = SHOTGUN_RELOAD_ANIM_START;

				// Play the reload start
				PlayReloadAnim( vmStartActivity, PLAYERANIMEVENT_RELOAD_START, shellsToReload );

				// Start animation inserts a shell
				m_shellsInserted = 1;
			}
			else
			{
				// No start or shell insert - just play the pump animation and we're done
				m_reloadStartDuration = 0.f;
				m_reloadInsertDuration = 0.f;
				m_reloadAnimState = SHOTGUN_RELOAD_ANIM_END;

				// Play the pump animation
				PlayReloadAnim( vmEndActivity, PLAYERANIMEVENT_RELOAD_END );
				m_shellsInserted = 0;
			}

			m_reloadEndDuration = SequenceDuration( SelectWeightedSequence( TranslateViewmodelActivity( vmEndActivity ) ) ) * GetReloadDurationModifier();

			// If m_reloadNumShells is 0, then m_reloadInsertDuration is also zero, so this math is safe.
			SetNextAttackTimes( m_reloadStartDuration + m_reloadInsertDuration * (m_reloadNumShells-1) + m_reloadEndDuration );

			m_flNextSecondaryAttack = gpGlobals->curtime;

			SuppressHelpingHands( m_reloadInsertDuration * (m_reloadNumShells-1) + m_reloadEndDuration );
			return true;
		}
	}

	return false;
#ifdef GAME_DLL
	}, this );
#endif
}


//--------------------------------------------------------------------------------------------------------
void CBaseShotgun::CheckQueuedReload( void )
{
	if ( m_reloadQueuedStartTime > 0 )
	{
		if ( m_reloadQueuedStartTime < gpGlobals->curtime )
		{
			m_reloadQueuedStartTime = 0.0f; // expired
		}
		else
		{
			CTerrorPlayer *player = GetPlayerOwner();
			if ( player )
			{
				if ( (player->m_nButtons & (IN_ATTACK | IN_ATTACK2)) != 0 )
				{
					m_reloadQueuedStartTime = 0.0f; // player did something else in the interim - forget about the reload
				}
				else
				{
					float oldQueuedReloadTime = m_reloadQueuedStartTime;
					Reload(); // Try to start a reload
					if ( m_reloadQueuedStartTime > 0.0f )
					{
						m_reloadQueuedStartTime = oldQueuedReloadTime;	// prevent Reload() from advancing the queued time forward
					}
				}
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CBaseShotgun::CheckReload( void )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
	{
		m_bInReload = false;
		return;
	}

	if ( ( player->IsPerformingAction() || player->IsRevivingSomeone() ) && m_bInReload )
	{
		AbortReload();
		return;
	}

	switch ( m_reloadState )
	{
	case SHOTGUN_RELOAD_FROM_LOADED:
		{
			// The start animation inserts a shell now, so don't count that one when calculating elapsed time
			int insertLoops = m_shellsInserted > 0 ? m_shellsInserted - 1 : 0;

			switch ( m_reloadAnimState )
			{
			case SHOTGUN_RELOAD_ANIM_START:
			case SHOTGUN_RELOAD_ANIM_INSERT_SHELL:
				m_bInReload = true;
				if ( gpGlobals->curtime > m_reloadStartTime + m_reloadStartDuration + m_reloadInsertDuration * insertLoops )
				{
					if ( m_shellsInserted < m_reloadNumShells )
					{
						++m_shellsInserted;
						m_reloadAnimState = SHOTGUN_RELOAD_ANIM_INSERT_SHELL;
						PlayReloadAnim( ACT_VM_RELOAD_LOOP, PLAYERANIMEVENT_RELOAD_LOOP );
					}
					else
					{
						m_reloadAnimState = SHOTGUN_RELOAD_ANIM_END;
						PlayReloadAnim( ACT_VM_RELOAD_END, PLAYERANIMEVENT_RELOAD_END );						
					}

					// Add to the clip.
					m_iClip1 += 1;
					player->RemoveAmmo( 1, m_iPrimaryAmmoType );
				}
				break;

			case SHOTGUN_RELOAD_ANIM_END:
				if ( gpGlobals->curtime > m_reloadStartTime + m_reloadStartDuration + m_reloadInsertDuration * (m_reloadNumShells-1) + m_reloadEndDuration )
				{
					m_reloadState = SHOTGUN_RELOAD_NONE;
					m_bInReload = false;
#ifdef GAME_DLL
					player->OnReloadEnd();
#endif
				}
				break;
			}
		}
		break;

	default:
		m_bInReload = false;
		break;
	}
}


//--------------------------------------------------------------------------------------------------------
void CBaseShotgun::FinishReload( void )
{
	// Called from within CBaseCombatWeapon::CheckReload - we don't use it since we've rolled our own shotgun reloads
}


//--------------------------------------------------------------------------------------------------------
void CBaseShotgun::AbortReload( void )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
	{
		m_reloadState = SHOTGUN_RELOAD_NONE;
		m_bInReload = false;
		return;
	}

	bool tryingToShoot = (player->m_nButtons & IN_ATTACK) != 0;
	if ( tryingToShoot )
	{
		if ( m_iClip1 == 0 )
		{
			// Trying to shoot out of a reload, but have no ammo...
			return;
		}
	}

	switch ( m_reloadState )
	{
	case SHOTGUN_RELOAD_FROM_LOADED:
		break; // don't need an extra pump
	}

#ifdef CLIENT_DLL
	// clear any looping reload animations
	ClearFiringAndReloadLayers();
#endif

	SetNextAttackTimes( 0.1 );
	
	m_reloadState = SHOTGUN_RELOAD_NONE;
	BaseClass::AbortReload();
}


//--------------------------------------------------------------------------------------------------------
void CBaseShotgun::Drop( const Vector &vecVelocity )
{
	m_reloadState = SHOTGUN_RELOAD_NONE;
	m_bInReload = false;

	BaseClass::Drop( vecVelocity );
}


//--------------------------------------------------------------------------------------------------------
bool CBaseShotgun::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	m_reloadState = SHOTGUN_RELOAD_NONE;
	m_bInReload = false;

	return BaseClass::Holster( pSwitchingTo );
}


#ifdef CLIENT_DLL

//--------------------------------------------------------------------------------------------------------
void CBaseShotgun::ClearFiringAndReloadLayers( void )
{
	C_BaseViewModel *pViewModel = GetPlayerOwner()->GetViewModel( m_nViewModelIndex );
	if ( pViewModel )
	{
		C_AnimationLayer *pLayer = pViewModel->GetAnimOverlay( VIEWMODEL_FIRE_LAYER );
		if ( pLayer )
		{
			pLayer->Reset();
			pLayer->SetOrder( C_BaseAnimatingOverlay::MAX_OVERLAYS );
		}

		pLayer = pViewModel->GetAnimOverlay( VIEWMODEL_FIREFADE_LAYER );
		if ( pLayer )
		{
			pLayer->Reset();
			pLayer->SetOrder( C_BaseAnimatingOverlay::MAX_OVERLAYS );
		}
	}
}

#endif // CLIENT_DLL


//-------------------------------------------------------------------------------------------------------
// Purpose:
//--------------------------------------------------------------------------------------------------------
bool CBaseShotgun::SendWeaponAnim( int iActivity )
{
	bool bResult = BaseClass::SendWeaponAnim( iActivity );

#ifdef CLIENT_DLL
	// If we are entering a melee swing, clear out the firing layers (they are not playing nice!) on the view model.
	if ( iActivity == ACT_VM_MELEE )
	{
		ClearFiringAndReloadLayers();
	}
#endif

	return bResult;
}


//--------------------------------------------------------------------------------------------------------
Activity CBaseShotgun::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_PRIMARYATTACK:
		return ACT_VM_PRIMARYATTACK_LAYER;

	case ACT_VM_RELOAD_LOOP:
		return ACT_VM_RELOAD_LOOP_LAYER;

	case ACT_VM_RELOAD_END:
		return ACT_VM_RELOAD_END_LAYER;
	}

	return BaseClass::TranslateViewmodelActivity( vmActivity );
}

//--------------------------------------------------------------------------------------------------------
Activity CBaseShotgun::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
		return BaseClass::GetWeaponFireActivity( animEvent, mainActivity );

	default:
		return ACT_PRIMARYATTACK_PUMPSHOTGUN;
	}
}


//--------------------------------------------------------------------------------------------------------
Activity CBaseShotgun::GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch( animEvent )
	{
	case PLAYERANIMEVENT_RELOAD_START:
		return ACT_RELOAD_PUMPSHOTGUN_START;
	case PLAYERANIMEVENT_RELOAD_LOOP:
		return ACT_RELOAD_PUMPSHOTGUN_LOOP;
	case PLAYERANIMEVENT_RELOAD_END:
		return ACT_RELOAD_PUMPSHOTGUN_END;
	}

	return ACT_RELOAD_PUMPSHOTGUN_END;
}