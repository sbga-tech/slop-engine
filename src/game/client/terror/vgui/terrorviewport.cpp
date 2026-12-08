//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"

// VGUI panel includes
#include <vgui_controls/panel.h>
#include <vgui/isurface.h>
#include <keyvalues.h>
#include <vgui/cursor.h>
#include <vgui/ischeme.h>
#include <vgui/ivgui.h>
#include <vgui/ilocalize.h>

// client dll/engine defines
#include "hud.h"
#include <voice_status.h>

// L4D-specific dialogs
#include "cstrikeclassmenu.h"
#include "clientscoreboardterror.h"
#include "terrorteammenu.h"
#include "terror/hud/terrorspectatorgui.h"
#include "terror/hud/radialmenu.h"
#include "readycountdown.h"
#include "vgui/terrortextwindow.h"
#include "takeovermenus.h"
#include "upgrademenu.h"
#include "zombieintropanel.h"
#include "terrormessagebox.h"
#include "versusmodescoreboard.h"
#include "survivalmodescoreboard.h"
#include "scavengemodescoreboard.h"
#include "terrorgamerules.h"
#include "transitionstats.h"
#include "spawnmodemenus.h"

// viewport definitions
#include <baseviewport.h>
#include "terrorviewport.h"

#include "clientterrorplayer.h"
#include "vgui_int.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
CON_COMMAND( chooseteam, "Choose a new team" )
{
	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		GetViewPortInterface()->ShowPanel( PANEL_TEAM, true );
	}
}

//--------------------------------------------------------------------------------------------------------
CON_COMMAND( spawnmodemenu, "Show the Spawn Mode menu" )
{
	if ( developer.GetBool() )
	{
		GetViewPortInterface()->RecreatePanel( PANEL_SPAWNMODE );
	}
	GetViewPortInterface()->ShowPanel( PANEL_SPAWNMODE, true );
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND( spawnhuntermenu, "Show the Spawn Mode menu for hunters" )
{
	if ( developer.GetBool() )
	{
		GetViewPortInterface()->RecreatePanel( PANEL_SPAWNHUNTER );
	}
	GetViewPortInterface()->ShowPanel( PANEL_SPAWNHUNTER, true );
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND( spawnsmokermenu, "Show the Spawn Mode menu for smokers" )
{
	if ( developer.GetBool() )
	{
		GetViewPortInterface()->RecreatePanel( PANEL_SPAWNSMOKER );
	}
	GetViewPortInterface()->ShowPanel( PANEL_SPAWNSMOKER, true );
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND( spawnboomermenu, "Show the Spawn Mode menu for boomers" )
{
	if ( developer.GetBool() )
	{
		GetViewPortInterface()->RecreatePanel( PANEL_SPAWNBOOMER );
	}
	GetViewPortInterface()->ShowPanel( PANEL_SPAWNBOOMER, true );
}

//--------------------------------------------------------------------------------------------------------
CON_COMMAND( spawnjockeymenu, "Show the Spawn Mode menu for jockeys" )
{
	if ( developer.GetBool() )
	{
		GetViewPortInterface()->RecreatePanel( PANEL_SPAWNJOCKEY );
	}
	GetViewPortInterface()->ShowPanel( PANEL_SPAWNJOCKEY, true );
}

//--------------------------------------------------------------------------------------------------------
CON_COMMAND( spawnspittermenu, "Show the Spawn Mode menu for spitters" )
{
	if ( developer.GetBool() )
	{
		GetViewPortInterface()->RecreatePanel( PANEL_SPAWNSPITTER );
	}
	GetViewPortInterface()->ShowPanel( PANEL_SPAWNSPITTER, true );
}

//--------------------------------------------------------------------------------------------------------
CON_COMMAND( spawnchargermenu, "Show the Spawn Mode menu for chargers" )
{
	if ( developer.GetBool() )
	{
		GetViewPortInterface()->RecreatePanel( PANEL_SPAWNCHARGER );
	}
	GetViewPortInterface()->ShowPanel( PANEL_SPAWNCHARGER, true );
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( spec_help, "Show spectator help screen", FCVAR_CLIENTCMD_CAN_EXECUTE)
{
	if ( GetViewPortInterface())
		GetViewPortInterface()->ShowPanel( PANEL_INFO, true );
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( spec_menu, "Activates spectator menu", FCVAR_CLIENTCMD_CAN_EXECUTE)
{
	bool bShowIt = true;

	C_TerrorPlayer *pPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

	if ( pPlayer && !pPlayer->IsObserver() )
		return;

	if ( args.ArgC() == 2 )
	{
		 bShowIt = atoi( args[ 1 ] ) == 1;
	}
	
	if ( GetViewPortInterface())
		GetViewPortInterface()->ShowPanel( PANEL_SPECMENU, bShowIt );
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( togglescores, "Toggles score panel", FCVAR_CLIENTCMD_CAN_EXECUTE )
{
	if ( !GetViewPortInterface())
		return;
	
	IViewPortPanel *scoreboard = GetViewPortInterface()->FindPanelByName( PANEL_SCOREBOARD );

	if ( !scoreboard && GetFullscreenViewPortInterface() )
	{
		scoreboard = GetFullscreenViewPortInterface()->FindPanelByName( PANEL_SCOREBOARD );
	}

	if ( !scoreboard )
		return;

	if ( scoreboard->IsVisible() )
	{
		GetViewPortInterface()->ShowPanel( scoreboard, false );
		GetClientVoiceMgr()->StopSquelchMode();
	}
	else
	{
		GetViewPortInterface()->ShowPanel( scoreboard, true );
	}
}

//--------------------------------------------------------------------------------------------------------
void TerrorViewport::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	GetHud().InitColors( pScheme );

	SetPaintBackgroundEnabled( false );
}


//--------------------------------------------------------------------------------------------------------
IViewPortPanel* TerrorViewport::CreatePanelByName(const char *szPanelName)
{
	MEM_ALLOC_CREDIT();
	IViewPortPanel* newpanel = NULL;

	// overwrite MOD specific panel creation

	if ( Q_strcmp( PANEL_SCOREBOARD, szPanelName ) == 0)
	{
		// fullscreen creates the scoreboard
	}

	else if ( Q_strcmp( PANEL_SPECGUI, szPanelName ) == 0 )
	{
		newpanel = new CTerrorSpectatorGUI( this );	
	}

	else if ( Q_strcmp( PANEL_SPECMENU, szPanelName ) == 0 )
	{
		// Don't create a spectator menu
	}

	else if ( Q_strcmp( PANEL_TEAM, szPanelName ) == 0 )
	{
		newpanel = new CTerrorTeamMenu( this );
	}

	else if ( Q_strcmp( PANEL_TAKEOVER_SURVIVOR_BAR, szPanelName ) == 0 )
	{
		newpanel = new CTakeoverBar( this );
	}

	else if ( Q_strcmp( PANEL_READY_COUNTDOWN, szPanelName ) == 0 )
	{
		newpanel = new CReadyCountdown( this );
	}

	else if ( Q_strcmp( PANEL_INFO, szPanelName ) == 0 )
	{
		newpanel = new CTerrorTextWindow( this );
	}

	else if ( Q_strcmp( PANEL_RADIAL_MENU, szPanelName ) == 0 )
	{
		newpanel = new CRadialMenu( this );
	}

	else if ( Q_strcmp( PANEL_ZOMBIE_INTRO, szPanelName ) == 0 )
	{
		newpanel = new CZombieIntroPanel( this );
	}

	else if ( Q_strcmp( PANEL_MESSAGE_BOX, szPanelName ) == 0 )
	{
		if ( IsPC() )
		{
			newpanel = new CTerrorMessageBox( this, PANEL_MESSAGE_BOX );
		}
	}
	else if ( Q_strcmp( PANEL_INFO_WINDOW, szPanelName ) == 0 )
	{
		newpanel = new CTerrorInfoWindow( this, PANEL_INFO_WINDOW );
	}

	else if ( Q_strcmp( PANEL_FULLSCREEN_VS_SCORES, szPanelName ) == 0 )
	{
		newpanel = new CFullscreenVersusModeScoreboard( this );
	}

	else if ( Q_strcmp( PANEL_FULLSCREEN_VS_RESULTS, szPanelName ) == 0 )
	{
		newpanel = new CFullscreenVersusModeResults( this );
	}

	else if ( Q_strcmp( PANEL_FULLSCREEN_SCAVENGE_SCORES, szPanelName ) == 0 )
	{
		newpanel = new CFullscreenScavengeModeScoreboard( this );
	}

	else if ( Q_strcmp( PANEL_VS_SHUTTING_DOWN, szPanelName ) == 0 )
	{
		newpanel = new CVsModeShutdown( this );
	}

	else if ( Q_strcmp( PANEL_SURVIVAL_SHUTTING_DOWN, szPanelName ) == 0 )
	{
		newpanel = new CSurvivalModeShutdown( this );
	}

	else if ( Q_strcmp( PANEL_FULLSCREEN_SURVIVAL_SCORES, szPanelName ) == 0 )
	{
		newpanel = new CFullscreenSurvivalModeScoreboard( this );
	}
	else if ( Q_strcmp( PANEL_SPAWNMODE_BAR, szPanelName ) == 0 )
	{
		newpanel = new CSpawnModeBar( this );	
	}
	else if ( Q_strcmp( PANEL_SPAWNMODE, szPanelName ) == 0 )
	{
		newpanel = new CSpawnModeMenu( this, PANEL_SPAWNMODE );	
	}
	else if ( Q_strcmp( PANEL_SPAWNHUNTER, szPanelName ) == 0 )
	{
		newpanel = new CSpawnHunterMenu( this, PANEL_SPAWNHUNTER );	
	}
	else if ( Q_strcmp( PANEL_SPAWNCHARGER, szPanelName ) == 0 )
	{
		newpanel = new CSpawnChargerMenu( this, PANEL_SPAWNCHARGER );	
	}
	else if ( Q_strcmp( PANEL_SPAWNSMOKER, szPanelName ) == 0 )
	{
		newpanel = new CSpawnSmokerMenu( this, PANEL_SPAWNSMOKER );	
	}
	else if ( Q_strcmp( PANEL_SPAWNBOOMER, szPanelName ) == 0 )
	{
		newpanel = new CSpawnBoomerMenu( this, PANEL_SPAWNBOOMER );	
	}
	else if ( Q_strcmp( PANEL_SPAWNSPITTER, szPanelName ) == 0 )
	{
		newpanel = new CSpawnSpitterMenu( this, PANEL_SPAWNSPITTER );	
	}
	else if ( Q_strcmp( PANEL_SPAWNJOCKEY, szPanelName ) == 0 )
	{
		newpanel = new CSpawnJockeyMenu( this, PANEL_SPAWNJOCKEY );	
	}
	else
	{
		// create a generic base panel, don't add twice
		newpanel = BaseClass::CreatePanelByName( szPanelName );
	}

	return newpanel; 
}


//--------------------------------------------------------------------------------------------------------
void TerrorViewport::CreateDefaultPanels( void )
{
	if ( !IsConsole() )
	{
		AddNewPanel( CreatePanelByName( PANEL_TEAM ), "PANEL_TEAM" );
	}
	AddNewPanel( CreatePanelByName( PANEL_TAKEOVER_SURVIVOR_BAR ), "PANEL_TAKEOVER_SURVIVOR_BAR" );
	AddNewPanel( CreatePanelByName( PANEL_RADIAL_MENU ), "PANEL_RADIAL_MENU" );
	AddNewPanel( CreatePanelByName( PANEL_SPAWNMODE_BAR ), "PANEL_SPAWNMODE_BAR" );
	AddNewPanel( CreatePanelByName( PANEL_SPAWNMODE ), "PANEL_SPAWNMODE" );
	AddNewPanel( CreatePanelByName( PANEL_SPAWNHUNTER ), "PANEL_SPAWNHUNTER" );
	AddNewPanel( CreatePanelByName( PANEL_SPAWNCHARGER ), "PANEL_SPAWNCHARGER" );
	AddNewPanel( CreatePanelByName( PANEL_SPAWNSMOKER ), "PANEL_SPAWNSMOKER" );
	AddNewPanel( CreatePanelByName( PANEL_SPAWNBOOMER ), "PANEL_SPAWNBOOMER" );
	AddNewPanel( CreatePanelByName( PANEL_SPAWNSPITTER ), "PANEL_SPAWNSPITTER" );
	AddNewPanel( CreatePanelByName( PANEL_SPAWNJOCKEY ), "PANEL_SPAWNJOCKEY" );
	AddNewPanel( CreatePanelByName( PANEL_ZOMBIE_INTRO ), "PANEL_ZOMBIE_INTRO" );
	if ( IsPC() )
	{
		AddNewPanel( CreatePanelByName( PANEL_MESSAGE_BOX ), "PANEL_MESSAGE_BOX" );
	}
	AddNewPanel( CreatePanelByName( PANEL_INFO_WINDOW ), "PANEL_INFO_WINDOW" );

	BaseClass::CreateDefaultPanels();
}

//--------------------------------------------------------------------------------------------------------
void FullscreenTerrorViewport::CreateDefaultPanels( void )
{
	CEG_PROTECT_VIRTUAL( FullscreenTerrorViewport_CreateDefaultPanels );

	AddNewPanel( CreatePanelByName( PANEL_LOBBY ), "PANEL_LOBBY" );
	AddNewPanel( CreatePanelByName( PANEL_READY_COUNTDOWN ), "PANEL_READY_COUNTDOWN" );
	AddNewPanel( CreatePanelByName( PANEL_FULLSCREEN_VS_SCORES ), "PANEL_FULLSCREEN_VS_SCORES" );
	AddNewPanel( CreatePanelByName( PANEL_FULLSCREEN_VS_RESULTS ), "PANEL_FULLSCREEN_VS_RESULTS" );
	AddNewPanel( CreatePanelByName( PANEL_FULLSCREEN_SCAVENGE_SCORES ), "PANEL_FULLSCREEN_SCAVENGE_SCORES" );
	AddNewPanel( CreatePanelByName( PANEL_VS_SHUTTING_DOWN ), "PANEL_VS_SHUTTING_DOWN" );
	AddNewPanel( CreatePanelByName( PANEL_INFO ), "PANEL_INFO" );
	AddNewPanel( CreatePanelByName( PANEL_TRANSITION_STATS ), "PANEL_TRANSITION_STATS" );
	AddNewPanel( CreatePanelByName( PANEL_FULLSCREEN_SURVIVAL_SCORES ), "PANEL_FULLSCREEN_SURVIVAL_SCORES" );
	AddNewPanel( CreatePanelByName( PANEL_SURVIVAL_SHUTTING_DOWN ), "PANEL_SURVIVAL_SHUTTING_DOWN" );

	CBaseViewport::CreateDefaultPanels();
}

void FullscreenTerrorViewport::InitViewportSingletons( void )
{
	SetAsFullscreenViewportInterface();
}

IViewPortPanel* FullscreenTerrorViewport::CreatePanelByName(const char *szPanelName)
{
	CEG_PROTECT_VIRTUAL( FullscreenTerrorViewport_CreatePanelByName );

	IViewPortPanel* newpanel = NULL;

	if ( Q_strcmp( PANEL_SPECGUI, szPanelName ) == 0)
	{
		 // fullscreen doesn't make a specgui
	}
	else if ( Q_strcmp( PANEL_SCOREBOARD, szPanelName ) == 0)
	{
		newpanel = new CTerrorClientScoreBoardDialog( this );
	}
	else if ( Q_strcmp( PANEL_TRANSITION_STATS, szPanelName ) == 0)
	{
		newpanel = new CTransitionStatsPanel( this );
	}
	else
	{
		// create a generic base panel, don't add twice
		newpanel = BaseClass::CreatePanelByName( szPanelName );
	}

	return newpanel; 
}
