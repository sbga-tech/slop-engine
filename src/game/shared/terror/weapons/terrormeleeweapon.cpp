//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#ifdef GAME_DLL
#include "namedpoints.h"
#endif
#include "terrormeleeweapon.h"
#include "sharedfunctorutils.h"

// Server specific.
#if !defined( CLIENT_DLL )
#include "terrorplayer.h"
#include "ilagcompensationmanager.h"
#include "debugoverlay_shared.h"
#include "terrorfunctorutils.h"
#include "te_effect_dispatch.h"
#include "effect_dispatch_data.h"
#include "zombiebot/infected/infected.h"
#include "abilities/tongueserver.h"
// Client specific.
#else
#include "clientterrorplayer.h"
#include "c_rumble.h"
#include "rumble_shared.h"
#include "c_te_effect_dispatch.h"
#include "clientfunctorutils.h"
#endif

#include "terrorgamerules.h"
#include "rumble_shared.h"
#include "activitylist.h"
#include "eventlist.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar melee_show_swing( "melee_show_swing", "0", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar melee_range( "melee_range", "70", FCVAR_CHEAT | FCVAR_REPLICATED );// Any longer, and most swings hit the ground under the player and make noise! (sjb)
ConVar melee_combo_reset_time( "melee_combo_reset_time", "1.2", FCVAR_CHEAT | FCVAR_REPLICATED, "Seconds after a swing until we reset the combo activities" );

extern ConVar TongueBulletRadius;// For chopping tongues with melee weapons

//=============================================================================
//
// TFWeaponBase Melee tables.
//
IMPLEMENT_NETWORKCLASS_ALIASED( TerrorMeleeWeapon, DT_TerrorMeleeWeapon )

BEGIN_NETWORK_TABLE( CTerrorMeleeWeapon, DT_TerrorMeleeWeapon )
#if !defined( CLIENT_DLL )
	SendPropTime( SENDINFO( m_flLastAttackTime ) ),
	SendPropInt( SENDINFO( m_hMeleeWeaponInfo ), 4, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_iNextPrimaryAttackIndex ), 4, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_iNextStrongAttackIndex ), 4, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_iNextSecondaryAttackIndex ), 4, SPROP_UNSIGNED ),
	SendPropBool( SENDINFO( m_bInMeleeSwing ) ),
	SendPropDataTable( SENDINFO_DT(m_meleeSwingTimer), &REFERENCE_SEND_TABLE(DT_CountdownTimer) ),
#else
	RecvPropTime( RECVINFO( m_flLastAttackTime ) ),
	RecvPropInt( RECVINFO( m_hMeleeWeaponInfo ) ),
	RecvPropInt( RECVINFO( m_iNextPrimaryAttackIndex ) ),
	RecvPropInt( RECVINFO( m_iNextStrongAttackIndex ) ),
	RecvPropInt( RECVINFO( m_iNextSecondaryAttackIndex ) ),
	RecvPropInt( RECVINFO( m_bInMeleeSwing ) ),
	RecvPropDataTable( RECVINFO_DT(m_meleeSwingTimer), 0, &REFERENCE_RECV_TABLE(DT_CountdownTimer) ),
#endif
END_NETWORK_TABLE()

#if defined( CLIENT_DLL )
BEGIN_PREDICTION_DATA( CTerrorMeleeWeapon )
	DEFINE_PRED_FIELD( m_flLastAttackTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_iNextPrimaryAttackIndex, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_iNextStrongAttackIndex, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_iNextSecondaryAttackIndex, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_bInMeleeSwing, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_TYPEDESCRIPTION( m_meleeSwingTimer, CountdownTimer ),
END_PREDICTION_DATA()
#endif

LINK_ENTITY_TO_CLASS( weapon_melee, CTerrorMeleeWeapon );
PRECACHE_WEAPON_REGISTER( weapon_melee );

// Server specific.

#if !defined( CLIENT_DLL ) 
BEGIN_DATADESC( CTerrorMeleeWeapon )
	DEFINE_KEYFIELD( m_strMapSetScriptName, FIELD_STRING, "melee_script_name" ),
END_DATADESC()
#endif


// -----------------------------------------------------------------------------
// Purpose: Constructor.
// -----------------------------------------------------------------------------
CTerrorMeleeWeapon::CTerrorMeleeWeapon()
{
	m_strMapSetScriptName = NULL_STRING;
	m_flLastAttackTime = 0.0f;
	m_hMeleeWeaponInfo = g_MeleeWeaponInfoStore.GetInvalidHandle();
}

// -----------------------------------------------------------------------------
// Purpose:
// -----------------------------------------------------------------------------
void CTerrorMeleeWeapon::Precache()
{
	// precache all the weapon assets in the melee weapon scripts
	BaseClass::Precache();

	PrecacheEffect( "bloodslash" );
}

// -----------------------------------------------------------------------------
// Purpose:
// -----------------------------------------------------------------------------
void CTerrorMeleeWeapon::Spawn()
{
	// Get the weapon information.
	WEAPON_FILE_INFO_HANDLE	hWpnInfo = LookupWeaponInfoSlot( GetClassname() );
	Assert( hWpnInfo != GetInvalidWeaponInfoHandle() );
	CTerrorWeaponInfo *pWeaponInfo = dynamic_cast< CTerrorWeaponInfo* >( GetFileWeaponInfoFromHandle( hWpnInfo ) );
	Assert( pWeaponInfo && "Failed to get CTerrorWeaponInfo in melee weapon spawn" );
	m_pWeaponInfo = pWeaponInfo;
	Assert( m_pWeaponInfo );

	Precache();

	// No ammo.
	m_iClip1 = -1;

	// If we are map placed, set our type
	if ( m_strMapSetScriptName != NULL_STRING )
	{
		MELEE_WEAPON_INFO_HANDLE hMeleeWeaponInfo = g_MeleeWeaponInfoStore.GetInfoHandle( STRING(m_strMapSetScriptName) );
		if ( hMeleeWeaponInfo != g_MeleeWeaponInfoStore.GetInvalidHandle() )
		{
			SetMeleeWeaponInfoHandle( hMeleeWeaponInfo );
		}
	}

	m_iNextPrimaryAttackIndex = 0;
	m_iNextStrongAttackIndex = 0;
	m_iNextSecondaryAttackIndex = 0;

	m_pCurrentAttackAnim = NULL;

	m_flCurrentSwingPercentage = 0.0f;

	BaseClass::Spawn();
}

//-----------------------------------------------------------------------------
void CTerrorMeleeWeapon::SetMeleeWeaponInfoHandle( MELEE_WEAPON_INFO_HANDLE hInfo )
{
	Assert( g_MeleeWeaponInfoStore.GetMeleeWeaponInfo( hInfo ) );

	m_hMeleeWeaponInfo = hInfo;
}

//-----------------------------------------------------------------------------
MELEE_WEAPON_INFO_HANDLE CTerrorMeleeWeapon::GetMeleeWeaponInfoHandle( void ) const
{
	return m_hMeleeWeaponInfo;
}

//-----------------------------------------------------------------------------
CMeleeWeaponInfo *CTerrorMeleeWeapon::GetMeleeWeaponInfo( void ) const
{
	return g_MeleeWeaponInfoStore.GetMeleeWeaponInfo(m_hMeleeWeaponInfo);
}

//-----------------------------------------------------------------------------
Activity CTerrorMeleeWeapon::WeaponTranslateMainActivity( Activity actDesired )
{
	CMeleeWeaponInfo *pInfo = GetMeleeWeaponInfo();
	if ( pInfo )
	{
		switch( actDesired )
		{
			case ACT_IDLE:
				return (Activity)ActivityList_IndexForName( pInfo->m_szActivityIdle );
			case ACT_WALK:
				return (Activity)ActivityList_IndexForName( pInfo->m_szActivityWalk );
			case ACT_RUN:
				return (Activity)ActivityList_IndexForName( pInfo->m_szActivityRun );
			case ACT_CROUCHIDLE:
				return (Activity)ActivityList_IndexForName( pInfo->m_szActivityCrouchIdle );
			case ACT_WALK_CROUCH:
				return (Activity)ActivityList_IndexForName( pInfo->m_szActivityCrouchWalk );
			case ACT_RUN_CROUCH:
				return (Activity)ActivityList_IndexForName( pInfo->m_szActivityCrouchRun );
			case ACT_IDLE_INJURED:
				return (Activity)ActivityList_IndexForName( pInfo->m_szActivityIdleInjured );
			case ACT_WALK_INJURED:
				return (Activity)ActivityList_IndexForName( pInfo->m_szActivityWalkInjured );
			case ACT_RUN_INJURED:
				return (Activity)ActivityList_IndexForName( pInfo->m_szActivityRunInjured );
			case ACT_IDLE_CALM:
				return (Activity)ActivityList_IndexForName( pInfo->m_szActivityIdleCalm );
			case ACT_WALK_CALM:
				return (Activity)ActivityList_IndexForName( pInfo->m_szActivityWalkCalm );
			case ACT_RUN_CALM:
				return (Activity)ActivityList_IndexForName( pInfo->m_szActivityRunCalm );
			case ACT_JUMP:
				return (Activity)ActivityList_IndexForName( pInfo->m_szActivityJump );
		}
	}

	return actDesired;
}

//-----------------------------------------------------------------------------
Activity CTerrorMeleeWeapon::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	if ( m_pCurrentAttackAnim )
	{
		if ( m_pCurrentAttackAnim->m_playerActivityIdle != ACT_INVALID && mainActivity == ACT_IDLE )
		{
			return m_pCurrentAttackAnim->m_playerActivityIdle;
		}
		
		return m_pCurrentAttackAnim->m_playerActivity;
	}

	return BaseClass::GetWeaponFireActivity( animEvent, mainActivity );
}

//-----------------------------------------------------------------------------
Activity CTerrorMeleeWeapon::GetWeaponDeployActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	CMeleeWeaponInfo *pInfo = GetMeleeWeaponInfo();
	if ( pInfo )
	{
		return (Activity)ActivityList_IndexForName( pInfo->m_szActivityDeploy );
	}

	return BaseClass::GetWeaponDeployActivity( animEvent, mainActivity );
}

//-----------------------------------------------------------------------------
Activity CTerrorMeleeWeapon::GetWeaponBaseShoveActivity()
{
	CMeleeWeaponInfo *pInfo = GetMeleeWeaponInfo();
	if ( pInfo )
	{
		return (Activity)ActivityList_IndexForName( pInfo->m_szActivityShove );
	}

	return ACT_INVALID;
}

//-----------------------------------------------------------------------------
const char *CTerrorMeleeWeapon::GetViewModel( int viewmodelindex /* = 0  */ ) const
{
	CMeleeWeaponInfo *pInfo = GetMeleeWeaponInfo();
	if ( pInfo )
	{
		return pInfo->m_szViewModel;
	}

	return BaseClass::GetViewModel();
}


//-----------------------------------------------------------------------------
const char *CTerrorMeleeWeapon::GetWorldModel( void ) const
{
	CMeleeWeaponInfo *pInfo = GetMeleeWeaponInfo();
	if ( pInfo )
	{
		return pInfo->m_szWorldModel;
	}

	return BaseClass::GetViewModel();
}

// -----------------------------------------------------------------------------
void CTerrorMeleeWeapon::PrimaryAttack()
{
	// Get the current player.
	CTerrorPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	// No attacking at all when grabbed by a smoker, even in the early stages, or we can cut the tongue ourselves
	if ( pPlayer->IsTongueVictim() )
		return;	

	if ( !pPlayer->CanAttack() )
	{
		DevMsg( "melee attack failed - !player->CanAttack()\n" );
		return;
	}

	// holstered weapon...
	if ( !IsWeaponVisible() )
	{
		DevMsg( "melee attack failed - !IsWeaponVisible()\n" );
		return;
	}

	if ( HelpingHandPrimaryAttack() )
		return;

	StartMeleeSwing( pPlayer, true );

	m_flLastAttackTime = gpGlobals->curtime;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorMeleeWeapon::HasSecondaryMelee( void )
{
	CMeleeWeaponInfo *pInfo = GetMeleeWeaponInfo();
	if ( !pInfo )
		return false;

	return pInfo->m_SecondaryAttacks.Count() > 0;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorMeleeWeapon::SecondaryAttack( void )
{
	CTerrorPlayer *pPlayer = GetPlayerOwner();

	if ( !pPlayer )
		return;

	if ( !HasSecondaryMelee() )
		return;

	// No attacking at all when grabbed by a smoker, even in the early stages, or we can cut the tongue ourselves
	if ( pPlayer->IsTongueVictim() )
		return;	

	if ( pPlayer->IsIncapacitated() )
		return;

	if ( !pPlayer->CanAttack() )
		return;

	if ( HelpingHandSecondaryAttack() )
		return;

	// holstered weapon...
	if ( !IsWeaponVisible() )
		return;

	CMeleeWeaponInfo *pInfo = GetMeleeWeaponInfo();
	if ( !pInfo )
		return;

	if ( pPlayer->IsReadyToShove() )
	{
		SendWeaponAnim( GetSecondaryAttackActivity( pInfo ) );

		TrySwing( ZombieGunSwingInterval.GetFloat(), ZombieGunSwingDuration.GetFloat(), ZombieGunRange.GetFloat() );
	}
}

#if defined( GAME_DLL )

void CTerrorMeleeWeapon::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	CTerrorPlayer *pPlayer = ToTerrorPlayer( pActivator );
	if ( !pPlayer )
		return;

	// can't use if we're incapped, knocked down, drunk etc
	if ( !CanDeployFor( pPlayer ) )
		return;

	BaseClass::Use( pActivator, pCaller, useType, value );
}

#endif //GAME_DLL

//--------------------------------------------------------------------------------------------------------
bool CTerrorMeleeWeapon::Holster( CBaseCombatWeapon *pSwitchingTo )
{
#if defined( GAME_DLL )
	if ( GetSlot() == WEAPON_SLOT_CARRIED_PROP )
	{
		CTerrorPlayer *pOwner = GetPlayerOwner();
		if ( pOwner && pOwner->GetMoveType() == MOVETYPE_LADDER )
		{
			// Don't drop carried props when climbing ladders
			BaseClass::Holster( pSwitchingTo );
		}
		else
		{
			// drop ourselves whenever we get switched away from -- convert ourselves to dropped physics object
			pOwner->DropWeapon( this, true );
		}
	}	
#endif
	return BaseClass::Holster( pSwitchingTo );
}


Activity CTerrorMeleeWeapon::GetPrimaryAttackActivity( CMeleeWeaponInfo *pInfo )
{
	int nAttackActivites = pInfo->m_PrimaryAttacks.Count();

	if ( nAttackActivites <= 0 )
	{
		return ACT_VM_PRIMARYATTACK;
	}

	if ( melee_combo_reset_time.GetFloat() > 0 && ( gpGlobals->curtime - m_flLastAttackTime ) > melee_combo_reset_time.GetFloat() )
	{
		m_iNextPrimaryAttackIndex = 0;
	}

	// clamp this value to (1<<3)-1 for networking
	if ( m_iNextPrimaryAttackIndex > nAttackActivites-1 || m_iNextPrimaryAttackIndex > ((1<<3)-1) )
	{
		m_iNextPrimaryAttackIndex = 0;
	}

	m_pCurrentAttackAnim = &(pInfo->m_PrimaryAttacks.Element( m_iNextPrimaryAttackIndex ));

	m_iNextPrimaryAttackIndex++;
	
	return m_pCurrentAttackAnim->m_vmActivity;
}

Activity CTerrorMeleeWeapon::GetSecondaryAttackActivity( CMeleeWeaponInfo *pInfo )
{
	int nAttackActivites = pInfo->m_SecondaryAttacks.Count();

	if ( nAttackActivites <= 0 )
	{
		return ACT_VM_SECONDARYATTACK;
	}

	// clamp this value to (1<<3)-1 for networking
	if ( m_iNextSecondaryAttackIndex > nAttackActivites-1 || m_iNextSecondaryAttackIndex > ((1<<3)-1) )
	{
		m_iNextSecondaryAttackIndex = 0;
	}

	m_pCurrentAttackAnim = &(pInfo->m_SecondaryAttacks.Element( m_iNextSecondaryAttackIndex ));

	m_iNextSecondaryAttackIndex++;

	return m_pCurrentAttackAnim->m_vmActivity;
}

Activity CTerrorMeleeWeapon::GetViewmodelMeleeActivity( void )
{
	CMeleeWeaponInfo *pInfo = GetMeleeWeaponInfo();
	if ( !pInfo )
		return BaseClass::GetViewmodelMeleeActivity();

	return GetSecondaryAttackActivity( pInfo );
}

PlayerAnimEvent_t CTerrorMeleeWeapon::GetPlayerAnimEvent( CMeleeWeaponInfo *pInfo )
{
	return PLAYERANIMEVENT_FIRE_GUN_PRIMARY;
	//return pInfo->m_PlayerAnimEvent;
}

melee_anim_t *CTerrorMeleeWeapon::GetMeleeAnimInfo()
{
	return m_pCurrentAttackAnim;
}

char const *CTerrorMeleeWeapon::GetShootSound( int iIndex ) const
{
	CMeleeWeaponInfo *pInfo = GetMeleeWeaponInfo();
	if ( !pInfo )
		return "";

	if ( Q_strlen( pInfo->m_aShootSounds[iIndex] ) > 0 )
	{
		return pInfo->m_aShootSounds[iIndex];
	}

	return BaseClass::GetShootSound( iIndex );
}

void CTerrorMeleeWeapon::RememberEntityAsHitThisSwing( IHandleEntity *pHandleEntity )
{
	// Add the handle to our list of recently hit entities
	int i = m_HitEntities.Find( pHandleEntity );
	if ( i == m_HitEntities.InvalidIndex() )
	{
		m_HitEntities.AddToTail( pHandleEntity );
	}	
}
bool CTerrorMeleeWeapon::WasEntityHitThisSwing( IHandleEntity *pHandleEntity )
{
	int i = m_HitEntities.Find( pHandleEntity );

	return i != m_HitEntities.InvalidIndex();
}

void CTerrorMeleeWeapon::ResetHitEntities( void )
{
	m_HitEntities.RemoveAll();
}


void CTerrorMeleeWeapon::ItemPostFrame( void )
{
	BaseClass::ItemPostFrame();

	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
		return;

	if ( player && ( player->IsStunned() || player->IsPounceVictim() || player->IsPummelVictim() || player->IsJockeyVictim() ) )
	{
		if ( m_bInMeleeSwing )
		{
			m_bInMeleeSwing = false;
		}
		return;
	}

	if ( m_bInMeleeSwing )
	{
		DoMeleeSwing();
	}

	if (m_meleeSwingTimer.IsElapsed())
	{
		if ( m_bInMeleeSwing )
		{
			m_bInMeleeSwing = false;
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorMeleeWeapon::DoMeleeSwing( void )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if (player == NULL)
		return;

	if ( !m_pCurrentAttackAnim )
		return;

	// See if we are in the 'effective' range of the animation. That is, the period of time where the weapon
	// is in the 'striking' phase of its animation (as opposed to the inert 'windup' and 'follow through' portions).
	float flTotalElapsedTime = m_meleeSwingTimer.GetElapsedTime();
	if( flTotalElapsedTime < m_pCurrentAttackAnim->m_startTime || flTotalElapsedTime > m_pCurrentAttackAnim->m_endTime )
	{
		// Do nothing, we're not in the effective portion of the attack animation.
		return;
	}

#if defined( GAME_DLL )
	// Move other players back to history positions based on local player's lag
	lagcompensation->StartLagCompensation( player, LAG_COMPENSATE_BOUNDS );
#endif 

	Vector forward = GetSwingForward();
	Assert( m_pCurrentAttackAnim != NULL );

	flTotalElapsedTime -= m_pCurrentAttackAnim->m_startTime;
	float flTotalTime = m_pCurrentAttackAnim->m_endTime - m_pCurrentAttackAnim->m_startTime;

	// determine where in the effective portion we are
	m_flCurrentSwingPercentage = clamp( flTotalElapsedTime / flTotalTime, 0.0f, 1.0f );

	// turn the swing into angles
	QAngle swingAngles;
	VectorAngles( forward, swingAngles );

	// add in the yaw based on deltaT
	swingAngles[YAW] += GetSwingYawForDirection( m_pCurrentAttackAnim->m_startDir ) * (1-m_flCurrentSwingPercentage);
	swingAngles[YAW] += GetSwingYawForDirection( m_pCurrentAttackAnim->m_endDir ) * m_flCurrentSwingPercentage;
	swingAngles[PITCH] += GetSwingPitchForDirection( m_pCurrentAttackAnim->m_startDir ) * (1-m_flCurrentSwingPercentage);
	swingAngles[PITCH] += GetSwingPitchForDirection( m_pCurrentAttackAnim->m_endDir ) * m_flCurrentSwingPercentage;

	// turn back to a vector
	Vector swingVector;
	AngleVectors( swingAngles, &swingVector );

	bool bHitTarget = false;

	// sweep from last position to current
	if ( m_vecLastSwing != vec3_origin )
	{
		const int subDivisions = 3;
		const int start = 0;

		for( int i=start; i<=subDivisions; ++i )
		{
			float t = (float)i/(float)subDivisions;
			Vector lerpSwingVector = m_vecLastSwing + t * (swingVector - m_vecLastSwing);
			lerpSwingVector.NormalizeInPlace();
			if ( TestMeleeSwingCollision( lerpSwingVector ) )
			{
				bHitTarget = true;
			}
		}
	}

	// If we hit something, rumble the controller
#ifdef GAME_DLL
	if ( bHitTarget )
	{
		// If we hit a target, get the rumble effect declared in the weapon's script
		CMeleeWeaponInfo *pInfo = GetMeleeWeaponInfo();
		if ( pInfo && pInfo->m_iRumbleEffect >= 0 )
		{
			player->RumbleEffect( pInfo->m_iRumbleEffect, 0, RUMBLE_FLAG_RESTART );
		}
	}
#endif // GAME_DLL

	m_vecLastSwing = swingVector;

#if defined( GAME_DLL )
	lagcompensation->FinishLagCompensation( player );
#endif
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorMeleeWeapon::ShouldHitEntity( CBaseEntity *pVictim )
{
	if ( pVictim && IsASurvivorTeam( pVictim->GetTeamNumber() ) && pVictim->IsPlayer() )
	{
		// No damage unless we're looking right at them
		if ( m_flCurrentSwingPercentage < 0.4f || m_flCurrentSwingPercentage > 0.6f )
			return false;
	}

	// Don't collide with other weapons
	if ( pVictim->GetCollisionGroup() == COLLISION_GROUP_WEAPON )
	{
		return false;
	}

	return true;
}

#ifdef GAME_DLL

//--------------------------------------------------------------------------------------------------------
__declspec( noinline )
float CTerrorMeleeWeapon::GetDamageForVictim( CBaseEntity *pVictim )
{
#ifdef GAME_DLL
	return Named::CTerrorMeleeWeapon_GetDamageForVictim.Invoke( [&]() -> float
	{
#endif
	// damage to specials is increased to kill them in one shot
	CMeleeWeaponInfo *pInfo = GetMeleeWeaponInfo();

	CBaseCombatCharacter *pCombatCharacterVictim = pVictim->MyCombatCharacterPointer();
	if ( pCombatCharacterVictim )
	{
		// If they are specials, kill them in one shot ( except chargers )
		switch( pCombatCharacterVictim->GetClass() )
		{
		case ZOMBIE_HUNTER:
		case ZOMBIE_BOOMER:
		case ZOMBIE_SMOKER:
		case ZOMBIE_JOCKEY:
		case ZOMBIE_SPITTER:
		case ZOMBIE_NORMAL:
			return pCombatCharacterVictim->GetHealth();

		case ZOMBIE_CHARGER:
			return ( pCombatCharacterVictim->GetMaxHealth() * 0.65f );	// at most 2 hits

		case ZOMBIE_WITCH:
			return ( pCombatCharacterVictim->GetMaxHealth() * 0.25f );

		case ZOMBIE_TANK:
			return ( pCombatCharacterVictim->GetMaxHealth() * 0.05f );
			break;

		default:
			break;
		}
	}
	else
	{
		// Not a combat character. World, doors, etc
		return 175;
	}

	return pInfo->m_flDamage;
#ifdef GAME_DLL
	}, this, pVictim );
#endif
}

#endif


#ifdef GAME_DLL
ConVar melee_force_scalar( "melee_force_scalar", "20", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar melee_force_scalar_combat_character( "melee_force_scalar_combat_character", "5", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar melee_collateral_shove_count( "melee_collateral_shove_count", "16", FCVAR_CHEAT );
#endif

//--------------------------------------------------------------------------------------------------------
bool CTerrorMeleeWeapon::TestMeleeSwingCollision( const Vector &vecSwing )
{
	CTerrorPlayer *pAttacker = GetPlayerOwner();
	if ( pAttacker == NULL )
		return false;

	CMeleeWeaponInfo *pInfo = GetMeleeWeaponInfo();
	if ( !pInfo )
		return false;

	trace_t trace;

	const Vector start = pAttacker->Weapon_ShootPosition();

	float flRange = melee_range.GetFloat();

	// if we're at the start or the end of our swing, shrink the range so we don't hit the ground

	Vector vecForward, vecRight, vecUp;
	QAngle eyeAngles = pAttacker->EyeAngles();
	AngleVectors(eyeAngles, &vecForward, &vecRight, &vecUp );

	Vector vecSwingDir = vecSwing - start;
	vecSwingDir.NormalizeInPlace();

	Vector vecNormalizedSwing = vecSwing.Normalized();
	float flDot = DotProduct( vecForward, vecNormalizedSwing );

	const Vector end = pAttacker->Weapon_ShootPosition() + ( ( flRange * flDot ) * vecSwing );

	float hullSize = 4.0f;

#if defined( CLIENT_DLL )
	
	CEffectData data;
	data.m_vStart = pAttacker->Weapon_ShootPosition();
	data.m_vOrigin = end;
	data.m_nDamageType = DMG_CLUB;
	MDLCACHE_CRITICAL_SECTION();
	DispatchEffect( "RagdollImpact", data );

#endif

	// If this is a vertical swing, make the box bigger to hit more people
	if ( GetSwingPitchForDirection( m_pCurrentAttackAnim->m_startDir ) != 0.0f || 
		GetSwingPitchForDirection( m_pCurrentAttackAnim->m_endDir ) != 0.0f )
	{
		hullSize = 16.0f;
	}

	Vector mins( -hullSize, -hullSize, -hullSize );
	Vector maxs(  hullSize,  hullSize,  hullSize );
	CTraceFilterSimpleListNoGhosts traceFilter( COLLISION_GROUP_NONE );
	traceFilter.AddEntityToIgnore( pAttacker );

#if defined( CLIENT_DLL )
	traceFilter.AddEntityToIgnore( CBaseEntity::Instance( 0 ) );
#endif

	int mask = MASK_SOLID|CONTENTS_DEBRIS|CONTENTS_HITBOX;

	if( m_pCurrentAttackAnim->m_isPrimaryAttack )
	{
		// Use a line for attacks so that we get precise results back for hit location.
		UTIL_TraceLine( start, end, mask, &traceFilter, &trace );
	}
	else
	{
		// Bashes are tracehulls, a bit more 'loose'
		UTIL_TraceHull( start, end, mins, maxs, mask, &traceFilter, &trace );
	}


#if defined( GAME_DLL )
	if ( melee_show_swing.GetBool() )
	{
		Color c = ( trace.DidHit() ) ? Color( 255, 0, 0 ) : Color( 255, 255, 0 );
		if ( melee_show_swing.GetInt() > 1 )
		{
			NDebugOverlay::SweptBox( start, end, mins, maxs, vec3_angle, c.r(), c.g(), c.b(), 255, 3.0f );
		}
		else
		{
			// small boxes
			Vector vecSmallBox(0.5, 0.5, 0.5 );
			NDebugOverlay::SweptBox( start, end, -vecSmallBox, vecSmallBox, vec3_angle, c.r(), c.g(), c.b(), 255, 3.0f );
		}
	}

	// If this is a slashing weapon, check against tongues
	if( pInfo->m_iDamageFlags & DMG_SLASH )
	{
		ClipTraceToTongue tongueTest( trace.startpos, trace.endpos );
		ForEachTerrorPlayer( tongueTest );
		if ( ( tongueTest.m_tongue ) && ( tongueTest.m_flTongueDist < TongueBulletRadius.GetFloat() ) )
		{
			tongueTest.m_tongue->OnTongueShot( pAttacker, 100.0f, tongueTest.m_tonguePos, vecSwingDir );
		}
	}
#endif

	if ( trace.DidHit() )
	{
		CBaseEntity *pVictim = trace.m_pEnt;

		if (pVictim == NULL)
			return false;

		if ( !ShouldHitEntity( pVictim ) )
			return false;

#if defined( GAME_DLL )

		if( !m_pCurrentAttackAnim->m_isPrimaryAttack )
		{
			// Shove them.
			if( !WasEntityHitThisSwing( pVictim ) )
			{
				OnHit( trace, vecSwing, true );
			}
		}
		else
		{
			// Do damage in that location
			float flDamage = GetDamageForVictim( pVictim );
			int iDamageFlags = pInfo->m_iDamageFlags;
			Vector vecAttackPosition = pAttacker->Weapon_ShootPosition();

			CTakeDamageInfo damageInfo( this, pAttacker, this, vec3_origin, vecAttackPosition, flDamage, iDamageFlags );

			// Only use subsequent hits for purposes of creating wounds, so decrease the damage to nothing
			if ( WasEntityHitThisSwing( pVictim ) )
			{
				damageInfo.SetDamage( 0.0f );
			}

			CBaseAnimating *pBaseAnimating = dynamic_cast<CBaseAnimating *>( pVictim );
			if( pBaseAnimating != NULL && pBaseAnimating->GetTeamNumber() == TEAM_ZOMBIE )
			{
				Ray_t ray;
				Vector vecRayStart = start;
				Vector vecRayEnd = end;

				ray.Init( vecRayStart, vecRayEnd );
				pBaseAnimating->TestHitboxes( ray, mask, trace );

				if( damageInfo.GetDamageType() & ( DMG_SLASH | DMG_CLUB ) )
				{
					bool bSlash = ( ( damageInfo.GetDamageType( ) & DMG_SLASH ) != 0 );

					// In L4D2 melee, anything that can slash can dismember (sjb)
					if ( bSlash )
					{
						damageInfo.SetDamageType( damageInfo.GetDamageType() | DMG_DISMEMBER );
					}

					if( trace.hitgroup != HITGROUP_GENERIC )
					{
						// If we hit a hitgroup that's likely to be juicy,
						// splatter some extra blood.
						CRecipientFilter filter;
						filter.MakeReliable();
						filter.AddRecipient( pAttacker );
						const char* pMessageName = ( bSlash ? "MeleeSlashSplatter" : "MeleeClubSplatter" );
						UserMessageBegin( filter, pMessageName );
							WRITE_BYTE( 1 );
						MessageEnd();
					}
				}
			}

			Vector vecForce = vecForward * m_pCurrentAttackAnim->m_vecForceDir.x + 
									vecRight * m_pCurrentAttackAnim->m_vecForceDir.y + 
									vecUp * m_pCurrentAttackAnim->m_vecForceDir.z;

			vecForce *= melee_force_scalar.GetFloat();

			// Swing dir is all y, no outward (x) or upward (z) component
			Vector vecSwingDir = vecRight * m_pCurrentAttackAnim->m_vecForceDir.y;

			damageInfo.SetDamageDirection( vecSwingDir );

			if ( pVictim->MyCombatCharacterPointer() != NULL )
			{
				vecForce *= melee_force_scalar_combat_character.GetFloat();
			}

			damageInfo.SetDamageForce( vecForce );

			const float MaxShovedMass = 400;
			if ( pVictim->VPhysicsGetNonShadowMass() > MaxShovedMass || ( !TerrorGameRules()->IsCurrentRoundActive() && TerrorGameRules()->IsSurvivalMode() ) )
			{
				damageInfo.ScaleDamageForce( 0.0f );
				damageInfo.AddDamageType( DMG_PREVENT_PHYSICS_FORCE );
			}

			ClearMultiDamage();
			pVictim->DispatchTraceAttack( damageInfo, vecSwingDir, &trace ); 
			ApplyMultiDamage();
		}
#endif

		if( !WasEntityHitThisSwing( pVictim ) && m_pCurrentAttackAnim->m_isPrimaryAttack )
		{
#ifdef CLIENT_DLL
			UTIL_ImpactTrace( &trace, pInfo->m_iDamageFlags );
#endif

			// only combat characters bleed
			if ( ToBaseCombatCharacter( pVictim ) )
			{
				WeaponSound( MELEE_HIT );

				bool bSlash = ( ( pInfo->m_iDamageFlags & DMG_SLASH ) != 0 );
				bool bClub = ( ( pInfo->m_iDamageFlags & DMG_CLUB ) != 0 );

				if ( bSlash || bClub )
				{
#ifdef CLIENT_DLL
					if ( bSlash )
					{
						C_BaseViewModel *pViewModel = pAttacker->GetViewModel();
						if ( pViewModel )
						{
							// Create on viewmodel, control point is spawn position
							CNewParticleEffect *pEffect = pViewModel->ParticleProp()->Create( "blood_melee_slash_FP", PATTACH_POINT_FOLLOW, "attach_blade" );
							if ( pEffect )
							{
								pViewModel->ParticleProp()->AddControlPoint( pEffect, 1, NULL, PATTACH_WORLDORIGIN, NULL, trace.endpos );
							}								
						}		
					}
#else
					// 3rd person blood slash effect
					if ( bSlash )
					{
						CEffectData	data;
						data.m_vOrigin = trace.endpos;
						data.m_nEntIndex = entindex();
						DispatchEffect( "bloodslash", data );
					}

					// If we hit a zombie put some blood on the screen
					if ( pVictim->GetTeamNumber() == TEAM_ZOMBIE )
					{
						CTerrorPlayer::SplatterType_t splatterType = ( bSlash ? CTerrorPlayer::MELEE_SLASH_SPLATTER : CTerrorPlayer::MELEE_CLUB_SPLATTER );
						pAttacker->QueueScreenBloodSplatter( 1, 0, splatterType );

						// The riot control cops need to be shoved away from a melee swing (since it won't really damage them normally)
						Infected *pInfected = pVictim->MyInfectedPointer();
						if ( pInfected && pInfected->IsUncommonCommon() && pInfected->GetGender() == GENDER_RIOT_CONTROL )
						{
							pInfected->OnShoved( pAttacker );
						}
					}

					// Melee weapons have a collateral effect on infected near the victim. Collect the nearest N victims within six feet
					if ( pVictim->MyCombatCharacterPointer() != NULL )
					{
						CollectClosestCommonInfectedScan CollateralVictims( pVictim->GetAbsOrigin(), pVictim->MyCombatCharacterPointer(), 12.0f * 6.0f, melee_collateral_shove_count.GetInt() );
						TheNextBots().ForEachCombatCharacter( CollateralVictims );

						for( int i = 0 ; i < CollateralVictims.Count() ; i++ )
						{
							CBaseCombatCharacter *pVictim = CollateralVictims.GetClosestInfected( i );
							if ( pVictim != NULL )
							{
								Infected *pInfected = pVictim->MyInfectedPointer();
								if( pInfected != NULL )
								{
									pInfected->OnShoved( pAttacker );
								}
							}
						}
					}

#endif
				}

				BloodyWeapon_Increment();
			}
			else
			{
				WeaponSound( MELEE_HIT_WORLD );
			}
		}

		RememberEntityAsHitThisSwing( pVictim );

		return true;
	}

	return false;
}

//--------------------------------------------------------------------------------------------------------
float CTerrorMeleeWeapon::GetSwingYawForDirection( MeleeSwingDirection direction )
{
	switch( direction )
	{
	default:
	case SWING_N:
	case SWING_S:
		return 0.0f;

	case SWING_E:
	case SWING_NE:
	case SWING_SE:
		return -45.0f;

	case SWING_W:
	case SWING_NW:
	case SWING_SW:
		return 45.0f;
	}
}

//--------------------------------------------------------------------------------------------------------
float CTerrorMeleeWeapon::GetSwingPitchForDirection( MeleeSwingDirection direction )
{
	switch( direction )
	{
	default:
	case SWING_E:
	case SWING_W:
		return 0.0f;

	case SWING_N:
	case SWING_NE:
	case SWING_NW:
		return -45.0f;

	case SWING_S:
	case SWING_SE:
	case SWING_SW:
		return 45.0f;
	}
}

//--------------------------------------------------------------------------------------------------------
__declspec( noinline )
void CTerrorMeleeWeapon::StartMeleeSwing( CTerrorPlayer *pPlayer, bool bIsPrimaryAttack /*otherwise, it's secondary*/ )
{
#ifdef GAME_DLL
	return Named::CTerrorMeleeWeapon_StartMeleeSwing.Invoke( [&]() -> void
	{
#endif
	CMeleeWeaponInfo *pInfo = GetMeleeWeaponInfo();
	if ( !pInfo )
		return;

	if( bIsPrimaryAttack ) 
	{
		SendWeaponAnim( GetPrimaryAttackActivity( pInfo ) );

		// Must do this after we pick our swing, in GetPrimaryAttackActivity or GetStrongAttackActivity
		pPlayer->DoAnimationEvent( PLAYERANIMEVENT_FIRE_GUN_PRIMARY );

		// Set next attack times.
		m_flNextPrimaryAttack = gpGlobals->curtime + SequenceDuration();
		m_flNextSecondaryAttack = gpGlobals->curtime + 0.7;
	}
	else
	{
		SendWeaponAnim( GetSecondaryAttackActivity( pInfo ) );
		pPlayer->DoAnimationEvent( PLAYERANIMEVENT_FIRE_GUN_SECONDARY );

		// Set next attack times.
		m_flNextPrimaryAttack = m_flNextSecondaryAttack = gpGlobals->curtime + SequenceDuration();
	}

	SetWeaponIdleTime( pInfo->m_flWeaponIdleTime );

	WeaponSound( MELEE_MISS );

	SuppressHelpingHands();

	// start the swing
	m_meleeSwingTimer.Start( m_pCurrentAttackAnim->m_duration );
	m_bInMeleeSwing = true;

	ResetHitEntities();
	m_vecLastSwing = vec3_origin;
	m_flCurrentSwingPercentage = 0.0f;
	DoMeleeSwing();	// start off initializing m_vecLastSwing

#if defined( CLIENT_DLL )

	RumbleEffect( XBX_GetActiveUserId(), RUMBLE_CROWBAR_SWING, 0, RUMBLE_FLAG_RESTART );

#else

	const CTerrorWeaponInfo &info = GetTerrorWeaponData();
	pPlayer->CreateNoise( info.m_flNoiseFactor );
	pPlayer->InhibitCalm( 2.0f );
	pPlayer->OnWeaponFired();

#endif
#ifdef GAME_DLL
	}, this, pPlayer, bIsPrimaryAttack );
#endif
}

//--------------------------------------------------------------------------------------------------------
const char *CTerrorMeleeWeapon::GetResponseRulesWeaponName( void ) const
{
	CMeleeWeaponInfo *pInfo = GetMeleeWeaponInfo();
	if ( !pInfo )
		return "";

	return pInfo->GetWeaponName();
}

//--------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL 

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudTexture const *CTerrorMeleeWeapon::GetSpriteActive( void ) const
{
	CMeleeWeaponInfo *pInfo = GetMeleeWeaponInfo();
	if ( !pInfo )
		return NULL;

	return pInfo->GetSpriteActive();
}

CHudTexture const *CTerrorMeleeWeapon::GetSpriteInactive( void ) const
{
	return GetSpriteActive();
}

void MeleeBloodSlash3rdPersonCallback( const CEffectData &data )
{
	C_BaseEntity *pAnimating = dynamic_cast< C_BaseAnimating * > ( C_BaseEntity::Instance( data.m_hEntity ) );
	if ( pAnimating && !pAnimating->IsDormant() )
	{
		int iAttach = pAnimating->LookupAttachment( "attach_blade" );
		CNewParticleEffect *pEffect = NULL;

		if ( iAttach > 0 )
		{
			pEffect = pAnimating->ParticleProp()->Create( "blood_melee_slash_TP", PATTACH_POINT_FOLLOW, iAttach );
		}
		else
		{
			// Some melee weapons shipped without an "attach_blade", use a position near the weapon
			pEffect = pAnimating->ParticleProp()->Create( "blood_melee_slash_TP", PATTACH_CUSTOMORIGIN_FOLLOW, -1, data.m_vOrigin + Vector(0,0,10), NULL ); 
		}

		if ( pEffect )
		{
			pAnimating->ParticleProp()->AddControlPoint( pEffect, 1, NULL, PATTACH_WORLDORIGIN, NULL, data.m_vOrigin );
		}	
	}	
}

DECLARE_CLIENT_EFFECT_BEGIN( bloodslash, MeleeBloodSlash3rdPersonCallback )
DECLARE_CLIENT_EFFECT_END()

#endif	// CLIENT_DLL