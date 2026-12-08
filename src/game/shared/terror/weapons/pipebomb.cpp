// PipeBomb.cpp
// Implementation of the PipeBomb for Terror
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#include "weapon_csbase.h"
#include "gamerules.h"
#include "npcevent.h"
#include "engine/ienginesound.h"
#include "pipebomb.h"
#include "terroractivities.h"
#include "weaponactivities.h"
#include "viewmodelactivities.h"

#ifdef CLIENT_DLL

	#include "input.h"

#else

	#include "cs_player.h"
	#include "items.h"
	#include "pipebombprojectile.h"

#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


#define GRENADE_TIMER	3.0f //Seconds



IMPLEMENT_NETWORKCLASS_ALIASED( PipeBomb, DT_PipeBomb )

BEGIN_NETWORK_TABLE(CPipeBomb, DT_PipeBomb)
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CPipeBomb )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_pipe_bomb, CPipeBomb );
PRECACHE_WEAPON_REGISTER( weapon_pipe_bomb );


#ifndef CLIENT_DLL

	BEGIN_DATADESC( CPipeBomb )
	END_DATADESC()

	void CPipeBomb::EmitGrenade( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer )
	{
		CPipeBombProjectile::Create( vecSrc, vecAngles, vecVel, angImpulse, pPlayer, GRENADE_TIMER );
	}
	
#endif


//--------------------------------------------------------------------------------------------------------
void CPipeBomb::SecondaryAttack( void )
{
	if ( IsPinPulled() || IsBeingThrown() )
		return;

	BaseClass::SecondaryAttack();
}


//--------------------------------------------------------------------------------------------------------
Activity CPipeBomb::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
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
bool CPipeBomb::SendWeaponAnim( int iActivity )
{
	iActivity = TranslateViewmodelActivity( (Activity)iActivity );
	return BaseClass::SendWeaponAnim( iActivity );
}


//--------------------------------------------------------------------------------------------------------
Activity CPipeBomb::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_IDLE:
		return ACT_VM_IDLE_PIPEBOMB;

	case ACT_VM_DEPLOY:
		return ACT_VM_DEPLOY_PIPEBOMB;
	case ACT_VM_DEPLOY_PIPEBOMB:
		return ACT_VM_DEPLOY_PIPEBOMB_LAYER;

	case ACT_VM_PULLPIN:
		return ACT_VM_PULLPIN_PIPEBOMB;
	case ACT_VM_PULLPIN_PIPEBOMB:
		return ACT_VM_PULLPIN_PIPEBOMB_LAYER;

	case ACT_VM_THROW:
		return ACT_VM_THROW_PIPEBOMB;
	case ACT_VM_THROW_PIPEBOMB:
		return ACT_VM_THROW_PIPEBOMB_LAYER;

	case ACT_VM_MELEE:
		return ACT_VM_MELEE_PIPEBOMB;
	case ACT_VM_MELEE_PIPEBOMB:
		return ACT_VM_MELEE_PIPEBOMB_LAYER;

	case ACT_VM_HELPINGHAND_EXTEND:
		return ACT_VM_HELPINGHAND_EXTEND_PIPEBOMB;
	case ACT_VM_HELPINGHAND_EXTEND_PIPEBOMB:
		return ACT_VM_HELPINGHAND_EXTEND_PIPEBOMB_LAYER;
	case ACT_VM_HELPINGHAND_LOOP:
		return ACT_VM_HELPINGHAND_LOOP_PIPEBOMB;
	case ACT_VM_HELPINGHAND_LOOP_PIPEBOMB:
		return ACT_VM_HELPINGHAND_LOOP_PIPEBOMB_LAYER;
	case ACT_VM_HELPINGHAND_RETRACT:
		return ACT_VM_HELPINGHAND_RETRACT_PIPEBOMB;
	case ACT_VM_HELPINGHAND_RETRACT_PIPEBOMB:
		return ACT_VM_HELPINGHAND_RETRACT_PIPEBOMB_LAYER;

	case ACT_VM_ITEMPICKUP_EXTEND:
		return ACT_VM_ITEMPICKUP_EXTEND_PIPEBOMB;
	case ACT_VM_ITEMPICKUP_EXTEND_PIPEBOMB:
		return ACT_VM_ITEMPICKUP_EXTEND_PIPEBOMB_LAYER;
	case ACT_VM_ITEMPICKUP_LOOP:
		return ACT_VM_ITEMPICKUP_LOOP_PIPEBOMB;
	case ACT_VM_ITEMPICKUP_LOOP_PIPEBOMB:
		return ACT_VM_ITEMPICKUP_LOOP_PIPEBOMB_LAYER;
	case ACT_VM_ITEMPICKUP_RETRACT:
		return ACT_VM_ITEMPICKUP_RETRACT_PIPEBOMB;
	case ACT_VM_ITEMPICKUP_RETRACT_PIPEBOMB:
		return ACT_VM_ITEMPICKUP_RETRACT_PIPEBOMB_LAYER;
	}

	return BaseClass::TranslateViewmodelActivity( vmActivity );
}

//--------------------------------------------------------------------------------------------------------
bool CPipeBomb::CanFidget( void )
{
	return false;
}


//--------------------------------------------------------------------------------------------------------


#ifdef CLIENT_DLL


//--------------------------------------------------------------------------------------------------------
//
//--------------------------------------------------------------------------------------------------------
static int s_nPipeBombFuse;
PRECACHE_REGISTER_BEGIN( GLOBAL, CPipeBomb )
PRECACHE_INDEX( PARTICLE_SYSTEM, "weapon_pipebomb_fuse", s_nPipeBombFuse );
PRECACHE_REGISTER_END()

void CPipeBomb::UpdateParticles()
{
	// FIXME: This is bogus; we need to make the particle property have particle system types:
	// first person, third person, owner, and logic in the particle property to know whether
	// to render a given system given these rules and knowledge of what mode the owner is in
	C_TerrorPlayer *pPlayer = ToTerrorPlayer( GetOwner() );
	int nRenderFlags = 0;
	if ( pPlayer && ( pPlayer->GetActiveWeapon() == this ) )
	{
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
		
		if ( m_pipebombParticleEffect.IsValid() ) 
		{
			m_pipebombParticleEffect->SetDormant( pPlayer->GetPlayerAnimState()->ShouldHideWeapon() );
		}
	}

	if ( nRenderFlags )
	{				   
		if ( !m_pipebombParticleEffect() )
		{
			// FIXME: Precache 'Wick' attachment index
			m_pipebombParticleEffect = ParticleProp()->CreatePrecached( s_nPipeBombFuse, PATTACH_POINT_FOLLOW, LookupAttachment( "fuse" ) );
		}
		if ( nRenderFlags != 3 )
		{
			m_pipebombParticleEffect->SetDrawOnlyForSplitScreenUser( nRenderFlags - 1 );
		}
		else
		{
			m_pipebombParticleEffect->SetDrawOnlyForSplitScreenUser( -1 );
		}
	}
	else
	{
		if ( m_pipebombParticleEffect.IsValid() )
		{
			m_pipebombParticleEffect->StopEmission( false, false );
			m_pipebombParticleEffect->SetRemoveFlag();
			m_pipebombParticleEffect = NULL;
		}
	}
}

bool CPipeBomb::Simulate( void )
{
	UpdateParticles( );
	return BaseClass::Simulate();
}

//--------------------------------------------------------------------------------------------------------
void CPipeBomb::OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect )
{
	if ( m_pipebombParticleEffect() == pParticleEffect )
	{
		m_pipebombParticleEffect = NULL;
	}
}

#endif