//===== Copyright © 1996-2009, Valve Corporation, All rights reserved. ======//

#include "cbase.h"
#include "infectedragdoll.h"
#include "c_guts.h"
#include "terror/zombiebot/clientinfected.h"
#include "shaderapi/ishaderapi.h"
#include "infectedwoundrenderdata.h"
#include "toolframework/itoolframework.h"
#include "toolframework_client.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar z_wound_offset_enabled;
extern ConVar z_infected_damage_cutouts;
extern Vector g_vCommonInfectedRootBoneOffset;


C_InfectedRagdoll::C_InfectedRagdoll( bool bRestoring, bool fullInit)
: C_ClientRagdoll2(bRestoring)
{
	m_pShadowDrawMaterial = NULL;
	m_burningTimer.Invalidate();
	m_pGuts[0] = NULL;
	m_pGuts[1] = NULL;
	m_pVisor = NULL;
	for ( int i = 0; i < MAX_DAMAGE_CUTOUTS; i++ )
	{
		m_DamageCutoutRagdollData[i].bActive = false;
	}

	m_iWound[0] = -1;
	m_iWound[1] = -1;

	// Wait a couple hundred milliseconds before restarting the particle effects so the
	// ragdoll has had enough time to initialize and be simualted
	m_RefireParticleTimer.Start( 0.2f );
}

void C_InfectedRagdoll::Release()
{
	for ( int i = 0; i < 2; i++ )
	{
		if ( m_pGuts[i] )
		{
			UTIL_Remove( m_pGuts[i] );
			m_pGuts[i] = NULL;
		}
	}

	if ( m_pVisor != NULL )
	{
		UTIL_Remove( m_pVisor );
		m_pVisor = NULL;
	}

	BaseClass::Release();
}

bool C_InfectedRagdoll::Simulate()
{
	if ( m_RefireParticleTimer.HasStarted() && m_RefireParticleTimer.IsElapsed() )
	{
		// Re-activate any wound blood effects
		for ( int i = 0; i < 2; i++ )
		{
			int iActivewound = GetActiveWound( i );
			if ( iActivewound != -1 )
			{
				// Headshot wounds only trigger from the infected, we don't want them to retrigger on the ragdoll
				CUtlVector<sDamageCutoutInfo> &damageInfoArray = GetDamageCutoutInfoArray( GetGender() );
				if ( damageInfoArray.IsValidIndex( iActivewound ) )
				{
					if ( damageInfoArray[ iActivewound ].m_Type & WOUND_HEADSHOT )
						continue;

					C_Infected::EmitWoundParticles( this, GetActiveWound( i ) );
				}
			}
		}
		m_RefireParticleTimer.Invalidate();
	}

	return true;
}

void C_InfectedRagdoll::SUB_Remove( void )
{
	for ( int i = 0; i < 2; i++ )
	{
		if ( m_pGuts[i] )
			m_pGuts[i]->SetEFlags( EF_NODRAW );
	}

	BaseClass::SUB_Remove();
}


IMaterial *C_InfectedRagdoll::GetShadowDrawMaterial()
{
	return m_pShadowDrawMaterial;
	/*
	bool bWounded = IsDamageCutoutActive( 0 ) || IsDamageCutoutActive( 1 );

	return bWounded ? g_pMaterialSystem->FindMaterial( "models/infected/common/L4D2/ci_shadowbuild", TEXTURE_GROUP_OTHER ) : NULL;
	*/
}

//----------------------------------------------------------------------------
// Hooks into the fast path render system
//----------------------------------------------------------------------------
bool C_InfectedRagdoll::GetRenderData( void *pData, ModelDataCategory_t nCategory )
{
	if ( nCategory == MODEL_DATA_INFECTED_WOUNDS )
	{
		return ComputeWoundRenderData( (InfectedWoundRenderData_t*)pData );
	}
	return BaseClass::GetRenderData( pData, nCategory );
}

//----------------------------------------------------------------------------
// Computes wound render data for the model fast path
//----------------------------------------------------------------------------
bool C_InfectedRagdoll::ComputeWoundRenderData( InfectedWoundRenderData_t *pData )
{
	if ( UTIL_IsLowViolence() || !z_infected_damage_cutouts.GetBool() )
	{
		return false;
	}

	if ( !IsDamageCutoutActive( 0 ) && !IsDamageCutoutActive( 1 ) )
	{
		// no wound
		return false;
	}

	Vector offset = z_wound_offset_enabled.GetBool() ? g_vCommonInfectedRootBoneOffset : Vector(0,0,0);

	// If we have a cutout active, always update the material parameters
	for ( int iCutoutIndex = 0; iCutoutIndex < MAX_DAMAGE_CUTOUTS; iCutoutIndex++ )
	{
		if ( IsDamageCutoutActive( iCutoutIndex ) )
		{
			pData->m_ellipsoidCenter[ iCutoutIndex ] = GetDamageCutoutCenter( iCutoutIndex ) - offset;
			pData->m_ellipsoidLookAt[ iCutoutIndex ] = GetDamageCutoutLookat( iCutoutIndex );
			pData->m_ellipsoidUp[ iCutoutIndex ] = GetDamageCutoutUp( iCutoutIndex );
			pData->m_ellipsoidScale[ iCutoutIndex ] = GetDamageCutoutScale( iCutoutIndex );
			pData->m_ellipsoidUvScaleBias[ iCutoutIndex ] = GetDamageCutoutUvScaleBias( iCutoutIndex );
			pData->m_ellipsoidUvBiasPreClamp[ iCutoutIndex ] = GetDamageCutoutUvBiasPreClamp( iCutoutIndex );

			if ( iCutoutIndex == 1 )
			{
				if ( GetActiveWound( 1 ) != -1 )
				{
					// we have a real 2nd wound with a ragged edge
					pData->m_bEllipsoid2IsCleanCull = false;
				}
				else
				{
					// this cutout is the secondary clean cull ellipsoid for the first wound
					pData->m_bEllipsoid2IsCleanCull = true;
				}
			}
		}
		else
		{
			// If the cutout isn't active, just copy the values from the 1st one.
			pData->m_ellipsoidCenter[ iCutoutIndex ] = GetDamageCutoutCenter( 0 ) - offset;
			pData->m_ellipsoidLookAt[ iCutoutIndex ] = GetDamageCutoutLookat( 0 );
			pData->m_ellipsoidUp[ iCutoutIndex ] = GetDamageCutoutUp( 0 );
			pData->m_ellipsoidScale[ iCutoutIndex ] = GetDamageCutoutScale( 0 );
			pData->m_ellipsoidUvScaleBias[ iCutoutIndex ] = GetDamageCutoutUvScaleBias( 0 );
			pData->m_ellipsoidUvBiasPreClamp[ iCutoutIndex ] = GetDamageCutoutUvBiasPreClamp( 0 );

			// Make sure we set the cutout type a ragged texture cutout for disabled 2nd ellipsoids
			if ( iCutoutIndex == 1 )
			{
				pData->m_bEllipsoid2IsCleanCull = false;
			}
		}
	}
	return true;
}

void C_InfectedRagdoll::GetToolRecordingState( KeyValues *msg )
{
	if ( !ToolsEnabled() )
		return;

	BaseClass::GetToolRecordingState( msg );

	static InfectedWoundRenderData_t data;
	ComputeWoundRenderData( &data );
	msg->SetPtr( "infectedWoundData", &data );
}

void C_InfectedRagdoll::SetBurningTimer( float time )
{
	if ( time > 0.0f )
	{
		m_burningTimer.StartFromTime( gpGlobals->curtime - time );
	}
}


//----------------------------------------------------------------------------
// Overridden to encode skin tint, color tint, and sheet index.
//----------------------------------------------------------------------------

extern ConVar z_burn_effect_duration;
extern ConVar z_burn_effect_strength;

void C_InfectedRagdoll::GetColorModulation( float *pColor )
{
	if ( GetRagdollType() == RAGDOLL_GIB )
	{
		// Sometimes spawned gibs are of class C_InfectedRagdoll, but they don't use the infected shader.
		// So give them the real modulation color.
		BaseClass::GetColorModulation( pColor );
		return;
	}

	pColor[0] = m_nSkinTint;
	pColor[1] = m_nColorTint;

	// Encode two params into one float
	float flBurnStrength = z_burn_effect_strength.GetFloat() * ( m_burningTimer.HasStarted() ? ( MIN( 1.0f, m_burningTimer.GetElapsedTime() / z_burn_effect_duration.GetFloat() ) ) : 0.0f );
	uint32 nBurnStrength = uint32( flBurnStrength * 65535.0f );
	uint32 nTemp = ( m_nSheetIndex << 16 ) + nBurnStrength;
	pColor[2] = nTemp;
}

void C_InfectedRagdoll::SetDamageCutout( int iCutoutIndex, const Vector &vCenter, const Vector &vLookat, const Vector &vUp, const Vector &vScale, const Vector4D &vUvScaleBias,
										 const Vector2D &vUvBiasPreClamp )
{
	AssertMsg1( iCutoutIndex >= 0 && iCutoutIndex < MAX_DAMAGE_CUTOUTS, "Attempt to access out-of-bounds Damage Cutout index: ", iCutoutIndex );

	m_DamageCutoutRagdollData[ iCutoutIndex ].bActive = true;
	m_DamageCutoutRagdollData[ iCutoutIndex ].vCenter = vCenter;
	m_DamageCutoutRagdollData[ iCutoutIndex ].vLookat = vLookat;
	m_DamageCutoutRagdollData[ iCutoutIndex ].vUp = vUp;
	m_DamageCutoutRagdollData[ iCutoutIndex ].vScale = vScale;
	m_DamageCutoutRagdollData[ iCutoutIndex ].vUvScaleBias = vUvScaleBias;
	m_DamageCutoutRagdollData[ iCutoutIndex ].vUvBiasPreClamp = vUvBiasPreClamp;
}

bool C_InfectedRagdoll::IsDamageCutoutActive( int iCutoutIndex ) const
{
	AssertMsg1( iCutoutIndex >= 0 && iCutoutIndex < MAX_DAMAGE_CUTOUTS, "Attempt to access out-of-bounds Damage Cutout index: ", iCutoutIndex );
	return m_DamageCutoutRagdollData[ iCutoutIndex ].bActive;
}

const Vector &C_InfectedRagdoll::GetDamageCutoutCenter( int iCutoutIndex ) const
{
	AssertMsg1( iCutoutIndex >= 0 && iCutoutIndex < MAX_DAMAGE_CUTOUTS, "Attempt to access out-of-bounds Damage Cutout index: ", iCutoutIndex );
	return m_DamageCutoutRagdollData[ iCutoutIndex ].vCenter;
}

const Vector &C_InfectedRagdoll::GetDamageCutoutLookat( int iCutoutIndex ) const
{
	AssertMsg1( iCutoutIndex >= 0 && iCutoutIndex < MAX_DAMAGE_CUTOUTS, "Attempt to access out-of-bounds Damage Cutout index: ", iCutoutIndex );
	return m_DamageCutoutRagdollData[ iCutoutIndex ].vLookat;
}

const Vector &C_InfectedRagdoll::GetDamageCutoutUp( int iCutoutIndex ) const
{
	AssertMsg1( iCutoutIndex >= 0 && iCutoutIndex < MAX_DAMAGE_CUTOUTS, "Attempt to access out-of-bounds Damage Cutout index: ", iCutoutIndex );
	return m_DamageCutoutRagdollData[ iCutoutIndex ].vUp;
}

const Vector &C_InfectedRagdoll::GetDamageCutoutScale( int iCutoutIndex ) const
{
	AssertMsg1( iCutoutIndex >= 0 && iCutoutIndex < MAX_DAMAGE_CUTOUTS, "Attempt to access out-of-bounds Damage Cutout index: ", iCutoutIndex );
	return m_DamageCutoutRagdollData[ iCutoutIndex ].vScale;
}

const Vector4D &C_InfectedRagdoll::GetDamageCutoutUvScaleBias( int iCutoutIndex ) const
{
	AssertMsg1( iCutoutIndex >= 0 && iCutoutIndex < MAX_DAMAGE_CUTOUTS, "Attempt to access out-of-bounds Damage Cutout index: ", iCutoutIndex );
	return m_DamageCutoutRagdollData[ iCutoutIndex ].vUvScaleBias;
}

const Vector2D &C_InfectedRagdoll::GetDamageCutoutUvBiasPreClamp( int iCutoutIndex ) const
{
	AssertMsg1( iCutoutIndex >= 0 && iCutoutIndex < MAX_DAMAGE_CUTOUTS, "Attempt to access out-of-bounds Damage Cutout index: ", iCutoutIndex );
	return m_DamageCutoutRagdollData[ iCutoutIndex ].vUvBiasPreClamp;
}
