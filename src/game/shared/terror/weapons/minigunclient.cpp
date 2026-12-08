//--------------------------------------------------------------------------------------------------------
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "in_buttons.h"
#include "weapon_csbase.h"
#include "ammodef.h"
#include "bullet.h"
#include "fmtstr.h"

#include "minigunclient.h"
#include "clientterrorplayer.h"
#include "input.h"
#include "r_efx.h"
#include "dlight.h"
#include "ieffects.h"
#include "effect_dispatch_data.h"
#include "c_te_effect_dispatch.h"
#include "c_te_legacytempents.h"
#include "fx.h"
#include "debugoverlay_shared.h"

#include "functionproxy.h"
#include "toolframework_client.h"

#include "model_types.h"

#include "imaterialproxydict.h"
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


extern ConVar MinigunSpinUpSpeed;
extern ConVar MinigunSpinDownSpeed;
extern ConVar MinigunFiringSpeed;
extern ConVar MinigunStandDistance;
extern ConVar MinigunSpread;

// Test particle system (smoker_tongue works between 2 attachment points, similar to what we want for tracers)
//#define MUZZLE_FLASH_PARTICLE_EFFECT_NAME "smoker_tongue"
#define MUZZLE_FLASH_PARTICLE_EFFECT_NAME "weapon_muzzle_flash_minigun"
#define OVERHEAT_SMOKE_PARTICLE_EFFECT_NAME "minigun_overheat_smoke"

#define IMPACT_INTERVAL		0.09f
#define TRACER_INTERVAL		0.11f
#define RICOCHET_INTERVAL	0.5f

ConVar MinigunParticles( "z_minigun_particles", "1", FCVAR_NONE, "1=attachment, 2=control points (like smoker_tongue drip)" );

extern void CreateRicochet( const trace_t &trace, const Vector &vecDir, int damageType, int material );

//--------------------------------------------------------------------------------------------------------
C_PropMinigun::C_PropMinigun()
{
	m_activeEffectType = MINIGUN_EFFECT_NONE;
	m_soundPatch = NULL;
	m_lastFireEffectTimer.Invalidate();
	m_flTracerTime = 0.0f;
	m_flRicochetTime = 0.0f;
	m_flImpactTime = 0.0f;
	EnableIKAttachTarget( true );
}


//--------------------------------------------------------------------------------------------------------
C_PropMinigun::~C_PropMinigun()
{
	if ( m_soundPatch )
	{
		CSoundEnvelopeController::GetController().SoundDestroy( m_soundPatch );
		m_activeEffectType = MINIGUN_EFFECT_NONE;
		m_soundPatch = NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
bool C_PropMinigun::InSameTeam( C_BaseEntity *other )
{
	if ( m_owner.Get() != NULL )
	{
		return false;
	}

	return IsASurvivorTeam( other->GetTeamNumber() );
}


//--------------------------------------------------------------------------------------------------------
void C_PropMinigun::UpdateEffects( void )
{
	CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();
	MinigunEffectType idealEffect = MINIGUN_EFFECT_NONE;
	const char *soundName = NULL;
	if ( m_firing && m_flBarrelCurrentVelocity >= MinigunFiringSpeed.GetFloat() )
	{
		idealEffect = MINIGUN_EFFECT_FIRING;
		soundName = "Minigun.Fire";
	}
	else if ( m_firing )
	{
		idealEffect = MINIGUN_EFFECT_SPIN_UP;
		soundName = "Minigun.SpinUp";
	}
	else if ( m_flBarrelCurrentVelocity > 0 )
	{
		if ( m_overheated )
		{
			idealEffect = MINIGUN_EFFECT_SPIN_DOWN_OVERHEATED;
		}
		else
		{
			idealEffect = MINIGUN_EFFECT_SPIN_DOWN;
		}
		soundName = "Minigun.SpinDown";
	}
	else if ( m_overheated )
	{
		idealEffect = MINIGUN_EFFECT_OVERHEATED;
		soundName = NULL;
	}

	// if we're already playing the desired sound, nothing to do
	if ( m_activeEffectType == idealEffect )
	{
		if ( m_soundPatch && idealEffect == MINIGUN_EFFECT_FIRING )
		{
			// Keep poking the sound so it gets restarted if it gets eaten
			controller.SoundChangeVolume( m_soundPatch, RandomFloat( 0.9, 1.0f ), 0.1 );
		}
		return;
	}

	// if we're playing some other sound, stop it
	if ( m_soundPatch )
	{
		bool isActiveEffectSpinDown = m_activeEffectType == MINIGUN_EFFECT_SPIN_DOWN || m_activeEffectType == MINIGUN_EFFECT_SPIN_DOWN_OVERHEATED;
		if ( isActiveEffectSpinDown && ( idealEffect == MINIGUN_EFFECT_NONE ) )
		{
			// special case: if going from wind down sound to silence, fade out the old sound to avoid abrupt cutoff.
			// Auto-destroy the old sound
			CSoundEnvelopeController::GetController().SoundFadeOut( m_soundPatch, 0.2, true );
		}
		else
		{
			// Stop the previous sound immediately
			CSoundEnvelopeController::GetController().SoundDestroy( m_soundPatch );
		}
		m_soundPatch = NULL;
	}

	m_activeEffectType = idealEffect;

	// if there's no sound to play for current state, we're done
	if ( idealEffect == MINIGUN_EFFECT_NONE || !soundName )
		return;

	// play the appropriate sound
	CPASAttenuationFilter filter( GetAbsOrigin() );

	m_soundPatch = controller.SoundCreate( filter, entindex(), soundName );
	controller.Play( m_soundPatch, 1.0, 100 );
	controller.SoundChangeVolume( m_soundPatch, 1.0, 0.1 );
}


//--------------------------------------------------------------------------------------------------------
void C_PropMinigun::ProcessMuzzleFlashEvent( void )
{
	C_TerrorPlayer *owner = ToTerrorPlayer( m_owner.Get() );
	if ( !owner )
		return;

	owner->OnWeaponFired();

	Vector eyePosition, eyeForward;
	owner->EyePositionAndVectors( &eyePosition, &eyeForward, NULL, NULL );

	QAngle angles;
	Vector startPoint;
	GetAttachment( m_muzzleFlashAttachment, startPoint, angles );

	// randomize the bullet dir inside the spread
	QAngle bulletAngles = owner->EyeAngles();
	float dir = RandomFloat( 0, 2 * M_PI );
	float spreadAmount = RandomFloat( 0, MinigunSpread.GetFloat() * 0.5f );
	bulletAngles[YAW] += cosf( dir ) * spreadAmount;
	bulletAngles[PITCH] += sinf( dir ) * spreadAmount;
	AngleVectors( bulletAngles, &eyeForward, NULL, NULL );

	// Get the current time.
	float flCurrentTime = gpGlobals->curtime;

	trace_t trace;
	CTraceFilterNoNPCsOrPlayer filter( this, COLLISION_GROUP_NONE );
	UTIL_TraceLine( eyePosition, eyePosition + eyeForward * 3072.0f, MASK_SOLID, &filter, &trace );
	if ( !( trace.surface.flags & (SURF_SKY|SURF_NODRAW|SURF_HINT|SURF_SKIP) ) && ( trace.fraction != 1.0f ) )
	{
		if ( m_flImpactTime < flCurrentTime )
		{
			C_BaseEntity *entity = trace.m_pEnt;
			if ( entity && !entity->MyCombatCharacterPointer() )
			{
				UTIL_ImpactTrace( &trace, DMG_BULLET | DMG_DISMEMBER );
			}
			m_flImpactTime = ( flCurrentTime + IMPACT_INTERVAL );
		}
	}

	// Tracer.
	if ( m_flTracerTime < flCurrentTime )
	{
		UTIL_ParticleTracer( "weapon_tracers", startPoint, trace.endpos, 0, TRACER_DONT_USE_ATTACHMENT, true );
		m_flTracerTime = ( flCurrentTime + TRACER_INTERVAL );
	}

	// Ricochet.
	if ( ( m_flRicochetTime < flCurrentTime ) && ( trace.fraction != 1.0f ) )
	{
		surfacedata_t *surfaceData = physprops->GetSurfaceData( trace.surface.surfaceProps );
		int enterMaterial = surfaceData->game.material;
		CreateRicochet( trace, eyeForward, DMG_BULLET | DMG_BLAST, enterMaterial );
		m_flRicochetTime = ( flCurrentTime + RICOCHET_INTERVAL );
	}
}


//--------------------------------------------------------------------------------------------------------
int C_PropMinigun::DrawModel( int flags, const RenderableInstance_t &instance )
{
	// Don't draw flashlight shadows for the local player
	if ( flags == (STUDIO_RENDER | STUDIO_SHADOWDEPTHTEXTURE) )
	{
		C_TerrorPlayer *owner = ToTerrorPlayer( m_owner.Get() );
		if ( owner && owner == C_TerrorPlayer::GetLocalOrInEyeTerrorPlayer() )
		{
			return 0;
		}
	}

	return BaseClass::DrawModel( flags, instance );
}

//--------------------------------------------------------------------------------------------------------
void C_PropMinigun::OnDataChanged( DataUpdateType_t updateType )
{
	BaseClass::OnDataChanged( updateType );

	ClientThinkList()->SetNextClientThink( GetClientHandle(), CLIENT_THINK_ALWAYS );
}


//--------------------------------------------------------------------------------------------------------
int	C_PropMinigun::ObjectCaps( void )
{
	if ( m_owner.Get() != NULL )
	{
		return BaseClass::ObjectCaps();
	}

	return BaseClass::ObjectCaps() | FCAP_IMPULSE_USE | FCAP_USE_IN_RADIUS;
}


//--------------------------------------------------------------------------------------------------------
unsigned int C_PropMinigun::ComputeClientSideAnimationFlags( void )
{
	return C_BaseAnimating::ComputeClientSideAnimationFlags();
}


//--------------------------------------------------------------------------------------------------------
void C_PropMinigun::UpdateClientSideAnimation( void )
{
	BaseClass::UpdateClientSideAnimation();

	UpdatePoseParameters();
}


//--------------------------------------------------------------------------------------------------------
// Client Think emits smoke particles based on heat
void C_PropMinigun::ClientThink( void )
{
	UpdateEffects();
	UpdateParticles();

	if ( m_firing && m_flBarrelCurrentVelocity >= MinigunFiringSpeed.GetFloat() )
	{
		const float effectInterval = 0.033f;
		if ( m_lastFireEffectTimer.HasStarted() )
		{
			if ( m_lastFireEffectTimer.IsGreaterThen( effectInterval ) )
			{
				float elapsed = m_lastFireEffectTimer.GetElapsedTime();
				while ( elapsed >= effectInterval )
				{
					DoMuzzleFlash();
					ProcessMuzzleFlashEvent();
					elapsed -= effectInterval;
				}
				m_lastFireEffectTimer.StartFromTime( gpGlobals->curtime - elapsed );
			}
		}
		else
		{
			m_lastFireEffectTimer.Start();
			DoMuzzleFlash();
			ProcessMuzzleFlashEvent();
		}
	}
	else
	{
		// Reset timers.
		m_lastFireEffectTimer.Invalidate();
		m_flTracerTime = 0.0f;
		m_flRicochetTime = 0.0f;
		m_flImpactTime = 0.0f;
	}
}


//--------------------------------------------------------------------------------------------------------
CStudioHdr *C_PropMinigun::OnNewModel( void )
{
	CStudioHdr *ret = BaseClass::OnNewModel();

	m_pitchPoseParameterIndex = LookupPoseParameter( "minigun_vertical" );
	m_yawPoseParameterIndex = LookupPoseParameter( "minigun_horizontal" );
	m_pitchPoseParameter = 0.0f;
	m_yawPoseParameter = 0.0f;

	m_barrelBone = LookupBone( "ValveBiped.barrels" );

	m_linkAttachment = LookupAttachment( "link" );
	m_shellAttachment = LookupAttachment( "shell" );
	m_muzzleFlashAttachment = LookupAttachment( "muzzle_flash" );

	return ret;
}


//--------------------------------------------------------------------------------------------------------
void C_PropMinigun::StandardBlendingRules( CStudioHdr *hdr, const matrix3x4_t &rootTransform, Vector pos[], QuaternionAligned q[], float currentTime, int boneMask )
{
	BaseClass::StandardBlendingRules( hdr, rootTransform, pos, q, currentTime, boneMask );

	if (m_barrelBone != -1)
	{
		UpdateBarrelMovement( gpGlobals->frametime );

		// Weapon happens to be aligned to (0,0,0)
		// If that changes, use this code block instead to
		// modify the angles

		/*
		RadianEuler a;
		QuaternionAngles( q[iBarrelBone], a );

		a.x = m_flBarrelAngle;

		AngleQuaternion( a, q[iBarrelBone] );
		*/

		AngleQuaternion( RadianEuler( 0, 0, m_flBarrelAngle ), q[m_barrelBone] );
	}
}


//--------------------------------------------------------------------------------------------------------
void C_PropMinigun::OnFireStart( void )
{
	// Start the brass ejection.
	if ( m_shellAttachment != -1 && !m_pMinigunBrassEffect.IsValid() )
	{
		m_pMinigunBrassEffect = ParticleProp()->Create( "weapon_shell_casing_minigun", PATTACH_POINT_FOLLOW, m_shellAttachment );
	}
}


//--------------------------------------------------------------------------------------------------------
void C_PropMinigun::OnFireStop( void )
{
	// Stop the brass ejection.
	if ( m_pMinigunBrassEffect.IsValid() )
	{
		ParticleProp()->StopEmission( m_pMinigunBrassEffect.GetObject() );
		m_pMinigunBrassEffect = NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
void C_PropMinigun::Precache( void )
{
	PrecacheParticleSystem( MUZZLE_FLASH_PARTICLE_EFFECT_NAME );
	PrecacheParticleSystem( OVERHEAT_SMOKE_PARTICLE_EFFECT_NAME );
	PrecacheEffect( "ParticleTracer" );
	PrecacheParticleSystem( "weapon_tracers" );

	BaseClass::Precache();
}


//--------------------------------------------------------------------------------------------------------
void C_PropMinigun::OnNewParticleEffect( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect )
{
	if ( FStrEq( pszParticleName, MUZZLE_FLASH_PARTICLE_EFFECT_NAME ) )
	{
		m_muzzleFlashParticleEffect = pNewParticleEffect;
	}
	else if ( FStrEq( pszParticleName, OVERHEAT_SMOKE_PARTICLE_EFFECT_NAME ) )
	{
		m_overheatSmokeParticleEffect = pNewParticleEffect;
	}
}


//--------------------------------------------------------------------------------------------------------
void C_PropMinigun::OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect )
{
	if ( m_muzzleFlashParticleEffect == pParticleEffect )
	{
		m_muzzleFlashParticleEffect = NULL;
	}
	else if ( m_overheatSmokeParticleEffect == pParticleEffect )
	{
		m_overheatSmokeParticleEffect = NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
void C_PropMinigun::UpdateParticles( void )
{
	if ( m_activeEffectType == MINIGUN_EFFECT_FIRING && m_owner.Get() != NULL )
	{
		if ( MinigunParticles.GetInt() == 2 )
		{
			if ( !m_muzzleFlashParticleEffect.IsValid() )
			{
				QAngle angles;
				Vector startPoint;
				GetAttachment( m_muzzleFlashAttachment, startPoint, angles );
				DispatchParticleEffect( MUZZLE_FLASH_PARTICLE_EFFECT_NAME, startPoint, angles, this );
			}
			else
			{
				QAngle angles;
				Vector startPoint;
				GetAttachment( m_muzzleFlashAttachment, startPoint, angles );

				Vector eyePosition, eyeForward;
				m_owner->EyePositionAndVectors( &eyePosition, &eyeForward, NULL, NULL );

				trace_t trace;
				CTraceFilterNoNPCsOrPlayer filter( this, COLLISION_GROUP_NONE );
				UTIL_TraceLine( eyePosition, eyePosition + eyeForward * 10000.0f, MASK_SOLID, &filter, &trace );

				m_muzzleFlashParticleEffect->SetControlPoint( 0, startPoint );
				m_muzzleFlashParticleEffect->SetControlPoint( 1, trace.endpos );
			}
		}
		else
		{
			if ( !m_muzzleFlashParticleEffect.IsValid() )
			{
				DispatchParticleEffect( MUZZLE_FLASH_PARTICLE_EFFECT_NAME, PATTACH_POINT_FOLLOW, this, m_muzzleFlashAttachment );
			}
		}
	}
	else
	{
		if ( m_muzzleFlashParticleEffect.IsValid() )
		{
			m_muzzleFlashParticleEffect->StopEmission();
			m_muzzleFlashParticleEffect = NULL;
		}
	}

	if ( m_overheated )
	{
		if ( !m_overheatSmokeParticleEffect.IsValid() )
		{
			MDLCACHE_CRITICAL_SECTION();
			DispatchParticleEffect( OVERHEAT_SMOKE_PARTICLE_EFFECT_NAME, PATTACH_POINT_FOLLOW, this, m_muzzleFlashAttachment );
		}
	}
	else
	{
		if ( m_overheatSmokeParticleEffect.IsValid() )
		{
			m_overheatSmokeParticleEffect->StopEmission();
			m_overheatSmokeParticleEffect = NULL;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
wchar_t *C_PropMinigun::GetUseString( CBaseEntity *pActivator )
{
	return UTIL_GetLocalizedKeyString( "+use", "L4D_Use_Minigun" );
}


//--------------------------------------------------------------------------------------------------------
class CProxyHeat : public CResultProxy
{
public:
	bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind( void *pC_BaseEntity );
};


//--------------------------------------------------------------------------------------------------------
bool CProxyHeat::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	if (!CResultProxy::Init( pMaterial, pKeyValues ))
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
void CProxyHeat::OnBind( void *pC_BaseEntity )
{
	if (!pC_BaseEntity)
		return;

	Assert( m_pResult );

	C_BaseEntity *pEntity = BindArgToEntity( pC_BaseEntity );
	C_PropMinigun *minigun = dynamic_cast< C_PropMinigun * >( pEntity );
	if ( minigun )
	{
		SetFloatResult( minigun->GetHeat() );
	}
	else
	{
		SetFloatResult( 0.0f );
	}
}


//--------------------------------------------------------------------------------------------------------
EXPOSE_MATERIAL_PROXY( CProxyHeat, Heat );


//--------------------------------------------------------------------------------------------------------
