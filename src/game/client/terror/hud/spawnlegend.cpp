// Copyright 2007 Turtle Rock Studios, Inc.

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
#include <vgui_controls/richtext.h>
#include "iconpanel.h"
#include "clientterrorplayer.h"
#include "fmtstr.h"
#include <vgui/ivgui.h>
#include "zombiecolors.h"
#include "terrorpanels.h"
#include "bindpanel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


extern ConVar gameui_ingame_menu_active;


//--------------------------------------------------------------------------------------------------------
class CHudGhostPanel : public CHudElement, public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudGhostPanel, vgui::EditablePanel );

public:

	CHudGhostPanel( const char *pElementName );

	virtual void PerformLayout( void );
	virtual bool ShouldDraw( void );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnTick( void );
	virtual void OnCommand( const char *command );
	virtual void LevelInit( void );
	virtual void OnScreenSizeChanged( int iOldWide, int iOldTall );

private:
	void InitPanelPointers( void );

private:
	CIconPanel	*m_pClassImage;
	vgui::Label	*m_pClassName ;
	vgui::Label	*m_pSelectSpawn;
	vgui::Label	*m_pReady;
	vgui::Label	*m_pInfo;
	vgui::Panel	*m_pBackground;
	CBindPanel	*m_pSpawnBind;
	vgui::Label *m_pSpawnLabel;

	vgui::PHandle m_hHunterPanel;
	vgui::PHandle m_hSpitterPanel;
	vgui::PHandle m_hJockeyPanel;
	vgui::PHandle m_hChargerPanel;
	vgui::PHandle m_hSmokerPanel;
	vgui::PHandle m_hBoomerPanel;
	vgui::PHandle m_hSpawnModePanel;
	vgui::PHandle m_hScoreboard;
	vgui::PHandle m_hVersusScores;
	vgui::PHandle m_hVersusResults;
	vgui::PHandle m_hZombiePanel;
	vgui::PHandle m_hVotePanel;
	vgui::PHandle m_hTeamMenu;
	vgui::PHandle m_hScavengeScores;

	int m_priorSpawnState; // to detect when spawn state bits change
	int	m_iCurrentWarning;
	int	m_iCurrentClass;

	CPanelAnimationVar( Color, m_clrWhite, "WhiteText", "FgColor" );
	CPanelAnimationVar( Color, m_clrRed, "RedText", "FgColor" );
	CPanelAnimationVarAliasType( int, m_iPadding, "padding", "4", "proportional_int" );
};

//--------------------------------------------------------------------------------------------------------
DECLARE_HUDELEMENT_DEPTH( CHudGhostPanel, 51 )

//--------------------------------------------------------------------------------------------------------
CHudGhostPanel::CHudGhostPanel( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HudGhostPanel" ) 
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );
	SetHiddenBits( HIDEHUD_MISCSTATUS );

	m_pClassImage = new CIconPanel( this, "ClassImage" );
	m_pClassName = new vgui::Label( this, "ClassName", "" );
	m_pSelectSpawn = new vgui::Label( this, "SelectSpawn", "" );
	m_pReady = new vgui::Label( this, "Ready", "" );
	m_pInfo = new vgui::Label( this, "Info", "" );
	m_pBackground = new vgui::Panel( this, "Background" );
	m_pSpawnLabel = new vgui::Label( this, "SpawnLabel", "" );
	m_pSpawnBind = new CBindPanel( this, "SpawnBind" );

	if ( m_pSpawnBind )
	{
		m_pSpawnBind->AddActionSignalTarget( this );
	}

	vgui::ivgui()->AddTickSignal( GetVPanel() );

	m_hHunterPanel = NULL;
	m_hSpitterPanel = NULL;
	m_hJockeyPanel = NULL;
	m_hChargerPanel = NULL;
	m_hSmokerPanel = NULL;
	m_hBoomerPanel = NULL;
	m_hSpawnModePanel = NULL;
	m_hScoreboard = NULL;
	m_hZombiePanel = NULL;
	m_hVotePanel = NULL;
	m_hTeamMenu = NULL;
	m_hVersusScores = NULL;
	m_hVersusResults = NULL;
	m_hScavengeScores = NULL;

	LevelInit();

	SetDialogVariable( "classname", "" );
	SetDialogVariable( "ready", "" );
	SetDialogVariable( "info", "" );
}

//--------------------------------------------------------------------------------------------------------
void CHudGhostPanel::PerformLayout( void )
{
	BaseClass::PerformLayout();

	if ( m_pSpawnBind )
	{
		m_pSpawnBind->InvalidateLayout( true );

		// move text to the right of the bind panel
		if ( m_pSpawnLabel )
		{
			int bx, by;
			m_pSpawnBind->GetPos( bx, by );

			int iTextLeft = bx + m_pSpawnBind->GetWide() + m_iPadding;
			int tx, ty;
			m_pSpawnLabel->GetPos( tx, ty );
			m_pSpawnLabel->SetBounds( iTextLeft, by, GetWide() - iTextLeft, m_pSpawnBind->GetTall() );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudGhostPanel::OnScreenSizeChanged( int iOldWide, int iOldTall )
{
	m_hHunterPanel = NULL;
	m_hSpitterPanel = NULL;
	m_hJockeyPanel = NULL;
	m_hChargerPanel = NULL;
	m_hSmokerPanel = NULL;
	m_hBoomerPanel = NULL;
	m_hSpawnModePanel = NULL;
	m_hScoreboard = NULL;
	m_hZombiePanel = NULL;
	m_hVotePanel = NULL;
	m_hTeamMenu = NULL;
	m_hVersusScores = NULL;
	m_hVersusResults = NULL;
	m_hScavengeScores = NULL;
}

//--------------------------------------------------------------------------------------------------------
void CHudGhostPanel::InitPanelPointers( void )
{
	if ( !m_hHunterPanel.Get() )
	{
		m_hHunterPanel = GetClientMode()->GetViewport()->FindChildByName( PANEL_SPAWNHUNTER );
	}

	if ( !m_hSpitterPanel.Get() )
	{
		m_hSpitterPanel = GetClientMode()->GetViewport()->FindChildByName( PANEL_SPAWNSPITTER );
	}

	if ( !m_hJockeyPanel.Get() )
	{
		m_hJockeyPanel = GetClientMode()->GetViewport()->FindChildByName( PANEL_SPAWNJOCKEY );
	}

	if ( !m_hChargerPanel.Get() )
	{
		m_hChargerPanel = GetClientMode()->GetViewport()->FindChildByName( PANEL_SPAWNCHARGER );
	}

	if ( !m_hSmokerPanel.Get() )
	{
		m_hSmokerPanel = GetClientMode()->GetViewport()->FindChildByName( PANEL_SPAWNSMOKER );
	}

	if ( !m_hBoomerPanel.Get() )
	{
		m_hBoomerPanel = GetClientMode()->GetViewport()->FindChildByName( PANEL_SPAWNBOOMER );
	}

	if ( !m_hSpawnModePanel.Get() )
	{
		m_hSpawnModePanel = GetClientMode()->GetViewport()->FindChildByName( PANEL_SPAWNMODE );
	}

	if ( !m_hScoreboard.Get() )
	{
		m_hScoreboard = GetFullscreenClientMode()->GetViewport()->FindChildByName( PANEL_SCOREBOARD );
	}

	if ( !m_hVersusScores.Get() )
	{
		m_hVersusScores = GetFullscreenClientMode()->GetViewport()->FindChildByName( PANEL_FULLSCREEN_VS_SCORES );
	}

	if ( !m_hVersusResults.Get() )
	{
		m_hVersusResults = GetFullscreenClientMode()->GetViewport()->FindChildByName( PANEL_FULLSCREEN_VS_RESULTS );
	}

	if ( !m_hScavengeScores.Get() )
	{
		m_hScavengeScores = GetFullscreenClientMode()->GetViewport()->FindChildByName( PANEL_FULLSCREEN_SCAVENGE_SCORES );
	}

	if ( !m_hZombiePanel.Get() )
	{
		m_hZombiePanel = GetClientMode()->GetViewport()->FindChildByName( "HudZombiePanel" );
	}

	if ( !m_hVotePanel.Get() )
	{
		m_hVotePanel = GetClientMode()->GetViewport()->FindChildByName( "CHudVote" );
	}

	if ( !m_hTeamMenu.Get() )
	{
		m_hTeamMenu = GetClientMode()->GetViewport()->FindChildByName( PANEL_TEAM );
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudGhostPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/HudGhostPanel.res" );

	LevelInit();

	if ( m_pClassName )
	{
		m_pClassName->SetFgColor( m_clrWhite );
	}

	if ( m_pSelectSpawn )
	{
		m_pSelectSpawn->SetFgColor( m_clrWhite );
	}

	if ( m_pSpawnBind )
	{
		ASSERT_LOCAL_PLAYER_RESOLVABLE();
		m_pSpawnBind->SetBind( "+attack", GET_ACTIVE_SPLITSCREEN_SLOT() );
	}
}

//--------------------------------------------------------------------------------------------------------
bool CHudGhostPanel::ShouldDraw( void )
{
	ACTIVE_SPLITSCREEN_PLAYER_GUARD_VGUI( GetSplitScreenPlayerSlot() );

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer || !localPlayer->IsGhost() )
		return false;

	InitPanelPointers();

	if ( m_hHunterPanel.Get() && m_hHunterPanel->IsVisible() )
		return false;

	if ( m_hSpitterPanel.Get() && m_hSpitterPanel->IsVisible() )
		return false;

	if ( m_hJockeyPanel.Get() && m_hJockeyPanel->IsVisible() )
		return false;

	if ( m_hChargerPanel.Get() && m_hChargerPanel->IsVisible() )
		return false;

	if ( m_hSmokerPanel.Get() && m_hSmokerPanel->IsVisible() )
		return false;

	if ( m_hBoomerPanel.Get() && m_hBoomerPanel->IsVisible() )
		return false;

	if ( m_hSpawnModePanel.Get() && m_hSpawnModePanel->IsVisible() )
		return false;

	if ( m_hScoreboard.Get() && m_hScoreboard->IsVisible() )
		return false;

	if ( m_hVersusScores.Get() && m_hVersusScores->IsVisible() )
		return false;

	if ( m_hVersusResults.Get() && m_hVersusResults->IsVisible() )
		return false;

	if ( m_hZombiePanel.Get() && m_hZombiePanel->IsVisible() )
		return false;

	if ( m_hVotePanel.Get() && m_hZombiePanel->IsVisible() )
		return false;

	if ( m_hTeamMenu.Get() && m_hTeamMenu->IsVisible() )
		return false;

	if ( m_hScavengeScores.Get() && m_hScavengeScores->IsVisible() )
		return false;

	if ( gameui_ingame_menu_active.GetBool() )
		return false;

	return CHudElement::ShouldDraw();
}

//--------------------------------------------------------------------------------------------------------
void CHudGhostPanel::LevelInit( void )
{
	m_priorSpawnState = -1; // reset this value
	m_iCurrentWarning = -1; // reset this value
	m_iCurrentClass = -1; // reset this value
}

//--------------------------------------------------------------------------------------------------------
void CHudGhostPanel::OnTick( void )
{
	ACTIVE_SPLITSCREEN_PLAYER_GUARD_VGUI( GetSplitScreenPlayerSlot() );

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer )
		return;

 	if ( !ShouldDraw() )
		return;

	int iLocalPlayerClass = localPlayer->GetClass();

	if ( m_iCurrentClass != iLocalPlayerClass )
	{
		const char *pszClass = "#L4D_spawn_select_mode_BOOMER";
		const char *pszImage = "tip_boomer";

		switch ( iLocalPlayerClass )
		{
		case ZOMBIE_HUNTER:
			pszClass = "#L4D_spawn_select_mode_class_HUNTER";
			pszImage = "tip_hunter";
			break;
		case ZOMBIE_SPITTER:
			pszClass = "#L4D_spawn_select_mode_class_SPITTER";
			pszImage = "tip_spitter";
			break;
		case ZOMBIE_JOCKEY:
			pszClass = "#L4D_spawn_select_mode_class_JOCKEY";
			pszImage = "tip_jockey";
			break;
		case ZOMBIE_CHARGER:
			pszClass = "#L4D_spawn_select_mode_class_CHARGER";
			pszImage = "tip_charger";
			break;
		case ZOMBIE_SMOKER:
			pszClass = "#L4D_spawn_select_mode_class_SMOKER";		
			pszImage = "tip_smoker";
			break;
		case ZOMBIE_TANK: // CAB: Mutation19 (Taaannnk Run!) allows player's to spawn directly as a tank
			pszClass = "#L4D_pz_spawn_btn_tank";		
			pszImage = "tip_tank";
			break;
		case ZOMBIE_BOOMER:
		default:
			pszClass = "#L4D_spawn_select_mode_class_BOOMER";
			pszImage = "tip_boomer";
			break;
		}

		SetDialogVariable( "classname", g_pVGuiLocalize->Find( pszClass ) );

		if ( m_pClassImage )
		{
			m_pClassImage->SetIcon( pszImage );
		}

		m_iCurrentClass = iLocalPlayerClass;
	}

	int spawnState = localPlayer->GetGhostSpawnState();
	int currentTime = localPlayer->GetGhostSpawnClockCurrentDelay();

	if ( m_priorSpawnState == spawnState )
		return;

	if ( spawnState == GHOST_SPAWN_VALID && currentTime <= 0 )
	{
		if ( m_pReady )
		{
			m_pReady->SetFgColor( m_clrWhite );
		}

		if ( m_pInfo )
		{
			m_pInfo->SetFgColor( m_clrWhite );
		}

		m_pSpawnBind->SetVisible( true );
		m_pSpawnLabel->SetVisible( true );

		SetDialogVariable( "ready", g_pVGuiLocalize->Find( "#L4D_Zombie_UI_Action" ) );
		SetDialogVariable( "info", "" );

		// play alert sound effect when this message is first shown
		localPlayer->EmitSound( "PZ.Hud.Action" );

		m_iCurrentWarning = -1; // reset this value
	}
	else
	{
		bool bNewWarning = false;
		const char *pszReady = "";
		const char *pszInfo = "";

		m_pSpawnBind->SetVisible( false );
		m_pSpawnLabel->SetVisible( false );

		if ( spawnState & GHOST_SPAWN_RESTRICTED_AREA )
		{
			pszReady = "#L4D_Zombie_UI_BadPlace";
			pszInfo = "#L4D_spawn_select_mode_restricted_area";
			bNewWarning = m_iCurrentWarning != GHOST_SPAWN_RESTRICTED_AREA;
			m_iCurrentWarning = GHOST_SPAWN_RESTRICTED_AREA;
		}
		else if ( spawnState & GHOST_SPAWN_INSIDE_ENTITY )
		{
			pszReady = "#L4D_Zombie_UI_BadPlace";
			pszInfo = "#L4D_spawn_select_mode_inside_entity";
			bNewWarning = m_iCurrentWarning != GHOST_SPAWN_INSIDE_ENTITY;
			m_iCurrentWarning = GHOST_SPAWN_INSIDE_ENTITY;
		}
		else if ( spawnState & GHOST_SPAWN_TOO_CLOSE )
		{
			pszReady = "#L4D_Zombie_UI_BadPlace";
			pszInfo = "#L4D_spawn_select_mode_too_close";
			bNewWarning = m_iCurrentWarning != GHOST_SPAWN_TOO_CLOSE;
			m_iCurrentWarning = GHOST_SPAWN_TOO_CLOSE;
		}
		else if ( spawnState & GHOST_SPAWN_IN_SIGHT )
		{
			pszReady = "#L4D_Zombie_UI_BadPlace";
			pszInfo = "#L4D_spawn_select_mode_in_sight";
			bNewWarning = m_iCurrentWarning != GHOST_SPAWN_IN_SIGHT;
			m_iCurrentWarning = GHOST_SPAWN_IN_SIGHT;
		}
		else if ( spawnState & GHOST_SPAWN_PAUSED_DEBUGGING )
		{
			pszReady = "#L4D_Zombie_UI_Spawn_Disabled";
			m_iCurrentWarning = -1; // reset this value
		}
		else if ( spawnState & GHOST_SPAWN_PAUSED_COOLDOWN )
		{
			pszReady = "#L4D_Zombie_UI_Director_TimeOut";
			m_iCurrentWarning = -1; // reset this value
		}
		else if ( spawnState & GHOST_SPAWN_PAUSED_IN_START_AREA )
		{
			pszReady = "#L4D_Zombie_UI_Wait_For_Safe_Area";
			m_iCurrentWarning = -1; // reset this value
		}
		else if ( spawnState & GHOST_SPAWN_PAUSED_IN_FINALE_AREA )
		{
			pszReady = "#L4D_Zombie_UI_Wait_For_Finale";
			m_iCurrentWarning = -1; // reset this value
		}
		else if ( spawnState & GHOST_SPAWN_PAUSED_IN_TANK_BATTLE )
		{
			pszReady = "#L4D_Zombie_UI_Wait_For_Tank";
			m_iCurrentWarning = -1; // reset this value
		}
		else if ( spawnState & GHOST_SPAWN_PAUSED_MISSION_OVER )
		{
			pszReady = "#L4D_Zombie_UI_Survivor_Escaped";
			m_iCurrentWarning = -1; // reset this value
		}
		else if ( spawnState & GHOST_SPAWN_PAUSED_FINALE_BETWEEN_WAVES )
		{
			pszReady = "#L4D_Zombie_UI_Wait_For_Stampede";
			m_iCurrentWarning = -1; // reset this value
		}

		if ( m_pReady )
		{
			m_pReady->SetFgColor( m_clrRed );
		}

		if ( m_pInfo  )
		{
			m_pInfo->SetFgColor( m_clrRed );
		}

		SetDialogVariable( "ready", g_pVGuiLocalize->Find( pszReady ) );
		SetDialogVariable( "info", g_pVGuiLocalize->Find( pszInfo ) );
				
		if ( bNewWarning )
		{
			// a new warning has occurred
			localPlayer->EmitSound( "PZ.Hud.BadPlace" );
		}
	}

	m_priorSpawnState = spawnState;
}

//-----------------------------------------------------------------------------------------------------------------------------
void CHudGhostPanel::OnCommand( const char *command )
{
	CEG_PROTECT_VIRTUAL( CHudGhostPanel_OnCommand );

	BaseClass::OnCommand( command );

	if( !Q_stricmp( "KeyChanged", command ) )
	{
		InvalidateLayout();
	}
}