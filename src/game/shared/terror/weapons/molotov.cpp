// Molotov.cpp
// Implementation of the Molotov for Terror
// Author: Michael Booth, October 2005
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#include "weapon_csbase.h"
#include "weapons/molotov.h"
#include "terroractivities.h"
#include "weaponactivities.h"
#include "viewmodelactivities.h"

#ifdef CLIENT_DLL

#include "input.h"

#else

#include "cs_player.h"
#include "items.h"
#include "molotovprojectile.h"
#include "effects/inferno.h"

#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


IMPLEMENT_NETWORKCLASS_ALIASED( Molotov, DT_Molotov )

BEGIN_NETWORK_TABLE( CMolotov, DT_Molotov )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CMolotov )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_molotov, CMolotov );
PRECACHE_WEAPON_REGISTER( weapon_molotov );


#ifndef CLIENT_DLL

BEGIN_DATADESC( CMolotov )
END_DATADESC()


//--------------------------------------------------------------------------------------------------------
void CMolotov::EmitGrenade( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer )
{
	CMolotovProjectile::Create( vecSrc, vecAngles, vecVel, angImpulse, pPlayer );
}


void CMolotov::Precache( void )
{
	BaseClass::Precache();

	PrecacheScriptSound( "Molotov.IdleLoop" );
}

#endif


CMolotov::CMolotov( void )
{
#ifdef CLIENT_DLL
	m_pIdleSound = NULL;
#endif

}

void CMolotov::SecondaryAttack( void )
{
	if ( IsPinPulled() || IsBeingThrown() )
		return;

	BaseClass::SecondaryAttack();
}


//--------------------------------------------------------------------------------------------------------
Activity CMolotov::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
		return BaseClass::GetWeaponFireActivity( animEvent, mainActivity );

	default:
		return ACT_INVALID;
	}
}


//--------------------------------------------------------------------------------------------------------
bool CMolotov::SendWeaponAnim( int iActivity )
{
	iActivity = TranslateViewmodelActivity( (Activity)iActivity );
	return BaseClass::SendWeaponAnim( iActivity );
}


//--------------------------------------------------------------------------------------------------------
Activity CMolotov::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_IDLE:
		return ACT_VM_IDLE_MOLOTOV;

	case ACT_VM_DEPLOY:
		return ACT_VM_DEPLOY_MOLOTOV;
	case ACT_VM_DEPLOY_MOLOTOV:
		return ACT_VM_DEPLOY_MOLOTOV_LAYER;

	case ACT_VM_PULLPIN:
		return ACT_VM_PULLPIN_MOLOTOV;
	case ACT_VM_PULLPIN_MOLOTOV:
		return ACT_VM_PULLPIN_MOLOTOV_LAYER;

	case ACT_VM_THROW:
		return ACT_VM_THROW_MOLOTOV;
	case ACT_VM_THROW_MOLOTOV:
		return ACT_VM_THROW_MOLOTOV_LAYER;

	case ACT_VM_MELEE:
		return ACT_VM_MELEE_MOLOTOV;
	case ACT_VM_MELEE_MOLOTOV:
		return ACT_VM_MELEE_MOLOTOV_LAYER;

	case ACT_VM_HELPINGHAND_EXTEND:
		return ACT_VM_HELPINGHAND_EXTEND_MOLOTOV;
	case ACT_VM_HELPINGHAND_EXTEND_MOLOTOV:
		return ACT_VM_HELPINGHAND_EXTEND_MOLOTOV_LAYER;
	case ACT_VM_HELPINGHAND_LOOP:
		return ACT_VM_HELPINGHAND_LOOP_MOLOTOV;
	case ACT_VM_HELPINGHAND_LOOP_MOLOTOV:
		return ACT_VM_HELPINGHAND_LOOP_MOLOTOV_LAYER;
	case ACT_VM_HELPINGHAND_RETRACT:
		return ACT_VM_HELPINGHAND_RETRACT_MOLOTOV;
	case ACT_VM_HELPINGHAND_RETRACT_MOLOTOV:
		return ACT_VM_HELPINGHAND_RETRACT_MOLOTOV_LAYER;

	case ACT_VM_ITEMPICKUP_EXTEND:
		return ACT_VM_ITEMPICKUP_EXTEND_MOLOTOV;
	case ACT_VM_ITEMPICKUP_EXTEND_MOLOTOV:
		return ACT_VM_ITEMPICKUP_EXTEND_MOLOTOV_LAYER;
	case ACT_VM_ITEMPICKUP_LOOP:
		return ACT_VM_ITEMPICKUP_LOOP_MOLOTOV;
	case ACT_VM_ITEMPICKUP_LOOP_MOLOTOV:
		return ACT_VM_ITEMPICKUP_LOOP_MOLOTOV_LAYER;
	case ACT_VM_ITEMPICKUP_RETRACT:
		return ACT_VM_ITEMPICKUP_RETRACT_MOLOTOV;
	case ACT_VM_ITEMPICKUP_RETRACT_MOLOTOV:
		return ACT_VM_ITEMPICKUP_RETRACT_MOLOTOV_LAYER;
	}

	return BaseClass::TranslateViewmodelActivity( vmActivity );
}


//--------------------------------------------------------------------------------------------------------
bool CMolotov::CanFidget( void )
{
	return false;
}


//--------------------------------------------------------------------------------------------------------
bool CMolotov::Deploy( void )
{
	bool bRet = BaseClass::Deploy();

	if ( bRet )
	{
#ifdef CLIENT_DLL
		CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();

		CLocalPlayerFilter filter;
		m_pIdleSound = controller.SoundCreate( filter, entindex(), "Molotov.IdleLoop" );
		controller.Play( m_pIdleSound, 1.0, 100 );
#endif
	}

	return bRet;
}

#ifdef CLIENT_DLL

void CMolotov::ThrowGrenade()
{
	BaseClass::ThrowGrenade();

	if ( m_pIdleSound )
	{
		CSoundEnvelopeController::GetController().SoundDestroy( m_pIdleSound );
		m_pIdleSound = NULL;
	}
}

CMolotov::~CMolotov()
{
	if ( m_pIdleSound )
	{
		CSoundEnvelopeController::GetController().SoundDestroy( m_pIdleSound );
		m_pIdleSound = NULL;
	}
}

//--------------------------------------------------------------------------------------------------------
//
//--------------------------------------------------------------------------------------------------------
static int s_nMolotovFire;
PRECACHE_REGISTER_BEGIN( GLOBAL, CMolotov )
	PRECACHE_INDEX( PARTICLE_SYSTEM, "weapon_molotov_held", s_nMolotovFire );
PRECACHE_REGISTER_END()

void CMolotov::UpdateParticles()
{
	// FIXME: This is bogus; we need to make the particle property have particle system types:
	// first person, third person, owner, and logic in the particle property to know whether
	// to render a given system given these rules and knowledge of what mode the owner is in
	C_TerrorPlayer *pPlayer = ToTerrorPlayer( GetOwner() );
	int nRenderFlags = 0;
	if ( pPlayer && ( pPlayer->GetActiveWeapon() == this ) )
	{
		// Only render the effect if the weapon that it is attached to is visible.
		if ( pPlayer->GetActiveWeapon()->IsWeaponVisible() )
		{
			FOR_EACH_VALID_SPLITSCREEN_PLAYER( nSlot )
			{
				if ( pPlayer->GetPlayerRenderMode( nSlot ) == PLAYER_RENDER_THIRDPERSON )
				{
					nRenderFlags |= 1 << nSlot;
				}
			}
		}

		if ( m_molotovParticleEffect.IsValid() ) 
		{
			m_molotovParticleEffect->SetDormant( pPlayer->GetPlayerAnimState()->ShouldHideWeapon() );
		}
	}

	if ( nRenderFlags )
	{				   
 		if ( !m_molotovParticleEffect() )
		{
			// FIXME: Precache 'Wick' attachment index
			m_molotovParticleEffect = ParticleProp()->CreatePrecached( s_nMolotovFire, PATTACH_POINT_FOLLOW, LookupAttachment( "Wick" ) );
		}
		if ( nRenderFlags != 3 )
		{
			m_molotovParticleEffect->SetDrawOnlyForSplitScreenUser( nRenderFlags - 1 );
		}
		else
		{
			m_molotovParticleEffect->SetDrawOnlyForSplitScreenUser( -1 );
		}
	}
	else
	{
		if ( m_molotovParticleEffect.IsValid() )
		{
			m_molotovParticleEffect->StopEmission( false, false );
			m_molotovParticleEffect->SetRemoveFlag();
			m_molotovParticleEffect = NULL;
		}
	}
}

bool CMolotov::Simulate( void )
{
	UpdateParticles( );
	return BaseClass::Simulate();
}

//--------------------------------------------------------------------------------------------------------
void CMolotov::OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect )
{
	if ( m_molotovParticleEffect() == pParticleEffect )
	{
		m_molotovParticleEffect = NULL;
	}
}

#endif

//--------------------------------------------------------------------------------------------------------
bool CMolotov::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	bool bRet = BaseClass::Holster( pSwitchingTo );

	if ( bRet )
	{
#ifdef CLIENT_DLL
		if ( m_pIdleSound )
		{
			CSoundEnvelopeController::GetController().SoundDestroy( m_pIdleSound );
			m_pIdleSound = NULL;
		}
#endif
	}

	return bRet;
}


//--------------------------------------------------------------------------------------------------------
