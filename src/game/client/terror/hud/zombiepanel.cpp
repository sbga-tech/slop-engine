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
#include "iconpanel.h"
#include <vgui/ischeme.h>
#include <vgui/isurface.h>
#include <vgui/ilocalize.h>
#include <keyvalues.h>
#include <vgui_controls/animationcontroller.h>
#include <vgui_controls/editablepanel.h>
#include <vgui_controls/label.h>
#include <vgui_controls/richtext.h>
#include "terror/zombiecolors.h"
#include "c_cs_playerresource.h"
#include "buy_presets/buy_presets.h"
#include "terrorshared.h"
#include "vgui/ivgui.h"
#include "bot/shared_util.h"
#include "engine/ienginesound.h"
#include "fmtstr.h"
#include "bindpanel.h"
#include "terrorpanels.h"
#include "pzendgamepanel.h"

#include "terrorgamerules.h"
#include "clientterrorplayer.h"
#include "clientterrorplayerresource.h"

#include "vgui/ilocalize.h"

extern vgui::ILocalize *g_pVGuiLocalize;
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------------------------
class CHudZombiePanel : public vgui::EditablePanel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudZombiePanel, vgui::EditablePanel );

public:
	CHudZombiePanel( const char *pElementName );
	virtual bool ShouldDraw( void );
	virtual void OnTick( void );
	virtual void Init( void );
	virtual void PerformLayout();
	virtual void OnCommand( const char *command );
	virtual void OnScreenSizeChanged( int iOldWide, int iOldTall );

protected:
	virtual void ApplySchemeSettings(vgui::IScheme *scheme);

	bool ShouldDrawTankPanel( C_TerrorPlayer *pPlayer );
	bool ShouldDrawTooFarPanel( C_TerrorPlayer *pPlayer );
	void UpdateTankPanel();
	void UpdateTooFarPanel();

private:
	void InitPanelPointers( void );

	ZombieClassType m_takeoverZombieClass;
	vgui::EditablePanel *m_pTooFarPanel;
	vgui::EditablePanel *m_pTankPanel;
	CBindPanel *m_pBindPanel;
	vgui::Label *m_pTooFarText;
	int m_iPreviousTankPlayer;

	vgui::PHandle m_hScoreboard;
	vgui::PHandle m_hFullscreenScores;
	vgui::PHandle m_hVersusResults;
	vgui::PHandle m_hScavengeScores;
	vgui::PHandle m_hTeamMenu;

	CPanelAnimationVarAliasType( int, m_iPadding, "padding", "4", "proportional_int" );
};

extern ConVar tank_raffle_debug;
ConVar debug_zombie_panel( "debug_zombie_panel", "0", FCVAR_CHEAT, "-1 = Too Far 1 = Tank 2 = Someone else tank" );

//-----------------------------------------------------------------------------------------------------------------------------
CHudZombiePanel::CHudZombiePanel( const char *pElementName ) : CHudElement(pElementName), BaseClass(NULL, "HudZombiePanel")
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	SetHiddenBits( HIDEHUD_MISCSTATUS );

	m_pTankPanel = new vgui::EditablePanel( this, "TankTakeover" );
	m_pTooFarPanel = new vgui::EditablePanel( this, "TooFarFromSurvivors" );
	m_iPreviousTankPlayer = -1;

	m_pTankPanel->SetDialogVariable( "tanktitle", "" );
	m_pTankPanel->SetDialogVariable( "tanktext", "" );

	// create panel to show the key bound to move PZs closer
	m_pBindPanel = new CBindPanel( m_pTooFarPanel, "UseBind" );
	m_pBindPanel->AddActionSignalTarget( this );
	m_pTooFarText = NULL;

	m_takeoverZombieClass = NUM_ZOMBIE_CLASSES;
}

//-----------------------------------------------------------------------------------------------------------------------------
void CHudZombiePanel::ApplySchemeSettings( vgui::IScheme *scheme )
{
	LoadControlSettings( "resource/UI/ZombiePanel.res" );

	BaseClass::ApplySchemeSettings(scheme);

	CIconPanel* pSurvivorsIcon = dynamic_cast< CIconPanel* >( FindChildByName( "SurvivorsImage", true ) );
	if ( pSurvivorsIcon )
	{
		pSurvivorsIcon->SetIcon( "tip_crouch" );
	}
	m_pTooFarText = dynamic_cast< vgui::Label* >( FindChildByName( "TooFarText", true ) );
	if ( m_pBindPanel )
	{
		ASSERT_LOCAL_PLAYER_RESOLVABLE();
		m_pBindPanel->SetBind( "+use", GET_ACTIVE_SPLITSCREEN_SLOT() );
	}
}

//-----------------------------------------------------------------------------------------------------------------------------
void CHudZombiePanel::PerformLayout()
{
	BaseClass::PerformLayout();

	if ( m_pBindPanel )
	{
		m_pBindPanel->InvalidateLayout( true );

	}
}

//-----------------------------------------------------------------------------------------------------------------------------
void CHudZombiePanel::Init( void )
{
	// Make sure we get ticked...
	vgui::ivgui()->AddTickSignal( GetVPanel(), 50 );
}


//-----------------------------------------------------------------------------------------------------------------------------
bool CHudZombiePanel::ShouldDraw( void )
{
	m_takeoverZombieClass = NUM_ZOMBIE_CLASSES;

	if ( debug_zombie_panel.GetInt() != 0 )
		return true;

	InitPanelPointers();

	if ( m_hFullscreenScores.Get() && m_hFullscreenScores->IsVisible() )
		return false;

	if ( m_hVersusResults.Get() && m_hVersusResults->IsVisible() )
		return false;

	if ( m_hTeamMenu.Get() && m_hTeamMenu->IsVisible() )
		return false;

	if ( g_pPZEndGamePanel && g_pPZEndGamePanel->IsVisible() )
		return false;

	C_TerrorPlayer *pPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( pPlayer )
	{
		if ( pPlayer->GetTeamNumber() != TEAM_ZOMBIE )
			return false;

		if ( ShouldDrawTooFarPanel( pPlayer ) )
		{
			return CHudElement::ShouldDraw();
		}

		if ( ShouldDrawTankPanel( pPlayer ) )
		{
			return CHudElement::ShouldDraw();
		}

		// HACK - Show ourselves without our children when the scoreboard is up, to prevent a flicker conflict with the SpawnLegend
		if ( m_hScoreboard.Get() && m_hScoreboard->IsVisible() )
		{
			return CHudElement::ShouldDraw();
		}
	}

	return false;
}

bool CHudZombiePanel::ShouldDrawTankPanel( C_TerrorPlayer *pPlayer )
{
	if ( !pPlayer || pPlayer->GetTeamNumber() != TEAM_ZOMBIE )
		return false;

	C_TerrorPlayerResource *playerResource = TerrorPlayerResource();
	if ( !playerResource )
		return false;

	if ( m_hScoreboard.Get() && m_hScoreboard->IsVisible() )
		return false;

	if ( debug_zombie_panel.GetInt() > 0 )
		return true;

	return playerResource && playerResource->GetTankLotteryActive( GetLocalPlayerIndex() )							// tank lottery?
			&& playerResource->GetPendingTankPlayerIndex() != 0														// has the tank been picked?
			&& ( playerResource->GetPendingTankPlayerIndex() == GetLocalPlayerIndex() || !pPlayer->IsGhost() );		// don't show the tank panel when we're in ghost mode unless we've been picked
}

bool CHudZombiePanel::ShouldDrawTooFarPanel( C_TerrorPlayer *pPlayer )
{
	if ( !pPlayer || pPlayer->GetTeamNumber() != TEAM_ZOMBIE )
		return false;
	
	if ( m_pTankPanel->IsVisible() )
		return false;

	if ( m_hScoreboard.Get() && m_hScoreboard->IsVisible() )
		return false;

	if ( CTerrorGameRules::IsScavengeMode() )
		return false;

	if ( debug_zombie_panel.GetInt() < 0 )
		return true;

	// Brock H. - TRS - 07/22/09
	// Show this if the player is a ghost and has jumped into deep water
	// There's a lot in the river campaign, and some playtesters would try to find a way to climb out....
	if ( pPlayer->IsGhost() && pPlayer->GetWaterLevel() >= WL_Eyes && !(pPlayer->GetFlags() & FL_ONGROUND) )
	{
		if ( C_TerrorGameRules::IsRiverCampaign() )
		{
			return true;
		}
	}

	return pPlayer->IsAbleToBeRelocated() && pPlayer->IsAlive();
}

//-----------------------------------------------------------------------------------------------------------------------------
void CHudZombiePanel::OnTick( void )
{
	ACTIVE_SPLITSCREEN_PLAYER_GUARD_VGUI( GetSplitScreenPlayerSlot() );

	UpdateTankPanel();
	UpdateTooFarPanel();
}

//-----------------------------------------------------------------------------------------------------------------------------
void CHudZombiePanel::UpdateTankPanel( void )
{
	C_TerrorPlayer *pPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	C_TerrorPlayerResource *playerResource = TerrorPlayerResource();
	if ( IsVisible() && ShouldDrawTankPanel( pPlayer ) )  
	{
		m_pTankPanel->SetVisible( true );

		if ( m_iPreviousTankPlayer != playerResource->GetPendingTankPlayerIndex() )
		{
			if( GetLocalPlayerIndex() == playerResource->GetPendingTankPlayerIndex() || debug_zombie_panel.GetInt() == 1 )
			{
				m_pTankPanel->SetDialogVariable( "tanktitle", g_pVGuiLocalize->Find( "#L4D_tank_take_control" ) );
				m_pTankPanel->SetDialogVariable( "tanktext", g_pVGuiLocalize->Find( "#L4D_tank_take_control_tip" ) );
			}
			else
			{	
				m_pTankPanel->SetDialogVariable( "tanktitle", g_pVGuiLocalize->Find( "#L4D_tank_awoken" ) );
				wchar_t wszTankPlayer[128];
				wchar_t wszPlayerName[MAX_PLAYER_NAME_LENGTH];
				g_pVGuiLocalize->ConvertANSIToUnicode( playerResource->GetPlayerName( playerResource->GetPendingTankPlayerIndex() ), wszPlayerName, sizeof(wszPlayerName) );
				g_pVGuiLocalize->ConstructString( wszTankPlayer, sizeof( wszTankPlayer ), g_pVGuiLocalize->Find( "#L4D_tank_is_becoming" ), 1, wszPlayerName );
				m_pTankPanel->SetDialogVariable( "tanktext", wszTankPlayer );
			}
			m_iPreviousTankPlayer = playerResource->GetPendingTankPlayerIndex();
		}
	}
	else
	{
		m_pTankPanel->SetVisible( false );
		m_iPreviousTankPlayer = -1;
	}
}

//-----------------------------------------------------------------------------------------------------------------------------
void CHudZombiePanel::UpdateTooFarPanel( void )
{
	C_TerrorPlayer *pPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( IsVisible() && ShouldDrawTooFarPanel( pPlayer ) )
	{
		if ( !m_pTooFarPanel->IsVisible() )
		{
			m_pTooFarPanel->SetVisible( true );

			// update the icon to show our class
			CIconPanel* pSurvivorsIcon = dynamic_cast< CIconPanel* >( FindChildByName( "SurvivorsImage", true ) );
			if ( pSurvivorsIcon )
			{
				switch( pPlayer->GetClass() )
				{
				case ZOMBIE_TANK:
					pSurvivorsIcon->SetIcon( "tip_tank_incap" );
					break;
				case ZOMBIE_BOOMER:
					pSurvivorsIcon->SetIcon( "tip_boomer" );
					break;
				case ZOMBIE_SMOKER:
					pSurvivorsIcon->SetIcon( "tip_smoker" );
					break;
				case ZOMBIE_HUNTER:
					pSurvivorsIcon->SetIcon( "tip_hunter" );
					break;
				case ZOMBIE_JOCKEY:
					pSurvivorsIcon->SetIcon( "tip_jockey" );
					break;
				case ZOMBIE_SPITTER:
					pSurvivorsIcon->SetIcon( "tip_spitter" );
					break;
				case ZOMBIE_CHARGER:
					pSurvivorsIcon->SetIcon( "tip_charger" );
					break;

				default:
					pSurvivorsIcon->SetIcon( "tip_crouch" );
					break;
				}
			}
		}
	}
	else
	{
		m_pTooFarPanel->SetVisible( false );
	}
}

//-----------------------------------------------------------------------------------------------------------------------------
void CHudZombiePanel::OnCommand( const char *command )
{
	CEG_PROTECT_VIRTUAL( CHudZombiePanel_OnCommand );

	BaseClass::OnCommand( command );

	if( !Q_stricmp( "KeyChanged", command ) )
	{
		InvalidateLayout();
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudZombiePanel::OnScreenSizeChanged( int iOldWide, int iOldTall )
{
	m_hScoreboard = NULL;
	m_hFullscreenScores = NULL;
	m_hVersusResults = NULL;
	m_hTeamMenu = NULL;

	BaseClass::OnScreenSizeChanged( iOldWide, iOldTall );
}

//--------------------------------------------------------------------------------------------------------
void CHudZombiePanel::InitPanelPointers( void )
{
	if ( !m_hScoreboard.Get() )
	{
		m_hScoreboard = GetFullscreenClientMode()->GetViewport()->FindChildByName( PANEL_SCOREBOARD );
	}

	if ( !m_hFullscreenScores.Get() )
	{
		m_hFullscreenScores = GetFullscreenClientMode()->GetViewport()->FindChildByName( PANEL_FULLSCREEN_VS_SCORES );
	}

	if ( !m_hVersusResults.Get() )
	{
		m_hVersusResults = GetFullscreenClientMode()->GetViewport()->FindChildByName( PANEL_FULLSCREEN_VS_RESULTS );
	}

	if ( !m_hScavengeScores.Get() )
	{
		m_hScavengeScores = GetFullscreenClientMode()->GetViewport()->FindChildByName( PANEL_FULLSCREEN_SCAVENGE_SCORES );
	}

	if ( !m_hTeamMenu.Get() )
	{
		m_hTeamMenu = GetClientMode()->GetViewport()->FindChildByName( PANEL_TEAM );
	}
}

//-----------------------------------------------------------------------------------------------------------------------------
DECLARE_HUDELEMENT_DEPTH( CHudZombiePanel, 49 );
