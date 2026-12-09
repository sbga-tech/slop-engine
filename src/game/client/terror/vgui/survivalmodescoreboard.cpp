//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
//=====================================================================================//

#include "cbase.h"
#include "survivalmodescoreboard.h"
#include "vgui/ilocalize.h"
#include "vgui/isurface.h"
#include "vgui_controls/label.h"
#include "vgui_avatarimage.h"
#include "clientterrorplayerresource.h"
#include "terrorgamerules.h"
#include "statcollection.h"
#include "iconpanel.h"
#include "survivorbot/survivorbotclient.h"
#include "iclientmode.h"
#include "matchmaking/mm_helpers.h"

#ifndef	NO_STEAM
#include	"CegClientWrapper.h"
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

DECLARE_BUILD_FACTORY( CSurvivalModeScoreboard );

// Defined in SurvivalTimer.cpp
void SplitTime( float flTime, int &nMinutes, int &nSeconds, int &nFraction );
// Defined in baseviewport.cpp
void AddSubKeyNamed( KeyValues *pKeys, const char *pszName );

extern ConVar mp_gamemode;

//--------------------------------------------------------------------------------------------------------
CSurvivalModeScoreboard::CSurvivalModeScoreboard( vgui::Panel *parent, const char *panelName ) : BaseClass( parent, panelName )
{
	for ( int i = 0; i < NUM_SURVIVOR_CHARACTERS; ++i )
	{
		m_pSurvivorPanels[i] = new CScoreboardEntry( this, VarArgs( "Survivor%dEntry", i+1 ) );
	}
}

//--------------------------------------------------------------------------------------------------------
CSurvivalModeScoreboard::~CSurvivalModeScoreboard()
{
	for ( int i = 0; i < NUM_SURVIVOR_CHARACTERS; ++i )
	{
		delete m_pSurvivorPanels[i];
	}
}

//--------------------------------------------------------------------------------------------------------
void CSurvivalModeScoreboard::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings( "Resource/UI/SurvivalModeScoreboard.res" );

	BaseClass::ApplySchemeSettings( pScheme );

	// No background
	SetPaintBackgroundType( 0 );
	SetPaintBackgroundEnabled( false );

	Init();
}

//--------------------------------------------------------------------------------------------------------
void CSurvivalModeScoreboard::Init( void )
{
	if ( !TerrorGameRules() || !TerrorPlayerResource() )
		return;

	// Set the team's current time
	int nMinutes, nSeconds, nFraction;
	SplitTime( TerrorGameRules()->GetRoundDuration( TEAM_SURVIVOR ), nMinutes, nSeconds, nFraction );

	char szTime[12];
	Q_snprintf( szTime, sizeof( szTime ), "%02d:%02d.%02d", nMinutes, nSeconds, nFraction );
	SetControlString( "FinalTimeDigits", szTime );

	// Clear them to start
	for ( int i = 0; i < NUM_SURVIVOR_CHARACTERS; ++i )
	{
		m_pSurvivorPanels[i]->SetVisible( true );
		m_pSurvivorPanels[i]->SetHasFocus( false );

		m_pSurvivorPanels[i]->SetPlayerName( "", false );
		m_pSurvivorPanels[i]->SetPlayerIndex( 0 );
		m_pSurvivorPanels[i]->SetPlayerTime( "" );
		m_pSurvivorPanels[i]->SetMedalIcon( "" );
	}

	if ( !Q_stricmp( mp_gamemode.GetString(), "versussurvival" ) )
	{
		SetControlVisible( "FinalTimeDigits", false );
		if ( TerrorGameRules()->GetRoundDuration( TEAM_SURVIVOR ) < TerrorGameRules()->GetTeamBestRoundTime() )
		{
			SetControlString( "FinalTimeLabel", g_pVGuiLocalize->Find( "#L4D360UI_VersusSurvival_SurvivorsDefeated" ) );
		}
		else
		{
			SetControlString( "FinalTimeLabel", g_pVGuiLocalize->Find( "#L4D_Scavenge_TeamFlip" ) );
		}
	}

	// Set each player name, best time, and medal
	int idx = 0;
	for ( int iPlayer = 1; iPlayer <= MAX_PLAYERS; ++iPlayer )
	{
		if ( TerrorPlayerResource()->IsConnected( iPlayer ) && TerrorPlayerResource()->GetTeam( iPlayer ) != TEAM_ZOMBIE )
		{
			C_TerrorPlayer *pPlayer = ToTerrorPlayer( UTIL_PlayerByIndex( iPlayer ) );
			if ( !pPlayer || pPlayer->IsBot() )
				continue;

			float flRecordTime = TerrorPlayerResource()->GetSurvivalRecordTime( iPlayer );
			if ( flRecordTime >= 0 )
			{
				int nMinutes, nSeconds, nFraction;
				SplitTime( flRecordTime, nMinutes, nSeconds, nFraction );
				Q_snprintf( szTime, sizeof( szTime ), "%02d:%02d.%02d", nMinutes, nSeconds, nFraction );

				CScoreboardEntry *pEntry = m_pSurvivorPanels[idx];
				if ( pEntry )
				{
					C_TerrorPlayer *pPlayer = ToTerrorPlayer( UTIL_PlayerByIndex( iPlayer ) );
					bool bWasPresentAtRoundStart = pPlayer && pPlayer->WasPresentAtSurvivalStart();

					pEntry->SetPlayerName( TerrorPlayerResource()->GetPlayerName( iPlayer ), bWasPresentAtRoundStart );
					pEntry->SetPlayerIndex( iPlayer );

					if ( bWasPresentAtRoundStart )
					{
						pEntry->SetPlayerTime( szTime );
						pEntry->SetMedalIcon( TerrorPlayerResource()->GetSurvivalTopMedalIcon( iPlayer ) );
					}
					else
					{
						pEntry->SetPlayerTime( "" );
						pEntry->SetMedalIcon( "" );
					}

					if ( IsX360() && idx == 0 )
					{
						pEntry->SetHasFocus( true );
						m_iSelectedItem = 0;
					}

					++idx;
				}
			}
		}
	}

	// Fill in the number of infected killed
	CStatCollection stats;
	stats.Init( STAT_RANGE_CHECKPOINT, TEAM_SURVIVOR );

	SetControlString( "CommonKillsDigits", VarArgs( "%d", stats.GetStatScore( STAT_MOST_COMMON_INFECTED_KILLED ) ) );
	SetControlString( "HunterKillsDigits", VarArgs( "%d", stats.GetStatScore( STAT_MOST_HUNTERS_KILLED ) ) );
	SetControlString( "SmokerKillsDigits", VarArgs( "%d", stats.GetStatScore( STAT_MOST_SMOKERS_KILLED ) ) );
	SetControlString( "BoomerKillsDigits", VarArgs( "%d", stats.GetStatScore( STAT_MOST_BOOMERS_KILLED ) ) );
	SetControlString( "ChargerKillsDigits", VarArgs( "%d", stats.GetStatScore( STAT_MOST_CHARGERS_KILLED ) ) );
	SetControlString( "JockeyKillsDigits", VarArgs( "%d", stats.GetStatScore( STAT_MOST_JOCKEYS_KILLED ) ) );
	SetControlString( "SpitterKillsDigits", VarArgs( "%d", stats.GetStatScore( STAT_MOST_SPITTERS_KILLED ) ) );
	SetControlString( "TankKillsDigits", VarArgs( "%d", stats.GetStatScore( STAT_MOST_TANKS_KILLED ) ) );
}

#if defined ( _X360 )

//--------------------------------------------------------------------------------------------------------
int	CSurvivalModeScoreboard::HudElementKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding )
{
	if ( !IsVisible() || !down )
		return 1;

	switch( keynum )
	{
	case KEY_XBUTTON_UP:
		{
			bool bMoveDown = false;
			MoveSelection( bMoveDown );			
		}
		return 0;

	case KEY_XBUTTON_DOWN:
		{
			bool bMoveDown = true;
			MoveSelection( bMoveDown );	
		}
		return 0;

	case KEY_XBUTTON_A:	// Show GamerCard for the selected player
		{
			ShowGamerCardForSelectedPlayer();
		}
		return 0;

	default:
		break;
	}

	return 1;
}

//--------------------------------------------------------------------------------------------------------
void CSurvivalModeScoreboard::MoveSelection( bool bMoveDown )
{
	// unselect the current
	if ( m_iSelectedItem >= 0 && m_iSelectedItem < NUM_SURVIVOR_CHARACTERS )
	{
		m_pSurvivorPanels[m_iSelectedItem]->SetHasFocus( false );
	}

	int iNewSelection = m_iSelectedItem;

	do 
	{
		iNewSelection = iNewSelection + ( ( bMoveDown ) ? 1 : -1 );

		if ( iNewSelection < 0 )
		{
			iNewSelection = NUM_SURVIVOR_CHARACTERS - 1;
		}
		else if ( iNewSelection >= NUM_SURVIVOR_CHARACTERS )
		{
			iNewSelection = 0;
		}

		Assert( iNewSelection >= 0 && iNewSelection < NUM_SURVIVOR_CHARACTERS );

	} while ( !m_pSurvivorPanels[iNewSelection]->IsVisible() && iNewSelection != m_iSelectedItem );

	m_iSelectedItem = iNewSelection;

	// select the new one
	if ( m_iSelectedItem >= 0 && m_iSelectedItem < NUM_SURVIVOR_CHARACTERS )
	{
		m_pSurvivorPanels[m_iSelectedItem]->SetHasFocus( true );
	}

	vgui::surface()->PlaySound( "UI/buttonrollover.wav" );
}

//--------------------------------------------------------------------------------------------------------
void CSurvivalModeScoreboard::ShowGamerCardForSelectedPlayer( void )
{
	int iLocalPlayerIndex = 0;

	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( pPlayer )
	{
		iLocalPlayerIndex = pPlayer->entindex();
	}

	int iSelectedPlayer = GetSelectedPlayerIndex();

	if ( !CanViewGamerCard( iSelectedPlayer, iLocalPlayerIndex ) )
	{
		vgui::surface()->PlaySound( "player/suit_denydevice.wav" );
		return;
	}

	if ( iSelectedPlayer > 0 )
	{
		int iRepresentedPlayer = iSelectedPlayer;

		if ( g_PR->IsFakePlayer( iSelectedPlayer ) )
		{
			// see if they're representing a human
			C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( UTIL_PlayerByIndex( iSelectedPlayer ) );
			if ( pBot && !pBot->IsDormant() )
			{
				if ( pBot->HasAHumanSpectator() )
				{
					iRepresentedPlayer = pBot->GetHumanSpectatorEntIndex();
					Assert( iRepresentedPlayer > 0 );
				}
			}
		}

		if ( iRepresentedPlayer > 0 )
		{
			DevMsg( 2, "show gamercard for player index %d\n", iRepresentedPlayer );

			player_info_t pi;
			if ( engine->GetPlayerInfo( iRepresentedPlayer, &pi ) )
			{
				XShowGamerCardUI( XBX_GetActiveUserIdNonGuest(), SessionMembersFindNonGuestXuid( pi.xuid ) );
			}
		}
	}
}

//--------------------------------------------------------------------------------------------------------
int CSurvivalModeScoreboard::GetSelectedPlayerIndex( void )
{
	if ( m_iSelectedItem < 0 || m_iSelectedItem > NUM_SURVIVOR_CHARACTERS )
		return 0;

	int iPlayerIndex = m_pSurvivorPanels[m_iSelectedItem]->GetPlayerIndex();
	
	return iPlayerIndex;
}

//--------------------------------------------------------------------------------------------------------
bool CSurvivalModeScoreboard::CanViewGamerCard( int iSelectedPlayer, int iLocalPlayer )
{
	if ( iSelectedPlayer <= 0 )
		return false;

	// am I a guest?
	if ( XBX_GetPrimaryUserIsGuest() )
	{
		// guests aren't allowed to view gamercards
		return false;
	}

	C_BasePlayer *pPlayer = UTIL_PlayerByIndex( iSelectedPlayer );

	if ( !pPlayer )
		return false;

	// Is this a bot?
	if ( pPlayer->IsBot() )
	{
		C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( pPlayer );

		if ( !pBot )
			return false;

		// we don't represent an idle player
		if ( pBot->GetHumanSpectatorUserID() <= 0 )
			return false;
	}

	return true;
}

#endif // X360

//--------------------------------------------------------------------------------------------------------
CFullscreenSurvivalModeScoreboard::CFullscreenSurvivalModeScoreboard( IViewPort *pViewPort ) : CTerrorViewportPanel( pViewPort, PANEL_FULLSCREEN_SURVIVAL_SCORES )
{
	m_pScorePanel = NULL;
}

//--------------------------------------------------------------------------------------------------------
CFullscreenSurvivalModeScoreboard::~CFullscreenSurvivalModeScoreboard()
{
}

//--------------------------------------------------------------------------------------------------------
void CFullscreenSurvivalModeScoreboard::ShowPanel( bool bShow )
{
	if ( !IsVisible() && bShow )
	{
#if !defined(NO_STEAM) && defined(USE_CEG)
		Steamworks_TestSecret(); 
		Steamworks_SelfCheck(); 
#endif
		// Force an update before we're drawn
		m_pScorePanel = dynamic_cast< CSurvivalModeScoreboard* >( FindChildByName( "SurvivalModeScoreboard" ) );
		if ( m_pScorePanel )
		{
			m_pScorePanel->Init();
		}
	}

	BaseClass::ShowPanel( bShow );
}

//--------------------------------------------------------------------------------------------------------
void CFullscreenSurvivalModeScoreboard::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings( "Resource/UI/FullscreenSurvivalModeScoreboard.res" );

	BaseClass::ApplySchemeSettings( pScheme );

	m_pScorePanel = dynamic_cast< CSurvivalModeScoreboard* >( FindChildByName( "SurvivalModeScoreboard" ) );

	vgui::Panel *pBackground = FindChildByName( "ScoreboardImgBackground" );
	if ( pBackground )
	{
		int x, y, wide, tall;
		pBackground->GetBounds( x, y, wide, tall );
		pBackground->SetBounds( 0, y, x + wide, tall );
	}
}

#ifdef _X360
int	CFullscreenSurvivalModeScoreboard::HudElementKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding )
{
	if ( IsVisible() )
	{
		if ( m_pScorePanel )
		{
			return m_pScorePanel->HudElementKeyInput( down, keynum, pszCurrentBinding );
		}
	}
	return 1;
}
#endif

//--------------------------------------------------------------------------------------------------------
#ifdef _DEBUG
CON_COMMAND( test_survival, "Toggles the survival scoreboard for testing" )
{
	static bool bTest = false;
	bTest = !bTest;
	GetViewPortInterface()->ShowPanel( PANEL_FULLSCREEN_SURVIVAL_SCORES, bTest );
}
#endif

//--------------------------------------------------------------------------------------------------------
CSurvivalModeShutdown::CSurvivalModeShutdown( IViewPort *pViewPort ) : CTerrorViewportPanel( NULL, PANEL_SURVIVAL_SHUTTING_DOWN )
{
	vgui::Panel *pParent = GetFullscreenClientMode()->GetViewport();
	SetParent( pParent );
}


//--------------------------------------------------------------------------------------------------------
CSurvivalModeShutdown::~CSurvivalModeShutdown()
{
}


//--------------------------------------------------------------------------------------------------------
void CSurvivalModeShutdown::ApplySchemeSettings(IScheme *pScheme)
{
	KeyValues *pConditions = NULL;
	if ( engine->IsSplitScreenActive() )
	{
		pConditions = new KeyValues( "conditions" );
		if ( pConditions )
		{
			AddSubKeyNamed( pConditions, "if_split_screen_active" );

			ConVarRef ss_verticalsplit( "ss_verticalsplit" );
			if ( ss_verticalsplit.IsValid() && ss_verticalsplit.GetBool() )
			{
				AddSubKeyNamed( pConditions, "if_split_screen_vertical" );
			}
		}
	}
	LoadControlSettings("Resource/UI/SurvivalModeShutdown.res", 0, 0, pConditions );
	if ( pConditions )
	{
		pConditions->deleteThis();
	}

	BaseClass::ApplySchemeSettings(pScheme);
}

//--------------------------------------------------------------------------------------------------------
#ifdef _DEBUG
CON_COMMAND( test_survival_shutdown, "Toggles the survival shutdown for testing" )
{
	static bool bTest = false;
	bTest = !bTest;
	GetViewPortInterface()->ShowPanel( PANEL_SURVIVAL_SHUTTING_DOWN, bTest );
}
#endif
