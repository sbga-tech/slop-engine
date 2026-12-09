//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "spawnmodemenus.h"
#include <keyvalues.h>
#include "clientterrorplayer.h"
#include "igameuifuncs.h" // for key bindings
#include <vgui_controls/cvartogglecheckbutton.h>
#include "iclientmode.h"
#include "matchmaking/left4dead/imatchext_l4d.h"
#include "matchmaking/imatchframework.h"
#include "matchmaking/mm_helpers.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

extern void AddSubKeyNamed( KeyValues *pKeys, const char *pszName );

#define SPAWN_MENU_MAX_VIEWS	5
#define SPAWN_TIPS_MAX_VIEWS	5

//--------------------------------------------------------------------------------------------------------
extern ConVar gameui_ingame_menu_active;

//--------------------------------------------------------------------------------------------------------
const char *GetPanelForZombieClass( ZombieClassType zombieType )
{
	switch( zombieType )
	{
	case ZOMBIE_NORMAL:		return PANEL_SPAWNMODE;
	case ZOMBIE_SMOKER:		return PANEL_SPAWNSMOKER;
	case ZOMBIE_BOOMER:		return PANEL_SPAWNBOOMER;
	case ZOMBIE_HUNTER:		return PANEL_SPAWNHUNTER;
	case ZOMBIE_SPITTER:	return PANEL_SPAWNSPITTER;
	case ZOMBIE_JOCKEY:		return PANEL_SPAWNJOCKEY;
	case ZOMBIE_CHARGER:	return PANEL_SPAWNCHARGER;
	default:
		return NULL;
	}
}

//--------------------------------------------------------------------------------------------------------
// How many times has the user seen this zombie panel?
int GetSpawnPanelViewCount( IPlayerLocal *pPlayer, ZombieClassType zombieType )
{
	TitleData2 const *pTitleData = ( TitleData2 const * )pPlayer->GetPlayerTitleData( 1 );	

	if ( pTitleData )
	{
		switch( zombieType )
		{
		case ZOMBIE_NORMAL:		return pTitleData->iCountZombiePanelIntro;
		case ZOMBIE_SMOKER:		return pTitleData->iCountZombiePanelSmoker;
		case ZOMBIE_BOOMER:		return pTitleData->iCountZombiePanelBoomer;
		case ZOMBIE_HUNTER:		return pTitleData->iCountZombiePanelHunter;
		case ZOMBIE_SPITTER:	return pTitleData->iCountZombiePanelSpitter;
		case ZOMBIE_JOCKEY:		return pTitleData->iCountZombiePanelJockey;
		case ZOMBIE_CHARGER:	return pTitleData->iCountZombiePanelCharger;
		default:
			break;
		}
	}

	return 0;
}

//--------------------------------------------------------------------------------------------------------
int IncrementSpawnPanelViewCount( IPlayerLocal *pPlayer, ZombieClassType zombieType )
{
	TitleData2 const *pTitleData = ( TitleData2 const * )pPlayer->GetPlayerTitleData( 1 );	

	TitleData2 tdNew;

	if ( pTitleData )
	{
		switch( zombieType )
		{
		case ZOMBIE_NORMAL:
			tdNew.iCountZombiePanelIntro = pTitleData->iCountZombiePanelIntro + 1;
			pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ZOMBIE_PANEL_INTRO" ), &tdNew.iCountZombiePanelIntro, sizeof( tdNew.iCountZombiePanelIntro ) );
			break;
		case ZOMBIE_SMOKER:
			tdNew.iCountZombiePanelSmoker = pTitleData->iCountZombiePanelSmoker + 1;
			pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ZOMBIE_PANEL_SMOKER" ), &tdNew.iCountZombiePanelSmoker, sizeof( tdNew.iCountZombiePanelSmoker ) );
			break;
		case ZOMBIE_BOOMER:
			tdNew.iCountZombiePanelBoomer = pTitleData->iCountZombiePanelBoomer + 1;
			pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ZOMBIE_PANEL_BOOMER" ), &tdNew.iCountZombiePanelBoomer, sizeof( tdNew.iCountZombiePanelBoomer ) );
			break;
		case ZOMBIE_HUNTER:
			tdNew.iCountZombiePanelHunter = pTitleData->iCountZombiePanelHunter + 1;
			pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ZOMBIE_PANEL_HUNTER" ), &tdNew.iCountZombiePanelHunter, sizeof( tdNew.iCountZombiePanelHunter ) );
			break;
		case ZOMBIE_SPITTER:
			tdNew.iCountZombiePanelSpitter = pTitleData->iCountZombiePanelSpitter + 1;
			pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ZOMBIE_PANEL_SPITTER" ), &tdNew.iCountZombiePanelSpitter, sizeof( tdNew.iCountZombiePanelSpitter ) );
			break;
		case ZOMBIE_JOCKEY:
			tdNew.iCountZombiePanelJockey = pTitleData->iCountZombiePanelJockey + 1;
			pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ZOMBIE_PANEL_JOCKEY" ), &tdNew.iCountZombiePanelJockey, sizeof( tdNew.iCountZombiePanelJockey ) );
			break;
		case ZOMBIE_CHARGER:
			tdNew.iCountZombiePanelCharger = pTitleData->iCountZombiePanelCharger + 1;
			pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ZOMBIE_PANEL_CHARGER" ), &tdNew.iCountZombiePanelCharger, sizeof( tdNew.iCountZombiePanelCharger ) );
			break;
		default:
			break;
		}
	}

	return 0;
}

static void ResetSpawnMenuViewCounts()
{
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( iSlot )
	{
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( iSlot );
		if ( !localPlayer )
			continue;

#ifdef _X360
		int iCtrlr = XBX_GetUserId( iSlot );
#else
		int iCtrlr = 0;
#endif

		IPlayerLocal *pPlayer = g_pMatchFramework->GetMatchSystem()->GetPlayerManager()->GetLocalPlayer( iCtrlr );
		if ( !pPlayer )
			continue;

		TitleData2 const *pTitleData = ( TitleData2 const * )pPlayer->GetPlayerTitleData( 1 );	
		if ( !pTitleData )
			continue;

		TitleData2 tdNew;

		tdNew.iCountZombiePanelIntro = 0;
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ZOMBIE_PANEL_INTRO" ), &tdNew.iCountZombiePanelIntro, sizeof( tdNew.iCountZombiePanelIntro ) );

		tdNew.iCountZombiePanelSmoker = 0;
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ZOMBIE_PANEL_SMOKER" ), &tdNew.iCountZombiePanelSmoker, sizeof( tdNew.iCountZombiePanelSmoker ) );

		tdNew.iCountZombiePanelBoomer = 0;
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ZOMBIE_PANEL_BOOMER" ), &tdNew.iCountZombiePanelBoomer, sizeof( tdNew.iCountZombiePanelBoomer ) );

		tdNew.iCountZombiePanelHunter = 0;
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ZOMBIE_PANEL_HUNTER" ), &tdNew.iCountZombiePanelHunter, sizeof( tdNew.iCountZombiePanelHunter ) );

		tdNew.iCountZombiePanelSpitter = 0;
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ZOMBIE_PANEL_SPITTER" ), &tdNew.iCountZombiePanelSpitter, sizeof( tdNew.iCountZombiePanelSpitter ) );

		tdNew.iCountZombiePanelJockey = 0;
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ZOMBIE_PANEL_JOCKEY" ), &tdNew.iCountZombiePanelJockey, sizeof( tdNew.iCountZombiePanelJockey ) );

		tdNew.iCountZombiePanelCharger = 0;
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ZOMBIE_PANEL_CHARGER" ), &tdNew.iCountZombiePanelCharger, sizeof( tdNew.iCountZombiePanelCharger ) );
	}
}

static ConCommand reset_spawnmenu_counts("reset_spawnmenu_counts", ResetSpawnMenuViewCounts );

//--------------------------------------------------------------------------------------------------------
CSpawnBaseMenu::CSpawnBaseMenu( IViewPort *pViewPort, const char *name ) : BaseClass( pViewPort, name )
{
	m_zombieClass = ZOMBIE_HUNTER;

	m_pContinueBind = new CBindPanel( this, "ContinueBind" );
	m_pContinueLabel = new vgui::Label( this, "ContinueLabel", "" );
	m_pBackground = new vgui::Panel( this, "Background" );

	if ( m_pContinueBind )
	{
		m_pContinueBind->AddActionSignalTarget( this );
	}

	SetKeyBoardInputEnabled( false );
	SetMouseInputEnabled( false );

	m_hScoreboard = NULL;
	m_hFullscreenScores = NULL;
	m_hVersusResults = NULL;
	m_hScavengeScores = NULL;
	m_hZombiePanel = NULL;
	m_hVotePanel = NULL;
	m_hTeamMenu = NULL;
}

//--------------------------------------------------------------------------------------------------------
void CSpawnBaseMenu::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	KeyValues *pConditions = NULL;
	if ( engine->IsSplitScreenActive() )
	{
		pConditions = new KeyValues( "conditions" );
		if ( pConditions )
		{
			AddSubKeyNamed( pConditions, "if_split_screen_active" );

			static ConVarRef ss_verticalsplit( "ss_verticalsplit" );

			if ( ss_verticalsplit.IsValid() && ss_verticalsplit.GetBool() )
			{
				AddSubKeyNamed( pConditions, "if_split_screen_vertical" );

				if ( GET_ACTIVE_SPLITSCREEN_SLOT() == 0 )
				{
					AddSubKeyNamed( pConditions, "if_split_screen_left" );
				}
				else
				{
					AddSubKeyNamed( pConditions, "if_split_screen_right" );
				}
			}
			else
			{
				AddSubKeyNamed( pConditions, "if_split_screen_horizontal" );

				if ( GET_ACTIVE_SPLITSCREEN_SLOT() == 0 )
				{
					AddSubKeyNamed( pConditions, "if_split_screen_top" );
				}
				else
				{
					AddSubKeyNamed( pConditions, "if_split_screen_bottom" );
				}
			}
		}	
	}

	LoadControlSettings( GetResFileName(), 0, 0, pConditions );

	if ( pConditions )
	{
		pConditions->deleteThis();
	}
}

//--------------------------------------------------------------------------------------------------------
void CSpawnBaseMenu::PerformLayout( void )
{
	BaseClass::PerformLayout();

	if ( m_pContinueBind && m_pContinueLabel )
	{
		int bx, by, bw, bt;
		m_pContinueBind->InvalidateLayout( true );
		m_pContinueBind->GetBounds( bx, by, bw, bt );

		int tx, ty, tw, tt, cw, ct;
		m_pContinueLabel->GetBounds( tx, ty, tw, tt );
		m_pContinueLabel->GetContentSize( cw, ct );
		if ( cw > tw )
		{
			m_pContinueLabel->SetBounds( tx, tw, cw, tt );
			m_pContinueLabel->InvalidateLayout();
		}

		int startXPos = ( m_pBackground->GetWide() - cw - bw ) / 2;
		if ( startXPos < 0 )
		{
			startXPos = 0;
		}
			
		m_pContinueBind->SetPos( startXPos, by );
		m_pContinueLabel->SetPos( startXPos + bw, ty );
	}
}

//--------------------------------------------------------------------------------------------------------
bool CSpawnBaseMenu::HandleKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding )
{
	if ( IsVisible() && pszCurrentBinding )
	{
		if ( down && FStrEq( pszCurrentBinding, "+attack" ) )
		{
			OnCommand( "close" );
			return 0;
		}
	}

	return 1;
}

//--------------------------------------------------------------------------------------------------------
void CSpawnBaseMenu::OnCommand( const char *command )
{
	CEG_PROTECT_VIRTUAL( CSpawnBaseMenu_OnCommand );

	if( FStrEq( command, "KeyChanged" ) )
	{
		InvalidateLayout();
	}
	else if ( FStrEq( command, "close" ) )
	{
		Close();
	}
	else
	{
		BaseClass::OnCommand( command );
	}
}

//--------------------------------------------------------------------------------------------------------
// returns true if this panel can appear on top of the given panel
bool CSpawnBaseMenu::CanReplace( const char *panelName ) const
{
	if ( FStrEq( panelName, PANEL_TEAM ) )
	{
		return false;
	}

	return true;
}

//--------------------------------------------------------------------------------------------------------
// returns true if this panel can be re-opened after being hidden by another panel
bool CSpawnBaseMenu::CanBeReopened( void ) const
{
	int iMessageContext = vgui::ipanel()->GetMessageContextId( const_cast<CSpawnBaseMenu*>( this )->GetVPanel() );
	ACTIVE_SPLITSCREEN_PLAYER_GUARD( iMessageContext );

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( iMessageContext );
	if ( !localPlayer )
		return false;

	if ( localPlayer->GetTeamNumber() == TEAM_ZOMBIE )
	{
		if ( localPlayer->IsGhost() )
		{
			return true;
		}
	}

	return false;
}

//--------------------------------------------------------------------------------------------------------
void CSpawnBaseMenu::InitPanelPointers( void )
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
void CSpawnBaseMenu::OnThink( void )
{
	int iMessageContext = vgui::ipanel()->GetMessageContextId( GetVPanel() );
	ACTIVE_SPLITSCREEN_PLAYER_GUARD( iMessageContext );

	BaseClass::OnThink();

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( iMessageContext );
	if ( !localPlayer || !localPlayer->IsGhost() || localPlayer->GetTeamNumber() != TEAM_ZOMBIE  )
	{
		Close();
		return;
	}

	InitPanelPointers();

	if ( ( m_hFullscreenScores.Get() && m_hFullscreenScores->IsVisible() ) ||
		 ( m_hVersusResults.Get() && m_hVersusResults->IsVisible() ) ||
		 ( m_hScavengeScores.Get() && m_hScavengeScores->IsVisible() ) ||
		 ( m_hZombiePanel.Get() && m_hZombiePanel->IsVisible() ) ||
		 ( m_hTeamMenu.Get() && m_hTeamMenu->IsVisible() ) )
	{
		Close();
		return;
	}

	if ( ( m_hScoreboard.Get() && m_hScoreboard->IsVisible() ) || localPlayer->GetViewEntity() != NULL )
	{
		SetAlpha( 0 );  // HACK to hide ourselves if the scoreboard is showing
	}
	else
	{
		SetAlpha( 255 );
	}
}

//--------------------------------------------------------------------------------------------------------
void CSpawnBaseMenu::SetVisible( bool state )
{
	SetAlpha( 255 );  // make sure this always gets reset
	BaseClass::SetVisible( state );
}

bool CSpawnBaseMenu::IsVisible( void )
{
	InitPanelPointers();

	if ( m_hVotePanel.Get() && m_hVotePanel->IsVisible() )
	{
		return false;
	}

	if ( gameui_ingame_menu_active.GetBool() )
	{
		return false;
	}

	return BaseClass::IsVisible();
}

//--------------------------------------------------------------------------------------------------------
void CSpawnBaseMenu::ShowPanel( bool bShow )
{
	if ( BaseClass::IsVisible() == bShow )
		return;

	if ( bShow )
	{
		SetVisible( true );
	}
	else
	{
		SetVisible( false );
	}
}

//--------------------------------------------------------------------------------------------------------
CSpawnModeMenu::CSpawnModeMenu( IViewPort *pViewPort, const char *name ) : CSpawnBaseMenu( pViewPort, name )
{
}

//--------------------------------------------------------------------------------------------------------
void CSpawnModeMenu::OnCommand( const char *command )
{
	int iMessageContext = vgui::ipanel()->GetMessageContextId( GetVPanel() );
	ACTIVE_SPLITSCREEN_PLAYER_GUARD( iMessageContext );

	BaseClass::OnCommand( command );

	if ( FStrEq( command, "close" ) )
	{
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( iMessageContext );
		if ( localPlayer && localPlayer->IsGhost() && g_pMatchFramework )
		{
#ifdef _X360
			int iCtrlr = XBX_GetUserId( iMessageContext );
#else
			int iCtrlr = 0;
#endif
			IPlayerLocal *pPlayerLocal = g_pMatchFramework->GetMatchSystem()->GetPlayerManager()->GetLocalPlayer( iCtrlr );
			if ( pPlayerLocal )
			{
				ZombieClassType zombieType = localPlayer->GetClass();

				const char *pszPanelName = GetPanelForZombieClass( zombieType );
				if ( pszPanelName )
				{
					int nViews = GetSpawnPanelViewCount( pPlayerLocal, zombieType );
					if ( nViews < SPAWN_TIPS_MAX_VIEWS )
					{
						IncrementSpawnPanelViewCount( pPlayerLocal, zombieType );
						GetViewPortInterface()->ShowPanel( pszPanelName, true );
					}
				}
			}
		}
	}
}

//--------------------------------------------------------------------------------------------------------
CSpawnHunterMenu::CSpawnHunterMenu( IViewPort *pViewPort, const char *name ) : CSpawnBaseMenu( pViewPort, name )
{
	m_pActionOneBind = new CBindPanel( this, "ActionOneBind" );
	m_pActionOneLabel = new vgui::Label( this, "ActionOneLabel", "" );
	m_pActionTwoBind = new CBindPanel( this, "ActionTwoBind" );
	m_pActionTwoLabel = new vgui::Label( this, "ActionTwoLabel", "" );

	if ( m_pActionOneBind )
	{
		m_pActionOneBind->AddActionSignalTarget( this );
	}

	if ( m_pActionTwoBind )
	{
		m_pActionTwoBind->AddActionSignalTarget( this );
	}
}

//--------------------------------------------------------------------------------------------------------
CSpawnSpitterMenu::CSpawnSpitterMenu( IViewPort *pViewPort, const char *name ) : CSpawnBaseMenu( pViewPort, name )
{
	m_pActionOneBind = new CBindPanel( this, "ActionOneBind" );
	m_pActionOneLabel = new vgui::Label( this, "ActionOneLabel", "" );
	m_pActionTwoBind = new CBindPanel( this, "ActionTwoBind" );
	m_pActionTwoLabel = new vgui::Label( this, "ActionTwoLabel", "" );

	if ( m_pActionOneBind )
	{
		m_pActionOneBind->AddActionSignalTarget( this );
	}

	if ( m_pActionTwoBind )
	{
		m_pActionTwoBind->AddActionSignalTarget( this );
	}
}

//--------------------------------------------------------------------------------------------------------
CSpawnJockeyMenu::CSpawnJockeyMenu( IViewPort *pViewPort, const char *name ) : CSpawnBaseMenu( pViewPort, name )
{
	m_pActionOneBind = new CBindPanel( this, "ActionOneBind" );
	m_pActionOneLabel = new vgui::Label( this, "ActionOneLabel", "" );
	m_pActionTwoBind = new CBindPanel( this, "ActionTwoBind" );
	m_pActionTwoLabel = new vgui::Label( this, "ActionTwoLabel", "" );

	if ( m_pActionOneBind )
	{
		m_pActionOneBind->AddActionSignalTarget( this );
	}

	if ( m_pActionTwoBind )
	{
		m_pActionTwoBind->AddActionSignalTarget( this );
	}
}

//--------------------------------------------------------------------------------------------------------
CSpawnChargerMenu::CSpawnChargerMenu( IViewPort *pViewPort, const char *name ) : CSpawnBaseMenu( pViewPort, name )
{
	m_pActionOneBind = new CBindPanel( this, "ActionOneBind" );
	m_pActionOneLabel = new vgui::Label( this, "ActionOneLabel", "" );
	m_pActionTwoBind = new CBindPanel( this, "ActionTwoBind" );
	m_pActionTwoLabel = new vgui::Label( this, "ActionTwoLabel", "" );

	if ( m_pActionOneBind )
	{
		m_pActionOneBind->AddActionSignalTarget( this );
	}

	if ( m_pActionTwoBind )
	{
		m_pActionTwoBind->AddActionSignalTarget( this );
	}
}

//--------------------------------------------------------------------------------------------------------
CSpawnSmokerMenu::CSpawnSmokerMenu( IViewPort *pViewPort, const char *name ) : CSpawnBaseMenu( pViewPort, name )
{
	m_pActionOneBind = new CBindPanel( this, "ActionOneBind" );
	m_pActionOneLabel = new vgui::Label( this, "ActionOneLabel", "" );
	m_pActionTwoBind = new CBindPanel( this, "ActionTwoBind" );
	m_pActionTwoLabel = new vgui::Label( this, "ActionTwoLabel", "" );

	if ( m_pActionOneBind )
	{
		m_pActionOneBind->AddActionSignalTarget( this );
	}

	if ( m_pActionTwoBind )
	{
		m_pActionTwoBind->AddActionSignalTarget( this );
	}
}

//--------------------------------------------------------------------------------------------------------
CSpawnBoomerMenu::CSpawnBoomerMenu( IViewPort *pViewPort, const char *name ) : CSpawnBaseMenu( pViewPort, name )
{
	m_pActionOneBind = new CBindPanel( this, "ActionOneBind" );
	m_pActionOneLabel = new vgui::Label( this, "ActionOneLabel", "" );
	m_pActionTwoBind = new CBindPanel( this, "ActionTwoBind" );
	m_pActionTwoLabel = new vgui::Label( this, "ActionTwoLabel", "" );

	if ( m_pActionOneBind )
	{
		m_pActionOneBind->AddActionSignalTarget( this );
	}

	if ( m_pActionTwoBind )
	{
		m_pActionTwoBind->AddActionSignalTarget( this );
	}
}
//--------------------------------------------------------------------------------------------------------
CSpawnModeBar::CSpawnModeBar( IViewPort *pViewPort ) : BaseClass( pViewPort, PANEL_SPAWNMODE_BAR )
{
}

//--------------------------------------------------------------------------------------------------------
void CSpawnModeBar::SetData( KeyValues *data )
{
	m_zombieClass = (ZombieClassType)data->GetInt( "zombieClass" );
	if ( m_zombieClass != ZOMBIE_HUNTER && m_zombieClass != ZOMBIE_SMOKER && m_zombieClass != ZOMBIE_BOOMER && m_zombieClass != ZOMBIE_CHARGER && m_zombieClass != ZOMBIE_SPITTER && m_zombieClass !=  ZOMBIE_JOCKEY )
	{
		m_zombieClass = ZOMBIE_HUNTER;
	}
}

//--------------------------------------------------------------------------------------------------------
void CSpawnModeBar::ShowPanel( bool bShow )
{
	if ( BaseClass::IsVisible() == bShow )
		return;

	BaseClass::ShowPanel( bShow );

	if ( bShow )
	{
		int iMessageContext = vgui::ipanel()->GetMessageContextId( GetVPanel() );
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( iMessageContext );

		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( iMessageContext );
		if ( localPlayer && g_pMatchFramework  )
		{
#ifdef _X360
			int iCtrlr = XBX_GetUserId( iMessageContext );
#else
			int iCtrlr = 0;
#endif
			IPlayerLocal *pPlayerLocal = g_pMatchFramework->GetMatchSystem()->GetPlayerManager()->GetLocalPlayer( iCtrlr );
			if ( pPlayerLocal )
			{
				bool bShowIntroPanel = false;

				ZombieClassType zombieClass = ZOMBIE_NORMAL;
				const char *pszPanelName = GetPanelForZombieClass( zombieClass );		// Generic intro panel

				if ( pszPanelName )
				{
					int nViews = GetSpawnPanelViewCount( pPlayerLocal, zombieClass );

					// Show spawn mode dialog if desired, or spawn class
					if ( nViews < SPAWN_MENU_MAX_VIEWS )
					{
						IncrementSpawnPanelViewCount( pPlayerLocal, zombieClass );
						GetViewPortInterface()->ShowPanel( pszPanelName, true );
						bShowIntroPanel = true;
					}
				}

				if ( !bShowIntroPanel )
				{
					pszPanelName = GetPanelForZombieClass( m_zombieClass );
					if ( pszPanelName )
					{
						int nViews = GetSpawnPanelViewCount( pPlayerLocal, m_zombieClass );
						if ( nViews < SPAWN_TIPS_MAX_VIEWS )
						{
							IncrementSpawnPanelViewCount( pPlayerLocal, m_zombieClass );
							GetViewPortInterface()->ShowPanel( pszPanelName, true );
						}
					}	
				}
			}
		}
	}
}
