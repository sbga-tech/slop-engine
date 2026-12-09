//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Responsible for drawing the scene
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"
#include "view.h"
#include "iviewrender.h"
#include "view_shared.h"
#include "ivieweffects.h"
#include "iinput.h"
#include "model_types.h"
#include "clientsideeffects.h"
#include "particlemgr.h"
#include "viewrender.h"
#include "iclientmode.h"
#include "voice_status.h"
#include "radio_status.h"
#include "glow_overlay.h"
#include "materialsystem/imesh.h"
#include "materialsystem/itexture.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "detailobjectsystem.h"
#include "tier0/vprof.h"
#include "engine/ienginetrace.h"
#include "engine/ivmodelinfo.h"
#include "view_scene.h"
#include "particles_ez.h"
#include "engine/istaticpropmgr.h"
#include "engine/ivdebugoverlay.h"
#include "cs_view_scene.h"
#include "c_cs_player.h"
#include "cs_gamerules.h"
#include "shake.h"
#include "precache_register.h"
#include <vgui/isurface.h>

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


PRECACHE_REGISTER_BEGIN( GLOBAL, PrecacheCSViewScene )
PRECACHE( MATERIAL, "effects/flashbang" )
PRECACHE( MATERIAL, "effects/flashbang_white" )
PRECACHE( MATERIAL, "effects/nightvision" )
PRECACHE_REGISTER_END()

// TERROR:
ConVar ZombieSpectatorNightVision( "z_spec_nightvision", "1", FCVAR_REPLICATED, "In-eye spectators will see 0=no glow, 1=normal glow, 2=weak glow" );
ConVar ZombieNightvisionRed( "z_nightvision_r", "255", FCVAR_ARCHIVE );
ConVar ZombieNightvisionGreen( "z_nightvision_g", "192", FCVAR_ARCHIVE );
ConVar ZombieNightvisionBlue( "z_nightvision_b", "128", FCVAR_ARCHIVE );

#ifndef TERROR
static CCSViewRender g_ViewRender;
IViewRender *GetViewRenderInstance()
{
	return &g_ViewRender;
}
#endif

CCSViewRender::CCSViewRender()
{
	m_pFlashTexture = NULL;
}

void CCSViewRender::Init( void )
{
	CViewRender::Init();
}

void CCSViewRender::PerformNightVisionEffect( const CViewSetup &view )
{
	C_CSPlayer *pPlayer = C_CSPlayer::GetLocalCSPlayer();

	if ( !pPlayer )
		return;

	bool isSpectating = false;
	if (pPlayer->GetObserverMode() == OBS_MODE_IN_EYE)
	{
		CBaseEntity *target = pPlayer->GetObserverTarget();
		if (target && target->IsPlayer())
		{
			pPlayer = (C_CSPlayer *)target;
			isSpectating = true;
		}
	}

	if ( pPlayer && pPlayer->m_flNightVisionAlpha > 0 )
	{
		IMaterial *pMaterial = materials->FindMaterial( "effects/nightvision", TEXTURE_GROUP_CLIENT_EFFECTS, true );

		if ( pMaterial )
		{
			// TERROR: Made it red
			int iMaxValue = 255;
			byte overlaycolor[4];

			overlaycolor[0] = ZombieNightvisionRed.GetInt();
			overlaycolor[1] = ZombieNightvisionGreen.GetInt();
			overlaycolor[2] = ZombieNightvisionBlue.GetInt();
			overlaycolor[3] = 255;

			// Terror: lessen the effect for in-eye observers
			if ( isSpectating )
			{
				if ( ZombieSpectatorNightVision.GetInt() == 0 )
				{
					overlaycolor[0] = 0;
					overlaycolor[3] = 0;
				}
				else if ( ZombieSpectatorNightVision.GetInt() == 2 )
				{
					overlaycolor[0] = 128;
					overlaycolor[1] = 64;
				}
			}
			
			UpdateScreenEffectTexture( 0, view.x, view.y, view.width, view.height );

			float speed, targetAlpha;
			if ( pPlayer->m_bNightVisionOn )
			{
				targetAlpha = iMaxValue;
				speed = 15;
			}
			else
			{
				targetAlpha = 0;
				speed = 40;
			}

			if ( pPlayer->m_flNightVisionAlpha < targetAlpha )
			{
				pPlayer->m_flNightVisionAlpha += speed;
				pPlayer->m_flNightVisionAlpha = MIN( pPlayer->m_flNightVisionAlpha, iMaxValue );
			}
			else if ( pPlayer->m_flNightVisionAlpha > targetAlpha )
			{
				pPlayer->m_flNightVisionAlpha -= speed;
				pPlayer->m_flNightVisionAlpha = MAX( pPlayer->m_flNightVisionAlpha, 0 );
			}

			overlaycolor[3] = pPlayer->m_flNightVisionAlpha;
	
			render->ViewDrawFade( overlaycolor, pMaterial );

			CMatRenderContextPtr pRenderContext( materials );
			pRenderContext->DrawScreenSpaceQuad( pMaterial );
			render->ViewDrawFade( overlaycolor, pMaterial );
			pRenderContext->DrawScreenSpaceQuad( pMaterial );
		}
	}
}


//Adrian - Super Nifty Flashbang Effect(tm)
// this does the burn in for the flashbang effect.
void CCSViewRender::PerformFlashbangEffect( const CViewSetup &view )
{
	C_CSPlayer *pPlayer = C_CSPlayer::GetLocalCSPlayer();

	if ( pPlayer == NULL )
		 return;

	if ( pPlayer->m_flFlashBangTime < gpGlobals->curtime )
		return;
	
	IMaterial *pMaterial = materials->FindMaterial( "effects/flashbang", TEXTURE_GROUP_CLIENT_EFFECTS, true );

	if ( !pMaterial )
		return;

	// TERROR:
	byte overlaycolor[4] = { 255, 255, 255, 255 };
	
	CMatRenderContextPtr pRenderContext( materials );
	
	if ( pPlayer->m_flFlashAlpha < pPlayer->m_flFlashMaxAlpha )
	{
		pPlayer->m_flFlashAlpha += 45;
		
		pPlayer->m_flFlashAlpha = MIN( pPlayer->m_flFlashAlpha, pPlayer->m_flFlashMaxAlpha );

		overlaycolor[0] = overlaycolor[1] = overlaycolor[2] = pPlayer->m_flFlashAlpha;

		m_pFlashTexture = GetFullFrameFrameBufferTexture( 1 );

		bool foundVar;

		IMaterialVar* m_BaseTextureVar = pMaterial->FindVar( "$basetexture", &foundVar, false );
	
		Rect_t srcRect;
		srcRect.x = view.x;
		srcRect.y = view.y;
		srcRect.width = view.width;
		srcRect.height = view.height;
		m_BaseTextureVar->SetTextureValue( m_pFlashTexture );
		pRenderContext->CopyRenderTargetToTextureEx( m_pFlashTexture, 0, &srcRect, NULL );
		pRenderContext->SetFrameBufferCopyTexture( m_pFlashTexture );

		render->ViewDrawFade( overlaycolor, pMaterial );

		pRenderContext->DrawScreenSpaceRectangle( pMaterial, view.x, view.y, view.width, view.height,
			0, 0, m_pFlashTexture->GetActualWidth()-1, m_pFlashTexture->GetActualHeight()-1, 
			m_pFlashTexture->GetActualWidth(), m_pFlashTexture->GetActualHeight() );
		render->ViewDrawFade( overlaycolor, pMaterial );
		pRenderContext->DrawScreenSpaceRectangle( pMaterial, view.x, view.y, view.width, view.height,
			0, 0, m_pFlashTexture->GetActualWidth()-1, m_pFlashTexture->GetActualHeight()-1, 
			m_pFlashTexture->GetActualWidth(), m_pFlashTexture->GetActualHeight() );
	}
	else if ( m_pFlashTexture )
	{
		float flAlpha = pPlayer->m_flFlashMaxAlpha * (pPlayer->m_flFlashBangTime - gpGlobals->curtime) / pPlayer->m_flFlashDuration;

		flAlpha = clamp( flAlpha, 0, pPlayer->m_flFlashMaxAlpha );
		
		overlaycolor[0] = overlaycolor[1] = overlaycolor[2] = flAlpha;

		render->ViewDrawFade( overlaycolor, pMaterial );

		pRenderContext->DrawScreenSpaceRectangle( pMaterial, view.x, view.y, view.width, view.height,
			0, 0, m_pFlashTexture->GetActualWidth()-1, m_pFlashTexture->GetActualHeight()-1, 
			m_pFlashTexture->GetActualWidth(), m_pFlashTexture->GetActualHeight() );
		render->ViewDrawFade( overlaycolor, pMaterial );
		pRenderContext->DrawScreenSpaceRectangle( pMaterial, view.x, view.y, view.width, view.height,
			0, 0, m_pFlashTexture->GetActualWidth()-1, m_pFlashTexture->GetActualHeight()-1, 
			m_pFlashTexture->GetActualWidth(), m_pFlashTexture->GetActualHeight() );
	}

	// this does the pure white overlay part of the flashbang effect.
	pMaterial = materials->FindMaterial( "effects/flashbang_white", TEXTURE_GROUP_CLIENT_EFFECTS, true );

	if ( !pMaterial )
		return;

	float flAlpha = 255;

	if ( pPlayer->m_flFlashAlpha < pPlayer->m_flFlashMaxAlpha )
	{
		 flAlpha = pPlayer->m_flFlashAlpha;
	}
	else
	{
		float flFlashTimeLeft = pPlayer->m_flFlashBangTime - gpGlobals->curtime;
		float flAlphaPercentage = 1.0;
		const float certainBlindnessTimeThresh = 3.0; // yes this is a magic number, necessary to match CS/CZ flashbang effectiveness cause the rendering system is completely different.

		if (flFlashTimeLeft > certainBlindnessTimeThresh)
		{
			// if we still have enough time of blindness left, make sure the player can't see anything yet.
			flAlphaPercentage = 1.0;
		}
		else
		{
			// blindness effects shorter than 'certainBlindnessTimeThresh' will start off at less than 255 alpha.
			flAlphaPercentage = flFlashTimeLeft / certainBlindnessTimeThresh;

			// reduce alpha level quicker with dx 8 support and higher to compensate
			// for having the burn-in effect.
			flAlphaPercentage *= flAlphaPercentage;
		}

		flAlpha = flAlphaPercentage *= pPlayer->m_flFlashMaxAlpha; // scale a [0..1) value to a [0..MaxAlpha] value for the alpha.

		// make sure the alpha is in the range of [0..MaxAlpha]
		flAlpha = MAX( flAlpha, 0 );
		flAlpha = MIN( flAlpha, pPlayer->m_flFlashMaxAlpha);
	}

	overlaycolor[0] = overlaycolor[1] = overlaycolor[2] = flAlpha;
	render->ViewDrawFade( overlaycolor, pMaterial );
}


//-----------------------------------------------------------------------------
// Purpose: Renders extra 2D effects in derived classes while the 2D view is on the stack
//-----------------------------------------------------------------------------
void CCSViewRender::Render2DEffectsPreHUD( const CViewSetup &view )
{
	PerformNightVisionEffect( view );	// this needs to come before the HUD is drawn, or it will wash the HUD out
}


//-----------------------------------------------------------------------------
// Purpose: Renders extra 2D effects in derived classes while the 2D view is on the stack
//-----------------------------------------------------------------------------
void CCSViewRender::Render2DEffectsPostHUD( const CViewSetup &view )
{
	PerformFlashbangEffect( view );
}


//-----------------------------------------------------------------------------
// Purpose: Renders voice feedback and other sprites attached to players
// Input  : none
//-----------------------------------------------------------------------------
void CCSViewRender::RenderPlayerSprites()
{
	GetClientVoiceMgr()->SetHeadLabelOffset( 40 );

	CViewRender::RenderPlayerSprites();
#ifndef TERROR
	RadioManager()->DrawHeadLabels();
#endif
}

