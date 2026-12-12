// TerrorWeapon.cpp
// Base weapon functionality for Terror
// Author: Matthew D. Campbell, October 2005
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#ifdef GAME_DLL
#include "namedpoints.h"
static ServerHooks::CNamedPoint s_CTerrorWeapon_CanDeployFor( "CTerrorWeapon::CanDeployFor",
	ServerHooks::Type::Entity, ServerHooks::Type::Bool,
	ServerHooks::CParameter{ ServerHooks::Type::Entity, ServerHooks::Pass::Pointer } );
#include "zoneswitches.h"
#endif
#include "weapons/terrorweapon.h"
#include "cs_gamerules.h"
#include "terrorshared.h"
#include "effect_dispatch_data.h"
#include "in_buttons.h"
#include "tier0/vprof.h"
#include "keyvalues.h"
#include "datacache/imdlcache.h"
#include "bot/shared_util.h"
#include "abilities/tongue.h"
#include "sharedfunctorutils.h"
#include "ammodef.h"
#include "prophealthcabinet.h"
#include "terrorgamerules.h"

#if defined( CLIENT_DLL )

	#include "clientterrorplayer.h"
	#include "debugoverlay_shared.h"
	#include "c_te_effect_dispatch.h"
	#include "clientfunctorutils.h"
	#include "clientitemweaponspawn.h"
	#include "rumble_shared.h"
	#include "c_rumble.h"
	#include "shaderapi/ishaderapi.h"

#else

	#include "terrorplayer.h"
	#include "nextbotinterface.h"
	#include "nextbotbodyinterface.h"
	#include "functorutils.h"
	#include "zombiebot/infected/infected.h"
	#include "zombiebot/witch/witch.h"

	#include "abilities/baseability.h"
	#include "director.h"
	#include "doors.h"
	#include "itemweaponspawn.h"
	#include "buttons.h"
	#include "director_challenge.h"

	#include "ilagcompensationmanager.h"
	#include "rumble_shared.h"

#endif // CLIENT_DLL

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


ConVar ZombieShowSwings( "z_show_swings", "0", FCVAR_CHEAT | FCVAR_REPLICATED );

ConVar ZombieGunSwingInterval( "z_gun_swing_interval", "0.7", FCVAR_CHEAT | FCVAR_REPLICATED );	
ConVar ZombieGunSwingDuration( "z_gun_swing_duration", "0.2", FCVAR_CHEAT | FCVAR_REPLICATED );	
ConVar ZombieGunRange( "z_gun_range", "75", FCVAR_CHEAT | FCVAR_REPLICATED );	
ConVar ZombieGunDamage( "z_gun_damage", "10", FCVAR_CHEAT | FCVAR_REPLICATED );	
ConVar ZombieGunStunDuration( "z_gun_stun_duration", "1.25", FCVAR_CHEAT | FCVAR_REPLICATED );	
ConVar ZombieGunSurvivorFriendPush("z_gun_survivor_friend_push", "1", FCVAR_CHEAT | FCVAR_REPLICATED, "Allow survivors to push survivors with a right click." );
ConVar SurvivorUpgradeReloadDuration( "survivor_upgrade_reload_duration", "0.5", FCVAR_REPLICATED, "Upgraded survivors reload in this fraction of the base time.", true, 0.1f, true, 1.0f );
ConVar ZombieKnockOffDeath( "z_zombie_knockoff_death", "0", FCVAR_CHEAT | FCVAR_REPLICATED, "Knocking off a pouncing zombie instantly kills them." );
#ifdef GAME_DLL
ConVar ZombieStompAlways( "z_stomp_always", "0", FCVAR_CHEAT, "Force melee attacks on single infected to always be stomps." );
ConVar ZombieGunForce( "z_gun_force", "300", FCVAR_CHEAT );
ConVar ZombieGunSurvivorForce( "z_gun_survivor_force", "200", FCVAR_CHEAT );
ConVar ZombieGunPhysicsForce( "z_gun_physics_force", "25", FCVAR_CHEAT, "How hard we push things that aren't players or doors." );
ConVar ZombieGunSurvivorShoveDot( "z_gun_survivor_shove_dot", "0.95", FCVAR_CHEAT, "Max dot of a shove swing that can push a fellow survivor" );

ConVar SurvivorTeamHitPitchMin("survivor_team_hit_pitch_min","-10", FCVAR_CHEAT);
ConVar SurvivorTeamHitPitchMax("survivor_team_hit_pitch_max","10", FCVAR_CHEAT);
ConVar SurvivorTeamHitYawMin("survivor_team_hit_yaw_min","-10", FCVAR_CHEAT);
ConVar SurvivorTeamHitYawMax("survivor_team_hit_yaw_max","10", FCVAR_CHEAT);

ConVar SurvivorShoveTeammates( "survivor_shove_teammates", "0", FCVAR_CHEAT );
#endif

ConVar SurvivorIncapacitatedAccuracyPenalty("survivor_incapacitated_accuracy_penalty", "0.4", FCVAR_CHEAT | FCVAR_REPLICATED, "Penalty given for shooting while incapacitated.");
ConVar SurvivorIncapacitatedCycleTime("survivor_incapacitated_cycle_time", "0.3", FCVAR_CHEAT | FCVAR_REPLICATED, "New cycle time (RoF) used when incapacitated, overriding weapon.");
ConVar SurvivorIncapacitatedReloadMultiplier("survivor_incapacitated_reload_multiplier", "1.25", FCVAR_CHEAT | FCVAR_REPLICATED, "Multiplier to reload time when incapacitated.");
ConVar SurvivorIncapacitatedDizzyTimer("survivor_incapacitated_dizzy_timer", "2.5", FCVAR_CHEAT | FCVAR_REPLICATED, "How often our incap'd dizzy-drift changes directions.");
ConVar SurvivorIncapacitatedDizzySeverity("survivor_incapacitated_dizzy_severity", "2.0", FCVAR_CHEAT | FCVAR_REPLICATED, "From negative to positive this, how much bump we add to a incap'd player's mouse.");

#ifdef GAME_DLL
ConVar SurvivorMeleeHitSoundIntervalTimer( "survivor_hitsound_interval_timer", "0.1", FCVAR_CHEAT);
#endif

extern ConVar versus_shove_hunter_fov;
extern ConVar versus_shove_hunter_fov_pouncing;

IMPLEMENT_NETWORKCLASS_ALIASED( TerrorWeapon, DT_TerrorWeapon )

#ifdef GAME_DLL
extern void* SendProxy_SendActiveLocalWeaponDataTable( const SendProp *pProp, const void *pStruct, const void *pVarData, CSendProxyRecipients *pRecipients, int objectID );
#endif

//--------------------------------------------------------------------------------------------------------
BEGIN_NETWORK_TABLE_NOBASE( CTerrorWeapon, DT_LocalActiveL4DWeaponData )
#if !defined( CLIENT_DLL )
	SendPropDataTable( SENDINFO_DT(m_helpingHandSuppressionTimer), &REFERENCE_SEND_TABLE(DT_CountdownTimer) ),
	SendPropDataTable( SENDINFO_DT(m_helpingHandTimer), &REFERENCE_SEND_TABLE(DT_IntervalTimer) ),
	SendPropDataTable( SENDINFO_DT(m_helpingHandTargetTimer), &REFERENCE_SEND_TABLE(DT_IntervalTimer) ),
	SendPropInt( SENDINFO( m_helpingHandState ) ),
	SendPropEHandle( SENDINFO( m_helpingHandTarget ) ),
	SendPropFloat( SENDINFO( m_helpingHandExtendDuration ) ),
	SendPropFloat( SENDINFO( m_reloadQueuedStartTime ) ),
	SendPropBool( SENDINFO( m_releasedAltFireButton ) ),
	SendPropBool( SENDINFO( m_releasedFireButton ) ),
	SendPropBool( SENDINFO( m_isHoldingAltFireButton ) ),
	SendPropBool( SENDINFO( m_isHoldingFireButton ) ),
	SendPropBool( SENDINFO( m_bPickedUpOnTransition ) ),
	SendPropInt( SENDINFO( m_DroppedByInfectedGender ), 6, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_iBloodyWeaponLevel ), 4, SPROP_UNSIGNED ),
#else
	RecvPropDataTable( RECVINFO_DT(m_helpingHandSuppressionTimer), 0, &REFERENCE_RECV_TABLE(DT_CountdownTimer) ),
	RecvPropDataTable( RECVINFO_DT(m_helpingHandTimer), 0, &REFERENCE_RECV_TABLE(DT_IntervalTimer) ),
	RecvPropDataTable( RECVINFO_DT(m_helpingHandTargetTimer), 0, &REFERENCE_RECV_TABLE(DT_IntervalTimer) ),
	RecvPropInt( RECVINFO( m_helpingHandState ) ),
	RecvPropEHandle( RECVINFO( m_helpingHandTarget ) ),
	RecvPropFloat( RECVINFO( m_helpingHandExtendDuration ) ),
	RecvPropFloat( RECVINFO( m_reloadQueuedStartTime ) ),
	RecvPropBool( RECVINFO( m_releasedAltFireButton ) ),
	RecvPropBool( RECVINFO( m_releasedFireButton ) ),
	RecvPropBool( RECVINFO( m_isHoldingAltFireButton ) ),
	RecvPropBool( RECVINFO( m_isHoldingFireButton ) ),
	RecvPropBool( RECVINFO( m_bPickedUpOnTransition ) ),
	RecvPropInt( RECVINFO( m_DroppedByInfectedGender ) ),
	RecvPropInt( RECVINFO( m_iBloodyWeaponLevel ) ),
#endif
END_NETWORK_TABLE()


//--------------------------------------------------------------------------------------------------------
BEGIN_NETWORK_TABLE( CTerrorWeapon, DT_TerrorWeapon )
#ifdef GAME_DLL
	SendPropDataTable("LocalL4DWeaponData", 0, &REFERENCE_SEND_TABLE(DT_LocalActiveL4DWeaponData), SendProxy_SendActiveLocalWeaponDataTable ),
	SendPropDataTable( SENDINFO_DT(m_attackTimer), &REFERENCE_SEND_TABLE(DT_CountdownTimer) ),
	SendPropDataTable( SENDINFO_DT(m_swingTimer), &REFERENCE_SEND_TABLE(DT_CountdownTimer) ),
	SendPropInt( SENDINFO(m_nUpgradedPrimaryAmmoLoaded), 8, SPROP_UNSIGNED ),
#else
	RecvPropDataTable("LocalL4DWeaponData", 0, 0, &REFERENCE_RECV_TABLE(DT_LocalActiveL4DWeaponData)),
	RecvPropDataTable( RECVINFO_DT(m_attackTimer), 0, &REFERENCE_RECV_TABLE(DT_CountdownTimer) ),
	RecvPropDataTable( RECVINFO_DT(m_swingTimer), 0, &REFERENCE_RECV_TABLE(DT_CountdownTimer) ),
	RecvPropInt( RECVINFO(m_nUpgradedPrimaryAmmoLoaded) ),
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL

BEGIN_PREDICTION_DATA( CTerrorWeapon )
//	DEFINE_PRED_TYPEDESCRIPTION( m_helpingHandSuppressionTimer, CountdownTimer ),
	DEFINE_PRED_TYPEDESCRIPTION( m_helpingHandTimer, IntervalTimer ),
//	DEFINE_PRED_TYPEDESCRIPTION( m_helpingHandTargetTimer, IntervalTimer ),
	DEFINE_PRED_FIELD( m_helpingHandState, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_helpingHandTarget, FIELD_EHANDLE, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_helpingHandExtendDuration, FIELD_FLOAT, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD_TOL( m_reloadQueuedStartTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
	DEFINE_PRED_FIELD( m_releasedAltFireButton, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_releasedFireButton, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_isHoldingAltFireButton, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_isHoldingFireButton, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_TYPEDESCRIPTION( m_swingTimer, CountdownTimer ),
	DEFINE_PRED_TYPEDESCRIPTION( m_attackTimer, CountdownTimer ),
	DEFINE_PRED_FIELD( m_iBloodyWeaponLevel, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
END_PREDICTION_DATA()

#else

BEGIN_DATADESC( CTerrorWeapon )
	//DEFINE_FUNCTION( GiveThink ),
END_DATADESC()

BEGIN_ENT_SCRIPTDESC( CTerrorWeapon, CBaseAnimating, "Weapon" )
	DEFINE_SCRIPTFUNC( GetMaxClip1, "" )
	DEFINE_SCRIPTFUNC( GetMaxClip2, "" )
	DEFINE_SCRIPTFUNC( GetDefaultClip1, "" )
	DEFINE_SCRIPTFUNC( GetDefaultClip2, "" )
	DEFINE_SCRIPTFUNC( Clip1, "" )
	DEFINE_SCRIPTFUNC( Clip2, "" )
	DEFINE_SCRIPTFUNC( GiveDefaultAmmo, "" )
	DEFINE_SCRIPTFUNC( Reload, "" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptSetClip1, "SetClip1", "" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptSetClip2, "SetClip2", "" )
END_SCRIPTDESC();

#endif


//--------------------------------------------------------------------------------------------------------
CTerrorWeapon::CTerrorWeapon()
{
	m_reloadQueuedStartTime = 0.0f;

#ifdef GAME_DLL
	SetDroppedByInfected( false );
#endif
}


//--------------------------------------------------------------------------------------------------------
CTerrorPlayer* CTerrorWeapon::GetPlayerOwner( void ) const
{
	return ToTerrorPlayer( GetOwner() );
}


//--------------------------------------------------------------------------------------------------------
#define GIVEWEAPON_THINK_CONTEXT			"Weapon_GiveThink"
void CTerrorWeapon::Spawn( void )
{
	BaseClass::Spawn();

	m_bAltFiresUnderwater = true;
	m_bFiresUnderwater = true;

	m_attackTimer.Invalidate();
	m_swingTimer.Invalidate();
	m_inSwing = false;
	m_dizzyX = 0.0f;
	m_dizzyY = 0.0f;
	SetHelpingHandState( HELPING_HAND_INACTIVE );
	m_bPlayingHelpingHandAnim = false;

#ifdef GAME_DLL
	m_dropTimer.Invalidate();
	m_droppingPlayer = NULL;
	m_dropTargetPlayer = NULL;
	SetContextThink( NULL, 0, GIVEWEAPON_THINK_CONTEXT );
#endif

	m_bPickedUpOnTransition = false;

}


//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
void CTerrorWeapon::OnDropped( CTerrorPlayer *droppingPlayer, CTerrorPlayer *dropTarget )
{
	const float DropInterval = 5.0f;
	m_droppingPlayer = droppingPlayer;
	m_dropTargetPlayer = dropTarget;
	m_dropTimer.Start( DropInterval );

	SetContextThink( &CTerrorWeapon::GiveThink, gpGlobals->curtime + 0.5f, GIVEWEAPON_THINK_CONTEXT );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorWeapon::GiveThink( void )
{
	CTerrorPlayer *target = ToTerrorPlayer( m_dropTargetPlayer.Get() );
	if ( target && !GetOwner() && CanPlayerTouch( target ) )
	{
		if ( target->BumpWeapon( this ) )
		{
			OnPickedUp( target );
			target->OnGivenWeapon( this );
		}
		else if ( GetDroppingPlayer() )
		{
			if ( ToTerrorPlayer( GetDroppingPlayer() )->BumpWeapon( this ) )
			{
				OnPickedUp( GetDroppingPlayer() );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorWeapon::CanPlayerTouch( CCSPlayer *player )
{
	if ( !player )
		return false;

	if ( !IsASurvivorTeam( player->GetTeamNumber() ) )
		return false;

	if ( !player->IsAlive() )
		return false;

	if ( GetWeaponID() == WEAPON_PISTOL )
	{
		CTerrorWeapon *playerPistol = assert_cast< CTerrorWeapon * >(player->GetCSWeapon( WEAPON_PISTOL ));
		if ( !playerPistol )
			return false;

		if ( playerPistol->IsDualWielding() )
			return false;
	}
	else
	{
		// Bots will accept trades
		CBaseCombatWeapon *playerWeapon = player->Weapon_GetSlot( GetSlot() );
		if ( playerWeapon && !player->IsBot() )
			return false;

		if ( !ToTerrorPlayer(player)->Weapon_CanUse( this ) )
			return false;
	}

	// Determine if we're the target of a drop-swap
	CTerrorPlayer *pDroppingPlayer = ToTerrorPlayer( GetDroppingPlayer() );
	if ( pDroppingPlayer && pDroppingPlayer != player )
	{
		// If we're the intended target, then allow us to pick this up
		if ( m_dropTargetPlayer == player )
			return true;
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
CBaseCombatCharacter *CTerrorWeapon::GetDroppingPlayer( void ) const
{
	// The dropping player is only valid if it's within the timer's lifetime
	if ( m_dropTimer.HasStarted() && !m_dropTimer.IsElapsed() )
		return m_droppingPlayer.Get();

	return NULL;
}

//--------------------------------------------------------------------------------------------------------
CBaseCombatCharacter *CTerrorWeapon::GetDropTarget( void ) const
{
	// The drop target is only valid if it's within the timer's lifetime
	if ( m_dropTimer.HasStarted() && !m_dropTimer.IsElapsed() )
		return m_dropTargetPlayer.Get();

	return NULL;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorWeapon::Drop( const Vector &vecVelocity )
{
	// Don't let another bot pick this up for a certain amount of time
	const float DropInterval = 5.0f;
	m_droppingPlayer = ToTerrorPlayer( GetOwner() );
	m_dropTargetPlayer = NULL;	// This stops anything from thinking it's intended for them
	m_dropTimer.Start( DropInterval );
	SetDroppedByInfected( false );

	BaseClass::Drop( vecVelocity );
	SetTouch( &CTerrorWeapon::DefaultTouch );
}


//--------------------------------------------------------------------------------------------------------
// whats going on here is that if the player drops this weapon, they shouldn't take it back themselves
// for a little while.  But if they throw it at someone else, the other player should get it immediately.
void CTerrorWeapon::DefaultTouch( CBaseEntity *pOther )
{
	CTerrorPlayer *player = ToTerrorPlayer( pOther );
	if ( !player )
		return;

	bool isNonSolid = IsSolidFlagSet( FSOLID_NOT_SOLID );
	CBaseCombatCharacter *currentOwner = GetOwner();
	if ( isNonSolid || currentOwner == player )
	{
		DevWarning( "Touching our own weapons\n" );
		return;
	}

	if ( !CanPlayerTouch( player ) )
		return;

	CBaseCombatWeapon::DefaultTouch( pOther );	// we're replacing CWeaponCSBase::DefaultTouch

	// Determine if I've now picked up a weapon which was given to me by another player
	if ( GetPlayerOwner() == player )
	{
		// See if someone else dropped this weapon
		CTerrorPlayer *pDropper = ToTerrorPlayer( GetDroppingPlayer() );
		if ( pDropper && player != pDropper )
		{
			// If there was a drop target, and it was us, we were given this weapon
			if ( m_dropTargetPlayer.Get() != NULL && player == m_dropTargetPlayer.Get() )
			{
				player->OnGivenWeapon( this );
			}
		}
	}
}

#endif


//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
void CTerrorWeapon::Operator_HandleAnimEvent( animevent_t *pEvent, CBaseCombatCharacter *pOperator )
{
	if ( (pEvent->type & AE_TYPE_NEWEVENTSYSTEM) && (pEvent->type & AE_TYPE_SERVER) )
	{
		CTerrorPlayer *player = GetPlayerOwner();
		if ( player )
		{
			CBaseAbility *ability = player->GetCustomAbility();
			if ( ability )
			{
				ability->Operator_HandleAnimEvent( pEvent, pOperator );
			}
		}
	}

}
#endif

//--------------------------------------------------------------------------------------------------------
float CTerrorWeapon::GetReloadDurationModifier( void )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if (player == NULL)
		return BaseClass::GetReloadDurationModifier();

	const CTerrorWeaponInfo &info = GetTerrorWeaponData();

	float baseDuration = SequenceDuration();
	if ( baseDuration == 0.0f )
	{
		return 1.0f;
	}
	float targetDuration = IsDualWielding() ? info.GetDualReloadDuration() : info.GetReloadDuration();
	if ( targetDuration <= 0.0f )
	{
		targetDuration = baseDuration;
	}

	float modifier = targetDuration / baseDuration;

	if( player->IsIncapacitated() )
		return modifier * SurvivorIncapacitatedReloadMultiplier.GetFloat();

	// Play the player's reload animation
	return modifier;
}


//--------------------------------------------------------------------------------------------------------
float CTerrorWeapon::GetDeployDurationModifier( void )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if (player == NULL)
		return BaseClass::GetDeployDurationModifier();

	const CTerrorWeaponInfo &info = GetTerrorWeaponData();

	float baseDuration = SequenceDuration();
	if ( baseDuration == 0.0f )
	{
		return 1.0f;
	}
	float targetDuration = IsDualWielding() ? info.GetDualDeployDuration() : info.GetDeployDuration();
	if ( targetDuration <= 0.0f )
	{
		targetDuration = baseDuration;
	}

	float modifier = targetDuration / baseDuration;
	return modifier;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorWeapon::CanDeploy( void )
{
	if ( !CanDeployFor( GetPlayerOwner() ) )
		return false;

	return BaseClass::CanDeploy();
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorWeapon::CanDeployFor( CTerrorPlayer *player )
{
#ifdef GAME_DLL
	return s_CTerrorWeapon_CanDeployFor.Invoke( [&]() -> bool
	{
#endif
	if ( player == NULL )
		return false;

	if( player->IsIncapacitated() && GetCSWpnData().m_WeaponType != WEAPONTYPE_PISTOL )
	{
		return false;
	}

	if ( player->IsCrawling() ) 
	{
		return false;
	}

/*
#ifdef GAME_DLL
	if( player->IsDraggingSomeone() && GetCSWpnData().m_WeaponType != WEAPONTYPE_PISTOL )
	{
		return false;
	}
#endif
*/

	if ( player->IsHangingFromLedge() )
	{
		return false;
	}

	if ( player->GetMoveType() == MOVETYPE_LADDER
#ifdef GAME_DLL
		 && !g_Zone.LadderDeploy
#endif
	)
	{
		return false;
	}

	if( player->IsHangingFromTongue() || player->IsDraggingFromTongueParalyzed() )
	{
		return false;
	}

	if ( player->GetUseEntity() != NULL )
	{
		return false;
	}

	if ( player->GetPushEntity() != NULL )
	{
		return false;
	}

	if ( player->IsPounceVictim() )
	{
		return false;
	}

	if ( player->IsPummelVictim() )
	{
		return false;
	}

	if ( player->IsJockeyVictim() )
	{
		return false;
	}

	if ( player->IsCarryVictim() )
	{
		return false;
	}

	if ( player->IsGettingUp() && player->GetKnockdownReason() == CTerrorPlayer::KNOCKDOWN_TANK_ROCK )
		return false;

	Activity mainActivity = player->GetMainActivity();
	switch ( mainActivity )
	{
	case ACT_TERROR_HIT_BY_TANKPUNCH:
	case ACT_TERROR_HIT_BY_CHARGER:
	case ACT_TERROR_IDLE_FALL_FROM_TANKPUNCH:
	case ACT_TERROR_IDLE_FALL_FROM_CHARGERHIT:
	case ACT_TERROR_TANKPUNCH_LAND:
	case ACT_TERROR_CHARGERHIT_LAND_SLOW:
	case ACT_TERROR_POUNCED_TO_STAND:
	case ACT_TERROR_SLAMMED_GROUND:
	case ACT_TERROR_SLAMMED_WALL:
		return false;

	default:
		break;
	}

	if ( GetSlot() == WEAPON_SLOT_PRIMARY && UsesPrimaryAmmo() && !HasPrimaryAmmo() )
		return false;

	return true;
#ifdef GAME_DLL
	}, this, player );
#endif
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorWeapon::CanFidget( void )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if (player == NULL)
		return false;

	if( player->IsIncapacitated() )
	{
		return false;
	}

#ifdef GAME_DLL
	if( player->IsDraggingSomeone() )
	{
		return false;
	}

	if ( player->IsReloading() )
	{
		return false;
	}

	if ( player->GetTimeSinceLastInjury() < 5.f )
	{
		return false;
	}
#endif

	if ( player->GetViewEntity() )
	{
		return false;
	}

	if ( player->IsHangingFromLedge() )
	{
		return false;
	}

	if ( player->GetMoveType() == MOVETYPE_LADDER )
	{
		return false;
	}

	if( player->IsRevivingSomeone() )
	{
		return false;
	}

	if( player->IsBeingRevived() )
	{
		return false;
	}

	if( player->IsHangingFromTongue() || player->IsDraggingFromTongueParalyzed() )
	{
		return false;
	}

	if ( player->GetUseEntity() )
	{
		return false;
	}

	if ( player->GetPushEntity() )
	{
		return false;
	}

	if ( player->IsPounceVictim() )
	{
		return false;
	}

	if ( player->IsPummelVictim() )
	{
		return false;
	}

	if ( player->IsGettingUp() )
	{
		return false;
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorWeapon::Deploy( void )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if (player == NULL)
		return false;

	m_releasedFireButton = (player->m_nButtons & IN_ATTACK) == 0;
	m_releasedAltFireButton = (player->m_nButtons & IN_ATTACK2) == 0;
	m_isHoldingFireButton = false;
	m_isHoldingAltFireButton = false;

	SetContextThink( NULL, 0, GIVEWEAPON_THINK_CONTEXT );

	SuppressHelpingHands( 2 );

	return BaseClass::Deploy();
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorWeapon::IsAttacking( void ) const
{
	return (m_attackTimer.GetRemainingTime() > 0.0f);
}

//--------------------------------------------------------------------------------------------------------
void CTerrorWeapon::TrySwing( float attackInterval, float swingDuration, float range )
{
	if ( IsAttacking() )
		return;

	CTerrorPlayer *player = GetPlayerOwner();
	if (player == NULL)
		return;

	if ( !player->IsReadyToShove() )
		return;

	if ( player->IsIncapacitated() )
		return;

	if ( player->IsGhost() )
		return;

	if ( player->IsLunging() )
		return;

	if( player->IsHangingFromTongue() || player->IsDraggingFromTongueParalyzed() )
		return; // Can't punch while held in the air by tongue

	if ( player->IsStunned() )
		return;

	if ( player->IsPounceVictim() )
		return;

	if ( player->IsPummelVictim() )
		return;

	if ( !m_releasedAltFireButton )
		return;

	SuppressHelpingHands();

	float flShovePenaltyDelay = 0;

	if ( player->IsOnASurvivorTeam() && !player->IsBot() )
	{
		int iShovePenalty = player->GetShovePenalty();

		if ( player->IsAdrenalineActive() )
		{
			player->SetShovePenalty( 0 );
			flShovePenaltyDelay = 0.0f;
		}
		else
		{
			float flDelta = gpGlobals->curtime - player->GetNextShoveTime();
			float flCooldown = z_gun_swing_vs_cooldown.GetFloat();
			if ( flCooldown )
			{
				float flAdjustment = 0;
				int iMinPenalty = CTerrorGameRules::IsCoopMode() ? z_gun_swing_coop_min_penalty.GetInt() : z_gun_swing_vs_min_penalty.GetInt();
				int iMaxPenalty = CTerrorGameRules::IsCoopMode() ? z_gun_swing_coop_max_penalty.GetInt() : z_gun_swing_vs_max_penalty.GetInt();

				if ( flDelta <= flCooldown )
				{
					flAdjustment += 1.0f;
				}
				else
				{
					flAdjustment -= RemapValClamped( (flDelta - flCooldown),
						0, z_gun_swing_vs_restore_time.GetFloat(),
						0, iMaxPenalty );
				}

				iShovePenalty = (int)( clamp( (float)iShovePenalty + flAdjustment, 0, iMaxPenalty ) );

				if ( iShovePenalty >= iMinPenalty )
				{
					flShovePenaltyDelay = RemapValClamped( (float)iShovePenalty,
						iMinPenalty, iMaxPenalty,
						0, z_gun_swing_vs_amt_penalty.GetFloat() );
				}

				player->SetShovePenalty( iShovePenalty );
			}
		}

#ifdef CLIENT_DLL
		player->SetLastShoveTime( gpGlobals->curtime );
#endif
	}

	// start the swing
	m_swingTimer.Start( swingDuration );
	m_attackTimer.Start( attackInterval );
	m_inSwing = true;
	m_swingRange = range;

	ResetHits();
	m_numSwingTries = 0;
	m_lastSwingVector = vec3_origin;
	DoSwing();	// start off initializing m_lastSwingVector

#ifdef CLIENT_DLL
	// Only need to push client-only entities (props, ragdolls) once, since we don't track them to prevent multiple hits
	Vector forward;
	player->EyeVectors( &forward );
	CEffectData data;
	data.m_vStart = player->Weapon_ShootPosition();
	data.m_vOrigin = data.m_vStart + forward * m_swingRange;
	data.m_nDamageType = DMG_CLUB;
	MDLCACHE_CRITICAL_SECTION();
	DispatchEffect( "RagdollImpact", data );
#endif

	const float nextAttack = gpGlobals->curtime + attackInterval;
	if ( m_bInReload )
	{
		// Reload may be longer than the swing anim, so don't shorten it
		m_flNextPrimaryAttack = fpmax( m_flNextPrimaryAttack, nextAttack );
		m_flNextSecondaryAttack = fpmax( m_flNextSecondaryAttack, nextAttack );
	}
	else
	{
		m_flNextPrimaryAttack = nextAttack; //Don't delay the next actual attack by the penalty, we only care about next melee swings.
		m_flNextSecondaryAttack = nextAttack;
	}

	player->SetNextShoveTime( nextAttack + flShovePenaltyDelay );

	OnSwingStart();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorWeapon::SecondaryAttack( void )
{
	CTerrorPlayer *player = GetPlayerOwner();

	if ( !player )
		return;

	if ( player->IsIncapacitated() )
		return;

	if ( !player->CanAttack() )
		return;

	if ( HelpingHandSecondaryAttack() )
		return;

	// holstered weapon...
	if ( !IsWeaponVisible() )
		return;

	if ( HasSecondaryMelee() )
	{
#ifndef CLIENT_DLL
		if ( player->GetFOV() != player->GetDefaultFOV() )
		{
			// bug 28600:  In vertical splitscreen the client side has a default fov which is 80 rather than 90, so we can get into a state
			//  where melee attacking when zoomed leaves the crosshairs up on the client so instead, when we melee and we have a zoomable weapon and
			//  our FOV is zoomed in, we go ahead an unzoom (CycleZoom) the weapon
			if ( CanZoom() )
			{
				CycleZoom();
			}
			else
			{
				// This code is probably never called, since fov wouldn't mismatch except for a CanZoom weapon
				player->SetFOV( player, player->GetDefaultFOV() );
			}
		}
#endif

		TrySwing( ZombieGunSwingInterval.GetFloat(), ZombieGunSwingDuration.GetFloat(), ZombieGunRange.GetFloat() );
		return;
	}

	BaseClass::SecondaryAttack();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorWeapon::ItemBusyFrame( void )
{
	BaseClass::ItemBusyFrame();

	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
		return;

	m_releasedAltFireButton = m_releasedAltFireButton || (player->m_nButtons & IN_ATTACK2) == 0;
	m_releasedFireButton = m_releasedFireButton || (player->m_nButtons & IN_ATTACK) == 0;
	if ( !(player->m_nButtons & (IN_ATTACK) ) )
	{
		m_isHoldingFireButton = false;
	}
	if ( !(player->m_nButtons & (IN_ATTACK2) ) )
	{
		m_isHoldingAltFireButton = false;
	}

	if ( player->IsStunned() || player->IsPounceVictim() ||	player->IsPummelVictim() )
	{
		if ( m_inSwing )
		{
			m_inSwing = false;
			OnSwingEnd( DidHitSomething() );
		}
		CheckQueuedReload();
		return;
	}

	if ( (player->m_nButtons & IN_ATTACK2) && HasSecondaryMelee() )
	{
		if ( CanSecondaryMeleeInterruptReload() || !m_bInReload )
		{
			// Need this to allow melee attack to begin
			player->SetNextAttack( gpGlobals->curtime );		
		}
	}

	if ( !m_bInReload )
	{
		CheckQueuedReload();
		return;
	}

	CheckCancelledReload();
	CheckQueuedReload();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorWeapon::CheckCancelledReload( void )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
		return;

	if ( IsAttacking() || !m_bInReload )
		return;

	bool tryingToCancel = player->IsRevivingSomeone();
	if ( !tryingToCancel && m_bReloadsSingly && (player->m_nButtons & IN_ATTACK) != 0 )
	{
		if ( m_iClip1 > 0 )
		{
			tryingToCancel = true;
		}
	}

	if ( tryingToCancel )
	{
		if ( gpGlobals->curtime >= m_flReloadCancelTime )
		{
			player->SetNextAttack( gpGlobals->curtime );

			m_bInReload = false;
			m_flNextPrimaryAttack = m_flNextSecondaryAttack = gpGlobals->curtime;

			// AbortReload is all we need for CBaseGun, but the rest need the time reset above.
			AbortReload();
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorWeapon::CheckQueuedReload( void )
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
Activity CTerrorWeapon::WeaponTranslateMainActivity( Activity actDesired )
{
	return ActivityOverride( actDesired, NULL );
}

//-----------------------------------------------------------------------------
Activity CTerrorWeapon::CalcViewmodelLayerActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_DEPLOY:
		return ACT_VM_DEPLOY_LAYER;
	case ACT_VM_PRIMARYATTACK:
		return ACT_VM_SHOOT_LAYER;
	case ACT_VM_SECONDARYATTACK:
		return ACT_VM_SECONDARYATTACK_LAYER;
	case ACT_VM_RELOAD:
		return ACT_VM_RELOAD_LAYER;
	case ACT_VM_RELOAD_CLIPOUT:
		return ACT_VM_RELOAD_CLIPOUT_LAYER;
	case ACT_VM_RELOAD_CLIPIN:
		return ACT_VM_RELOAD_CLIPIN_LAYER;
	case ACT_VM_THROW:
		return ACT_VM_THROW_LAYER;
	case ACT_VM_MELEE:
		return ACT_VM_MELEE_LAYER;

	case ACT_VM_PICKUP:
		return ACT_VM_PICKUP_LAYER;
	case ACT_VM_PICKUP_CLIPIN:
		return ACT_VM_PICKUP_CLIPIN_LAYER;
	case ACT_VM_PICKUP_CHARGING:
		return ACT_VM_PICKUP_CHARGING_LAYER;
	case ACT_VM_PICKUP_FASSIST:
		return ACT_VM_PICKUP_FASSIST_LAYER;

	case ACT_VM_RELOAD_EMPTY:
		return ACT_VM_RELOAD_EMPTY_LAYER;
	case ACT_VM_RELOAD_EMPTY_CLIPOUT:
		return ACT_VM_RELOAD_EMPTY_CLIPOUT_LAYER;
	case ACT_VM_RELOAD_EMPTY_CLIPIN:
		return ACT_VM_RELOAD_EMPTY_CLIPIN_LAYER;
	case ACT_VM_RELOAD_EMPTY_CLIPIN2:
		return ACT_VM_RELOAD_EMPTY_CLIPIN2_LAYER;

	case ACT_VM_LUNGE:
		return ACT_VM_LUNGE_LAYER;
	case ACT_VM_LUNGE_PUSH:
		return ACT_VM_LUNGE_PUSH_LAYER;
	case ACT_VM_LUNGE_OFFWALL:
		return ACT_VM_LUNGE_OFFWALL_LAYER;
	case ACT_VM_LUNGE_POUNCE:
		return ACT_VM_LUNGE_POUNCE_LAYER;
	case ACT_VM_POUNCE:
		return ACT_VM_POUNCE_LAYER;
	case ACT_VM_VOMIT:
		return ACT_VM_VOMIT_LAYER;
	case ACT_VM_TONGUE:
		return ACT_VM_TONGUE_LAYER;
	case ACT_VM_BITE:
		return ACT_VM_BITE_LAYER;
	case ACT_VM_COUGH:
		return ACT_VM_COUGH_LAYER;
	case ACT_VM_PULLPIN:
		return ACT_VM_PULLPIN_LAYER;

	case ACT_VM_HELPINGHAND_EXTEND:
		return ACT_VM_HELPINGHAND_EXTEND_LAYER;
	case ACT_VM_HELPINGHAND_LOOP:
		return ACT_VM_HELPINGHAND_LOOP_LAYER;
	case ACT_VM_HELPINGHAND_RETRACT:
		return ACT_VM_HELPINGHAND_RETRACT_LAYER;

	case ACT_VM_ITEMPICKUP_EXTEND:
		return ACT_VM_ITEMPICKUP_EXTEND_LAYER;
	case ACT_VM_ITEMPICKUP_LOOP:
		return ACT_VM_ITEMPICKUP_LOOP_LAYER;
	case ACT_VM_ITEMPICKUP_RETRACT:
		return ACT_VM_ITEMPICKUP_RETRACT_LAYER;

	}

	return vmActivity;
}

//--------------------------------------------------------------------------------------------------------
Activity CTerrorWeapon::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_CANCEL:
		return ACT_VM_CANCEL_LAYER;

	case ACT_VM_DEPLOY:
		return ACT_VM_DEPLOY_LAYER;

	case ACT_VM_MELEE:
		return ACT_VM_MELEE_LAYER;

	case ACT_VM_PRIMARYATTACK:
		return ACT_VM_SHOOT_RIFLE_LAYER;

	case ACT_VM_HELPINGHAND_EXTEND:
		return ACT_VM_HELPINGHAND_EXTEND_LAYER;

	case ACT_VM_HELPINGHAND_LOOP:
		return ACT_VM_HELPINGHAND_LOOP_LAYER;

	case ACT_VM_HELPINGHAND_RETRACT:
		return ACT_VM_HELPINGHAND_RETRACT_LAYER;

	case ACT_VM_ITEMPICKUP_EXTEND:
		return ACT_VM_ITEMPICKUP_EXTEND_LAYER;

	case ACT_VM_ITEMPICKUP_LOOP:
		return ACT_VM_ITEMPICKUP_LOOP_LAYER;

	case ACT_VM_ITEMPICKUP_RETRACT:
		return ACT_VM_ITEMPICKUP_RETRACT_LAYER;

	default:
		return vmActivity;
	}
}

//--------------------------------------------------------------------------------------------------------
Activity CTerrorWeapon::GetViewmodelMeleeActivity( void ) const
{
	return ACT_VM_MELEE;
}

//--------------------------------------------------------------------------------------------------------
int	CTerrorWeapon::GetLayerForViewmodelActivity( Activity vmActivity ) const
{
	if ( vmActivity == TranslateViewmodelActivity( GetViewmodelMeleeActivity() ) )
	{
		return VIEWMODEL_MELEE_LAYER;
	}

	return VIEWMODEL_FIRE_LAYER;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorWeapon::OnSwingStart( void )
{
#ifdef GAME_DLL
	return Named::CTerrorWeapon_OnSwingStart.Invoke( [&]() -> void
	{
#endif
	CTerrorPlayer *owner = GetPlayerOwner();
	if (owner == NULL)
		return;

#ifdef GAME_DLL
	const CTerrorWeaponInfo &info = GetTerrorWeaponData();
	owner->CreateNoise( info.m_flNoiseFactor );
	m_isStomp = false;
	m_stompTarget = NULL;
#endif

	SuppressHelpingHands();

	// player "shoot" animation
	SendWeaponAnim( GetViewmodelMeleeActivity() );

#ifdef GAME_DLL
	owner->InhibitCalm( 2.0f );

	const float ShoveScanDistance = 150.0f;
	const float ShoveScanDotTolerance = 2.0f;
	TargetScan< CBaseCombatCharacter > scan( owner, TEAM_ZOMBIE, ShoveScanDotTolerance, ShoveScanDistance );
	ForEachActor( scan );

	int numTargets = scan.GetAllTargets().Count();
	m_initialSwingTargets = numTargets;
	if ( numTargets > 2 )
	{
		owner->DoAnimationEvent( PLAYERANIMEVENT_MELEE_SWEEP );
	}
	else if ( numTargets > 0 )
	{
		bool playedAnim = false;
		if ( numTargets == 1 )
		{
			Infected *infected = dynamic_cast< Infected * >( scan.GetTarget() );
			if ( infected )
			{
				ZombieBotBody *body = infected->GetBodyInterface();
				if ( !body->IsArousal( IBody::INTENSE ) || ZombieStompAlways.GetBool() )
				{
					// Single infected, wandering or alert.  We can ambush him.  :)

					const float StompHeight = StepHeight * 2.0f;
					if ( ( body->GetActualPosture() == IBody::LIE && infected->GetAbsOrigin().z < owner->GetAbsOrigin().z + StompHeight ) || ZombieStompAlways.GetBool() )
					{
						bool isCrouched = owner->IsDucked() || owner->IsDucking();
						bool isRunning = owner->GetAbsVelocity().IsLengthGreaterThan( owner->GetWalkTopSpeed() * 1.1f );
						bool isJumping = owner->GetGroundEntity() == NULL;

						if ( !isJumping && !isRunning && !isCrouched )
						{
							owner->DoAnimationEvent( PLAYERANIMEVENT_MELEE_STOMP );
							m_isStomp = true;
							m_stompTarget = infected;
							playedAnim = true;
						}
					}

					if ( !playedAnim )
					{
						owner->DoAnimationEvent( PLAYERANIMEVENT_MELEE_STRAIGHT );
						playedAnim = true;
					}
				}
			}
		}

		if ( !playedAnim )
		{
			owner->DoAnimationEvent( PLAYERANIMEVENT_MELEE_SHOVE );
		}
	}
	else
	{
		bool playedAnim = false;
		Vector start, forward;
		owner->EyePositionAndVectors( &start, &forward, NULL, NULL );
		Vector end = start + forward * ShoveScanDistance;
		trace_t trace;
		UTIL_TraceLine( start, end, MASK_SOLID, owner, COLLISION_GROUP_NONE, &trace );
		if ( trace.fraction > 0 && trace.fraction < 1 && trace.m_pEnt )
		{
			if( FClassnameIs( trace.m_pEnt, "func_breakable" ) || FClassnameIs( trace.m_pEnt, "func_breakable_surf" ) )
			{
				// STRAIGHT to break windows
				owner->DoAnimationEvent( PLAYERANIMEVENT_MELEE_STRAIGHT );
				playedAnim = true;
			}
		}

		// or SHOVE for nothing around
		if ( !playedAnim )
		{
			owner->DoAnimationEvent( PLAYERANIMEVENT_MELEE_SHOVE );
		}
	}
#endif

#ifndef CLIENT_DLL

	// Mark the swing with a rumble
	owner->RumbleEffect( RUMBLE_CROWBAR_SWING, 0, RUMBLE_FLAG_RESTART );
	owner->EmitSound( "Weapon.Swing" );
	owner->OnMeleeAttack();

#endif
#ifdef GAME_DLL
	}, this );
#endif
}


//--------------------------------------------------------------------------------------------------------
void CTerrorWeapon::StartAttackTimer( float duration )
{
	m_attackTimer.Start( duration );
}


//--------------------------------------------------------------------------------------------------------
const CountdownTimer& CTerrorWeapon::GetAttackTimer( void ) const
{
	return m_attackTimer;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorWeapon::StartSwingTimer( float duration )
{
	m_swingTimer.Start( duration );
}


//--------------------------------------------------------------------------------------------------------
const CountdownTimer& CTerrorWeapon::GetSwingTimer( void ) const
{
	return m_swingTimer;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorWeapon::OnStunned( float duration )
{
	if ( m_inSwing )
	{
		m_inSwing = false;
		OnSwingEnd( DidHitSomething() );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorWeapon::OnPouncedUpon( void )
{
	if ( m_inSwing )
	{
		m_inSwing = false;
		OnSwingEnd( DidHitSomething() );
	}
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorWeapon::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	if ( m_inSwing )
	{
		m_inSwing = false;
		OnSwingEnd( DidHitSomething() );
	}

	return BaseClass::Holster( pSwitchingTo );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Called each frame by the player PostThink, but only on the client if held by the local player.
 */
void CTerrorWeapon::ItemPostFrame( void )
{
	VPROF( "CTerrorWeapon::ItemPostFrame" );

	CTerrorPlayer *player = GetPlayerOwner();
	if ( player )
	{
		m_releasedAltFireButton = m_releasedAltFireButton || (player->m_nButtons & IN_ATTACK2) == 0;
		m_releasedFireButton = m_releasedFireButton || (player->m_nButtons & IN_ATTACK) == 0;
		m_isHoldingAltFireButton = m_isHoldingAltFireButton && ((player->m_nButtons & IN_ATTACK2) != 0);
		m_isHoldingFireButton = m_isHoldingFireButton && ((player->m_nButtons & IN_ATTACK) != 0);
	}

	if ( player )
	{
		CheckCancelledReload();
	}

	if ( WantsCSItemPostFrame() )
	{
		BaseClass::ItemPostFrame();
	}
	else
	{
		if ( !IsWeaponVisible() )
		{
			CheckQueuedReload();
			return;
		}

		CBaseCombatWeapon::ItemPostFrame();
	}

	UpdateHelpingHand();

	if ( player && ( player->IsStunned() || player->IsPounceVictim() || player->IsPummelVictim() ) )
	{
		if ( m_inSwing )
		{
			m_inSwing = false;
			OnSwingEnd( DidHitSomething() );
		}
		CheckQueuedReload();
		return;
	}

	if (m_swingTimer.IsElapsed())
	{
		if ( m_inSwing )
		{
			m_inSwing = false;
			DoSwing();	// one last swing to get the remainder of the arc

			OnSwingEnd( DidHitSomething() );
		}
		CheckQueuedReload();
		return;
	}

	// damage anyone caught in our swing arc
	DoSwing();
	CheckQueuedReload();
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return true if the given entity has already been hit
 */
bool CTerrorWeapon::HasBeenPreviouslyHit( CBaseEntity *entity ) const
{
	for( int i=0; i < m_struckCount; ++i )
	{
		if ( m_struck[i] == entity )
		{
			return true;
		}
	}
	
	return false;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorWeapon::MarkAsHit( CBaseEntity *entity )
{
	if ( m_struckCount < MAX_STRUCK )
	{
		m_struck[ m_struckCount++ ] = entity;
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorWeapon::OnSwingEnd( bool hitAnything )
{
#ifdef GAME_DLL
	if ( m_isStomp )
	{
		CBaseEntity *struck = m_stompTarget.Get();
		if ( !struck )
			return;

		CTerrorPlayer *attacker = GetPlayerOwner();
		if (attacker == NULL)
			return;

		// stomp kills!
		float damage = struck->GetHealth() + 1.0f;
		CTakeDamageInfo info( attacker, attacker, damage, DMG_CLUB );
		struck->OnTakeDamage( info );

		// Tell the Ambush award listener about this kill
		IGameEvent *event = gameeventmanager->CreateEvent( "melee_kill" );
		if ( event )
		{
			event->SetInt( "userid", attacker->GetUserID() );
			event->SetInt( "entityid", struck->entindex() );
			event->SetBool( "ambush", false );
			gameeventmanager->FireEvent( event );
		}
	}
#endif
}


//--------------------------------------------------------------------------------------------------------
/**
* Deals damage and plays hit effects
 */
bool CTerrorWeapon::OnHit( trace_t &trace, const Vector &input_swingVector, bool firstTime )
{
	auto runOriginal = [&]( const Vector &swingVector ) -> bool
	{
	if ( !firstTime )
		return false;

	CBaseEntity *struck = trace.m_pEnt;
	if ( !struck )
		return false;

#ifdef GAME_DLL
	CTerrorPlayer *attacker = GetPlayerOwner();
	if (attacker == NULL)
		return false;

	bool bPushOnly = false;

	CTerrorPlayer *struckPlayer = ToTerrorPlayer( struck );
#ifdef TERROR
	eScriptAllowBashInfo bashInfo = TheDirector->GetChallengeMode()->ScriptAllowBash( attacker, struck );
	if (bashInfo == ALLOW_BASH_NONE)
		return false;
	bPushOnly = (bashInfo == ALLOW_BASH_PUSHONLY);
#endif

	if( struckPlayer && attacker->IsOnASurvivorTeam() && ( attacker->GetTeamNumber() == struck->GetTeamNumber() ) )
	{
		// A friendly survivor push can break you out of a tongue.
		if( struckPlayer->IsTongueVictim() && struckPlayer->GetTongueOwner() )
		{
			bool bShouldBreak = true;

			if ( CTerrorGameRules::HasPlayerControlledZombies() || CTerrorGameRules::IsSurvivalMode() )
			{
				bShouldBreak = struckPlayer->IsDraggingFromTongueParalyzed() || struckPlayer->IsHangingFromTongue();
			}

			if ( bShouldBreak == true )
			{
				if( struckPlayer->IsHangingFromTongue() )
				{
					IGameEvent *event = gameeventmanager->CreateEvent( "choke_stopped" );
					if( event )
					{
						event->SetInt("userid", attacker->GetUserID() );
						event->SetInt("victim", struckPlayer->GetUserID() );
						event->SetInt("smoker", struckPlayer->GetTongueOwner()->GetUserID() );
						event->SetInt("release_type", TOUNGE_RELEASE_S_SHOVED );

						gameeventmanager->FireEvent( event );
						//ConColorMsg( Color( 255, 255, 0, 255 ), "%0.1f: choke_stopped (shoved survivor)\n", gpGlobals->curtime );
					}
				}
				else
				{
					IGameEvent *event = gameeventmanager->CreateEvent( "tongue_pull_stopped" );
					if( event )
					{
						event->SetInt("userid", attacker->GetUserID() );
						event->SetInt("victim", struckPlayer->GetUserID() );
						event->SetInt("smoker", struckPlayer->GetTongueOwner()->GetUserID() );
						event->SetInt("release_type", TOUNGE_RELEASE_S_SHOVED );

						gameeventmanager->FireEvent( event );
						//ConColorMsg( Color( 255, 255, 0, 255 ), "%0.1f: tongue_pull_stopped (shoved survivor)\n", gpGlobals->curtime );
					}
				}

				CTongue *tongue = dynamic_cast< CTongue * >(struckPlayer->GetTongueOwner()->GetCustomAbility());
				if ( tongue )
				{
					tongue->AbilityDebug( struckPlayer, "Tongue letting go for a melee." );
				}
				
				struckPlayer->GetTongueOwner()->ReleaseTongueVictim();
			}
		}
		else if ( struckPlayer->IsPounceVictim() )
		{
			CTerrorPlayer *hunter = struckPlayer->GetPounceAttacker();

			// track the entity we hit
			MarkAsHit( hunter );

			// Deal damage and play the effects
			trace.m_pEnt = hunter;
			OnHit( trace, swingVector, true );
			trace.m_pEnt = struck;
		}
		else if ( struckPlayer->IsPummelVictim() )
		{
			CTerrorPlayer *charger = struckPlayer->GetPummelAttacker();

			// track the entity we hit
			MarkAsHit( charger );

			// Deal damage and play the effects
			trace.m_pEnt = charger;
			OnHit( trace, swingVector, true );
			trace.m_pEnt = struck;
		}
	}

	if( !ZombieGunSurvivorFriendPush.GetBool() 
		&& ( attacker->GetTeamNumber() == TEAM_SURVIVOR ) 
		&& ( attacker->GetTeamNumber() == struck->GetTeamNumber() ) 
		)
	{
		// No pushing of friends.
		return false;
	}

	if ( struckPlayer && struckPlayer->IsInvulnerable() )
	{
		return false;
	}

	// don't let bash interrupt healing
	if ( struckPlayer && ( struckPlayer->IsPerformingAction() || struckPlayer->IsRevivingSomeone() ) )
	{
		return false;
	}

	/*
	// Debugging bash visualization
	if ( struckPlayer )
	{
		NDebugOverlay::Line( attacker->EyePosition(), struckPlayer->GetAbsOrigin(), 0, 0, 255, false, 5.0 );
		NDebugOverlay::Line( attacker->EyePosition(), struckPlayer->WorldSpaceCenter(), 0, 0, 255, false, 5.0 );
		NDebugOverlay::Line( attacker->EyePosition(), struckPlayer->EyePosition(), 0, 0, 255, false, 5.0 );

		NDebugOverlay::Line( attacker->EyePosition(), trace.endpos, 0, 255, 255, false, 5.0 );
	}

	NDebugOverlay::Cone( attacker->EyePosition(), attacker->EyeDirection3D(), DEG2RAD( versus_shove_hunter_fov.GetFloat() ), 150, 255, 0, 0, 128, false, 5.0 );
	NDebugOverlay::Cone( attacker->EyePosition(), attacker->EyeDirection3D(), DEG2RAD( versus_shove_hunter_fov_pouncing.GetFloat() ), 150, 0, 255, 0, 128, false, 5.0 );
	*/

	if ( CTerrorGameRules::HasPlayerControlledZombies() && attacker->IsOnASurvivorTeam() && struckPlayer && struckPlayer->IsA( ZOMBIE_HUNTER ) )
	{
		bool bIsLookingTowards;

		if ( struckPlayer->IsAttemptingToPounce() )
		{
			// if he's pouncing, check 3 points on his bbox, with a smaller fov
			// this makes him harder to hit if we aim to the side, while keeping it easy to hit a ducked hunter in front of you
			bIsLookingTowards = attacker->IsLookingTowards( struckPlayer, cos( DEG2RAD( versus_shove_hunter_fov_pouncing.GetFloat() * 0.5f ) ) );
		}
		else
		{
			bIsLookingTowards = attacker->IsLookingTowards( struckPlayer->WorldSpaceCenter(), cos( DEG2RAD( versus_shove_hunter_fov.GetFloat() * 0.5f ) ) );
		}

		if ( !bIsLookingTowards )
		{
			return false;
		}
	}

	// always push up and away
	Vector push = Vector( swingVector.x, swingVector.y, MAX( swingVector.z, 0.1f ) );
	push.NormalizeInPlace();		
	Vector damageForce = ZombieGunForce.GetFloat() * push;

	bool didPush = true;		
	if ( struckPlayer )
	{
		if (struckPlayer->GetTeamNumber() == TEAM_ZOMBIE)
		{
			if (struckPlayer->IsA( ZOMBIE_TANK ) || struckPlayer->IsA(ZOMBIE_WITCH) || !struckPlayer->CanBeShoved(attacker) )
			{
				// Hulks are not pushed normally
				damageForce = vec3_origin;
				didPush = false;
			}
		}

		IGameEvent * event = gameeventmanager->CreateEvent( "player_shoved" );

		if ( event )
		{
			event->SetInt("userid", struckPlayer->GetUserID() );
			event->SetInt("attacker", attacker->GetUserID() ); // hurt by other player
			gameeventmanager->FireEvent( event );
		}
	}
	else
	{
		IGameEvent * event = gameeventmanager->CreateEvent( "entity_shoved" );

		if ( event )
		{
			event->SetInt("entityid", struck->entindex() );
			event->SetInt("attacker", attacker->GetUserID() ); // hurt by other player
			gameeventmanager->FireEvent( event );
		}
	}

	Vector damagePosition = trace.endpos;

	// emit sound effect and potentially end the swing
	if ( struckPlayer )
	{
		// swing stops them dead
		if ( !struckPlayer->GetStaggerDir() )
		{
			struck->SetAbsVelocity( vec3_origin );
		}

		Vector finalSwingVector( swingVector );

		// no damage, swing vector is from survivor-survivor for predictability
		if ( attacker->IsOnASurvivorTeam() && IsASurvivorTeam( struck->GetTeamNumber() ) )
		{
			attacker->EyeVectors( &finalSwingVector );
			finalSwingVector.NormalizeInPlace();
			Vector push = Vector( finalSwingVector.x, finalSwingVector.y, MAX( finalSwingVector.z, 0.1f ) );
			damageForce = ZombieGunSurvivorForce.GetFloat() * push;

			// a friendly shove, not a bone-crunching hit
			if(m_impactSoundInterval.IsElapsed())
			{
				// added hit sound to eliminate weird vacuum
				attacker->EmitSound( "Weapon.HitSurvivor" );
				m_impactSoundInterval.Start(SurvivorMeleeHitSoundIntervalTimer.GetFloat());
			}
		}
		else
		{
			if ( attacker->IsOnASurvivorTeam() && struckPlayer->IsA( ZOMBIE_BOOMER ) )
			{
				attacker->EyeVectors( &finalSwingVector );
				finalSwingVector.NormalizeInPlace();
				Vector push = Vector( finalSwingVector.x, finalSwingVector.y, MAX( finalSwingVector.z, 0.1f ) );
				damageForce = ZombieGunForce.GetFloat() * push;

				if(m_impactSoundInterval.IsElapsed())
				{
					attacker->EmitSound( "Weapon.HitBoomer" );
					m_impactSoundInterval.Start(SurvivorMeleeHitSoundIntervalTimer.GetFloat());
				}
			}
			else if(m_impactSoundInterval.IsElapsed())
			{
				// keep local for mixing
				// impact plus bullet for gore
				attacker->EmitSound( "Weapon.HitInfected" );
				m_impactSoundInterval.Start(SurvivorMeleeHitSoundIntervalTimer.GetFloat());
			}


		}
		CTakeDamageInfo damageInfo( attacker, attacker, 3.0f * damageForce, damagePosition, 0.0f, DMG_CLUB );
		CalculateMeleeDamageForce( &damageInfo, finalSwingVector, attacker->Weapon_ShootPosition() );

		// stun them so they don't push back
		if ( didPush && attacker->GetTeamNumber() != struck->GetTeamNumber() )
		{
			if ( struckPlayer->IsA( ZOMBIE_HUNTER ) && struckPlayer->IsPouncing() )
			{
				IGameEvent *event = gameeventmanager->CreateEvent( "pounce_stopped" );
				if( event )
				{
					event->SetInt("userid", attacker->GetUserID() );
					event->SetInt("victim", struckPlayer->GetPounceVictim()->GetUserID() );

					gameeventmanager->FireEvent( event );
				}

				// bot Hunters don't die when knocked off their Pounce
				if ( ZombieKnockOffDeath.GetBool() )
				{
					damageInfo.SetDamage( 500.0f ); // kill the pouncing hunter outright (mega damage in case we hit a leg hitgroup which reduces damage)
					CalculateMeleeDamageForce( &damageInfo, finalSwingVector, attacker->Weapon_ShootPosition() );
				}
			}
			else
			{
				CTerrorPlayer *tongueVictim = struckPlayer->GetTongueVictim();
				if ( tongueVictim )
				{
					if( tongueVictim->IsHangingFromTongue() )
					{
						IGameEvent *event = gameeventmanager->CreateEvent( "choke_stopped" );
						if( event )
						{
							event->SetInt("userid", attacker->GetUserID() );
							event->SetInt("victim", tongueVictim->GetUserID() );
							event->SetInt("smoker", struckPlayer->GetUserID() );
							event->SetInt("release_type", TOUNGE_RELEASE_Z_SHOVED );

							gameeventmanager->FireEvent( event );
							//ConColorMsg( Color( 255, 255, 0, 255 ), "%0.1f: choke_stopped (shoved smoker)\n", gpGlobals->curtime );
						}
					}
					else
					{
						IGameEvent *event = gameeventmanager->CreateEvent( "tongue_pull_stopped" );
						if( event )
						{
							event->SetInt("userid", attacker->GetUserID() );
							event->SetInt("victim", tongueVictim->GetUserID() );
							event->SetInt("smoker", struckPlayer->GetUserID() );
							event->SetInt("release_type", TOUNGE_RELEASE_Z_SHOVED );

							gameeventmanager->FireEvent( event );
							//ConColorMsg( Color( 255, 255, 0, 255 ), "%0.1f: tongue_pull_stopped (shoved smoker)\n", gpGlobals->curtime );
						}
					}
				}
				struckPlayer->OnStunned( ZombieGunStunDuration.GetFloat() );
			}
		}

		if ( damageInfo.GetDamage() >= 1 && !bPushOnly )
		{
			ClearMultiDamage();
			struck->DispatchTraceAttack( damageInfo, finalSwingVector, &trace ); 
			ApplyMultiDamage();
		}

		if ( !damageForce.IsZero() )
		{
			if ( struckPlayer->GetTeamNumber() == TEAM_ZOMBIE )
			{
				struckPlayer->OnShovedBySurvivor( attacker, damageForce );
			}
			else // hit survivor
			{
				if ( struckPlayer->IsPounceVictim() || struckPlayer->IsPummelVictim() || struckPlayer->IsInvulnerable() || struckPlayer->IsIncapacitatedRevivable() || struckPlayer->IsGettingUp() )
				{
					// don't shove teammates who are pounced etc
				}
				else if ( struckPlayer->IsJockeyVictim() )
				{
					// Transfer the shove to the riding jockey
					struckPlayer->GetJockeyAttacker()->OnShovedBySurvivor( attacker, damageForce );
				}
				else
				{
					float punchPitch = RandomFloat( SurvivorTeamHitPitchMin.GetFloat(), SurvivorTeamHitPitchMax.GetFloat() );
					float punchYaw = RandomFloat( SurvivorTeamHitYawMin.GetFloat(), SurvivorTeamHitYawMax.GetFloat() );
					QAngle punchQangle( punchPitch, punchYaw, 0 );
					struckPlayer->SetPunchAngle( punchQangle );
					struckPlayer->DoAnimationEvent( struckPlayer->GetFlinchEvent( damageInfo ) );
					if ( SurvivorShoveTeammates.GetBool() )
					{
						struckPlayer->SetShoveForce( damageForce );
						struckPlayer->SetResponsibleForAirMovement( attacker );
					}
				}
			}
		}

		INextBot *bot = dynamic_cast< INextBot * >( struck );
		if ( bot )
		{
			// struck a NextBot
			bot->OnShoved( attacker );
		}
	}
	else
	{
		// hit a non-player
		INextBot *bot = dynamic_cast< INextBot * >( struck );
		if ( bot )
		{
			// struck a NextBot
			Infected *pInf = struck->MyInfectedPointer();
			if (pInf)
				pInf->SetDontDoBashSideEffects(bPushOnly);
			bot->OnShoved( attacker );
			if (pInf)
				pInf->SetDontDoBashSideEffects(false);

			if(m_impactSoundInterval.IsElapsed())
			{
				if( bot->GetEntity()->GetGender() == GENDER_CLOWN )
				{
					// Beep my nose.
					// This is seriously respectless.
					attacker->EmitSound( "Weapon.HitClown" );
					IGameEvent *event = gameeventmanager->CreateEvent( "punched_clown" );
					if ( event )
					{
						event->SetInt( "userid", attacker->GetUserID() );
						gameeventmanager->FireEvent( event );
					}
				}
				else
				{
					// keep local for mixing
					attacker->EmitSound( "Weapon.HitInfected" );
				}
				
				m_impactSoundInterval.Start(SurvivorMeleeHitSoundIntervalTimer.GetFloat());
			}
		}
		else
		{
			// struck something other than a Player or Bot
			float damage = ZombieGunDamage.GetFloat();
			CTakeDamageInfo damageInfo( attacker, attacker, 3.0f * damageForce, damagePosition, damage, DMG_CLUB );
			CalculateMeleeDamageForce( &damageInfo, swingVector, attacker->Weapon_ShootPosition() );

			if ( !struck->IsWorld() )
			{
				const float MaxShovedMass = 400;
				if ( struck->VPhysicsGetNonShadowMass() > MaxShovedMass || ( !TerrorGameRules()->IsCurrentRoundActive() && TerrorGameRules()->IsSurvivalMode() ) )
				{
					damageInfo.ScaleDamageForce( 0.0f );
					damageInfo.AddDamageType( DMG_PREVENT_PHYSICS_FORCE );
					push.Init();
				}

				if (!bPushOnly)
				{
					ClearMultiDamage();
					struck->DispatchTraceAttack( damageInfo, swingVector, &trace ); 
					ApplyMultiDamage();
				}

				// this seems to only push on prop_physics & prop_car_alarm 
				// Maybe there are other cases.  But filtering on movetype seems to remove the objectionable cases:
				// e.g. miniguns, car windshields, weapon_spawn ents.  Those would all build velocity up due to this push
				// but never move.  BUGBUG: This should really be factored in to the regular push force code in take damage
				// that way entities could opt out with EFL_NO_DAMAGE_FORCES and everything would work fine
				int nMoveType = struck->GetMoveType();
				if ( nMoveType != MOVETYPE_NONE && nMoveType != MOVETYPE_PUSH && !struck->ClassMatches( "func_*" ) && !struck->ClassMatches( "prop_door*" ) )
				{
					// It's not a player, or a door.  So we do our physics push value to it
					damageForce = ZombieGunPhysicsForce.GetFloat() * push;
					struck->ApplyAbsVelocityImpulse( damageForce );
				}
			}
			else
			{
				if(m_impactSoundInterval.IsElapsed())
				{
					attacker->EmitSound( "Weapon.HitWorld" );
					m_impactSoundInterval.Start(SurvivorMeleeHitSoundIntervalTimer.GetFloat());
				}
			}
		}
	}
#else
	/* No decals for bashing
	CBaseEntity *struck = trace.m_pEnt;
	if ( !struck )
		return false;

	if ( struck->index == 0 )
		return false;

	CTerrorPlayer *attacker = GetPlayerOwner();
	if (attacker == NULL)
		return false;

	UTIL_ImpactTrace( &trace, DMG_CLUB );
	*/
#endif

#ifdef CLIENT_DLL
	// Rumble for the person doing the bashing.
	if( struck->IsPlayer() || struck->IsNextBot() )
	{
		RumbleEffect( XBX_GetActiveUserId(), RUMBLE_SHOTGUN_SINGLE, 0, RUMBLE_FLAG_RESTART );
	}
#endif

	return false;
	};
#ifdef GAME_DLL
	if ( Named::CTerrorWeapon_OnHit.m_Listener )
	{
		Vector swingVector = input_swingVector;
		return Named::CTerrorWeapon_OnHit.Invoke( [&]() { return runOriginal( swingVector ); },
			this, trace, swingVector, firstTime );
	}
#endif
	return runOriginal( input_swingVector );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Do collision with players and objects
 */
bool CTerrorWeapon::TestSwingCollision( const Vector &swingVector )
{
	CTerrorPlayer *attacker = GetPlayerOwner();
	if (attacker == NULL)
		return false;

#ifdef GAME_DLL
	if ( m_isStomp )
		return false;
#endif

	trace_t trace;

	const Vector start = attacker->Weapon_ShootPosition();
	const Vector end = attacker->Weapon_ShootPosition() + m_swingRange * swingVector;

	const float hullSize = 3.0f;
	Vector mins( -hullSize, -hullSize, -hullSize );
	Vector maxs(  hullSize,  hullSize,  hullSize );
	CTraceFilterSimpleListNoGhosts traceFilter( COLLISION_GROUP_NONE );
	traceFilter.AddEntityToIgnore( attacker );
	for ( int i=0; i<m_struckCount; ++i )
	{
		if ( !m_struck[i] )
			continue;

		// Swing through players and zombies after the first contact.  This lets us hit an incap
		// player and the survivor or zombie standing on top of him.
		if ( !m_struck[i]->MyCombatCharacterPointer() )
			continue;

		traceFilter.AddEntityToIgnore( m_struck[i] );
	}

#ifdef CLIENT_DLL
	traceFilter.AddEntityToIgnore( CBaseEntity::Instance( 0 ) );
#endif

	int mask = MASK_SOLID|CONTENTS_DEBRIS|CONTENTS_HITBOX;
	UTIL_TraceHull( start, end, mins, maxs, mask, &traceFilter, &trace );

	if ( ZombieShowSwings.GetBool() )
	{
		if ( ZombieShowSwings.GetInt() > 1 )
		{
			NDebugOverlay::SweptBox( start, end, mins, maxs, vec3_angle, 255, 255, 0, 255, 3.0f );
		}
		else
		{
			NDebugOverlay::Line( start, end, 255, 255, 0, true, 1.0f );
		}
	}
	
	if (trace.DidHit())
	{
		CBaseEntity *struck = trace.m_pEnt;
#ifdef GAME_DLL
		CTerrorPlayer *struckPlayer = ToTerrorPlayer( struck );
#endif

		if (struck == NULL)
			return false;

#ifdef GAME_DLL
		CDisablePredictionFiltering sendToAll;

		if ( struckPlayer )
		{
			// no damage, swing vector is from survivor-survivor for predictability
			if ( attacker->IsOnASurvivorTeam() && IsASurvivorTeam( struck->GetTeamNumber() ) )
			{
				// If we're swinging at infected, don't hit nearby teammates unless they're being choked or pounced
				if ( m_initialSwingTargets > 0 && !(struckPlayer->IsTongueVictim() || struckPlayer->IsPounceVictim() || struckPlayer->IsPummelVictim() || struckPlayer->IsJockeyVictim()  ) )
				{
					// track the player we didn't hit
					MarkAsHit( struck );
					return false;
				}

				// can shove fellow survivors if they're on the ground or being strangled
				if ( struck->GetGroundEntity() == NULL && !struckPlayer->IsTongueVictim() )
				{
					// track the player we didn't hit
					MarkAsHit( struck );
					return false;
				}

				if ( struckPlayer->IsIncapacitatedRevivable() )
				{
					// track the player we didn't hit
					MarkAsHit( struck );
					return false;
				}

				// determine where in the swing we are - only hit survivors in a narrow arc (unless they are on a tongue)
				Vector dir = struck->GetAbsOrigin() - attacker->GetAbsOrigin();
				dir.z = 0;
				dir.NormalizeInPlace();

				Vector forward;
				attacker->EyeVectors( &forward );
				forward.z = 0;
				forward.NormalizeInPlace();

				float dot = dir.Dot( forward );
				if ( dot < ZombieGunSurvivorShoveDot.GetFloat() && !struckPlayer->IsTongueVictim() )
				{
					// track the player we didn't hit
					MarkAsHit( struck );
					return false;
				}
			}
		}
#endif

		// dont hit same entity twice during swing
		if ( HasBeenPreviouslyHit( struck ) )
		{
			return OnHit( trace, swingVector, false );
		}

		// track the entity we hit
		MarkAsHit( struck );

		// Deal damage and play the effects
		return OnHit( trace, swingVector, true );
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
float CTerrorWeapon::SwingYawStart( void ) const
{
	return -45.0f;
}


//--------------------------------------------------------------------------------------------------------
float CTerrorWeapon::SwingYawEnd( void ) const
{
	return 45.0f;
}

//--------------------------------------------------------------------------------------------------------
Vector CTerrorWeapon::GetSwingForward( void )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if (player == NULL)
		return Vector( 0, 0, 0 );

	Vector forward, right, up;
	player->EyeVectors( &forward, &right, &up );

	return forward;
}

//--------------------------------------------------------------------------------------------------------
/**
 * Deal damage to objects in our swing arc.
 * Server-side.
 */
void CTerrorWeapon::DoSwing( void )
{
	VPROF( "CTerrorWeapon::DoSwing" );

	CTerrorPlayer *player = GetPlayerOwner();
	if (player == NULL)
		return;

#ifndef CLIENT_DLL
	// Move other players back to history positions based on local player's lag
	lagcompensation->StartLagCompensation( player, LAG_COMPENSATE_BOUNDS );
#endif // CLIENT_DLL

	Vector forward = GetSwingForward();

	// determine where in the swing we are
	float percent = clamp( m_swingTimer.GetElapsedTime()/m_swingTimer.GetCountdownDuration(), 0.0f, 1.0f );

	// turn the swing into angles
	QAngle swingAngles;
	VectorAngles( forward, swingAngles );

	// add in the yaw based on deltaT
	swingAngles[YAW] += SwingYawStart() * (1-percent);
	swingAngles[YAW] += SwingYawEnd() * percent;
	swingAngles[PITCH] += SwingPitchStart() * (1-percent);
	swingAngles[PITCH] += SwingPitchEnd() * percent;

	// turn back to a vector
	Vector swingVector;
	AngleVectors( swingAngles, &swingVector );

	// sweep from last position to current
	if (m_lastSwingVector != vec3_origin)
	{
		// if we're on our first swing, do an extra subdivision, and start at fraction 0.  This keeps an odd
		// number of SwingCollisions, and gets the rightmost edge of the sweep.  This is important for players
		// on poor connections - if they only get the first and last DoSwing, this will give them a decent arc
		// and get the center trace down the player's eye vectors.
		const int subDivisions = (m_numSwingTries) ? 3 : 4;
		const int start = (m_numSwingTries) ? 1 : 0;

		for( int i=start; i<=subDivisions; ++i )
		{
			float t = (float)i/(float)subDivisions;
			Vector lerpSwingVector = m_lastSwingVector + t * (swingVector - m_lastSwingVector);
			lerpSwingVector.NormalizeInPlace();
			
			if ( TestSwingCollision( lerpSwingVector ) )
			{
				m_swingTimer.Invalidate();
			}
		}

		++m_numSwingTries;
	}

	m_lastSwingVector = swingVector;

#ifndef CLIENT_DLL
	lagcompensation->FinishLagCompensation( player );
#endif // CLIENT_DLL
}


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL 
void CTerrorWeapon::OverrideMouseInput( float *x, float *y )
{
	CTerrorPlayer *owner = GetPlayerOwner();
	if( owner == NULL || !owner->IsIncapacitated() )
		return;

	if( m_dizzyDirectionTimer.IsElapsed() )
	{
		m_dizzyDirectionTimer.Start(SurvivorIncapacitatedDizzyTimer.GetFloat());
		m_dizzyX = RandomFloat(-1.0f * SurvivorIncapacitatedDizzySeverity.GetFloat(), SurvivorIncapacitatedDizzySeverity.GetFloat());
		m_dizzyY = RandomFloat(-1.0f * SurvivorIncapacitatedDizzySeverity.GetFloat(), SurvivorIncapacitatedDizzySeverity.GetFloat());
	}

	*x += m_dizzyX;
	*y += m_dizzyY;
}

//-----------------------------------------------------------------------------
// Purpose: Don't draw pickup effects when we level transition
//-----------------------------------------------------------------------------
bool CTerrorWeapon::ShouldDrawPickup( void )
{
	if ( m_bPickedUpOnTransition )
		return false;

	return BaseClass::ShouldDrawPickup();
}

#endif


//--------------------------------------------------------------------------------------------------------
const char *CTerrorWeapon::GetViewModel( int viewmodelindex /* = 0  */ ) const
{
	CTerrorPlayer *player = GetPlayerOwner();

	if ( player && player->IsOnASurvivorTeam() )
	{
		return GetTerrorWeaponData().GetViewModelName( SurvivorCharacterName( player->GetCharacter() ), IsDualWielding() );
	}

	return BaseClass::GetViewModel();
}

#ifdef GAME_DLL

//--------------------------------------------------------------------------------------------------------
bool CTerrorWeapon::ShouldPrecache( void )
{
	if ( TheDirector )
	{
		CDirectorItemManager *pItemManager = TheDirector->GetItemManager();
		if ( pItemManager )
		{
			return pItemManager->IsWeaponAllowedToExist( GetWeaponID() );
		}
	}

	return false;
}

#endif

//--------------------------------------------------------------------------------------------------------
void CTerrorWeapon::Precache( void )
{
	BaseClass::Precache();

	PrecacheEffect( "ExplosionForce" );
	if ( IsPrecacheAllowed() )
	{
		GetTerrorWeaponData().Precache();

		PrecacheParticleSystem( "weapon_laser_sight" );
		PrecacheParticleSystem( "weapon_laser_sight_FP" );
		PrecacheParticleSystem( "weapon_laser_sight_worldmodel" );
	}
}

//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL
bool CTerrorWeapon::Simulate( void )
{
	BaseClass::Simulate();
	return true;
}


//--------------------------------------------------------------------------------------------------------
CStudioHdr *CTerrorWeapon::OnNewModel( void )
{
	CStudioHdr *ret = BaseClass::OnNewModel();

	m_flashlightAttachment = LookupAttachment( "flashlight" );

	return ret;
}

//----------------------------------------------------------------------------
// Sets stencil for both fast- and slow- path rendering
//----------------------------------------------------------------------------
bool CTerrorWeapon::ComputeStencilState( ShaderStencilState_t *pStencilState )
{
	C_BaseCombatCharacter *pCombatChar = GetOwner();
	if ( pCombatChar && pCombatChar->IsPlayer() && ( m_iState == WEAPON_IS_ACTIVE ) )
	{
		if ( ComputeGlowStencilState( ToBasePlayer( GetOwner() ), pStencilState ) )
			return true;
	}
	return BaseClass::ComputeStencilState( pStencilState );
}

#endif // CLIENT_DLL

#define MAX_BLOODY_WEAPON_LEVEL 10

//--------------------------------------------------------------------------------------------------------
void CTerrorWeapon::BloodyWeapon_Increment( void )
{
	// 20% per
	m_iBloodyWeaponLevel = clamp( m_iBloodyWeaponLevel + 2, 0, MAX_BLOODY_WEAPON_LEVEL );
}

//--------------------------------------------------------------------------------------------------------
float CTerrorWeapon::GetBloodyWeaponPercent( void ) const
{
	if ( UTIL_IsLowViolence() )
		return 0.0f;

	return ( 0.1f * m_iBloodyWeaponLevel );
}

//--------------------------------------------------------------------------------------------------------
const char *CTerrorWeapon::GetResponseRulesWeaponName( void ) const
{
	return GetCSWpnData().GetResponseRulesName();
}

//--------------------------------------------------------------------------------------------------------
CBaseEntity::UseType GetUseTypeForWeapon( CBaseEntity *pActivator, CSWeaponID weaponID, int ammoInWeapon, int extraAmmo, CSWeaponID *weaponIDToDrop, bool bUpgraded )
{
	if ( !pActivator || !pActivator->IsPlayer() )
	{
		if ( weaponIDToDrop )
		{
			*weaponIDToDrop = WEAPON_NONE;
		}
		return CBaseEntity::USE_NORMAL;
	}

	CTerrorPlayer *player = assert_cast< CTerrorPlayer* >( pActivator );
	if ( !player->CanUseWeapon( weaponID ) )
	{
		return CBaseEntity::USE_DUPLICATE;
	}

	// WEAPON_AMMO is not really a weapon...
	if ( weaponID == WEAPON_AMMO )
	{
		CTerrorWeapon *pPrimaryWeapon = ToTerrorWeapon( player->Weapon_GetSlot( WEAPON_SLOT_PRIMARY ) );
		if ( pPrimaryWeapon && pPrimaryWeapon->UsesPrimaryAmmo() )
		{
			CSWeaponID weaponID = pPrimaryWeapon->GetWeaponID();

			// low priority glow, no helping hand for weapons that cannot refill ammo
			if ( weaponID == WEAPON_GRENADE_LAUNCHER || weaponID == WEAPON_RIFLE_M60 )
			{
				return CBaseEntity::USE_DUPLICATE;
			}

			CCSWeaponInfo *info = GetWeaponInfo( weaponID );
			if ( info && GetAmmoDef() )
			{		
				// Determine how many bullets the player is really carrying given clips and "overages" allowed when using an ammo pile
				int iMaxCarry = GetAmmoDef()->MaxCarry( info->iAmmoType, player );
				int iMaxClip = pPrimaryWeapon->GetMaxClip1();
				int iRealMax = iMaxCarry + iMaxClip;

				// Players can have max + clip size
				int iCurrentAmmo = player->GetAmmoCount( info->iAmmoType );
				int iCurrentClip = pPrimaryWeapon->Clip1();

				// if they have a clip full up upgrades, then those bullets do not count
				if ( pPrimaryWeapon->GetUpgradedPrimaryAmmoCount() > 0 )
				{
					iCurrentClip -= pPrimaryWeapon->GetUpgradedPrimaryAmmoCount();
				}

				// If their current total is less than their true max, they can pick up more
				if ( ( iCurrentAmmo + iCurrentClip ) < iRealMax )
					return CBaseEntity::USE_NORMAL;

			}
		}

		return CBaseEntity::USE_DUPLICATE;
	}

	CBaseEntity::UseType useType = CBaseEntity::USE_NORMAL;

	CCSWeaponInfo *pInfo = GetWeaponInfo( weaponID );
	if ( !pInfo )
		return useType;

	CSWeaponID weaponToDrop = WEAPON_NONE;

	CTerrorWeapon *pMyWeapon = ToTerrorWeapon( player->Weapon_GetSlot( pInfo->iSlot ) );
	if ( pMyWeapon )
	{
		weaponToDrop = pMyWeapon->GetWeaponID();

		if ( weaponID == pMyWeapon->GetWeaponID() )
		{
			if ( weaponID == WEAPON_PISTOL && !pMyWeapon->IsDualWielding() )
			{
				useType = CBaseEntity::USE_NORMAL;
			}
			else if ( ( weaponID == WEAPON_MELEE ) || ( weaponID == WEAPON_CHAINSAW ) )
			{
				// Always allow user to swap out melee weapons. (sjb)  And chainsaws. (cac)
				useType = CBaseEntity::USE_NORMAL;
			}
			else if ( bUpgraded )
			{
				useType = CBaseEntity::USE_NORMAL;
			}
			else
			{
				// let us pick up the same weapon if it has more ammo
				CCSWeaponInfo *info = GetWeaponInfo( weaponToDrop );
				if ( info )
				{
					int playerAmmo = player->GetAmmoCount( info->iAmmoType );
					if ( ( playerAmmo + pMyWeapon->m_iClip1 ) < ( extraAmmo + ammoInWeapon ) )
					{
						return CBaseEntity::USE_NORMAL;
					}
				}

				useType = CBaseEntity::USE_DUPLICATE;
			}
		}
		else if ( pInfo->iSlot == WEAPON_SLOT_PRIMARY )
		{
			TerrorWeaponTier weaponTier = pInfo->GetWeaponTier();

			CCSWeaponInfo *pMyWeaponInfo = GetWeaponInfo( pMyWeapon->GetWeaponID() );
			if ( pMyWeaponInfo )
			{
				TerrorWeaponTier myWeaponTier = pMyWeaponInfo->GetWeaponTier();

				if ( myWeaponTier > weaponTier )
				{
					useType = CBaseEntity::USE_DOWNGRADE;
				}
				else if ( myWeaponTier < weaponTier )
				{
					useType = CBaseEntity::USE_UPGRADE;
				}
			}
		}
	}

	if ( weaponIDToDrop )
	{
		*weaponIDToDrop = weaponToDrop;
	}

	return useType;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorWeaponInfo::Precache( void ) const
{
	BaseClass::Precache();

#ifdef GAME_DLL
	ViewmodelMap::IndexType_t i;
	for ( i = m_viewmodelAddons.FirstInorder(); i != m_viewmodelAddons.InvalidIndex(); i = m_viewmodelAddons.NextInorder( i ) )
	{
		CBaseEntity::PrecacheModel( m_viewmodelAddons[i] );
	}

	if ( *m_dualViewModel )
	{
		CBaseEntity::PrecacheModel( m_dualViewModel );
	}

	if ( *m_worldModel )
	{
		CBaseEntity::PrecacheModel( m_worldModel );
	}
#endif
}


//--------------------------------------------------------------------------------------------------------
const CTerrorWeaponInfo &CTerrorWeapon::GetTerrorWeaponData( void ) const
{
	const FileWeaponInfo_t *baseInfo = &GetWpnData();
	const CTerrorWeaponInfo *info = assert_cast<const CTerrorWeaponInfo *>( baseInfo );
	Assert( info );

	return *info;
}


//--------------------------------------------------------------------------------------------------------
FileWeaponInfo_t* CreateWeaponInfo()
{
	return new CTerrorWeaponInfo;
}


//--------------------------------------------------------------------------------------------------------
CTerrorWeaponInfo::CTerrorWeaponInfo()
{
	m_verticalPunch = 1.0f;
	m_horizontalPunch = 0.5f;
	m_horizontalPunchDirChance = 10.0f;
	m_spreadPerShot = 1.0f;
	m_maxSpread = 30.0f;
	m_spreadDecay = 5.0f;
	m_minDuckingSpread = 0.0f;
	m_minStandingSpread = 0.8f;
	m_minInAirSpread = 1.5f;
	m_maxMovementSpread = 5.0f;
	m_pelletScatter.Init();
	m_reloadDuration = 0.0f;
	m_dualReloadDuration = 0.0f;
	m_deployDuration = 0.0f;
	m_dualDeployDuration = 0.0f;
	m_viewmodelAddons.SetLessFunc( CaselessStringLessThan );
	m_dualViewModel[0] = m_dualPlayerModel[0] = '\0';
	m_addonAttachmentName[0] = '\0';
	m_worldModel[0] = '\0';

	m_penetrationNumLayers = 1;
	m_penetrationPower = 0;
	m_penetrationMaxDistance = 0;
	m_characterPenetrationMaxDistance = 0;
	m_flGainRange = 0.0f;

	m_maxAutoAimDeflection1 = 0.08f;
	m_maxAutoAimRange1 = 2160.0f;//180 feet
	m_weaponAutoAimScale = 1.0f;

	m_loadoutSlots = 1;

	m_vecAddonOffset = vec3_origin;
	m_vecAddonAngles = vec3_angle;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorWeaponInfo::RemoveViewmodels( void )
{
	ViewmodelMap::IndexType_t i;
	for ( i = m_viewmodelAddons.FirstInorder(); i != m_viewmodelAddons.InvalidIndex(); i = m_viewmodelAddons.NextInorder( i ) )
	{
		delete[] m_viewmodelAddons.Key(i);
		delete[] m_viewmodelAddons[i];
	}
	m_viewmodelAddons.RemoveAll();
}


//--------------------------------------------------------------------------------------------------------
CTerrorWeaponInfo::~CTerrorWeaponInfo()
{
	RemoveViewmodels();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorWeaponInfo::Parse( KeyValues *pKeyValuesData, const char *szWeaponName )
{
	BaseClass::Parse( pKeyValuesData, szWeaponName );

	m_verticalPunch				= pKeyValuesData->GetFloat( "VerticalPunch", m_verticalPunch );
	m_horizontalPunch			= pKeyValuesData->GetFloat( "HorizontalPunch", m_horizontalPunch );
	m_horizontalPunchDirChance	= pKeyValuesData->GetFloat( "HorizontalPunchDirChance", m_horizontalPunchDirChance );
	m_spreadPerShot				= pKeyValuesData->GetFloat( "SpreadPerShot", m_spreadPerShot );
	m_maxSpread					= pKeyValuesData->GetFloat( "MaxSpread", m_maxSpread );
	m_spreadDecay				= pKeyValuesData->GetFloat( "SpreadDecay", m_spreadDecay );
	m_minDuckingSpread			= pKeyValuesData->GetFloat( "MinDuckingSpread", m_minDuckingSpread );
	m_minStandingSpread			= pKeyValuesData->GetFloat( "MinStandingSpread", m_minStandingSpread );
	m_minInAirSpread			= pKeyValuesData->GetFloat( "MinInAirSpread", m_minInAirSpread );
	m_maxMovementSpread			= pKeyValuesData->GetFloat( "MaxMovementSpread", m_maxMovementSpread );
	m_pelletScatter[PITCH]		= pKeyValuesData->GetFloat( "PelletScatterPitch", m_pelletScatter[PITCH] );
	m_pelletScatter[YAW]		= pKeyValuesData->GetFloat( "PelletScatterYaw", m_pelletScatter[YAW] );
	m_reloadDuration			= pKeyValuesData->GetFloat( "ReloadDuration", m_reloadDuration );
	m_dualReloadDuration		= pKeyValuesData->GetFloat( "DualReloadDuration", m_dualReloadDuration );
	m_deployDuration			= pKeyValuesData->GetFloat( "DeployDuration", m_deployDuration );
	m_dualDeployDuration		= pKeyValuesData->GetFloat( "DualDeployDuration", m_dualDeployDuration );

	m_penetrationNumLayers		= pKeyValuesData->GetFloat( "PenetrationNumLayers", m_penetrationNumLayers );
	m_penetrationPower			= pKeyValuesData->GetFloat( "PenetrationPower", m_penetrationPower );
	m_penetrationMaxDistance	= pKeyValuesData->GetFloat( "PenetrationMaxDistance", m_penetrationMaxDistance );
	m_characterPenetrationMaxDistance = pKeyValuesData->GetFloat( "CharacterPenetrationMaxDistance", m_characterPenetrationMaxDistance );
	m_flGainRange				= pKeyValuesData->GetFloat( "GainRange", m_flGainRange );

	m_maxAutoAimDeflection1		= pKeyValuesData->GetFloat( "MaxAutoAimDeflection1", m_maxAutoAimDeflection1 );
	m_maxAutoAimRange1			= pKeyValuesData->GetFloat( "MaxAutoAimRange1", m_maxAutoAimRange1 );
	m_weaponAutoAimScale		= pKeyValuesData->GetFloat( "WeaponAutoAimScale", m_weaponAutoAimScale );

	m_loadoutSlots				= pKeyValuesData->GetInt( "LoadoutSlots", m_loadoutSlots );


	Q_strncpy( m_dualViewModel, pKeyValuesData->GetString( "viewmodel_dual" ), sizeof( m_dualViewModel ) );
	V_strncpy( m_dualPlayerModel, pKeyValuesData->GetString( "playermodel_dual" ), sizeof( m_dualPlayerModel ) );
	V_strncpy( m_addonAttachmentName, pKeyValuesData->GetString( "AddonAttachment" ), sizeof( m_addonAttachmentName ) );
	V_strncpy( m_worldModel, pKeyValuesData->GetString( "worldmodel" ), sizeof( m_addonAttachmentName ) );

	RemoveViewmodels();

	KeyValues *characterViewmodels = pKeyValuesData->FindKey( "CharacterViewmodelAddon", false );
	if ( characterViewmodels )
	{
		KeyValues *value = characterViewmodels->GetFirstValue();
		while ( value )
		{
			const char *characterName = value->GetName();
			const char *modelName = value->GetString();

			int index = m_viewmodelAddons.Find( characterName );
			if ( index == m_viewmodelAddons.InvalidIndex() )
			{
				m_viewmodelAddons.Insert( CloneString(characterName), CloneString(modelName) );
			}
			else
			{
				delete[] m_viewmodelAddons[index];
				m_viewmodelAddons[index] = CloneString(modelName);
			}

			value = value->GetNextValue();
		}
	}

	ParseVector( pKeyValuesData, "addon_offset", m_vecAddonOffset );
	ParseAngles( pKeyValuesData, "addon_angles", m_vecAddonAngles );
}


//--------------------------------------------------------------------------------------------------------
const char *CTerrorWeaponInfo::GetViewModelName( const char *character, bool dualWielding ) const
{
	if ( dualWielding && *m_dualViewModel )
	{
		return m_dualViewModel;
	}

	return szViewModel;
}


//--------------------------------------------------------------------------------------------------------
const char *CTerrorWeaponInfo::GetViewModelAddonName( const char *character, bool dualWielding ) const
{
	int index = m_viewmodelAddons.Find( character );
	if ( index != m_viewmodelAddons.InvalidIndex() )
	{
		return m_viewmodelAddons[index];
	}

	return "";
}

//--------------------------------------------------------------------------------------------------------
const char *CTerrorWeaponInfo::GetWorldModel( void ) const
{
	if ( *m_worldModel )
		return m_worldModel;

	return szWorldModel;	// what is called "playermodel" in the scripts.
}

//--------------------------------------------------------------------------------------------------------
Vector CTerrorWeaponInfo::GetAddonOffset( void ) const
{
	return m_vecAddonOffset;
}

//--------------------------------------------------------------------------------------------------------
QAngle CTerrorWeaponInfo::GetAddonAngles( void ) const
{
	return m_vecAddonAngles;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorWeaponInfo::Reload( void )
{
	char sz[128];
	Q_snprintf( sz, sizeof( sz ), "scripts/%s", szClassName );
	KeyValues *pKV = ReadEncryptedKVFile( filesystem, sz, g_pGameRules->GetEncryptionKey() );
	if ( !pKV )
		return;

	Parse( pKV, szClassName );
	pKV->deleteThis();
}


//--------------------------------------------------------------------------------------------------------
CTerrorWeaponInfo *CTerrorWeaponInfo::GetWeaponInfo( CSWeaponID weaponID )
{
	return assert_cast< CTerrorWeaponInfo * >(::GetWeaponInfo( weaponID ) );
}



//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL
CON_COMMAND_F( weapon_reparse_client, "Reloads the weapon script files", FCVAR_CHEAT )
#else
CON_COMMAND_F( weapon_reparse_server, "Reloads the weapon script files", FCVAR_CHEAT )
#endif
{
	for ( int weaponID=WEAPON_NONE; weaponID<WEAPON_MAX; ++weaponID )
	{
		CTerrorWeaponInfo *info = assert_cast< CTerrorWeaponInfo * >(GetWeaponInfo( (CSWeaponID)weaponID ));
		if ( info )
		{
			info->Reload();
		}
	}
}

//--------------------------------------------------------------------------------------------------------
