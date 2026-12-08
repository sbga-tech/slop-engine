// TeamDisplay.cpp
// Copyright (c) 2007 Turtle Rock Studios, Inc.

// cbase must be the first include file in a .cpp file!!!
#include "cbase.h"

#include "teamdisplay.h"

#include "clientterrorplayerresource.h"
#include "transitioningplayer.h"
#include <vgui/isurface.h>
#include <vgui/ilocalize.h>
#include <vgui/ivgui.h>
#include "utlvector.h"
#include "ienginevgui.h"
#include "teamdisplayplayer.h"
#include "survivorbot/survivorbotclient.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


extern ConVar gameui_ingame_menu_active;

//--------------------------------------------------------------------------------------------------------
int PlayerDataEntityIndexCompare( TeamDisplayPlayer * const *p1, TeamDisplayPlayer * const *p2 )
{
	return ( *p1 )->GetPlayerIndex() > ( *p2 )->GetPlayerIndex();
}


DECLARE_HUDELEMENT_FLAGS( CHudTeamDisplay, HUDELEMENT_SS_FULLSCREEN_ONLY );


//--------------------------------------------------------------------------------------------------------
static CUtlVector< CHudTeamDisplay * > s_vecTeamDisplay;


//--------------------------------------------------------------------------------------------------------
CHudTeamDisplay::CHudTeamDisplay( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, pElementName )
{
	s_vecTeamDisplay.AddToTail( this );

	vgui::Panel *pParent = GetFullscreenClientMode()->GetViewport();

	SetParent( pParent );

	SetHiddenBits( HIDEHUD_MISCSTATUS );

	ListenForGameEvent( "award_earned" );	

	for ( int i=0;i<MAX_TEAM_DISPLAY_PLAYERS;i++ )
	{
		m_pPlayerPanels[i] = new TeamDisplayPlayer( this, VarArgs( "TeamPlayer%d", i+1 ), false );
		if ( m_pPlayerPanels[i] )
		{
			m_pPlayerPanels[i]->SetBackground(i);
		}
	}

	m_iPrevSplitscreenTeam = -1;
	m_hScoreboard = vgui::INVALID_PANEL;
	vgui::ivgui()->AddTickSignal( GetVPanel() );
}


//--------------------------------------------------------------------------------------------------------
CHudTeamDisplay::~CHudTeamDisplay()
{
	s_vecTeamDisplay.FindAndFastRemove( this );
}


//--------------------------------------------------------------------------------------------------------
// Is the team display showing the entindex, directly, or in the form of a bot that represents that entindex
//--------------------------------------------------------------------------------------------------------
bool CHudTeamDisplay::IsPlayerVisible( int entIndex ) const
{
	for ( int i=0; i<m_players.Count(); ++i )
	{
		TeamDisplayPlayer *displayPlayer = m_players[i];
		if ( displayPlayer )
		{
			bool bVisible = displayPlayer->IsVisible();
			if ( !bVisible )
				continue;

			int iDisplayIndex = displayPlayer->GetPlayerIndex();

			if ( iDisplayIndex == entIndex )
			{
				return true;
			}

			// if it's a bot that represents the player with that entIndex
			C_BasePlayer *pPlayer = UTIL_PlayerByIndex(iDisplayIndex);
			if ( pPlayer && pPlayer->IsBot() && pPlayer->GetTeamNumber() == TEAM_SURVIVOR )
			{
				C_SurvivorBot *pBot = ToSurvivorBot( pPlayer );
				if ( pBot )
				{
					if ( pBot->HasAHumanSpectator() )
					{
						if ( entIndex == pBot->GetHumanSpectatorEntIndex() )
						{
							return true;
						}
					}
				}
			}			
		}
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
void CHudTeamDisplay::OnPlayerPanelDeleted( Panel *pDeletedPanel )
{
	m_players.FindAndRemove( dynamic_cast<TeamDisplayPlayer *>( pDeletedPanel ) );
}


//--------------------------------------------------------------------------------------------------------
void CHudTeamDisplay::PerformLayout( void )
{
	BaseClass::PerformLayout();
}


//--------------------------------------------------------------------------------------------------------
void CHudTeamDisplay::OnScreenSizeChanged(int iOldWide, int iOldTall)
{
	BaseClass::OnScreenSizeChanged(iOldWide, iOldTall);
	LoadControlSettings( "Resource/UI/HUD/TeamDisplayHud.res" );
}

void CHudTeamDisplay::ResetPlayerPanels()
{
	// remove everything, re-add valid players later
	for ( int j=0;j<m_players.Count();j++ )
	{
		m_players[j]->SetPlayerData( TEAM_UNASSIGNED, 0 );
		m_players[j]->SetVisible( false );
	}

	m_players.Purge();
}

void CHudTeamDisplay::OnTick( void )
{
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	C_TerrorPlayer *localOrSpectatedPlayer = C_TerrorPlayer::GetLocalOrSpectatedTerrorPlayer();

	if ( !localPlayer || !localOrSpectatedPlayer )
		return;

	int iPlayerCount = m_players.Count();

	int displayTeam = localPlayer->GetTeamNumber();
	if ( localPlayer->GetTeamNumber() == TEAM_SPECTATOR )
	{
		displayTeam = localOrSpectatedPlayer->GetTeamNumber();
	}

	// If we're in splitscreen, and the primary player is a zombie, we still show if the secondary player is a Survivor
	if ( engine->IsSplitScreenActive() )
	{
		// If our local player has changed team though, we need to reload the scheme. This handles
		// Vs games where each player is on a different team, and they swap at round end.
		if ( m_iPrevSplitscreenTeam != localPlayer->GetTeamNumber() )
		{
			if ( m_iPrevSplitscreenTeam != -1 )
			{
				InvalidateLayout( false, true );
			}

			m_iPrevSplitscreenTeam = localPlayer->GetTeamNumber();
		}

		if ( displayTeam == TEAM_ZOMBIE )
		{
			C_TerrorPlayer *localSplitPlayer = C_TerrorPlayer::GetLocalTerrorPlayer(1);
			if ( localSplitPlayer )
			{
				displayTeam = localSplitPlayer->GetTeamNumber();
				if ( localSplitPlayer->GetTeamNumber() == TEAM_SPECTATOR )
				{
					localOrSpectatedPlayer = C_TerrorPlayer::GetLocalOrSpectatedTerrorPlayer(1);
					if ( localOrSpectatedPlayer )
					{
						displayTeam = localOrSpectatedPlayer->GetTeamNumber();
					}
				}
			}
		}
	}

	for ( int i = m_players.Count()-1; i>=0; --i )
	{
		if ( !m_players[i]->IsValid() )
		{
			ResetPlayerPanels();
			break;
		}
	}

	if ( displayTeam != TEAM_ZOMBIE )
	{
		// NOTE: This is a fix for the following case.
		// 1) Start two players non-splitscreen, dedicated server
		// 2) Transition to next level
		// 3) Have one player die and the other leave the game
		// In this case, the local player gets added to the list of players to draw
		// since he is not alive. After switch restart, m_players.Purge()
		// is not called. Rather than figuring out the logic of where to call it
		// given the extremely short time to fix, just rebuild the list if 
		// an alive local player is in the list of players to render
		FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
		{
			C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer( hh );
			if ( pPlayer && pPlayer->GetTeamNumber() == TEAM_SURVIVOR && pPlayer->IsAlive() )
			{
				for ( int i = 0; i < m_players.Count(); ++i )
				{
					if ( m_players[i]->GetPlayerIndex() != pPlayer->entindex() )
						continue;

					// remove everything, re-add valid players later
					ResetPlayerPanels();
					break;
				}
			}
		}

		C_TerrorPlayerResource *playerResource = TerrorPlayerResource();
		if ( playerResource )
		{
			for ( int i=1; i<=MAX_PLAYERS; ++i )
			{
				if ( !playerResource->IsConnected( i ) )
					continue;

				if ( playerResource->GetTeam( i ) != TEAM_SURVIVOR )
					continue;

				// if they are a local player and on the survivors, don't add them
				bool bLocalSurvivor = false;
				FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
				{
					C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer( hh );
					if ( pPlayer && pPlayer->entindex() == i )
					{
						bLocalSurvivor = true;
						break;
					}
				}
				if ( bLocalSurvivor )
					continue;

				AddPlayer( i );
			}
		}

		for ( int i=0; i<g_TransitioningPlayers.Count(); ++i )
		{
			C_TransitioningPlayer *transitioningPlayer = g_TransitioningPlayers[i];
			if ( transitioningPlayer->GetTeamNumber() == TEAM_SURVIVOR && !transitioningPlayer->IsDormant() )
			{
				AddPlayer( transitioningPlayer->entindex() );
			}
		}
	}	

	if ( iPlayerCount != m_players.Count() )
	{
		// have we updated the number of panels being shown?
		InvalidateLayout( false, true );
	}

	// update all TeamDisplayPlayers ( not just the ones in m_players ) 
	// Only update one of them per tick, rotate through the g_TeamDisplayPlayerPanels array
	g_iTeamDisplayPlayerTick = ( g_iTeamDisplayPlayerTick + 1 ) % g_TeamDisplayPlayerPanels.Count();

	TeamDisplayPlayer *pPanel = g_TeamDisplayPlayerPanels[g_iTeamDisplayPlayerTick];

	if ( pPanel )
	{
		pPanel->Update();
	}
}

//--------------------------------------------------------------------------------------------------------
bool CHudTeamDisplay::ShouldDraw( void )
{
	if ( !CHudElement::ShouldDraw() )
		return false;

	bool bFoundASurvivor = false;

	// hide this if neither player is a survivor
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( localPlayer && localPlayer->GetTeamNumber() == TEAM_SURVIVOR )
		{
			bFoundASurvivor = true;
			break;
		}
	}

	if ( !bFoundASurvivor )
	{
		return false;
	}

	if ( gameui_ingame_menu_active.GetBool() )
	{
		return false;
	}

	vgui::VPANEL scoreboardPanel = vgui::ivgui()->HandleToPanel( m_hScoreboard );
	if ( !scoreboardPanel )
	{
		IViewPortPanel *pPanel = GetFullscreenViewPortInterface()->FindPanelByName( PANEL_SCOREBOARD );
		if ( pPanel )
		{
			m_hScoreboard = vgui::ivgui()->PanelToHandle(pPanel->GetVPanel());
		}
	}

	if ( scoreboardPanel && vgui::ipanel()->IsVisible(scoreboardPanel) )
		return false;

	// TODO: sorting the array of panels does nothing...
	// m_players.Sort( PlayerDataEntityIndexCompare );

	return ( m_players.Count() > 0 );
}


//--------------------------------------------------------------------------------------------------------
void CHudTeamDisplay::AddPlayer( int playerIndex )
{
	for ( int i=0; i<m_players.Count(); ++i )
	{
		if ( playerIndex == m_players[i]->GetPlayerIndex() )
		{
			return;
		}
	}

	C_TerrorPlayer *pPlayer = ToTerrorPlayer( UTIL_PlayerByIndex( playerIndex ) );
	if ( !pPlayer )
		return;

	// Find an unused panel to grab.
	for ( int i=0; i<MAX_TEAM_DISPLAY_PLAYERS; ++i )
	{
		TeamDisplayPlayer *newPlayer = m_pPlayerPanels[i];
		if ( !newPlayer )
			return;

		if ( m_players.HasElement( newPlayer ) )
		{
			if ( newPlayer->GetCharacter() == pPlayer->GetCharacter() )
			{
				// we're already drawing this panel and we just want to update the information in it
				newPlayer->SetPlayerData( TEAM_SURVIVOR, playerIndex );
				newPlayer->UpdateData();	// update right away
				return;
			}

			continue;
		}

		newPlayer->SetPlayerData( TEAM_SURVIVOR, playerIndex );
		newPlayer->UpdateData();	// update right away

		m_players.AddToTail( newPlayer );
		return;
	}
}

void AddSubKeyNamed( KeyValues *pKeys, const char *pszName );

//--------------------------------------------------------------------------------------------------------
void CHudTeamDisplay::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	CEG_PROTECT_VIRTUAL( CHudTeamDisplay_ApplySchemeSettings );

	// load control settings...
	static ConVarRef ss_verticalsplit( "ss_verticalsplit" );
	if ( engine->IsSplitScreenActive() && ss_verticalsplit.IsValid() && ss_verticalsplit.GetBool() )
	{
		KeyValues *pConditions = new KeyValues( "conditions" );
		if ( pConditions )
		{
			C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer(0);
			bool bLeftSurvivor = localPlayer ? localPlayer->GetTeamNumber() == TEAM_SURVIVOR : true;
			localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer(1);
			bool bRightSurvivor = localPlayer ? localPlayer->GetTeamNumber() == TEAM_SURVIVOR : true;
			if ( bLeftSurvivor && !bRightSurvivor )
			{
				AddSubKeyNamed( pConditions, "left_survivor_only" );
			}
			else if ( !bLeftSurvivor && bRightSurvivor )
			{
				AddSubKeyNamed( pConditions, "right_survivor_only" );
			}
		}
		LoadControlSettings( "Resource/UI/HUD/TeamDisplayHud_Vertical.res", 0, 0, pConditions );
		if ( pConditions )
		{
			pConditions->deleteThis();
		}
	}
	else
	{
		LoadControlSettings( "Resource/UI/HUD/TeamDisplayHud.res" );
	}

	SetBgColor( Color( 0, 0, 0, 0 ) );
	SetPaintBackgroundEnabled( false );
}


//--------------------------------------------------------------------------------------------------------
void CHudTeamDisplay::FireGameEvent( IGameEvent *event )
{
	if ( FStrEq(event->GetName(), "award_earned") )
	{
		int awardPlayerIndex = engine->GetPlayerForUserID( event->GetInt("userid") );
		AwardType award = (AwardType)(event->GetInt( "award" ));
		CBaseEntity *pSubject = NULL;
		int entidSubject = event->GetInt( "subjectentid" );
		if ( entidSubject )
		{
			pSubject = ClientEntityList().GetEnt( entidSubject );
		}
		for ( int i=0; i<m_players.Count(); ++i )
		{
			if ( m_players[i]->GetPlayerIndex() == awardPlayerIndex )
			{
				m_players[i]->OnAwardEarned( award, pSubject );
				break;
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CHudTeamDisplay::LevelInit( void )
{
	CHudElement::LevelInit();
	for ( int i=0; i<m_players.Count(); ++i )
	{
		m_players[i]->SetPlayerData( TEAM_UNASSIGNED, -1 );
	}
	m_players.RemoveAll();

	CEG_PROTECT_VIRTUAL( CHudTeamDisplay_LevelInit );
}


//--------------------------------------------------------------------------------------------------------
void CHudTeamDisplay::Init( void )
{
	CHudElement::Init();
	for ( int i=0; i<m_players.Count(); ++i )
	{
		m_players[i]->SetPlayerData( TEAM_UNASSIGNED, -1 );
	}
	m_players.RemoveAll();
}


//--------------------------------------------------------------------------------------------------------
void CHudTeamDisplay::Reset( void )
{
	CHudElement::Reset();
	for ( int i=0; i<m_players.Count(); ++i )
	{
		m_players[i]->SetPlayerData( TEAM_UNASSIGNED, -1 );
	}
	m_players.RemoveAll();
}

CON_COMMAND_F( terror_reload_team_display, "Reload team display", FCVAR_DEVELOPMENTONLY )
{
	for ( int i=0; i<s_vecTeamDisplay.Count(); ++i )
	{
		CHudTeamDisplay *display = s_vecTeamDisplay[i];
		display->InvalidateLayout( false, true );
	}
}

CON_COMMAND_F( terror_test_hud_glow, "Tests hud glow", FCVAR_DEVELOPMENTONLY )
{
	static int iVal = 0;

	CUtlVector<C_TerrorPlayer *> vecPlayers;
	C_TerrorPlayerResource *playerResource = TerrorPlayerResource();
	if ( !playerResource )
		return;

	for ( int playerIndex = 1; playerIndex <= gpGlobals->maxClients; ++playerIndex )
	{
		if ( playerResource->IsConnected( playerIndex ) )
		{
			if ( playerResource->GetTeam( playerIndex ) == TEAM_SURVIVOR )
			{
				C_TerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByIndex( playerIndex ) );
				if ( !player )
					continue;
				vecPlayers.AddToTail( player );
			}
		}
	}

	int iPlayer = iVal % vecPlayers.Count();
	int iSubject = ( iVal+1 ) % vecPlayers.Count();

	AwardType awardList[] = { AWARD_HELPING_HAND, AWARD_SAVIOR, AWARD_REVIVE_FRIEND, AWARD_SHARING, AWARD_PROTECTOR, AWARD_RESCUER, AWARD_MEDIC };

	int iAward = (int) awardList[iVal%ARRAYSIZE(awardList)];

	IGameEvent *event = gameeventmanager->CreateEvent( "award_earned" );
	if ( event )
	{
		event->SetInt("userid", vecPlayers[iPlayer]->GetUserID() );
		event->SetInt("award", iAward );
		event->SetInt("subjectentid",vecPlayers[iSubject]->entindex() );
		gameeventmanager->FireEventClientSide( event );
	}
	iVal++;
}
