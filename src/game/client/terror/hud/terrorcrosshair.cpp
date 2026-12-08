//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"
#include "hud.h"
#include "terrorcrosshair.h"
#include "clientterrorplayer.h"
#include "abilities/baseability.h"
#include "vgui_controls/controls.h"
#include "vgui_controls/circularprogressbar.h"
#include "terrorgamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


extern ConVar cl_colorblind;


using namespace vgui;

DECLARE_NAMED_HUDELEMENT( CHudTerrorCrosshair, CHudCrosshair );

//--------------------------------------------------------------------------------------------------------
CHudTerrorCrosshair::CHudTerrorCrosshair( const char *pElementName ) : BaseClass( pElementName )
{
	m_abilityProgress = new vgui::CircularProgressBar( this, "AbilityProgress" );
}


//--------------------------------------------------------------------------------------------------------
CHudTerrorCrosshair::~CHudTerrorCrosshair()
{
}


//--------------------------------------------------------------------------------------------------------
CHudTerrorCrosshair *GetHudCrosshair( void )
{
	return (CHudTerrorCrosshair *)GetHud().FindElement( "CHudCrosshair" );
}


//--------------------------------------------------------------------------------------------------------
void CHudTerrorCrosshair::ApplySchemeSettings( IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );

	m_abilityProgress->SetFgImage( "HUD/PZ_charge_crosshair" );
	m_pZombieCrosshair = HudIcons().GetIcon( "PZ_crosshair_open" );
	m_pItemCrosshair = HudIcons().GetIcon( "crosshair_default" );

	CEG_PROTECT_VIRTUAL( CHudTerrorCrosshair_ApplySchemeSettings );
}


//--------------------------------------------------------------------------------------------------------
void CHudTerrorCrosshair::SetCrosshairMode( CrosshairModeType crosshairMode )
{
	switch ( crosshairMode )
	{
	case L4D_CROSSHAIR_NONE:
		SetCrosshair( 0, Color( 255, 255, 255, 255 ) );
		break;

	case L4D_CROSSHAIR_DEFAULT:
		ResetCrosshair();
		break;

	case L4D_CROSSHAIR_ZOMBIE:
		SetCrosshair( m_pZombieCrosshair, Color( 255, 255, 255, 255 ) );
		break;

	case L4D_CROSSHAIR_ITEM:
		SetCrosshair( m_pItemCrosshair, Color( 255, 255, 255, 255 ) );
		break;

	case L4D_CROSSHAIR_SURVIVOR:
		SetCrosshair( m_pItemCrosshair, Color( 0, 0, 0, 0 ) );
		break;
	}
}


//--------------------------------------------------------------------------------------------------------
bool CHudTerrorCrosshair::ShouldDraw( void )
{
	bool draw = BaseClass::ShouldDraw();
	if ( draw )
	{
		// hide the crosshair if we can't do anything.
		C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( player && player->GetTeamNumber() == TEAM_ZOMBIE && 
			( player->IsIncapacitated() || ( player->GetStaggerDir() != NULL ) ) ) 
		{
			draw = false;
		}
	}

	return draw;
}

//--------------------------------------------------------------------------------------------------------
void CHudTerrorCrosshair::OnPaint( int x, int y, int wide, int tall )
{
	C_TerrorPlayer *pPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if( pPlayer == NULL || !pPlayer->IsAlive() || pPlayer->IsGhost() )
	{
		m_abilityProgress->SetVisible( false );
		return;
	}

	int iTeam = pPlayer->GetTeamNumber();

	if ( iTeam != TEAM_SURVIVOR && iTeam != TEAM_ZOMBIE )
	{
		m_abilityProgress->SetVisible( false );
		return;
	}

	// center ability timer
	int extra = m_abilitySize;
	m_abilityProgress->SetBounds( x - extra, y - extra, wide + 2 * extra, tall + 2 * extra );

	m_abilityProgress->SetVisible( true );

	if ( iTeam == TEAM_SURVIVOR )
	{
		m_abilityProgress->SetFgColor( Color( 255, 255, 255, 128 ) );

		float flShoveDelay = pPlayer->GetNextShoveTime() - pPlayer->GetLastShoveTime();
		int iMinPenalty = CTerrorGameRules::IsCoopMode() ? z_gun_swing_coop_min_penalty.GetInt() : z_gun_swing_vs_min_penalty.GetInt();

		if ( flShoveDelay <= 0 || pPlayer->GetShovePenalty() <= iMinPenalty )
		{
			m_abilityProgress->SetVisible( false );
			return;
		}

		float progress = ( gpGlobals->curtime - pPlayer->GetLastShoveTime() ) / flShoveDelay;
		m_abilityProgress->SetVisible( ( progress >= 0.0f && progress <= 1.0f ) );
		m_abilityProgress->SetProgress( progress );
	}
	else
	{
		const C_BaseAbility *ability = pPlayer->GetCustomAbility();
		if( ability == NULL )
		{
			m_abilityProgress->SetVisible( false );
			return;
		}

		// Zombie
		float progress = ability->GetTimerPercent();
		progress = clamp( progress, 0.0f, 1.0f );
		m_abilityProgress->SetProgress( progress );

		if ( ability->IsBeingSuppressed() )
		{
			m_abilityProgress->SetFgColor( m_abilitySurpressed );
		}
		else
		{
			if ( progress < 1.0f )
			{
				m_abilityProgress->SetFgColor( m_abilityCharging );
			}
			else
			{
				C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer();
				if ( player && ( player->IsA( ZOMBIE_SMOKER ) || player->IsA( ZOMBIE_BOOMER ) || player->IsA( ZOMBIE_SPITTER ) ) && ability->HasAbilityTarget() )
				{
					if ( cl_colorblind.GetInt() == 2 )
					{
						m_abilityProgress->SetFgColor( m_abilityShouldAttack_ColorBlind );
					}
					else
					{
						m_abilityProgress->SetFgColor( m_abilityShouldAttack );
					}
				}
				else
				{
					m_abilityProgress->SetFgColor( m_abilityReady );
				}
			}
		}
	}

	m_abilityProgress->SetBgColor( Color( 0, 0, 0, 0 ) );

}
