// ClientTerrorGun.cpp
// Client-specific code for the basic Terror gun
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#include "weapons/terrorgun.h"
#include "tier0/vprof.h"
#include "buy_presets/buy_presets.h"
#include "bot/shared_util.h"
#include "hud/radialmenu.h"
#include "soundemittersystem/isoundemittersystembase.h"

#include "input.h"
#include "c_te_effect_dispatch.h"
#include "vgui/isurface.h"
#include "vgui_controls/controls.h"
#include "hud_crosshair.h"
#include "weapons/mountedgunclient.h"
#include "terrorclientmode.h"
#include "view.h"
#include "flashlighteffect.h"
#include "eventlist.h"
#include "terrorviewscene.h"
#include "terrorviewmodel.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


ConVar cl_colorblind( "cl_colorblind", "0", FCVAR_ARCHIVE, "Set to 1 for high contrast crosshairs. Set to 2 for specific color changes intended to help common types of color blindness." );
ConVar CrosshairRed( "cl_crosshair_red", "138", FCVAR_ARCHIVE, "Crosshair red component", true, 0, true, 255 );
ConVar CrosshairGreen( "cl_crosshair_green", "182", FCVAR_ARCHIVE, "Crosshair green component", true, 0, true, 255 );
ConVar CrosshairBlue( "cl_crosshair_blue", "220", FCVAR_ARCHIVE, "Crosshair blue component", true, 0, true, 255 );
ConVar CrosshairAlpha( "cl_crosshair_alpha", "255", FCVAR_ARCHIVE, "Crosshair alpha", true, 0, true, 255 );
ConVar CrosshairThickness( "cl_crosshair_thickness", "2", FCVAR_ARCHIVE, "Crosshair thickness in pixels", true, 1, true, 5 );
ConVar CrosshairDynamic( "cl_crosshair_dynamic", "1", FCVAR_ARCHIVE, "Crosshair scales based on accuracy" );
ConVar CrosshairCircleAlpha( "cl_crosshair_circle_alpha", "0", FCVAR_NONE, "Crosshair circle alpha" );
ConVar CrosshairCircleMode( "cl_crosshair_circle_mode", "0", FCVAR_NONE, "Crosshair circle mode (0=actual aim error + pellet scatter, 1=green is aim error, red is pellet scatter, 2=inside of crosshair lines" );
extern ConVar cl_predict;
extern ConVar MinigunSpread;
extern ConVar gameui_ingame_menu_active;

extern void TerrorWeaponSound( C_TerrorPlayer *owner, int ownerIndex, WeaponSound_t soundtype, const Vector &origin, CCSWeaponInfo *weaponInfo, float soundTime );

struct CrossHairRect_t : public Rect_t
{
public:
	void Init( int x1, int y1, int x2, int y2 )
	{
		x = x1;
		y = y1;
		width = x2 - x1;
		height = y2 - y1;
	}
};

//--------------------------------------------------------------------------------------------------------
static void DrawCircleCrosshair( float aimError, const QAngle &scatter, float fov, bool bCenterDot )
{
	int centerX = ScreenWidth() / 2;
	int centerY = ScreenHeight() / 2;

	float yawOffset = (GetTerrorClientMode()) ? GetTerrorClientMode()->GetViewYawOffset() : 0.0f;
	if ( yawOffset )
	{
		float yawDeltaPercent = yawOffset*2/fov;
		centerX = centerX * ( 1 + yawDeltaPercent );
	}

	float radius = ScreenWidth() * (aimError + scatter[YAW]) / fov;

	bool isPoint = (radius < 0.5f);

	// show crosshair
	int crosshairThickness = CrosshairThickness.GetInt();

	int crosshairSize = ScreenWidth() / 128;
	int gap = crosshairSize/2;
	if ( CrosshairDynamic.GetBool() )
	{
		const float gapScale = 0.4f;
		const float lineScale = 0.1f;
		gap = radius * gapScale;
		gap = MAX( 2, gap );

		float dynamicCrosshairSize = 2.0f * radius * lineScale;
		crosshairSize = MAX( crosshairSize, dynamicCrosshairSize );
		crosshairSize = MAX(crosshairSize, gap*2);

		float linePercent = crosshairSize / (float)ScreenWidth();
		linePercent = MIN( 0.0125, linePercent );
		crosshairSize = ScreenWidth() * linePercent;
	}


	int crosshairThicknessOffset = crosshairThickness * 0.5f;
	
	CUtlVector< CrossHairRect_t > vecRects;

	CrossHairRect_t r;
	r.Init( centerX - gap - crosshairSize, centerY - crosshairThicknessOffset, centerX - gap, centerY + crosshairThickness - crosshairThicknessOffset );
	vecRects.AddToTail( r );
	r.Init( centerX + gap, centerY - crosshairThicknessOffset, centerX + gap + crosshairSize, centerY + crosshairThickness - crosshairThicknessOffset );
	vecRects.AddToTail( r );
	// top bar
	r.Init( centerX - crosshairThicknessOffset, centerY - gap - crosshairSize, centerX + crosshairThickness - crosshairThicknessOffset, centerY - gap);
	vecRects.AddToTail( r );
	// bottom bar
	r.Init( centerX - crosshairThicknessOffset, centerY + gap, centerX + crosshairThickness - crosshairThicknessOffset, centerY + gap + crosshairSize );
	vecRects.AddToTail( r );
	// center dot
	if ( bCenterDot )
	{
		r.Init( centerX - crosshairThicknessOffset, centerY - crosshairThicknessOffset, centerX + crosshairThickness - crosshairThicknessOffset, centerY + crosshairThickness - crosshairThicknessOffset );
		vecRects.AddToTail( r );
	}

	CMaterialReference &white = g_pTerrorViewRender->GetWhite();

	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->Bind( white );
	IMesh* pMesh = pRenderContext->GetDynamicMesh( true );

	float zpos = surface()->GetZPos();


	Color crosshairColor;
	unsigned char ubColor[4];

	CMeshBuilder meshBuilder;

	if ( cl_colorblind.GetInt() >= 1 )
	{
		// Extra black drop shadow behind the crosshair for the high-contrast color blind crosshair
		crosshairColor = Color( 0, 0, 0, CrosshairAlpha.GetInt() );

		vgui::surface()->DrawSetAlphaMultiplier( 1.0f );
		vgui::surface()->DrawSetColor( crosshairColor );

		for ( int i = 0; i < 4; ++i )
		{
			ubColor[ i ] = crosshairColor[ i ];
		}

		meshBuilder.Begin( pMesh, MATERIAL_QUADS, vecRects.Count() );

		for ( int i = 0 ;i < vecRects.Count(); ++i )
		{
			const CrossHairRect_t &r = vecRects[ i ];

			meshBuilder.Position3f( r.x - 1, r.y - 1, zpos );
			meshBuilder.Color4ubv( ubColor );
			meshBuilder.AdvanceVertex();

			meshBuilder.Position3f( r.x + r.width + 1, r.y - 1, zpos );
			meshBuilder.Color4ubv( ubColor );
			meshBuilder.AdvanceVertex();

			meshBuilder.Position3f( r.x + r.width + 1, r.y + r.height + 1, zpos );
			meshBuilder.Color4ubv( ubColor );
			meshBuilder.AdvanceVertex();

			meshBuilder.Position3f( r.x - 1, r.y + r.height + 1, zpos );
			meshBuilder.Color4ubv( ubColor );
			meshBuilder.AdvanceVertex();
		}

		meshBuilder.End();
		pMesh->Draw();
	}


	if ( cl_colorblind.GetInt() >= 1 )
	{
		// Bright white crosshair for the color blind
		crosshairColor = Color( 255, 255, 255, CrosshairAlpha.GetInt() );
	}
	else
	{
		// Custom colors
		crosshairColor = Color( CrosshairRed.GetInt(),
								CrosshairGreen.GetInt(),
								CrosshairBlue.GetInt(),
								CrosshairAlpha.GetInt() );
	}

	vgui::surface()->DrawSetAlphaMultiplier( 1.0f );
	vgui::surface()->DrawSetColor( crosshairColor );

	for ( int i = 0; i < 4; ++i )
	{
		ubColor[ i ] = crosshairColor[ i ];
	}

	meshBuilder.Begin( pMesh, MATERIAL_QUADS, vecRects.Count() );

	for ( int i = 0 ;i < vecRects.Count(); ++i )
	{
		const CrossHairRect_t &r = vecRects[ i ];

		meshBuilder.Position3f( r.x, r.y, zpos );
		meshBuilder.Color4ubv( ubColor );
		meshBuilder.AdvanceVertex();

		meshBuilder.Position3f( r.x + r.width, r.y, zpos );
		meshBuilder.Color4ubv( ubColor );
		meshBuilder.AdvanceVertex();

		meshBuilder.Position3f( r.x + r.width, r.y + r.height, zpos );
		meshBuilder.Color4ubv( ubColor );
		meshBuilder.AdvanceVertex();

		meshBuilder.Position3f( r.x, r.y + r.height, zpos );
		meshBuilder.Color4ubv( ubColor );
		meshBuilder.AdvanceVertex();
	}

	meshBuilder.End();
	pMesh->Draw();

	// show aim error
	if (!isPoint && CrosshairCircleAlpha.GetInt() != 0 )
	{
		crosshairColor[3] = CrosshairCircleAlpha.GetInt();
		switch ( CrosshairCircleMode.GetInt() )
		{
		case 0:
		case 1:
			// actual aim error + pellet scatter yaw
			radius = ScreenWidth() * (aimError + scatter[YAW]) / fov;
			break;

		case 2:
			// inside crosshair lines
			radius = gap;
			break;
		}

		if ( radius > 2 )
		{
			int numPieces = 64;
			if ( radius < 20 )
			{
				numPieces = 32;
			}
			if ( radius < 10 )
			{
				numPieces = 16;
			}
			vgui::surface()->DrawSetColor( crosshairColor );
			vgui::surface()->DrawOutlinedCircle( centerX, centerY, radius, 64 );
		}

		if ( CrosshairCircleMode.GetInt() == 1 )
		{
			// second circle for the scatter yaw
			radius = ScreenWidth() * scatter[YAW] / fov;

			if ( radius > 2 )
			{
				crosshairColor[0] = 255;
				crosshairColor[1] = 0;
				crosshairColor[2] = 0;
				int numPieces = 64;
				if ( radius < 20 )
				{
					numPieces = 32;
				}
				if ( radius < 10 )
				{
					numPieces = 16;
				}
				vgui::surface()->DrawSetColor( crosshairColor );
				vgui::surface()->DrawOutlinedCircle( centerX, centerY, radius, 64 );
			}

			// third circle for the aim error
			radius = ScreenWidth() * aimError / fov;

			if ( radius > 2 )
			{
				crosshairColor[0] = 0;
				crosshairColor[1] = 255;
				crosshairColor[2] = 0;
				int numPieces = 64;
				if ( radius < 20 )
				{
					numPieces = 32;
				}
				if ( radius < 10 )
				{
					numPieces = 16;
				}
				vgui::surface()->DrawSetColor( crosshairColor );
				vgui::surface()->DrawOutlinedCircle( centerX, centerY, radius, 64 );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorGun::DrawCrosshair( void )
{
	if ( !crosshair.GetInt() )
		return;

	ClearCrosshair();

	CTerrorPlayer* player = CTerrorPlayer::GetLocalOrInEyeTerrorPlayer();

	if ( !player )
		return;

	bool isUsingMountedWeapon = player->IsUsingMountedWeapon();

	// cant use weapons if terrified or incapacitated
	if ( !player->CanAttack() && !isUsingMountedWeapon )
		return;

	if ( !IsWeaponVisible() && !isUsingMountedWeapon )
		return;

	// localplayer must be owner if not in Spec mode
	Assert( (player == GetPlayerOwner()) || ( player->GetObserverMode()==OBS_MODE_IN_EYE) );

	// Draw the targeting zone around the pCrosshair
	if ( player->IsInVGuiInputMode() )
		return;

	if ( player->IsInThirdPersonView() || IsHelpingHandExtended() )
		return;

	if ( gameui_ingame_menu_active.GetBool() )
	{
		ClearCrosshair();
		return;
	}

	// don't draw the crosshairs under the radial menu
	IViewPortPanel *panel = GetViewPortInterface()->FindPanelByName( PANEL_RADIAL_MENU );
	if ( panel )
	{
		CRadialMenu *menu = static_cast< CRadialMenu * >(panel);
		bool isOpen = menu->IsVisible() && !menu->IsFading();
		if ( isOpen )
		{
			return;
		}
	}

	if ( isUsingMountedWeapon )
	{
		const float aimError = MinigunSpread.GetFloat() * 0.5f;
		const QAngle &scatter = vec3_angle;
		DrawCircleCrosshair( aimError, scatter, player->GetFOV(), false );
	}
	else
	{
		const float aimError = GetCurrentSpread();
		const QAngle &scatter = GetTerrorWeaponData().GetPelletScatter();
		
		bool bCenterDot = false;
		if ( GetCSWpnData().GetWeaponType() == WEAPONTYPE_SHOTGUN )
		{
			bCenterDot = true;
		}

		DrawCircleCrosshair( aimError, scatter, player->GetFOV(), bCenterDot );
	}
}


//--------------------------------------------------------------------------------------------------------
void TE_DynamicLight( IRecipientFilter& filter, float delay,
	const Vector* org, int r, int g, int b, int exponent, float radius, float time, float decay, int nLightIndex = LIGHT_INDEX_TE_DYNAMIC );


//--------------------------------------------------------------------------------------------------------
ConVar r_flashlightmuzzleflash( "r_flashlightmuzzleflash", "1" );

bool C_TerrorGun::OnFireEvent( C_BaseViewModel *pViewModel, const Vector& origin, const QAngle& angles, int eventNum, const char *options )
{
	C_TerrorViewModel *pTerrorViewModel = dynamic_cast< C_TerrorViewModel * > ( pViewModel );
	
	if ( eventNum == AE_MUZZLEFLASH )
	{
		C_TerrorPlayer *player = GetPlayerOwner();

		if ( player && player->GetFOV() < player->GetDefaultFOV() && HideViewModelWhenZoomed() )
		{
			/* Muzzleflash DLight disabled due to performance - Faked with Particle - Left code in the event that we optimize muzzleflashes
			Vector origin;
			QAngle angles;
			if ( pViewModel->GetAttachment( 1, origin, angles ) )
			{
				//CPVSFilter filter(player->EyePosition());
				//TE_DynamicLight( filter, 0.0, &origin, 255, 192, 64, 5, 210, 0.05, 768 ); // TERROR: brighter
			}*/
			return true;
		}

		if ( ::input->CAM_IsThirdPerson() )
			return true;


		if ( GetWeaponType() == WEAPONTYPE_SHOTGUN && C_BasePlayer::IsLocalPlayer( player ) )
		{
			ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( player );

			if ( !player->IsSurpressingFiringSounds() )
			{
				WeaponSound_t soundType = SINGLE;
				TerrorWeaponSound( player, player->entindex(), soundType, player->Weapon_ShootPosition(), GetWeaponInfo( GetWeaponID() ), gpGlobals->curtime );
				player->SurpressFiringSounds( 0.1f );
			}
		}

		// This is the first person effect only.  Other peoples guns flash in C_CSPlayer::ProcessMuzzleFlashEvent
		int iAttachment = -1;

		if ( pTerrorViewModel )
		{
			iAttachment = pTerrorViewModel->GetMuzzleAttachment( m_isDualWielding, IsFiringOnRightSide() );
		}

		const char *pszMuzzleFlashEffect = GetCSWpnData().GetMuzzleFlashEffectName_1stPerson();

		if ( pszMuzzleFlashEffect && Q_strlen(pszMuzzleFlashEffect) > 0 && iAttachment >= 0 )
		{
			DispatchParticleEffect( pszMuzzleFlashEffect, PATTACH_POINT_FOLLOW, pViewModel, iAttachment );
		}

		if ( r_flashlightmuzzleflash.GetBool() )
		{
			FlashlightEffectManager().TriggerMuzzleFlash();
		}

		return true;
	}
	else if ( eventNum == AE_CL_CREATE_PARTICLE_BRASS )
	{
		bool closeEnough = false;
		FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
		{
			if ( MainViewOrigin( hh ).DistToSqr( GetAbsOrigin() ) < (256 * 256) )
			{
				closeEnough = true;
				break;
			}
		}
		if ( closeEnough )
		{
			char token[256];
			char szParticleEffect[256];

			// Get the particle effect name
			const char *p = options;
			p = nexttoken(token, p, ' ');
			if ( token ) 
			{
				Q_strncpy( szParticleEffect, token, sizeof(szParticleEffect) );
			}

			if ( pTerrorViewModel )
			{
				pViewModel->EjectParticleBrass( szParticleEffect, pTerrorViewModel->GetShellAttachment( m_isDualWielding, IsFiringOnRightSide() ) );
			}
		}
		
		return true;
	}

	return CBaseCombatWeapon::OnFireEvent( pViewModel, origin, angles, eventNum, options );
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorGun::EjectBrass( void )
{
	// Use a persistent particle systems to eject brass
	EjectParticleBrass( GetCSWpnData().GetEjectBrassEffectName(), GetShellAttachment() );
}


//--------------------------------------------------------------------------------------------------------
int C_TerrorGun::GetMuzzleAttachment( void )
{
	if ( m_isDualWielding )
	{
		if ( IsFiringOnRightSide() )  //even number
		{
			return m_iMuzzleFlashAttachment_Right;
		}
		else
		{
			return m_iMuzzleFlashAttachment_Left;	
		}
	}

	return m_iMuzzleFlashAttachment;
}


//--------------------------------------------------------------------------------------------------------
int C_TerrorGun::GetShellAttachment( void )
{
	if ( m_isDualWielding )
	{
		if ( IsFiringOnRightSide() )  //even number
		{
			return m_iEjectBrassAttachment_Right;
		}
		else
		{
			return m_iEjectBrassAttachment_Left;	
		}
	}

	return m_iEjectBrassAttachment_Normal;
}

//--------------------------------------------------------------------------------------------------------
CStudioHdr *C_TerrorGun::OnNewModel( void )
{
	CStudioHdr *ret = BaseClass::OnNewModel();

	m_iMuzzleFlashAttachment = LookupAttachment( "muzzle_flash" );
	m_iMuzzleFlashAttachment_Right = LookupAttachment( "muzzle_flash_r" );
	m_iMuzzleFlashAttachment_Left = LookupAttachment( "muzzle_flash_l" );
	m_iEjectBrassAttachment_Normal = LookupAttachment( "shell" );
	m_iEjectBrassAttachment_Right = LookupAttachment( "shell_r" );
	m_iEjectBrassAttachment_Left = LookupAttachment( "shell_l" );

	return ret;
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorGun::OnMuzzleFlash( void )
{
	// We track muzzle flashes to determine when to add in the post-flash smoke effect.

	// We keep track of how many fast shots we make by looking at the timer with each new flash
	if( m_timeSinceLastMuzzleFlash.GetElapsedTime() < 0.5f )
		m_consecutiveFlashes++;
	else
		m_consecutiveFlashes = 1;

	// We always shut down the effect when we fire

	// The client doesn't have the ability to hold on to an effect, and the server doesn't have the ability to know 
	// which attachment object to use based on Local Player.  So we have to just shout to get the effect to stop.
	if( m_postFlashStarted )
	{
		C_BaseAnimating *vm = NULL;
		if ( GetPlayerOwner() )
		{
			vm = GetPlayerOwner()->GetViewModel();
		}
		StopParticleEffects( this );
		StopParticleEffects( vm );
	}

	m_timeSinceLastMuzzleFlash.Start();
	m_postFlashStarted = false;
	SetNextClientThink( 0.5f );
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorGun::ClientThink( void )
{
	// Think about starting the effect if it has been a while since we flashed and we haven't already started it
	if( m_timeSinceLastMuzzleFlash.HasStarted()  &&  m_timeSinceLastMuzzleFlash.GetElapsedTime() >= 0.5f  &&  !m_postFlashStarted )
	{
		if( m_consecutiveFlashes >= 5 )
		{
			FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
			{
				CBasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer(hh);
				bool isLocal = false;
				if( GetPlayerOwner() == pLocalPlayer )
				{
					isLocal = true; 
					ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );
					if ( ::input->CAM_IsThirdPerson() )
					{
						isLocal = false;
					}
				}
				if ( pLocalPlayer && pLocalPlayer->GetObserverMode() == OBS_MODE_IN_EYE )
				{
					if ( pLocalPlayer->GetObserverTarget() == this )
						isLocal = true;
				}

				// Local players get this effect on their viewmodel.  Other people get it right on their weapon.
				if( isLocal && GetPlayerOwner() )
				{
					C_BaseAnimating *vm = GetPlayerOwner()->GetViewModel();
					DispatchParticleEffect( "weapon_muzzle_smoke", PATTACH_POINT_FOLLOW, vm, 1, false, hh );
					if( m_isDualWielding )
						DispatchParticleEffect( "weapon_muzzle_smoke", PATTACH_POINT_FOLLOW, vm, 2, false, hh );
				}
				else
				{
					DispatchParticleEffect( "weapon_muzzle_smoke", PATTACH_POINT_FOLLOW, this, GetMuzzleAttachment(), false, hh );
				}
			}

			m_postFlashStarted = true;
		}
		SetNextClientThink( 9999 );
	}
	else
	{
		SetNextClientThink( 0.1f );
	}
}

//--------------------------------------------------------------------------------------------------------
wchar_t * C_TerrorGun::GetUseString( CBaseEntity *pActivator )
{
	return L"";
}

//--------------------------------------------------------------------------------------------------------
bool C_TerrorGun::Simulate( void )
{	
	BaseClass::Simulate();

	SimulateLaserSight();

	return true;
}

//--------------------------------------------------------------------------------------------------------
bool C_TerrorGun::ShouldShowLaserSight( void )
{
	if ( IsDormant() )
	{
		return false;
	}

	if ( GetOwner() != NULL )
	{
		return false;
	}

	if ( !HasUpgrade( UPGRADE_WEAPON_LASER_SIGHT ) )
	{
		return false;
	}

	return true;
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorGun::SimulateLaserSight( void )
{
	if ( !ShouldShowLaserSight() )
	{
		RemoveLaserSightEffect();
		return;
	}

	Vector vecOrigin;
	QAngle angles;

	int iAttachment = GetFlashlightAttachment();
	if ( iAttachment <= 0 )
	{
		RemoveLaserSightEffect();
		return;
	}

	GetAttachment( iAttachment, vecOrigin, angles );

	Vector vForward;
	Vector vRight;
	Vector vUp;
	AngleVectors( angles, &vForward, &vRight, &vUp );

	trace_t tr;
	UTIL_TraceLine( vecOrigin, vecOrigin + (vUp * 100), MASK_SHOT, this, COLLISION_GROUP_NONE, &tr );

	if ( !m_pLaserSightEffect )
	{
		m_pLaserSightEffect = ParticleProp()->Create( "weapon_laser_sight_worldmodel", PATTACH_POINT_FOLLOW, iAttachment );
		if ( m_pLaserSightEffect )
		{
			ParticleProp()->AddControlPoint( m_pLaserSightEffect, 1, this, PATTACH_CUSTOMORIGIN );
			ParticleProp()->AddControlPoint( m_pLaserSightEffect, 2, this, PATTACH_CUSTOMORIGIN );
			m_pLaserSightEffect->SetControlPoint( 1, tr.startpos );
			m_pLaserSightEffect->SetControlPoint( 2, tr.endpos );
			m_pLaserSightEffect->SetControlPointForwardVector ( 1, vUp );
		}
	}

	if ( m_pLaserSightEffect )
	{
		m_pLaserSightEffect->SetControlPoint( 1, tr.startpos );
		m_pLaserSightEffect->SetControlPoint( 2, tr.endpos );
		m_pLaserSightEffect->SetControlPointForwardVector ( 1, vUp );
		Vector vecImpactY, vecImpactZ;
		VectorVectors( tr.plane.normal, vecImpactY, vecImpactZ ); 
		vecImpactY *= -1.0f;
		m_pLaserSightEffect->SetControlPointOrientation( 2, vecImpactY, vecImpactZ, tr.plane.normal );
	}
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorGun::RemoveLaserSightEffect( void )
{
	if ( m_pLaserSightEffect )
	{
		ParticleProp()->StopEmissionAndDestroyImmediately( m_pLaserSightEffect );
		m_pLaserSightEffect = NULL;
	}
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorGun::UpdateOnRemove( void )
{
	BaseClass::UpdateOnRemove();

	RemoveLaserSightEffect();
}