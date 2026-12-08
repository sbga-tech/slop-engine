//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Mounted gun (adapted from L4D's Minigun)
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "in_buttons.h"
#include "weapon_csbase.h"
#include "ammodef.h"
#include "bullet.h"
#include "fmtstr.h"

#include "mountedgunclient.h"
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


#define MUZZLE_FLASH_PARTICLE_EFFECT_NAME "weapon_muzzle_flash_minigun"
#define OVERHEAT_SMOKE_PARTICLE_EFFECT_NAME "minigun_overheat_smoke"

#define IMPACT_INTERVAL		0.09f
#define TRACER_INTERVAL		0.11f
#define RICOCHET_INTERVAL	0.5f

extern void CreateRicochet( const trace_t &trace, const Vector &vecDir, int damageType, int material );

ConVar mounted_gun_overheat_time( "mounted_gun_overheat_time", "15", FCVAR_CHEAT|FCVAR_REPLICATED );
ConVar mounted_gun_cooldown_time( "mounted_gun_cooldown_time", "60", FCVAR_CHEAT|FCVAR_REPLICATED );

//--------------------------------------------------------------------------------------------------------
C_PropMountedGun::C_PropMountedGun()
{
	m_lastFireEffectTimer.Invalidate();
	m_flTracerTime = 0.0f;
	m_flRicochetTime = 0.0f;
	m_flImpactTime = 0.0f;
	EnableIKAttachTarget( true );
}


//--------------------------------------------------------------------------------------------------------
C_PropMountedGun::~C_PropMountedGun()
{
}


//--------------------------------------------------------------------------------------------------------
bool C_PropMountedGun::InSameTeam( C_BaseEntity *other )
{
	if ( m_owner.Get() != NULL )
	{
		return false;
	}

	return IsASurvivorTeam( other->GetTeamNumber() );
}


//--------------------------------------------------------------------------------------------------------
void C_PropMountedGun::UpdateEffects( void )
{
}


//--------------------------------------------------------------------------------------------------------
void C_PropMountedGun::ProcessMuzzleFlashEvent( void )
{
}


//--------------------------------------------------------------------------------------------------------
int C_PropMountedGun::DrawModel( int flags, const RenderableInstance_t &instance )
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
void C_PropMountedGun::OnDataChanged( DataUpdateType_t updateType )
{
	BaseClass::OnDataChanged( updateType );

	ClientThinkList()->SetNextClientThink( GetClientHandle(), CLIENT_THINK_ALWAYS );
}


//--------------------------------------------------------------------------------------------------------
int	C_PropMountedGun::ObjectCaps( void )
{
	if ( m_owner.Get() != NULL )
	{
		return BaseClass::ObjectCaps();
	}

	return BaseClass::ObjectCaps() | FCAP_IMPULSE_USE | FCAP_USE_IN_RADIUS;
}


//--------------------------------------------------------------------------------------------------------
unsigned int C_PropMountedGun::ComputeClientSideAnimationFlags( void )
{
	return C_BaseAnimating::ComputeClientSideAnimationFlags();
}


//--------------------------------------------------------------------------------------------------------
void C_PropMountedGun::UpdateClientSideAnimation( void )
{
	BaseClass::UpdateClientSideAnimation();
	UpdatePoseParameters();
}


//--------------------------------------------------------------------------------------------------------
// Client Think emits smoke particles based on heat
void C_PropMountedGun::ClientThink( void )
{
	UpdateEffects();
	UpdateParticles();
}


//--------------------------------------------------------------------------------------------------------
CStudioHdr *C_PropMountedGun::OnNewModel( void )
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
void C_PropMountedGun::StandardBlendingRules( CStudioHdr *hdr, const matrix3x4_t &rootTransform, Vector pos[], QuaternionAligned q[], float currentTime, int boneMask )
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
void C_PropMountedGun::OnFireStart( void )
{
	// Start the brass ejection.
	if ( m_shellAttachment != -1 && !m_pMinigunBrassEffect.IsValid() )
	{
		m_pMinigunBrassEffect = ParticleProp()->Create( "weapon_shell_casing_minigun", PATTACH_POINT_FOLLOW, m_shellAttachment );
	}
}


//--------------------------------------------------------------------------------------------------------
void C_PropMountedGun::OnFireStop( void )
{
	// Stop the brass ejection.
	if ( m_pMinigunBrassEffect.IsValid() )
	{
		ParticleProp()->StopEmission( m_pMinigunBrassEffect.GetObject() );
		m_pMinigunBrassEffect = NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
void C_PropMountedGun::Precache( void )
{
	PrecacheParticleSystem( MUZZLE_FLASH_PARTICLE_EFFECT_NAME );
	PrecacheParticleSystem( OVERHEAT_SMOKE_PARTICLE_EFFECT_NAME );
	PrecacheEffect( "ParticleTracer" );
	PrecacheParticleSystem( "weapon_tracers" );

	BaseClass::Precache();
}


//--------------------------------------------------------------------------------------------------------
void C_PropMountedGun::OnNewParticleEffect( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect )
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
void C_PropMountedGun::OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect )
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
void C_PropMountedGun::UpdateParticles( void )
{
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
wchar_t *C_PropMountedGun::GetUseString( CBaseEntity *pActivator )
{
	return UTIL_GetLocalizedKeyString( "+use", "L4D_Use_Minigun" );
}

#define GLOW_HEATUP_TRANSITION_TIME		3.0f
#define GLOW_COOLDOWN_TRANSITION_TIME	3.0f

//--------------------------------------------------------------------------------------------------------
float C_PropMountedGun::GetHeatRenderAmount( void ) const
{
	if ( m_overheated)
	{
		// Make the barrel glow red later in its heat cycle as a warning
		const float flCooldownPerc = ( GLOW_COOLDOWN_TRANSITION_TIME / mounted_gun_cooldown_time.GetFloat() );
		return RemapValClamped( m_heat, flCooldownPerc, 0.0f, 1.0f, 0.0f );
	}
	
	// Make the barrel glow red later in its heat cycle as a warning
	const float flHeatupPerc = 1.0f - ( GLOW_HEATUP_TRANSITION_TIME / mounted_gun_overheat_time.GetFloat() );
	return RemapValClamped( m_heat, flHeatupPerc, 1.0f, 0.0f, 1.0f );
}

//--------------------------------------------------------------------------------------------------------
class CProxyMountedGunHeat : public CResultProxy
{
public:
	bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind( void *pC_BaseEntity );
};


//--------------------------------------------------------------------------------------------------------
bool CProxyMountedGunHeat::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	if (!CResultProxy::Init( pMaterial, pKeyValues ))
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
void CProxyMountedGunHeat::OnBind( void *pC_BaseEntity )
{
	if (!pC_BaseEntity)
		return;

	Assert( m_pResult );

	C_BaseEntity *pEntity = BindArgToEntity( pC_BaseEntity );
	C_PropMountedGun *mountedgun = dynamic_cast< C_PropMountedGun * >( pEntity );
	if ( mountedgun )
	{
		SetFloatResult( mountedgun->GetHeatRenderAmount() );
	}
	else
	{
		SetFloatResult( 0.0f );
	}
}


//--------------------------------------------------------------------------------------------------------
EXPOSE_MATERIAL_PROXY( CProxyMountedGunHeat, MountedGunHeat );
