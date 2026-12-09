//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Client side view model implementation. Responsible for drawing
//			the view model.
//
// $NoKeywords: $
//===========================================================================//
#include "cbase.h"
#include "c_baseviewmodel.h"
#include "model_types.h"
#include "hud.h"
#include "view_shared.h"
#include "iviewrender.h"
#include "view.h"
#include "mathlib/vmatrix.h"
#include "cl_animevent.h"
#include "eventlist.h"
#include "tools/bonelist.h"
#include <keyvalues.h>
#include "hltvcamera.h"
#include "r_efx.h"
#include "dlight.h"

#include "input.h"
#include "clientterrorplayer.h"
#include "weapons/viewmodelactivities.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#if defined(CSTRIKE_DLL) && !defined(TERROR)
	ConVar cl_righthand( "cl_righthand", "1", FCVAR_ARCHIVE, "Use right-handed view models." );
#endif
ConVar vm_debug( "vm_debug", "0", FCVAR_CHEAT );
ConVar vm_draw_always( "vm_draw_always", "0" );

void PostToolMessage( HTOOLHANDLE hEntity, KeyValues *msg );
extern float g_flMuzzleFlashScale;

void FormatViewModelAttachment( C_BasePlayer *pPlayer, Vector &vOrigin, bool bInverse )
{
	int nSlot = 0;
	if ( pPlayer ) 
	{
		int nPlayerSlot = C_BasePlayer::GetSplitScreenSlotForPlayer( pPlayer );
		if ( nPlayerSlot == -1 )
		{
			nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();
		}
		else
		{
			nSlot = nPlayerSlot;
		}
	}

	Assert( nSlot != -1 );

	// Presumably, SetUpView has been called so we know our FOV and render origin.
	const CViewSetup *pViewSetup = view->GetPlayerViewSetup( nSlot );
	
	float worldx = tan( pViewSetup->fov * M_PI/360.0 );
	float viewx = tan( pViewSetup->fovViewmodel * M_PI/360.0 );

	// aspect ratio cancels out, so only need one factor
	// the difference between the screen coordinates of the 2 systems is the ratio
	// of the coefficients of the projection matrices (tan (fov/2) is that coefficient)
	float factorX = worldx / viewx;

	float factorY = factorX;
	
	// Get the coordinates in the viewer's space.
	Vector tmp = vOrigin - pViewSetup->origin;
	Vector vTransformed( MainViewRight(nSlot).Dot( tmp ), MainViewUp(nSlot).Dot( tmp ), MainViewForward(nSlot).Dot( tmp ) );

	// Now squash X and Y.
	if ( bInverse )
	{
		if ( factorX != 0 && factorY != 0 )
		{
			vTransformed.x /= factorX;
			vTransformed.y /= factorY;
		}
		else
		{
			vTransformed.x = 0.0f;
			vTransformed.y = 0.0f;
		}
	}
	else
	{
		vTransformed.x *= factorX;
		vTransformed.y *= factorY;
	}



	// Transform back to world space.
	Vector vOut = (MainViewRight(nSlot) * vTransformed.x) + (MainViewUp(nSlot) * vTransformed.y) + (MainViewForward(nSlot) * vTransformed.z);
	vOrigin = pViewSetup->origin + vOut;
}


void C_BaseViewModel::FormatViewModelAttachment( int nAttachment, matrix3x4_t &attachmentToWorld )
{
	C_BasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	Vector vecOrigin;
	MatrixPosition( attachmentToWorld, vecOrigin );
	::FormatViewModelAttachment( pPlayer, vecOrigin, false );
	PositionMatrix( vecOrigin, attachmentToWorld );
}

void C_BaseViewModel::UncorrectViewModelAttachment( Vector &vOrigin )
{
	C_BasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	// Unformat the attachment.
	::FormatViewModelAttachment( pPlayer, vOrigin, true );
}


//-----------------------------------------------------------------------------
// Purpose
//-----------------------------------------------------------------------------
void C_BaseViewModel::FireEvent( const Vector& origin, const QAngle& angles, int eventNum, const char *options )
{
	// We override sound requests so that we can play them locally on the owning player
	if ( ( eventNum == AE_CL_PLAYSOUND ) || ( eventNum == CL_EVENT_SOUND ) )
	{
		// Only do this if we're owned by someone
		if ( GetOwner() != NULL )
		{
			CLocalPlayerFilter filter;
			EmitSound( filter, GetOwner()->GetSoundSourceIndex(), options, &GetAbsOrigin() );
			return;
		}
	}

	C_BasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( !pOwner )
		return;

	ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( pOwner );

	// Otherwise pass the event to our associated weapon
	C_BaseCombatWeapon *pWeapon = pOwner->GetActiveWeapon();
	if ( pWeapon )
	{
		bool bResult = pWeapon->OnFireEvent( this, origin, angles, eventNum, options );
		if ( !bResult )
		{
			C_BasePlayer *owner = ToBasePlayer(pWeapon->GetOwner());
			bool isZoomed = ( owner && owner->GetFOV() != owner->GetDefaultFOV() );
			if ( eventNum == AE_CLIENT_EFFECT_ATTACH && (::input->CAM_IsThirdPerson() || isZoomed) )
			{
				return;
			}

			BaseClass::FireEvent( origin, angles, eventNum, options );
		}
	}
}

float C_BaseViewModel::ComputeElapsedTime( C_BasePlayer *pPlayer, float flGameTime, float flBaseTime )
{
	float elapsed_time = flGameTime - flBaseTime;

	if ( GetPredictable() || IsClientCreated() )
	{
		float curtime = pPlayer ? pPlayer->GetFinalPredictedTime() : flGameTime;
		elapsed_time = curtime - flBaseTime;
		// Adjust for interpolated partial frame
		if ( !engine->IsPaused() )
		{
			elapsed_time += ( gpGlobals->interpolation_amount * TICK_INTERVAL );
		}
	
		elapsed_time = MAX( 0.0f, elapsed_time );
	}
	return elapsed_time;
}

bool C_BaseViewModel::Interpolate( float currentTime )
{
	CStudioHdr *pStudioHdr = GetModelPtr();
	Assert( pStudioHdr );

	// Make sure we reset our animation information if we've switch sequences
	UpdateAnimationParity();

	bool bret = BaseClass::Interpolate( currentTime );

	if ( !pStudioHdr )
		return bret;

	C_BasePlayer *pPlayer = ToBasePlayer( GetOwner() );

	// Hack to extrapolate cycle counter for view model
	float elapsed_time = ComputeElapsedTime( pPlayer, currentTime, m_flAnimTime );

	// TERROR: track deltaT and add incremental cycle, instead of calculating cycle from scratch based on vm creation time
	if ( m_previousElapsedTime > elapsed_time )
	{
		m_previousElapsedTime = elapsed_time;
	}
	float deltaT = elapsed_time - m_previousElapsedTime;
	m_previousElapsedTime = elapsed_time;
	if ( engine->IsPaused() )
		deltaT = 0.0f;

	float playbackRate = 1.0f;
	C_BaseCombatWeapon *weapon = GetWeapon();
	if ( weapon )
	{
		playbackRate = weapon->GetPlaybackRate();
		Assert( IsFinite( playbackRate ) );
		if ( playbackRate <= 0.0f )
		{
			playbackRate = 1.0f;
		}
	}

	// TERROR: track deltaT and add incremental cycle, instead of calculating cycle from scratch based on vm creation time
	// This handles the pose params altering the idle sequence's cycle rate ;)
	float deltaCycle = deltaT * GetSequenceCycleRate( pStudioHdr, GetSequence() ) * playbackRate;
	float dt = m_previousCycle + deltaCycle;
	if ( dt >= 1.0f )
	{
		if ( !IsSequenceLooping( GetSequence() ) )
		{
			dt = 0.999f;
		}
		else
		{
			dt = fmod( dt, 1.0f );
		}
	}
	SetCycle( dt );
	m_previousCycle = dt;

	// Now calculate pose parameters for the layer
	if ( GetNumAnimOverlays() > 0 )
	{
		for ( int i=0; i<GetNumAnimOverlays(); ++i )
		{
			CAnimationLayer *pLayer = GetAnimOverlay( i );

			float elapsed_time = ComputeElapsedTime( pPlayer, currentTime, pLayer->m_flLayerAnimtime );

			float dt = elapsed_time * GetSequenceCycleRate( pStudioHdr, pLayer->GetSequence() ) * playbackRate;
			if ( dt >= 1.0f )
			{
				if ( !IsSequenceLooping( pLayer->GetSequence() ) )
				{
					Activity activity = GetSequenceActivity( pLayer->GetSequence() );

					if ( activity == ACT_VM_PULLPIN_PIPEBOMB_LAYER || activity == ACT_VM_THROW_PIPEBOMB_LAYER )
					{
						// Pipebomb throw anims stay at end
						dt = 1.0f;
					}
					else if ( activity == ACT_VM_PULLPIN_MOLOTOV_LAYER || activity == ACT_VM_THROW_MOLOTOV_LAYER )
					{
						// Molotov throw anims stay at end
						dt = 1.0f;
					}
					else if ( activity == ACT_VM_RELOAD_LOOP_LAYER || activity == ACT_VM_RELOAD_LAYER ||
								activity == ACT_VM_ITEMPICKUP_EXTEND_LAYER || activity == ACT_VM_HELPINGHAND_EXTEND_LAYER )
					{
						// Shotgun insert stays at end
						dt = 1.0f;
					}
					else
					{
						// Other anims just go away
						dt = 0.999f;
						pLayer->SetWeight( 0.0f );
						pLayer->SetCycle( dt );
						if ( i != 0 )
						{
							pLayer->SetOrder( C_BaseAnimatingOverlay::MAX_OVERLAYS );
						}
						continue;	// done with this layer
					}
				}
				else
				{
					dt = fmod( dt, 1.0f );
				}
			}
			pLayer->SetCycle( dt );

			if ( pLayer->GetSequence() >= 0 && pLayer->GetSequence() < pStudioHdr->GetNumSeq() )
			{
				float maxWeight = 1.0f;
				if ( i == VIEWMODEL_FIRE_LAYER )
				{
					// Melee will blend out the reload animation
 					C_AnimationLayer *meleeLayer = GetAnimOverlay( VIEWMODEL_MELEE_LAYER );
					if ( meleeLayer->GetSequence() == 0 )
					{
						meleeLayer->SetWeight( 0.F );
					}
					maxWeight = 1.0f - meleeLayer->GetWeight();
				}

				// Layer 1 is a fadeout of layer 0, so it's max is ramped down over 0.2 seconds, and is clamped at 1 - weight of layer 0
				if ( i == VIEWMODEL_FIREFADE_LAYER )
				{
					C_AnimationLayer *fireLayer = GetAnimOverlay( VIEWMODEL_FIRE_LAYER );
					maxWeight = 1.0f - fireLayer->GetWeight();

					const float FadeDuration = 0.2f;
					float elapsedFadeTime = gpGlobals->curtime - pLayer->m_flLayerFadeOuttime;
					elapsedFadeTime = clamp( elapsedFadeTime, 0, FadeDuration );

					if ( maxWeight <= 0.0f || elapsedFadeTime >= FadeDuration )
					{
						pLayer->SetWeight( 0.0f );
						pLayer->SetOrder( C_BaseAnimatingOverlay::MAX_OVERLAYS );
						continue; // go to next layer
					}

					maxWeight = MIN( maxWeight, (FadeDuration - elapsedFadeTime) / FadeDuration );
				}

				// Blend in/out fire sequences not marked as "snap" and not looping
				mstudioseqdesc_t &seqdesc = pStudioHdr->pSeqdesc( pLayer->GetSequence() );
				if ( !(seqdesc.flags & STUDIO_SNAP) && !IsSequenceLooping( pLayer->GetSequence() ) )
				{
					float duration = SequenceDuration( pStudioHdr, pLayer->GetSequence() );
					float elapsed = duration * pLayer->GetCycle();

					if ( elapsed < seqdesc.fadeintime )
					{
						// initial ramp up
						pLayer->SetWeight( 1.0f - ( seqdesc.fadeintime - elapsed ) / seqdesc.fadeintime );
					}
					else if ( duration - elapsed < seqdesc.fadeouttime )
					{
						// fade out
						pLayer->SetWeight( 1.0f - ( seqdesc.fadeouttime - ( duration - elapsed ) ) / seqdesc.fadeouttime );
					}
					else
					{
						pLayer->SetWeight( 1.0f );
					}
				}
				else
				{
					pLayer->SetWeight( 1.0f ); // STUDIO_SNAP is just full weight all the time
				}

				pLayer->SetWeight( pLayer->GetWeight() * maxWeight );
			}
			else
			{
				pLayer->SetWeight( 0.0f );
				if ( i != 0 )
				{
					pLayer->SetOrder( C_BaseAnimatingOverlay::MAX_OVERLAYS );
				}
			}
		}
	}

	return bret;
}


bool C_BaseViewModel::ShouldFlipViewModel()
{
#if defined(CSTRIKE_DLL) && !defined(TERROR)
	// If cl_righthand is set, then we want them all right-handed.
	CBaseCombatWeapon *pWeapon = m_hWeapon.Get();
	if ( pWeapon )
	{
		const FileWeaponInfo_t *pInfo = &pWeapon->GetWpnData();
		return pInfo->m_bAllowFlipping && pInfo->m_bBuiltRightHanded != cl_righthand.GetBool();
	}
#endif

#if defined( TERROR )

	CBaseCombatWeapon *pWeapon = m_hWeapon.Get();
	if ( pWeapon && !pWeapon->GetWpnData().m_bBuiltRightHanded )
	{	
		// flip weapons that were built left handed
		return true;
	}

#endif // TERROR

	
	return false;
}


void C_BaseViewModel::ApplyBoneMatrixTransform( matrix3x4_t& transform )
{
	if ( ShouldFlipViewModel() )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( GetOwner() );

		matrix3x4_t viewMatrix, viewMatrixInverse;

		// We could get MATERIAL_VIEW here, but this is called sometimes before the renderer
		// has set that matrix. Luckily, this is called AFTER the CViewSetup has been initialized.
		const CViewSetup *pSetup = view->GetPlayerViewSetup();
		AngleMatrix( pSetup->angles, pSetup->origin, viewMatrixInverse );
		MatrixInvert( viewMatrixInverse, viewMatrix );

		// Transform into view space.
		matrix3x4_t temp, temp2;
		ConcatTransforms( viewMatrix, transform, temp );
		
		// Flip it along X.
		
		// (This is the slower way to do it, and it equates to negating the top row).
		//matrix3x4_t mScale;
		//SetIdentityMatrix( mScale );
		//mScale[0][0] = 1;
		//mScale[1][1] = -1;
		//mScale[2][2] = 1;
		//ConcatTransforms( mScale, temp, temp2 );
		temp[1][0] = -temp[1][0];
		temp[1][1] = -temp[1][1];
		temp[1][2] = -temp[1][2];
		temp[1][3] = -temp[1][3];

		// Transform back out of view space.
		ConcatTransforms( viewMatrixInverse, temp, transform );
	}
}

//-----------------------------------------------------------------------------
// Purpose: check if weapon viewmodel should be drawn
//-----------------------------------------------------------------------------
bool C_BaseViewModel::ShouldDraw()
{
	if ( g_bEngineIsHLTV )
	{
		return ( HLTVCamera()->GetMode() == OBS_MODE_IN_EYE &&
				 HLTVCamera()->GetPrimaryTarget() == GetOwner()	);
	}
	else
	{
		Assert( !IsEffectActive( EF_NODRAW ) );
		Assert(	GetRenderMode() != kRenderNone );

		if ( vm_draw_always.GetBool() )
			return true;
		if ( GetOwner() != C_TerrorPlayer::GetLocalOrInEyeTerrorPlayer() )
			return false;

		return BaseClass::ShouldDraw();
	}
}

ConVar vm_camera( "vm_camera", "1" );
ConVar vm_camera_scale( "vm_camera_scale", "1.0f" );
ConVar vm_camera_no_roll( "vm_camera_no_roll", "0" );
ConVar vm_camera_interp_speed( "vm_camera_interp_speed", "8.0" );

//-----------------------------------------------------------------------------
// Purpose: Render the weapon. Draw the Viewmodel if the weapon's being carried
//			by this player, otherwise draw the worldmodel.
//-----------------------------------------------------------------------------
int C_BaseViewModel::DrawModel( int flags, const RenderableInstance_t &instance )
{
	if ( !m_bReadyToDraw )
		return 0;

	CTerrorPlayer *player = ToTerrorPlayer( GetOwner() );
	if ( player && player->IsInThirdPersonView() )
	{
		return 0;
	}

	if ( flags & STUDIO_RENDER )
	{
		// Determine blending amount and tell engine
		float blend = (float)( instance.m_nAlpha / 255.0f );

		// Totally gone
		if ( blend <= 0.0f )
			return 0;

		// Tell engine
		render->SetBlend( blend );

		float color[3];
		GetColorModulation( color );
		render->SetColorModulation(	color );
	}

	// A sun shadow-depth draw (viewmodel self-shadowing) precedes the visible draw each frame; only the visible draw
	// advances the camera attachment interpolation, the animation parity and the vm_debug output.
	const bool shadowDepth = ( flags & STUDIO_SHADOWDEPTHTEXTURE ) != 0;
	if ( !shadowDepth )
	{
		QAngle angCamera;

		if ( vm_camera.GetBool() && m_iCameraAttachment > 0 )
		{
			Vector vecDummy;
			GetAttachmentLocal( m_iCameraAttachment, vecDummy, angCamera );
		}
		else
		{
			angCamera = vec3_angle;
		}

		// Approach the desired camera angle - solves popping when we switch to a weapon that doesn't
		// have camera animations
		const float approachSpeed = vm_camera_interp_speed.GetFloat();
		UTIL_ApproachTarget( angCamera.x, approachSpeed, approachSpeed, &m_vecLastCameraAngles.x );
		UTIL_ApproachTarget( angCamera.y, approachSpeed, approachSpeed, &m_vecLastCameraAngles.y );
		UTIL_ApproachTarget( angCamera.z, approachSpeed, approachSpeed, &m_vecLastCameraAngles.z );
	}

	CMatRenderContextPtr pRenderContext( materials );
	
	if ( ShouldFlipViewModel() )
		pRenderContext->CullMode( MATERIAL_CULLMODE_CW );

	int ret = 0;
#ifndef TERROR
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	C_BaseCombatWeapon *pWeapon = GetOwningWeapon();

	// If the local player's overriding the viewmodel rendering, let him do it
	if ( pPlayer && pPlayer->IsOverridingViewmodel() )
	{
		ret = pPlayer->DrawOverriddenViewmodel( this, flags );
	}
	else if ( pWeapon && pWeapon->IsOverridingViewmodel() )
	{
		ret = pWeapon->DrawOverriddenViewmodel( this, flags );
	}
	else
#endif
	{
		ret = BaseClass::DrawModel( flags, instance );
	}

	pRenderContext->CullMode( MATERIAL_CULLMODE_CCW );

	// Now that we've rendered, reset the animation restart flag
	if ( ( flags & STUDIO_RENDER ) && !shadowDepth )
	{
		if ( m_nOldAnimationParity != m_nAnimationParity )
		{
			m_nOldAnimationParity = m_nAnimationParity;
		}

#ifndef TERROR
		// Tell the weapon itself that we've rendered, in case it wants to do something
		if ( pWeapon )
		{
			pWeapon->ViewModelDrawn( this );
		}
#endif

		if ( vm_debug.GetBool() )
		{
			MDLCACHE_CRITICAL_SECTION();

			int line = 16;
			CStudioHdr *hdr = GetModelPtr();
			engine->Con_NPrintf( line++, "%s: %s(%d), cycle: %.2f cyclerate: %.2f playbackrate: %.2f\n", 
				(hdr)?hdr->pszName():"(null)",
				GetSequenceName( GetSequence() ),
				GetSequence(),
				GetCycle(), 
				GetSequenceCycleRate( hdr, GetSequence() ),
				GetPlaybackRate()
				);
			for ( int i=0; i < GetNumAnimOverlays(); ++i )
			{
				CAnimationLayer *pLayer = GetAnimOverlay( i );
				engine->Con_NPrintf( line++, "%s(%d), weight: %.2f, cycle: %.2f, fadeouttime: %f order (%d)", 
					!pLayer->IsActive() ? "-- ": (pLayer->GetSequence() == 0 ? "-- " : GetSequenceName( pLayer->GetSequence() ) ), 
					!pLayer->IsActive() ? 0 : (int)pLayer->GetSequence(),
					!pLayer->IsActive() ? 0 : (float)pLayer->GetWeight(),
					!pLayer->IsActive() ? 0 : (float)pLayer->GetCycle(),
					!pLayer->IsActive() ? 0 : (float)pLayer->m_flLayerFadeOuttime,
					!pLayer->IsActive() ? 0 : (int)pLayer->GetOrder() );
			}
			if ( hdr )
			{
				for( int i=0; i < hdr->GetNumPoseParameters(); ++i )
				{
					const mstudioposeparamdesc_t &Pose = hdr->pPoseParameter( i );
					engine->Con_NPrintf( line++, "pose_param %s: %f",
						Pose.pszName(), GetPoseParameter( i ) );
				}
			}

			// Determine blending amount and tell engine
			float blend = (float)( instance.m_nAlpha / 255.0f );
			float color[3];
			GetColorModulation( color );
			engine->Con_NPrintf( line++, "blend=%f, color=%f,%f,%f", blend, color[0], color[1], color[2] );
			engine->Con_NPrintf( line++, "GetRenderMode()=%d", GetRenderMode() );
			engine->Con_NPrintf( line++, "m_nRenderFX=0x%8.8X", GetRenderFX() );

			color24 c = GetRenderColor();
			unsigned char a = GetRenderAlpha();
			engine->Con_NPrintf( line++, "rendercolor=%d,%d,%d,%d", c.r, c.g, c.b, a );

			engine->Con_NPrintf( line++, "origin=%f, %f, %f", GetRenderOrigin().x, GetRenderOrigin().y, GetRenderOrigin().z );
			engine->Con_NPrintf( line++, "angles=%f, %f, %f", GetRenderAngles()[0], GetRenderAngles()[1], GetRenderAngles()[2] );

			if ( IsEffectActive( EF_NODRAW ) )
			{
				engine->Con_NPrintf( line++, "EF_NODRAW" );
			}
		}
	}

	return ret;
}

//-----------------------------------------------------------------------------
// Purpose: Called by the player when the player's overriding the viewmodel drawing. Avoids infinite recursion.
//-----------------------------------------------------------------------------
int C_BaseViewModel::DrawOverriddenViewmodel( int flags, const RenderableInstance_t &instance )
{
	return BaseClass::DrawModel( flags, instance );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : int
//-----------------------------------------------------------------------------
uint8 C_BaseViewModel::OverrideAlphaModulation( uint8 nAlpha )
{
#ifndef TERROR
	// See if the local player wants to override the viewmodel's rendering
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( pPlayer && pPlayer->IsOverridingViewmodel() )
		return pPlayer->AlphaProp()->ComputeRenderAlpha();
	
	C_BaseCombatWeapon *pWeapon = GetOwningWeapon();
	if ( pWeapon && pWeapon->IsOverridingViewmodel() )
		return pWeapon->AlphaProp()->ComputeRenderAlpha();
#endif

	return nAlpha;

}


//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
RenderableTranslucencyType_t C_BaseViewModel::ComputeTranslucencyType( void )
{
#ifndef TERROR
	// See if the local player wants to override the viewmodel's rendering
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( pPlayer && pPlayer->IsOverridingViewmodel() )
		return pPlayer->ComputeTranslucencyType();

	C_BaseCombatWeapon *pWeapon = GetOwningWeapon();
	if ( pWeapon && pWeapon->IsOverridingViewmodel() )
		return pWeapon->ComputeTranslucencyType();
#endif

	return BaseClass::ComputeTranslucencyType();

}


//-----------------------------------------------------------------------------
// Purpose: If the animation parity of the weapon has changed, we reset cycle to avoid popping
//-----------------------------------------------------------------------------
void C_BaseViewModel::UpdateAnimationParity( void )
{
#ifndef TERROR
	C_BasePlayer *pPlayer = ToBasePlayer( GetOwner() );

	// If we're predicting, then we don't use animation parity because we change the animations on the clientside
	// while predicting. When not predicting, only the server changes the animations, so a parity mismatch
	// tells us if we need to reset the animation.
	if ( m_nOldAnimationParity != m_nAnimationParity && !GetPredictable() )
	{
		float curtime = (pPlayer && IsIntermediateDataAllocated()) ? pPlayer->GetFinalPredictedTime() : gpGlobals->curtime;
		// FIXME: this is bad
		// Simulate a networked m_flAnimTime and m_flCycle
		// FIXME:  Do we need the magic 0.1?
		if ( GetNumAnimOverlays() > 0 )
		{
			CAnimationLayer *pLayer = GetAnimOverlay( 0 );
			pLayer->SetCycle( 0.0f );
			m_flOverlayPrevEventCycle[0] = -0.01;
			pLayer->m_flLayerAnimtime = curtime;
		}
	}
#endif
}

bool C_ViewmodelWeapon::ShouldDraw( void )
{
	return true;
}

//--------------------------------------------------------------------------------------------------------
void C_BaseViewModel::OnLayerStartTimeReceived( float newValue )
{
	float deltaT = fabs( newValue - m_flLayerStartTime );
	if ( GetPredictable() && deltaT < 0.25f )
		return;

	m_checkForLayerRestart = true;
}

//-----------------------------------------------------------------------------
// Purpose: Return the player who will predict this entity
//-----------------------------------------------------------------------------
CBasePlayer *C_BaseViewModel::GetPredictionOwner()
{
	return ToBasePlayer( GetOwner() );
}

static ConVar vm_fade( "vm_fade", "1" );

//--------------------------------------------------------------------------------------------------------
void C_BaseViewModel::OnDataChanged( DataUpdateType_t updateType )
{
#ifndef TERROR
	if ( updateType == DATA_UPDATE_CREATED )
	{
		AlphaProp()->EnableAlphaModulationOverride( true );
	}
#endif

	SetPredictionEligible( true );

	if ( GetNumAnimOverlays() != VIEWMODEL_NUM_LAYERS )
	{
		SetNumAnimOverlays( VIEWMODEL_NUM_LAYERS );
		for ( int i=0; i<VIEWMODEL_NUM_LAYERS; ++i )
		{
			GetAnimOverlay( i )->Reset();
			GetAnimOverlay( i )->SetOrder( C_BaseAnimatingOverlay::MAX_OVERLAYS );
		}
	}

	if ( vm_fade.GetBool() &&
		 ( m_oldLayerSequence != m_nLayerSequence || 
		   m_oldLayerStartTime != m_flLayerStartTime || 
		   m_oldLayer != m_nLayer ) )
	{
		m_oldLayerSequence = m_nLayerSequence;
		m_oldLayerStartTime = m_flLayerStartTime;
		m_oldLayer = m_nLayer;

		float flCurrentTime = ComputeElapsedTime( ToBasePlayer( GetOwner() ), gpGlobals->curtime, 0.0f );

		C_AnimationLayer *layer = GetAnimOverlay( m_nLayer );

		bool canFade = true;
		Activity activity = ACT_INVALID;
		CStudioHdr *pStudioHdr = GetModelPtr();
		if ( pStudioHdr && layer->GetSequence() >= 0 && layer->GetSequence() < pStudioHdr->GetNumSeq() )
		{
			activity = GetSequenceActivity( layer->GetSequence() );
		}
		switch ( activity )
		{
		case ACT_INVALID:

			// Grenade throws shouldn't blend out
		case ACT_VM_PULLPIN_PIPEBOMB_LAYER:
		case ACT_VM_THROW_PIPEBOMB_LAYER:
		case ACT_VM_PULLPIN_MOLOTOV_LAYER:
		case ACT_VM_THROW_MOLOTOV_LAYER:
			canFade = false;
			break;

		default:
			canFade = true;
			break;
		}

		if ( layer->GetSequence() > 0 && m_nLayer != VIEWMODEL_MELEE_LAYER )
		{
			if ( layer->GetWeight() > 0.0f && layer->GetOrder() != CBaseAnimatingOverlay::MAX_OVERLAYS && layer->GetCycle() < 1.0f )
			{
				if ( !IsSequenceLooping( layer->GetSequence() ) )
				{
					if ( canFade )
					{
						C_AnimationLayer *fadeLayer = GetAnimOverlay( VIEWMODEL_FIREFADE_LAYER );
						*fadeLayer = *layer;
						fadeLayer->SetOrder( 1 );
						fadeLayer->m_flLayerFadeOuttime = flCurrentTime;
						//DevMsg( "%3.3f: Fading out old %d\n", flCurrentTime, layer->GetSequence() );
					}
				}
			}
		}

		// If we're supposed to start +/- 0.5 seconds from now, and it's a small fraction of the overall sequence duration, start it at the current time (from cycle 0).
		float startTime = MIN( flCurrentTime, m_flLayerStartTime.Get() );
		bool startLayer = true;
		if ( layer->GetSequence() == m_nLayerSequence && layer->GetOrder() != C_BaseAnimatingOverlay::MAX_OVERLAYS )
		{
			float duration = SequenceDuration( m_nLayerSequence );
			float layerStartTime = layer->m_flLayerAnimtime - duration * layer->GetCycle();
			float startDelta = fabs( flCurrentTime - layerStartTime );
			float allowableFraction = ( duration < 1.0f ) ? 0.5f : 0.05f;
			float fraction = startDelta / duration;
			if ( fraction < 1.0f )
			{
				if ( startDelta < 0.5f && fraction < allowableFraction && GetPredictable() )
				{
					startLayer = false;
					//DevMsg( "skipping restarting sequence: start delta is %.3f seconds, fraction of sequence is %.3f, allowable fraction is %.3f\n", startDelta, fraction, allowableFraction );
				}
				else
				{
					//DevMsg( "restarting sequence: start delta is %.3f seconds, fraction of sequence is %.3f, allowable fraction is %.3f\n", startDelta, fraction, allowableFraction );
				}

				/*
				if ( startLayer && canFade && duration <= 1.0f && GetPredictable() && layer->GetCycle() < 1.0f && layer->GetWeight() > 0.0f )
				{
					startLayer = false;
					//DevMsg( "2nd skipping restarting sequence: start delta is %.3f seconds, fraction of sequence is %.3f, allowable fraction is %.3f\n", startDelta, fraction, allowableFraction );
				}
				*/
			}
		}

		if ( startLayer )
		{
			layer->SetCycle( 0.0f );
			SetOverlayPrevEventCycle( 0, -0.01 );
			layer->SetSequence( m_nLayerSequence );
			layer->SetPlaybackRate( GetPlaybackRate() );
			layer->SetWeight( 1.0f );
//			layer->m_flLayerAnimtime = gpGlobals->curtime;
			layer->SetOrder( m_nLayer );

			layer->SetPrevCycle( 0.0f );
			layer->m_flLayerAnimtime = startTime;
			m_nOldAnimationParity = m_nAnimationParity;

			//DevMsg( "%3.3f: starting %d\n", gpGlobals->curtime, layer->GetSequence() );
		}
	}

	BaseClass::OnDataChanged( updateType );

}
void C_BaseViewModel::PostDataUpdate( DataUpdateType_t updateType )
{
	BaseClass::PostDataUpdate(updateType);
	OnLatchInterpolatedVariables( LATCH_ANIMATION_VAR );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void C_BaseViewModel::GetBoneControllers(float controllers[MAXSTUDIOBONECTRLS])
{
	BaseClass::GetBoneControllers( controllers );

	// Tell the weapon itself that we've rendered, in case it wants to do something
	C_BasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( !pPlayer )
		return;

	C_BaseCombatWeapon *pWeapon = pPlayer->GetActiveWeapon();
	if ( pWeapon )
	{
		pWeapon->GetViewmodelBoneControllers( this, controllers );
	}
}

//-----------------------------------------------------------------------------
CStudioHdr *C_BaseViewModel::OnNewModel( void )
{
	// TERROR: don't clear out layers
	CStudioHdr *hdr = CBaseAnimating::OnNewModel();

	m_previousElapsedTime = 0.0f;
	m_previousCycle = 0.0f;

	m_iCameraAttachment = LookupAttachment( "attach_camera" );

	return hdr;
}

void C_BaseViewModel::ProcessMuzzleFlashEvent()
{
#ifndef TERROR
	BaseClass::ProcessMuzzleFlashEvent();

	Vector vAttachment;
	QAngle dummyAngles;
	if ( GetAttachment( 1, vAttachment, dummyAngles ) )
	{
		dlight_t *el = effects->CL_AllocDlight( LIGHT_INDEX_MUZZLEFLASH + index );
		el->origin = vAttachment;
		el->radius = 70; 
		el->decay = el->radius / 0.05f;
		el->radius *=  g_flMuzzleFlashScale;
		el->die = gpGlobals->curtime + 0.05f;
		el->color.r = 255;
		el->color.g = 192;
		el->color.b = 64;
		el->color.exponent = 5;
	}
#endif
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void C_BaseViewModel::ModifyPlayerView( Vector& eyeOrigin, QAngle& eyeAngles, float& fov )
{
	if ( vm_camera.GetBool() && m_iCameraAttachment > 0 )
	{
		if ( vm_camera_no_roll.GetBool() )
		{
			m_vecLastCameraAngles[ROLL] = 0.0f;
		}

		eyeAngles += m_vecLastCameraAngles * vm_camera_scale.GetFloat();
	}
}
