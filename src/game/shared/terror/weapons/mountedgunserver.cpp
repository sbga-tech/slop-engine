//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Mounted gun (adapted from L4D's Minigun)
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "in_buttons.h"
#include "weapon_csbase.h"
#include "terrorammodef.h"
#include "bullet.h"
#include "fmtstr.h"

#include "mountedgunserver.h"
#include "terrorplayer.h"
#include "vprof.h"
#include "functorutils.h"

#include "particle_parse.h"
#include "rumble_shared.h"

#include "cvisibilitymonitor.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define FIRE_CONTEXT "FireContext"

ConVar MountedGunFireThinkInterval( "z_mounted_gun_fire_think_interval", "0.05", FCVAR_CHEAT );
ConVar MountedGunRateOfFire( "mounted_gun_rate_of_fire", "8", FCVAR_CHEAT );
ConVar mounted_gun_overheat_time( "mounted_gun_overheat_time", "15", FCVAR_CHEAT|FCVAR_REPLICATED, "Mouted gun overheat time", true, 0.1, true, 100 );
ConVar mounted_gun_cooldown_time( "mounted_gun_cooldown_time", "60", FCVAR_CHEAT|FCVAR_REPLICATED, "Mounted gun cooldown time", true, 0.1, true, 100 );
ConVar mounted_gun_overheat_penalty_time( "mounted_gun_overheat_penalty_time", "60", FCVAR_CHEAT );
ConVar mounted_gun_mount_cooldown_time( "mounted_gun_mount_cooldown_time", "0.5", FCVAR_CHEAT );

extern ConVar ZombieHealth;

//--------------------------------------------------------------------------------------------------------
BEGIN_DATADESC( CPropMountedGun )

	DEFINE_KEYFIELD( m_maxYaw, FIELD_FLOAT, "MaxYaw" ),
	DEFINE_KEYFIELD( m_maxPitch, FIELD_FLOAT, "MaxPitch" ),
	DEFINE_KEYFIELD( m_minPitch, FIELD_FLOAT, "MinPitch" ),
	DEFINE_THINKFUNC( AngleThink ),
	DEFINE_THINKFUNC( FireThink ),
	DEFINE_OUTPUT( m_OnFireStart, "OnFireStart" ),
	DEFINE_OUTPUT( m_OnFireStop, "OnFireStop" ),

END_DATADESC()
LINK_ENTITY_TO_CLASS( prop_mounted_machine_gun, CPropMountedGun );
LINK_ENTITY_TO_CLASS( prop_minigun, CPropMountedGun );


//--------------------------------------------------------------------------------------------------------
CPropMountedGun::CPropMountedGun( void )
{
}


//--------------------------------------------------------------------------------------------------------
CPropMountedGun::~CPropMountedGun()
{
}


//--------------------------------------------------------------------------------------------------------
void CPropMountedGun::Spawn( void )
{
	Precache();

	BaseClass::Spawn();
	m_owner = NULL;

	SetClassname( "prop_minigun" );
	
	SetModel( "models/w_models/weapons/50cal.mdl" );// Forcing this for now (sjb)

	SetGlobalFadeScale( 0.0f );
	m_ammoType = MAKE_STRING( AMMO_TYPE_MINIGUN );
	m_lastFireTime = 0.0f;

	SetSolid( SOLID_BBOX );
	const float BoundsWide = 10.0f;
	const float BoundsTall = 50.0f;
	SetSize( Vector ( -BoundsWide, -BoundsWide, 0 ), Vector ( BoundsWide, BoundsWide, BoundsTall ) );

	m_initialAngles = GetAbsAngles();
	m_parentAngles = m_initialAngles;
	CBaseEntity *parent = GetParent();
	if ( parent )
	{
		m_parentAngles = parent->GetAbsAngles();
	}

	SetNextThink( gpGlobals->curtime + 0.1f );
	SetThink( &CPropMountedGun::AngleThink );
	m_lastThinkTime = gpGlobals->curtime;

	if ( m_minPitch == 0.0f )
	{
		m_minPitch = -m_maxPitch;
	}

	m_maxYaw = clamp( m_maxYaw.Get(), 0.0f, 90.0f );
	m_maxPitch = clamp( m_maxPitch.Get(), 0.0f, 60.0f );
	m_minPitch = clamp( m_minPitch.Get(), -30.0f, 0.0f );

	m_firing = false;
	m_overheated = false;
	m_heat = 0.0f;

	VisibilityMonitor_AddEntity( this, 30.0f * 12.0f, NULL, NULL );

	m_mountCooldownTimer.Reset();
}


//--------------------------------------------------------------------------------------------------------
int CPropMountedGun::UpdateTransmitState( void )
{
	return SetTransmitState( FL_EDICT_FULLCHECK );
}


//--------------------------------------------------------------------------------------------------------
int CPropMountedGun::ShouldTransmit( const CCheckTransmitInfo *pInfo )
{
	CBasePlayer *pOwner = m_owner.Get();

	// If the barrel is spinning or the gun has an owner, keep transmitting so we can play sounds etc on the client
	if ( pOwner || m_flBarrelCurrentVelocity > 0.0f )
	{
		return FL_EDICT_ALWAYS;
	}

	// Otherwise, just transmit in-PVS
	return FL_EDICT_PVSCHECK;
}


//--------------------------------------------------------------------------------------------------------
void CPropMountedGun::AngleThink( void )
{
	SetNextThink( gpGlobals->curtime + 0.1f );

	const float deltaT = gpGlobals->curtime - m_lastThinkTime;
	m_lastThinkTime = gpGlobals->curtime;

	UpdateBarrelMovement( deltaT );
	UpdateHeat( deltaT );

	CBaseEntity *parent = GetParent();
	if ( !parent )
		return;

	QAngle parentDiff = parent->GetAbsAngles() - m_parentAngles;
	if ( parentDiff.Length() < 0.01f )
		return;

	m_initialAngles += parentDiff;
	m_initialAngles.GetForModify()[YAW] = AngleNormalize( m_initialAngles[YAW] );
	m_initialAngles.GetForModify()[PITCH] = AngleNormalize( m_initialAngles[PITCH] );

	m_parentAngles = parent->GetAbsAngles();
}


//--------------------------------------------------------------------------------------------------------
// Updates the heating/cooling 
void CPropMountedGun::UpdateHeat( float deltaT )
{
	// Gun does not overheat if a bot is using it
	if ( m_owner && m_owner->IsBot() )
		return;

	if ( m_firing )
	{
		m_heat = MIN( 1.0f, m_heat + deltaT / mounted_gun_overheat_time.GetFloat() );	// cvar is clamped to non-zero, so on divide by zero here
	}
	else
	{
		m_heat = MAX( 0.0f, m_heat - deltaT / mounted_gun_cooldown_time.GetFloat() );	// cvar is clamped to non-zero, so on divide by zero here
	}

	if ( m_heat == 1.0f )
	{
		m_overheated = true;
		m_firing = false;
		OnFireStop();

		if ( m_owner )
		{
			// Note that the gun has overheated for a text prompt
			IGameEvent *event = gameeventmanager->CreateEvent( "mounted_gun_overheated" );
			if( event )
			{
				event->SetInt( "userid", m_owner->GetUserID() );
				gameeventmanager->FireEvent( event );
			}
		}
	}
	else if ( m_overheated )
	{
		const float flOverheatTimeoutPerc = 1.0f - ( mounted_gun_overheat_penalty_time.GetFloat() / mounted_gun_cooldown_time.GetFloat() );
		if ( m_heat <= flOverheatTimeoutPerc )
		{
			m_overheated = false;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CPropMountedGun::Precache( void )
{
	PrecacheScriptSound( "50cal.fire" );
	PrecacheScriptSound( "Default.ClipEmpty_Rifle" );
	PrecacheModel( "models/w_models/weapons/50cal.mdl" );
	
	PrecacheEffect( "ParticleTracer" );
	PrecacheParticleSystem( "weapon_tracers" );
	PrecacheParticleSystem("weapon_muzzle_flash_50cal");
	PrecacheParticleSystem("weapon_shell_casing_50cal");
	PrecacheParticleSystem("weapon_tracers_50cal" );
	PrecacheParticleSystem("weapon_tracers_50cal_low" );

	BaseClass::Precache();
}

//--------------------------------------------------------------------------------------------------------
// Fire one round from the mounted gun
//--------------------------------------------------------------------------------------------------------
void MountedGunFire( CTerrorPlayer *owner, CPropMountedGun *gun, const Vector &bulletOrigin, const Vector &tracerOrigin, const Vector &vecBulletDir, float spreadDot, bool playEffects )
{
	if( gun->IsOverheated() )
	{
		owner->EmitSound( "Default.ClipEmpty_Rifle" );
		return;
	}

	owner->EmitSound( "50cal.fire" );

	UTIL_ScreenShake( owner->WorldSpaceCenter(), 1.0f, 0.5f, 0.3f, 120.0f, SHAKE_START );

	trace_t trace;
	CTraceFilterSimpleList filter( COLLISION_GROUP_NONE );
	filter.AddEntityToIgnore( gun );
	const Vector mins( -3.0f, -3.0f, -3.0f );
	const Vector maxs( 3.0f, 3.0f, 3.0f );
	UTIL_TraceHull( tracerOrigin, tracerOrigin + vecBulletDir * MAX_COORD_FLOAT, mins, maxs, MASK_SHOT, &filter, &trace );

	DispatchParticleEffect( "weapon_muzzle_flash_50cal", PATTACH_POINT_FOLLOW, gun, gun->m_muzzleFlashAttachment );
	DispatchParticleEffect( "weapon_shell_casing_50cal", PATTACH_POINT, gun, gun->m_shellAttachment );

	if( !trace.m_pEnt )
		return;

	// This mounted gun just does a simple trace for firing, rather than the more complex penetrating multi-trace
	// of regular L4D weapons.  We retrace here if necessary so you can save survivors from special infected.
	if ( trace.m_pEnt->IsPlayer() && IsASurvivorTeam( trace.m_pEnt->GetTeamNumber() ) )
	{
		CTerrorPlayer *pHitPlayer = ToTerrorPlayer( trace.m_pEnt );
		if ( pHitPlayer->IsPounceVictim() || pHitPlayer->IsPummelVictim() || pHitPlayer->IsTongueVictim() || pHitPlayer->IsJockeyVictim() )
		{
			filter.AddEntityToIgnore( pHitPlayer );
			UTIL_TraceHull( tracerOrigin, tracerOrigin + vecBulletDir * MAX_COORD_FLOAT, mins, maxs, MASK_SHOT, &filter, &trace );
		}
	}

	UTIL_ImpactTrace( &trace, DMG_BULLET|DMG_DISMEMBER );

	CBaseEntity *pHitEntity = trace.m_pEnt;

	DispatchParticleEffect( "weapon_tracers_50cal", trace.startpos, trace.endpos, QAngle(0,0,0) );

	ClearMultiDamage();
	int nBulletType = GetAmmoDef()->Index( AMMO_TYPE_MINIGUN );
	float damage = ZombieHealth.GetFloat(); // Always precisely the damage required to kill a common in one shot.
	CTakeDamageInfo info( gun, owner, damage, GetAmmoDef()->DamageType( nBulletType ) );
	CalculateBulletDamageForce( &info, nBulletType, vecBulletDir, trace.endpos );
	info.SetAmmoType( nBulletType );
	pHitEntity->DispatchTraceAttack( info, vecBulletDir, &trace );
	ApplyMultiDamage();
}


//--------------------------------------------------------------------------------------------------------
void CPropMountedGun::FireThink( void )
{
	const bool bWasFiring = m_firing;

	CTerrorPlayer *player = ToTerrorPlayer( m_owner );
	if ( m_owner == NULL || m_owner->GetUseEntity() != this || player == NULL )
	{
		// Shut us down properly if we were in the middle of firing
		if ( bWasFiring )
		{
			OnFireStop();
		}

		m_firing = false;
		m_owner = NULL;
		return;
	}

	VPROF( "CPropMountedGun::FireThink" );

	SetContextThink( &CPropMountedGun::FireThink, gpGlobals->curtime + MountedGunFireThinkInterval.GetFloat(), FIRE_CONTEXT );

	QAngle angleDiff = player->EyeAngles() - m_initialAngles;
	angleDiff[YAW] = AngleNormalize( angleDiff[YAW] );
	angleDiff[PITCH] = AngleNormalize( angleDiff[PITCH] );
	angleDiff[ROLL] = 0.0f;

	angleDiff[YAW] = clamp( angleDiff[YAW], -m_maxYaw, m_maxYaw );
	angleDiff[PITCH] = clamp( angleDiff[PITCH], m_minPitch, m_maxPitch );

	QAngle weaponAngles = m_initialAngles + angleDiff;

	UpdatePoseParameters();

	if ( !(player->m_nButtons & IN_ATTACK) )
	{
		m_firing = false;
	}

	if ( (player->m_nButtons & IN_ATTACK) && player->CanAttack() && !m_overheated )
	{
		m_firing = true;
		const float fireInterval = (1.0f / MountedGunRateOfFire.GetFloat() );

		Vector vecBulletDir;

		if ( (gpGlobals->curtime - m_lastFireTime) >= fireInterval )
		{
			player->OnWeaponFired();
			m_lastFireTime = gpGlobals->curtime;

			Vector tracerOrigin = GetAbsOrigin();
			int muzzleFlashAttachmentIndex = LookupAttachment( "muzzle_flash" );
			if ( muzzleFlashAttachmentIndex >= 0 )
			{
				QAngle bulletAngles;
				GetAttachment( muzzleFlashAttachmentIndex, tracerOrigin, bulletAngles );

				float dir = RandomFloat( 0, 2 * M_PI );
				float spreadAmount = RandomFloat( 0, 2.0f * 0.5f );
				bulletAngles[YAW] += cosf( dir ) * spreadAmount;
				bulletAngles[PITCH] += sinf( dir ) * spreadAmount;
				AngleVectors( bulletAngles, &vecBulletDir, NULL, NULL );
			}

			Vector shootPosition = player->EyePosition();

#ifdef GAME_DLL
			IGameEvent * event = gameeventmanager->CreateEvent( "weapon_fire" );
			if( event )
			{
				const char *weaponName = GetClassname();

				event->SetInt( "userid", player->GetUserID() );
				event->SetString( "weapon", weaponName );
				event->SetInt( "weaponid", WEAPON_AMMO );
				gameeventmanager->FireEvent( event );
			}
#endif

			const float noiseFactor = 300.0f;
			player->CreateNoise( noiseFactor );

			float flSpread = 1.0f - cosf( DEG2RAD( 7.0f /*MinigunSpread.GetFloat()*/ ) );
			CDisablePredictionFiltering sendToFiringPlayer;
			DoMuzzleFlash();
			MountedGunFire( player, this, shootPosition, tracerOrigin, vecBulletDir, flSpread, true );
		}
	}
	else if ( m_mountCooldownTimer.IsElapsed() && (player->m_nButtons & (IN_ATTACK2|IN_FORWARD|IN_MOVELEFT|IN_MOVERIGHT|IN_BACK)) )
	{
		// let go so he can bash or move
		player->SetUseEntity( NULL );
		StopRumbleEffect( player ); // We won't have a valid pointer down the road to turn off the rumble, so we do it here
		m_owner = NULL;
		if ( player->GetActiveWeapon() )
		{
			player->m_Local.m_iHideHUD &= ~HIDEHUD_WEAPONSELECTION;
			player->GetActiveWeapon()->Deploy();
		}
		m_firing = false;
	}
	else
	{
		m_firing = false;
	}

	// See if we've changed states
	if ( m_firing != bWasFiring )
	{
		if ( m_firing )
		{
			OnFireStart();
		}
		else
		{
			OnFireStop();
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CPropMountedGun::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if ( m_owner != NULL && m_owner != pActivator )
	{
		return;
	}

	CTerrorPlayer *player = ToTerrorPlayer( pActivator );
	if ( player )
	{
		if ( player->GetUseEntity() == this )
		{
			if ( useType == USE_SET )
			{
				return;
			}

			player->SetUseEntity( NULL );

			if ( m_firing )
			{
				OnFireStop();
			}

			m_owner = NULL;
			if ( player->GetActiveWeapon() )
			{
				player->m_Local.m_iHideHUD &= ~HIDEHUD_WEAPONSELECTION;
				player->GetActiveWeapon()->Deploy();
			}
			return;
		}

		if ( !OnControls( player ) )
			return;

		player->SetUseEntity( this );

		m_owner = player;
		if ( player->GetActiveWeapon() )
		{
			player->GetActiveWeapon()->Holster();
		}
		SetContextThink( &CPropMountedGun::FireThink, gpGlobals->curtime + MountedGunFireThinkInterval.GetFloat(), FIRE_CONTEXT );
		m_lastFireTime = gpGlobals->curtime;

		IGameEvent * event = gameeventmanager->CreateEvent( "mounted_gun_start" );
		if ( event )
		{
			event->SetInt( "userid", player->GetUserID() );
			event->SetInt( "subject", this->entindex() );
			gameeventmanager->FireEvent( event );
		}

		// Start a timer to track when we mounted the gun so we can make sure not to dismount too quickly afterwards
		m_mountCooldownTimer.Start( mounted_gun_mount_cooldown_time.GetFloat() );

		// Tell a player they've manned an overheated gun
		if ( m_overheated )
		{
			// Note that the gun has overheated for a text prompt
			IGameEvent *event = gameeventmanager->CreateEvent( "mounted_gun_overheated" );
			if( event )
			{
				event->SetInt( "userid", m_owner->GetUserID() );
				gameeventmanager->FireEvent( event );
			}
		}
	}

	m_shellAttachment = LookupAttachment( "shell" );
	m_muzzleFlashAttachment = LookupAttachment( "muzzle_flash" );
}

//--------------------------------------------------------------------------------------------------------
bool CPropMountedGun::IsOccupied( void ) const
{
	return ( m_owner.Get() != NULL );
}

//--------------------------------------------------------------------------------------------------------
bool CPropMountedGun::OnControls( CBaseEntity *pTest )
{
	if ( pTest == m_owner.Get() )
		return true;

	if ( m_owner.Get() != NULL )
		return false; // if pTest isn't our owner, and we have an owner, pTest isn't using our controls.

	Vector playerToMinigun = GetAbsOrigin() - pTest->GetAbsOrigin();
	playerToMinigun.z = 0.0f;
	playerToMinigun.NormalizeInPlace();

	QAngle angles;
	VectorAngles( playerToMinigun, angles );

	float angleDiff = fabs( AngleNormalize(angles[YAW] - m_initialAngles[YAW]) );
	const float UseAngle = 45.0f;
	if ( angleDiff > UseAngle )
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
void CPropMountedGun::PopulatePoseParameters( void )
{
	BaseClass::PopulatePoseParameters();

	m_pitchPoseParameterIndex = LookupPoseParameter( "minigun_vertical" );
	m_yawPoseParameterIndex = LookupPoseParameter( "minigun_horizontal" );

	m_pitchPoseParameter = 0.0f;
	m_yawPoseParameter = 0.0f;
}


//--------------------------------------------------------------------------------------------------------
void CPropMountedGun::OnFireStart( void )
{
	m_OnFireStart.FireOutput( this, this );
	
	CTerrorPlayer *player = ToTerrorPlayer( m_owner );	
	StartRumbleEffect( player );
}


//--------------------------------------------------------------------------------------------------------
void CPropMountedGun::OnFireStop( void )
{
	m_OnFireStop.FireOutput( this, this );

	CTerrorPlayer *player = ToTerrorPlayer( m_owner );	
	StopRumbleEffect( player );
}

//--------------------------------------------------------------------------------------------------------
void CPropMountedGun::StartRumbleEffect( CTerrorPlayer *pTarget )
{
	if ( pTarget == NULL )
		return;
	
	pTarget->RumbleEffect( RUMBLE_L4D_MOUNTED_GUN, 0, RUMBLE_FLAG_LOOP );
}

//--------------------------------------------------------------------------------------------------------
void CPropMountedGun::StopRumbleEffect( CTerrorPlayer *pTarget )
{
	if ( pTarget == NULL )
		return;

	pTarget->RumbleEffect( RUMBLE_L4D_MOUNTED_GUN, 0, RUMBLE_FLAG_STOP );
}

//--------------------------------------------------------------------------------------------------------
void CPropMountedGun::GetAngleConstraints( QAngle &initialAngles, float &flMinYaw, float &flMaxYaw, float &flMinPitch, float &flMaxPitch )
{
	initialAngles = m_initialAngles;
	flMinYaw = -m_maxYaw;
	flMaxYaw = m_maxYaw;
	flMinPitch = m_minPitch;
	flMaxPitch = m_maxPitch;
}
