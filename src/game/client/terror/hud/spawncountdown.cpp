// Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "hud_macros.h"
#include "hud_numericdisplay.h"
#include "iclientmode.h"
#include "c_cs_player.h"
#include "vguimatsurface/imatsystemsurface.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imesh.h"
#include "materialsystem/imaterialvar.h"
#include "c_playerresource.h"
#include "con_nprint.h"

#include <vgui/ischeme.h>
#include <vgui/isurface.h>
#include <vgui/ilocalize.h>
#include <keyvalues.h>
#include <vgui_controls/animationcontroller.h>
#include <vgui_controls/editablepanel.h>
#include <vgui_controls/label.h>
#include "clientterrorplayer.h"
#include "fmtstr.h"
#include <vgui/ivgui.h>
#include "zombiecolors.h"
#include "clientterrorplayerresource.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieGhostDelay;

//--------------------------------------------------------------------------------------------------------
class CHudSpawnCountdown : public vgui::Label, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudSpawnCountdown, vgui::Label );
	CHudSpawnCountdown( const char *pElementName );

	virtual bool ShouldDraw( void );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void LevelInit( void );
	virtual void OnTick( void );

	virtual void PerformLayout( void );

private:

	vgui::Label *m_countdownLabel;
	int m_lastTime;
	bool m_inFinale;

	CountdownTimer m_spawnBeep;
};


//--------------------------------------------------------------------------------------------------------
DECLARE_HUDELEMENT( CHudSpawnCountdown )


//--------------------------------------------------------------------------------------------------------
CHudSpawnCountdown::CHudSpawnCountdown( const char *pElementName ) : CHudElement(pElementName), BaseClass(NULL, "HudSpawnCountdown", "")
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );
	SetHiddenBits( HIDEHUD_MISCSTATUS );
	m_lastTime = -1;

	vgui::ivgui()->AddTickSignal( GetVPanel() );
}


//--------------------------------------------------------------------------------------------------------
void CHudSpawnCountdown::PerformLayout( void )
{
	int x, y, wide, tall;
	GetBounds( x, y, wide, tall );

	int screenWide, screenTall;
	vgui::surface()->GetScreenSize( screenWide, screenTall );

	SetPos( (screenWide - wide) / 2, y );

	BaseClass::PerformLayout();
}


//--------------------------------------------------------------------------------------------------------
void CHudSpawnCountdown::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	SetBgColor( pScheme->GetColor( "TransparentLightBlack", Color( 0, 0, 0, 0 ) ) );
	SetContentAlignment( vgui::Label::a_center );
}


//--------------------------------------------------------------------------------------------------------
void CHudSpawnCountdown::LevelInit( void )
{
	CEG_PROTECT_VIRTUAL( CHudSpawnCountdown_LevelInit );
	m_lastTime = -1;
	m_spawnBeep.Invalidate();
}


//--------------------------------------------------------------------------------------------------------
/**
 * Only draw for dead infected outside the finale
 */
bool CHudSpawnCountdown::ShouldDraw( void )
{
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer )
		return false;

	C_TerrorPlayerResource *playerResource = TerrorPlayerResource();
	if ( !playerResource )
		return false;

	if ( localPlayer->GetTimeUntilBecomingGhost() < 0 && localPlayer->GetDistanceUntilBecomingGhost() < 0 && localPlayer->GetGhostSpawnState() == GHOST_SPAWN_VALID )
		return false;

	return CHudElement::ShouldDraw() && localPlayer->GetTeamNumber() == TEAM_ZOMBIE && !localPlayer->IsAlive();
}


//--------------------------------------------------------------------------------------------------------
void CHudSpawnCountdown::OnTick( void )
{
	if ( !ShouldDraw() )
		return;

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer )
		return;

	C_TerrorPlayerResource *playerResource = TerrorPlayerResource();
	if ( !playerResource )
		return;

	SetFgColor( Color( ZOMBIE_COLOR_NORMAL ) );
	m_spawnBeep.Invalidate();

	int spawnState = localPlayer->GetGhostSpawnState();
	switch ( spawnState )
	{
	case GHOST_SPAWN_VALID:
		break;  // show distance/time remaining
	case GHOST_SPAWN_PAUSED_IN_TANK_BATTLE:
		SetText( "#L4D_Zombie_UI_Wait_For_Tank" );
		return; // deciding on the tank offer
	case GHOST_SPAWN_PAUSED_DEBUGGING:
		SetText( "#L4D_Zombie_UI_Spawn_Disabled" );
		return;
	case GHOST_SPAWN_PAUSED_IN_FINALE_AREA:
		SetText( "#L4D_Zombie_UI_Wait_For_Finale" );
		return;
	case GHOST_SPAWN_PAUSED_FINALE_BETWEEN_WAVES:
		SetText( "#L4D_Zombie_UI_Wait_For_Stampede" );
		return;
	case GHOST_SPAWN_PAUSED_MISSION_OVER:
		SetText( "#L4D_Zombie_UI_Survivor_Escaped" );
		return;
	case GHOST_SPAWN_PAUSED_IN_START_AREA:
		SetText( "#L4D_Zombie_UI_Wait_For_Survivors" );
		return;
	}

	// Show time until ghost for dead PZs
	const int feetLeft = localPlayer->GetDistanceUntilBecomingGhost();
	if ( feetLeft >= 0 )
	{
		SetText( "#L4D_Zombie_UI_Wait_For_Scrimmage" );
		return;
	}

	const int timeLeft = localPlayer->GetTimeUntilBecomingGhost();
	if ( timeLeft > 1 )
	{
		CFmtStrN<80> str;
		SetText( "#L4D_Zombie_UI_Enter_Spawn_Mode" );
		SetText( str.sprintf( " %d ", timeLeft ) );
		SetText( "#L4D_Zombie_UI_Seconds" );
	}
	else if ( timeLeft == 1 )
	{
		SetText( "#L4D_Zombie_UI_Spawn_In_Second" );
	}
	else
	{
		SetText( "#L4D_Zombie_UI_Entering_Spawn" );
	}
}


//--------------------------------------------------------------------------------------------------------
