//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Client side implementation of CBaseCombatWeapon.
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "c_combatweaponworldclone.h"
#include "clientalphaproperty.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


C_CombatWeaponClone::C_CombatWeaponClone( CBaseCombatWeapon *pWeaponParent ) 
: m_pWeaponParent( pWeaponParent ) 
{
	InitializeAsClientEntity( m_pWeaponParent->GetWorldModel(), false );
}

C_CombatWeaponClone::~C_CombatWeaponClone( void )
{
	m_pWeaponParent->NotifyWorldModelCloneReleased();
}

IClientModelRenderable*	C_CombatWeaponClone::GetClientModelRenderable()
{
	if ( !m_bReadyToDraw )
		return 0;

	if ( m_pWeaponParent->IsFirstPersonSpectated() ) //weapons have some first-person spectating logic that this hooks into
		return NULL;

	UpdateClone();
	if( ShouldDraw() )
	{
		return BaseClass::GetClientModelRenderable();
	}

	return NULL;
}

int C_CombatWeaponClone::DrawModel( int flags, const RenderableInstance_t &instance )
{
	if ( m_pWeaponParent->IsFirstPersonSpectated() ) //weapons have some first-person spectating logic that this hooks into
		return NULL;

	UpdateClone();
	if( !ShouldDraw() )
		return 0;

	return BaseClass::DrawModel( flags, instance );
}

bool C_CombatWeaponClone::ShouldDraw( void )
{
	return m_pWeaponParent->ShouldDrawThisOrWorldModelClone() && m_pWeaponParent->GetOwner() && !m_pWeaponParent->IsDormant() && BaseClass::ShouldDraw();
}

bool C_CombatWeaponClone::SetupBones( matrix3x4a_t *pBoneToWorldOut, int nMaxBones, int boneMask, float currentTime )
{
	UpdateClone();
	return BaseClass::SetupBones( pBoneToWorldOut, nMaxBones, boneMask, currentTime );
}

//----------------------------------------------------------------------------
// Sets stencil for both fast- and slow- path rendering
//----------------------------------------------------------------------------
bool C_CombatWeaponClone::ComputeStencilState( ShaderStencilState_t *pStencilState )
{
	return m_pWeaponParent->ComputeStencilState( pStencilState );
}

void C_CombatWeaponClone::UpdateClone( void )
{
	if( m_nLastUpdatedWorldModelClone != gpGlobals->curtime )
	{
		m_nLastUpdatedWorldModelClone = gpGlobals->curtime;

		//SetParent( m_pWeaponParent );
		SetParent( m_pWeaponParent->GetMoveParent(), m_pWeaponParent->GetParentAttachment() );
		SetLocalOrigin( m_pWeaponParent->GetLocalOrigin() );
		SetLocalAngles( m_pWeaponParent->GetLocalAngles() );
		SetCycle( m_pWeaponParent->GetCycle() );
		SetEffects( m_pWeaponParent->GetEffects() );
		m_flAnimTime = m_pWeaponParent->m_flAnimTime;
		SetBody( m_pWeaponParent->GetBody() );
		SetSkin( m_pWeaponParent->GetSkin() );
		SetPlaybackRate( m_pWeaponParent->GetPlaybackRate() );

		if( GetModelIndex() != m_pWeaponParent->GetWorldModelIndex() )
		{
			SetModelIndex( m_pWeaponParent->GetWorldModelIndex() );
		}

		CStudioHdr *pStudioHdr = GetModelPtr();
		if ( pStudioHdr && m_pWeaponParent->GetSequence() >= pStudioHdr->GetNumSeq() )
		{
			SetSequence( 0 );
		}
		else
		{
			SetSequence( m_pWeaponParent->GetSequence() );
		}

		//copied from C_BaseCombatWeapon::EnsureCorrectRenderingModel()
		const int FlashlightBodygroup = 1;
		if ( m_pWeaponParent->GetOwner() != NULL )
		{
			//m_pWeaponParent->SetBodygroup( FlashlightBodygroup, 1 );
			SetBodygroup( FlashlightBodygroup, 1 );
		}
		else
		{
			//m_pWeaponParent->SetBodygroup( FlashlightBodygroup, 0 );
			SetBodygroup( FlashlightBodygroup, 0 );
		}

		CGlowProperty *pGlowProp = GlowProp();
		CGlowProperty *pParentGlowProp = m_pWeaponParent->GlowProp();

		pGlowProp->SetGlowState( pParentGlowProp->GetGlowState() );
		pGlowProp->SetGlowRange( pParentGlowProp->GetGlowRange() );
		pGlowProp->SetGlowTeam( pParentGlowProp->GetGlowTeam() );

		CClientAlphaProperty *pAlphaProp = AlphaProp();
		CClientAlphaProperty *pParentAlphaProp = m_pWeaponParent->AlphaProp();

		pAlphaProp->SetAlphaModulation( pParentAlphaProp->GetAlphaModulation() );
		pAlphaProp->SetFade( pParentAlphaProp->GetGlobalFadeScale(), pParentAlphaProp->GetMinFadeDist(), pParentAlphaProp->GetMaxFadeDist() );
	}
}
