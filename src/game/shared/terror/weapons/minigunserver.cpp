//--------------------------------------------------------------------------------------------------------
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "in_buttons.h"
#include "weapon_csbase.h"
#include "terrorammodef.h"
#include "bullet.h"
#include "fmtstr.h"

#include "minigunserver.h"
#include "terrorplayer.h"
#include "vprof.h"
#include "functorutils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


extern ConVar MinigunSpinUpSpeed;
extern ConVar MinigunSpinDownSpeed;
extern ConVar MinigunFiringSpeed;
extern ConVar MinigunStandDistance;
extern ConVar MinigunSpread;
extern ConVar MinigunDebug;

ConVar MinigunRateOfFire( "z_minigun_rate_of_fire", "1500", FCVAR_CHEAT, "Minigun rate of fire, in bullets/minute", true, 60, false, 0 );
ConVar MinigunDamageRate( "z_minigun_damage_rate", "48000", FCVAR_CHEAT, "Minigun damage rate, in health/minute", true, 60, false, 0 );
ConVar MinigunFireThinkInterval( "z_minigun_fire_think_interval", "0.2", FCVAR_CHEAT );
ConVar MinigunOverheatTime( "z_minigun_overheat_time", "20", FCVAR_CHEAT, "Minigun overheat time", true, 0.1, true, 100 );
ConVar MinigunCooldownTime( "z_minigun_cooldown_time", "3", FCVAR_CHEAT, "Minigun cooldown time", true, 0.1, true, 100 );

#define FIRE_CONTEXT "FireContext"

//--------------------------------------------------------------------------------------------------------
BEGIN_DATADESC( CPropMinigun )

	DEFINE_KEYFIELD( m_maxYaw, FIELD_FLOAT, "MaxYaw" ),
	DEFINE_KEYFIELD( m_maxPitch, FIELD_FLOAT, "MaxPitch" ),
	DEFINE_KEYFIELD( m_minPitch, FIELD_FLOAT, "MinPitch" ),
	DEFINE_THINKFUNC( AngleThink ),
	DEFINE_THINKFUNC( FireThink ),
	DEFINE_OUTPUT( m_OnFireStart, "OnFireStart" ),
	DEFINE_OUTPUT( m_OnFireStop, "OnFireStop" ),

END_DATADESC()
//LINK_ENTITY_TO_CLASS( prop_minigun, CPropMinigun );
LINK_ENTITY_TO_CLASS( prop_minigun_l4d1, CPropMinigun );


//--------------------------------------------------------------------------------------------------------
CPropMinigun::CPropMinigun( void )
{
}


//--------------------------------------------------------------------------------------------------------
CPropMinigun::~CPropMinigun()
{
}


//--------------------------------------------------------------------------------------------------------
void CPropMinigun::Spawn( void )
{
	Precache();
	BaseClass::Spawn();
	SetClassname( "prop_minigun_l4d1" );

	m_owner = NULL;

	SetGlobalFadeScale( 0.0f );
	m_ammoType = MAKE_STRING( AMMO_TYPE_MINIGUN );
	m_lastFireTime = 0.0f;
	m_lastFireAngle.Init();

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
	SetThink( &CPropMinigun::AngleThink );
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
}


//--------------------------------------------------------------------------------------------------------
int CPropMinigun::UpdateTransmitState( void )
{
	return SetTransmitState( FL_EDICT_FULLCHECK );
}


//--------------------------------------------------------------------------------------------------------
int CPropMinigun::ShouldTransmit( const CCheckTransmitInfo *pInfo )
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
void CPropMinigun::AngleThink( void )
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
// Updates the heating/cooling of the minigun
void CPropMinigun::UpdateHeat( float deltaT )
{
	if ( m_firing && m_flBarrelCurrentVelocity >= MinigunFiringSpeed.GetFloat() )
	{
		m_heat = MIN( 1.0f, m_heat + deltaT / MinigunOverheatTime.GetFloat() );	// cvar is clamped to non-zero, so on divide by zero here
	}
	else
	{
		m_heat = MAX( 0.0f, m_heat - deltaT / MinigunCooldownTime.GetFloat() );	// cvar is clamped to non-zero, so on divide by zero here
	}

	if ( m_heat == 0.0f )
	{
		m_overheated = false;
	}
	else if ( m_heat == 1.0f )
	{
		m_overheated = true;
		m_firing = false;
	}
}


//--------------------------------------------------------------------------------------------------------
void CPropMinigun::Precache( void )
{
	PrecacheScriptSound( "Minigun.SpinUp" );
	PrecacheScriptSound( "Minigun.Fire" );
	PrecacheScriptSound( "Minigun.SpinDown" );
	PrecacheModel( "models/w_models/weapons/w_minigun.mdl" );

	PrecacheEffect( "ParticleTracer" );
	PrecacheParticleSystem( "weapon_tracers" );

	BaseClass::Precache();
}


//--------------------------------------------------------------------------------------------------------
class MinigunTargetScan
{
public:
	MinigunTargetScan( CBaseEntity *gun, CBaseCombatCharacter *me, const Vector &origin, const Vector &forward, float aimTolerance, float maxRange, int bulletType )
	{
		m_gun = gun;
		m_me = me;
		m_viewForward = forward;
		m_origin = origin;
		m_closeDot = 1.0f - aimTolerance;
		m_maxRange = maxRange;
		m_hitAnyCharacters = false;
		m_bulletType = bulletType;
	}

	bool operator() ( CBaseCombatCharacter *them )
	{
		if ( them != m_me && them->IsAlive() )
		{
			CTerrorPlayer *player = ToTerrorPlayer( them );
			if ( player && player->IsGhost() )
				return true;

			if ( RandomInt( 0, 100 ) > 25 )
				return true;	// reduce effective damage and randomize when zombies die

			Vector closestPos;
			Vector start = m_origin;
			Vector to = m_viewForward * m_maxRange;
			Vector end = start + to;
			float t;
			CalcClosestPointOnLineSegment( them->WorldSpaceCenter(), start, end, closestPos, &t );
			to *= t;

			// bail if they're too far or behind us
			if ( t < 0 || t > 1 )
				return true;

			// bail if the close point isn't in their abs box
			float distSqrToBounds = CalcSqrDistanceToAABB( them->GetAbsOrigin() + them->WorldAlignMins(), them->GetAbsOrigin() + them->WorldAlignMaxs(), start + to );
			if ( distSqrToBounds > 0 )
			{
				to = them->WorldSpaceCenter() - start;
			}

			float dist = to.NormalizeInPlace();
			float dot = DotProduct( m_viewForward, to );
			if ( dot > m_closeDot )
			{
				// target is within angle cone, check visibility
				trace_t trace;
				CTraceFilterNoNPCsOrPlayer filter( m_gun, COLLISION_GROUP_NONE );
				UTIL_TraceLine( start, start + to * dist, MASK_SOLID, &filter, &trace );
				if ( trace.fraction == 1.0f )
				{
					// Target in front, so real bullet.  deal damage
					ClearMultiDamage();

					//calculate the damage based on the distance the bullet traveled.
					float damage = MinigunDamageRate.GetFloat() / MinigunRateOfFire.GetFloat();
					CTakeDamageInfo info( m_gun, m_me, damage, DMG_BULLET | DMG_DISMEMBER );
					CalculateBulletDamageForce( &info, m_bulletType, m_viewForward, trace.endpos );
					info.SetAmmoType( m_bulletType );

					them->DispatchTraceAttack( info, m_viewForward, &trace );

					ApplyMultiDamage();
				}
			}
		}

		return true;
	}

	bool HitAnyCharacters( void ) const
	{
		return m_hitAnyCharacters;
	}

protected:
	CBaseEntity *m_gun;
	CBaseCombatCharacter *m_me;
	Vector m_origin;
	Vector m_viewForward;
	int m_bulletType;

	float m_closeDot;
	float m_maxRange;

	bool m_hitAnyCharacters;
};


//--------------------------------------------------------------------------------------------------------
/*
	This function gets called many times a tick.  The gun thinks about its RoF (way higher than even the best framerate)
	and calls it the right number of times (eg 6).  Instead of doing full bullet logic for every bullet, we ask all potential
	targets if they are close to being hit.  If so, then we do a real bullet.  If not, the last bullet each tick will
	go ahead and do a tracer and a window break trace anyway.
*/
void MinigunFire( CTerrorPlayer *owner, CPropMinigun *gun, const Vector &bulletOrigin, const Vector &tracerOrigin, const QAngle &angles, float spreadDot, bool playEffects )
{
	owner->StartNewBulletGroup();
	int bulletType = GetAmmoDef()->Index( AMMO_TYPE_MINIGUN );

	Vector forward;
	AngleVectors( angles, &forward, NULL, NULL );

	MinigunTargetScan scan( gun, owner, bulletOrigin, forward, spreadDot, 10000.0f, bulletType );
	ForEachActor( scan );

	// Need to hit tank rocks also...
	CBaseEntity *tankRockEntity = gEntList.FindEntityByClassname( NULL, "tank_rock" );
	if ( tankRockEntity )
	{
		CBaseCombatCharacter *tankRock = tankRockEntity->MyCombatCharacterPointer();
		if ( tankRock )
		{
			scan( tankRock );
		}
	}

	if ( !scan.HitAnyCharacters() && playEffects )
	{
		// This is the last miss for the tick, so do effects for it.

		// randomize the bullet dir inside the spread
		QAngle bulletAngles = angles;
		float dir = RandomFloat( 0, 2 * M_PI );
		float spreadAmount = RandomFloat( 0, MinigunSpread.GetFloat() * 0.5f );
		bulletAngles[YAW] += cosf( dir ) * spreadAmount;
		bulletAngles[PITCH] += sinf( dir ) * spreadAmount;
		AngleVectors( bulletAngles, &forward, NULL, NULL );

		// Find our endpos
		trace_t trace;
		CTraceFilterSkipClassname filter( gun, "player", COLLISION_GROUP_NONE );
		UTIL_TraceLine( bulletOrigin, bulletOrigin + forward * 10000.0f, MASK_SOLID, &filter, &trace );

		if ( MinigunDebug.GetBool() )
		{
			NDebugOverlay::Line( trace.startpos + Vector( 0, 0, -10 ), trace.endpos, 255, 0, 0, false, 0.1f );
		}

		//
		// Propogate a bullet impact event
		//
		IGameEvent * event = gameeventmanager->CreateEvent( "bullet_impact" );
		if ( event )
		{
			event->SetInt( "userid", owner->GetUserID() );
			event->SetFloat( "x", trace.endpos.x );
			event->SetFloat( "y", trace.endpos.y );
			event->SetFloat( "z", trace.endpos.z );
			gameeventmanager->FireEvent( event );
		}

		if ( !( trace.surface.flags & (SURF_SKY|SURF_NODRAW|SURF_HINT|SURF_SKIP) ) )
		{
			CBaseEntity *entity = trace.m_pEnt;
			if ( entity && !entity->MyCombatCharacterPointer() )
			{
				UTIL_ImpactTrace( &trace, DMG_BULLET | DMG_DISMEMBER );
			}
		}

		// Break grates etc on effect shots
		if ( trace.m_pEnt )
		{
			ClearMultiDamage();

			float scale = 50.0f;
			float mass = 1.0f;
			if ( trace.m_pEnt->VPhysicsGetObject() )
			{
				mass = trace.m_pEnt->VPhysicsGetObject()->GetMass();
			}

			if ( mass <= 1000.0f )
			{
				scale = 20.0f;
			}

			scale = scale * (mass / 1500.0f ) * 0.1f;

			float damage = MinigunDamageRate.GetFloat() / MinigunRateOfFire.GetFloat() * 10.0f;
			CTakeDamageInfo info( gun, owner, damage, DMG_BULLET | DMG_DISMEMBER );
			CalculateMeleeDamageForce( &info, forward, trace.endpos, scale );
			info.SetAmmoType( bulletType );

			trace.m_pEnt->DispatchTraceAttack( info, forward, &trace );

			owner->TraceAttackToTriggers( info, trace.startpos, trace.endpos, forward );

			ApplyMultiDamage();
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CPropMinigun::FireThink( void )
{
	if ( !m_owner )
	{
		m_firing = false;
		return;
	}

	if ( m_owner->GetUseEntity() != this )
	{
		m_firing = false;
		m_owner = NULL;
		return;
	}

	CTerrorPlayer *player = ToTerrorPlayer( m_owner );
	if ( !player )
	{
		m_firing = false;
		return;
	}

	VPROF( "CPropMinigun::FireThink" );

	SetContextThink( &CPropMinigun::FireThink, gpGlobals->curtime + MinigunFireThinkInterval.GetFloat(), FIRE_CONTEXT );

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
		m_lastFireTime = gpGlobals->curtime;
		m_firing = false;
	}

	if ( (player->m_nButtons & IN_ATTACK) && player->CanAttack() && !m_overheated )
	{
		m_firing = true;
		if ( m_flBarrelCurrentVelocity >= MinigunFiringSpeed.GetFloat() )
		{
			const float fireInterval = 60.0f / MinigunRateOfFire.GetFloat();

			if ( m_lastFireTime + fireInterval < gpGlobals->curtime )
			{
				player->OnWeaponFired();

				Vector tracerOrigin = GetAbsOrigin();
				int muzzleFlashAttachmentIndex = LookupAttachment( "muzzle_flash" );
				if ( muzzleFlashAttachmentIndex >= 0 )
				{
					QAngle tmp;
					GetAttachment( muzzleFlashAttachmentIndex, tracerOrigin, tmp );
				}

				Vector shootPosition = player->EyePosition();

#ifdef GAME_DLL
				// We send one event per tick, not per bullet, just like a shotgun.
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

				float elapsedTime = gpGlobals->curtime - m_lastFireTime;
				float numFireIntervals = elapsedTime / fireInterval;
				int numBullets = floor( numFireIntervals );
				m_lastFireTime += numBullets * fireInterval;

				// We fire multiple bullets a tick since our RoF is so high.  So we look at last tick's
				// aim, and this tick's aim, and then we spread the number of bullets meant for this tick
				// evenly across that arc.
				QAngle deltaAngles = weaponAngles - m_lastFireAngle;
				deltaAngles[YAW] = AngleNormalize( deltaAngles[YAW] ) / numFireIntervals;
				deltaAngles[PITCH] = AngleNormalize( deltaAngles[PITCH] ) / numFireIntervals;
				deltaAngles[ROLL] = AngleNormalize( deltaAngles[ROLL] ) / numFireIntervals;

				float flSpread = 1.0f - cosf( DEG2RAD( MinigunSpread.GetFloat() ) );
				CDisablePredictionFiltering sendToFiringPlayer;
				for ( int i=0; i<numBullets; ++i )
				{
					m_lastFireAngle += deltaAngles;

					MinigunFire( player, this, shootPosition, tracerOrigin, m_lastFireAngle, flSpread, (i == numBullets - 1) );
				}
			}
		}
	}
	else if ( player->m_nButtons & (IN_ATTACK2|IN_FORWARD|IN_MOVELEFT|IN_MOVERIGHT|IN_BACK) )
	{
		// let go so he can bash or move
		player->SetUseEntity( NULL );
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

	m_lastFireAngle = weaponAngles;
}


//--------------------------------------------------------------------------------------------------------
void CPropMinigun::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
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
		SetContextThink( &CPropMinigun::FireThink, gpGlobals->curtime + MinigunFireThinkInterval.GetFloat(), FIRE_CONTEXT );
		m_lastFireTime = gpGlobals->curtime;
	}
}


//--------------------------------------------------------------------------------------------------------
bool CPropMinigun::OnControls( CBaseEntity *pTest )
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
void CPropMinigun::PopulatePoseParameters( void )
{
	BaseClass::PopulatePoseParameters();

	m_pitchPoseParameterIndex = LookupPoseParameter( "minigun_vertical" );
	m_yawPoseParameterIndex = LookupPoseParameter( "minigun_horizontal" );

	m_pitchPoseParameter = 0.0f;
	m_yawPoseParameter = 0.0f;
}


//--------------------------------------------------------------------------------------------------------
void CPropMinigun::OnFireStart( void )
{
	m_OnFireStart.FireOutput( this, this );
}


//--------------------------------------------------------------------------------------------------------
void CPropMinigun::OnFireStop( void )
{
	m_OnFireStop.FireOutput( this, this );
}



