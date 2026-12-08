//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"
#include "terrorspectatorgui.h"
#include "hud.h"
#include "cs_shareddefs.h"
#include "vgui/deathpanel.h"

#include <vgui/ilocalize.h>
#include <vgui/isurface.h>
#include "cs_gamerules.h"
#include "c_team.h"
#include "clientterrorplayerresource.h"
#include "clientterrorplayer.h"
#include "transitioningplayer.h"
#include <vgui_controls/label.h>
#include <vgui_controls/textimage.h>
#include "vgui_avatarimage.h"
#include "fmtstr.h"
#include "iclientmode.h"
#include <vgui_controls/animationcontroller.h>
#include "vgui/transitionstats.h"
#include "terrorgamerules.h"
#include "scavengeprogress.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

extern void AddSubKeyNamed( KeyValues *pKeys, const char *pszName );

using namespace vgui;
Color GetClientColor( int clientIndex );

extern ConVar gameui_ingame_menu_active;

//--------------------------------------------------------------------------------------------------------
CTerrorSpectatorGUI::CTerrorSpectatorGUI( IViewPort *pViewPort ) : BaseClass( pViewPort, PANEL_SPECGUI )
{
	m_deathStats = NULL;
	m_pScoreboard = NULL;
	m_bScoreboardVisible = false;
}


//--------------------------------------------------------------------------------------------------------
CTerrorSpectatorGUI::~CTerrorSpectatorGUI()
{
	if ( m_deathStats )
	{
		m_deathStats->deleteThis();
		m_deathStats = NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorSpectatorGUI::ResetPlayerLabel( void )
{
	SetControlString( "playerlabel", "" );
	m_lastSpecColor = Color( 0, 0, 0, 0 );
	m_lastSpecHealth = 0;
	V_strncpy( m_lastSpecName, "", sizeof( m_lastSpecName ) );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Updates the observed player label
 */
void CTerrorSpectatorGUI::UpdatePlayerLabel( int specMode, C_BaseEntity *specTarget )
{
	IGameResources *gr = GameResources();
	if ( !specTarget || !gr )
	{
		ResetPlayerLabel();
		return;
	}

	vgui::Label *playerLabel = dynamic_cast< Label * >(FindChildByName( "playerlabel" ));
	if ( !playerLabel )
	{
		return;
	}

	C_TerrorPlayer *specTargetPlayer = ToTerrorPlayer( specTarget );
	if ( specTargetPlayer )
	{
		int teamNumber = specTargetPlayer->GetTeamNumber();
		Color c = gr->GetTeamColor( teamNumber ); // Player's team color
		c = GetClientColor( specTargetPlayer );

		playerLabel->SetFgColor( c );

		int iHealth = specTargetPlayer->GetHealth();
		if ( IsASurvivorTeam( teamNumber ) )
		{
			iHealth += specTargetPlayer->GetHealthBuffer();
		}

		wchar_t playerText[ 80 ], playerName[ 64 ];
		wcscpy( playerText, L"Unable to find #Spec_PlayerItem*" );
		memset( playerName, 0x0, sizeof( playerName ) );

		g_pVGuiLocalize->ConvertANSIToUnicode( UTIL_SafeName( specTargetPlayer->GetPlayerName() ), playerName, sizeof( playerName ) );
		g_pVGuiLocalize->ConstructString( playerText, sizeof( playerText ), g_pVGuiLocalize->FindSafe( "#Spec_PlayerItem" ), 1, playerName );

		m_lastSpecColor = c;
		m_lastSpecHealth = iHealth;
		V_strncpy( m_lastSpecName, specTargetPlayer->GetPlayerName(), sizeof( m_lastSpecName ) );

		// Only show player label if we're in-eye spectating
		playerLabel->SetVisible( specMode == OBS_MODE_IN_EYE );
		playerLabel->SetText( playerText );
	}
	else
	{
		m_lastSpecHealth = 0;

		Color c = gr->GetTeamColor( specTarget->GetTeamNumber() ); // Player's team color
		C_TransitioningPlayer *transitioningPlayer = dynamic_cast< C_TransitioningPlayer * >( specTarget );
		if ( transitioningPlayer )
		{
			c = transitioningPlayer->GetColor();
			V_strncpy( m_lastSpecName, specTarget->GetIDString(), sizeof( m_lastSpecName ) );
		}
		else
		{
			V_strncpy( m_lastSpecName, specTarget->GetIDString(), sizeof( m_lastSpecName ) );
		}

		playerLabel->SetFgColor( c );
		m_lastSpecColor = c;

		wchar_t playerText[ 80 ];
		g_pVGuiLocalize->ConvertANSIToUnicode( m_lastSpecName, playerText, sizeof( playerText ) );

		// Only show player label if we're in-eye spectating
		playerLabel->SetVisible( specMode == OBS_MODE_IN_EYE );
		playerLabel->SetText( playerText );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorSpectatorGUI::ShowPanel( bool bShow )
{
	if ( BaseClass::IsVisible() == bShow )
		return;

	if ( !bShow )
	{
		GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( "DeathPanelClose" );

		if ( m_deathStats )
		{
			m_deathStats->deleteThis();
			m_deathStats = NULL;

			SetControlVisible( "death", false );
		}
	}
	else
	{
		InvalidateLayout( false, true );
	}

	BaseClass::ShowPanel( bShow );
}

bool CTerrorSpectatorGUI::IsVisible( void )
{
	if ( gameui_ingame_menu_active.GetBool() )
	{
		return false;
	}

	return BaseClass::IsVisible();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorSpectatorGUI::SetData( KeyValues *data )
{
	if ( m_deathStats )
	{
		m_deathStats->deleteThis();
	}

	m_deathStats = data->MakeCopy();

	InvalidateLayout( false, true );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorSpectatorGUI::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	KeyValues *pConditions = NULL;
	bool bSplitScreenTop = false;
	bool bSplitScreenBottom = false;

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
					bSplitScreenTop = true;
				}
				else
				{
					AddSubKeyNamed( pConditions, "if_split_screen_bottom" );
					bSplitScreenBottom = true;
				}
			}
		}
	}

	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( player && player->GetTeamNumber() == TEAM_ZOMBIE )
	{
		// Are we in Scavenge game mode?
		if ( ( CTerrorGameRules::IsScavengeMode() || CTerrorGameRules::IsSurvivalMode() ) && TerrorGameRules() && !TerrorGameRules()->IsInIntro() )
		{
			// Need to move everything but the bottom on vertical splitscreen
			if ( !bSplitScreenBottom )
			{
				if ( !pConditions )
				{
					pConditions = new KeyValues( "conditions" );
				}

				if ( pConditions )
				{
					AddSubKeyNamed( pConditions, "if_overlap_scavenge_timer" );
				}
			}
		}
		else
		{
			if ( !engine->IsSplitScreenActive() || bSplitScreenTop )
			{
				CHudScavengeProgress *pScavengeProgress = GET_HUDELEMENT( CHudScavengeProgress );
				if ( pScavengeProgress && pScavengeProgress->ShouldDraw() )
				{
					if ( !pConditions )
					{
						pConditions = new KeyValues( "conditions" );
					}

					if ( pConditions )
					{
						AddSubKeyNamed( pConditions, "if_overlap_scavenge_can" );
					}
				}
			}
		}

		LoadControlSettings("Resource/UI/SpectatorInfected.res", 0, 0, pConditions );

		DeathPanel *deathPanel = dynamic_cast< DeathPanel * >(FindChildByName( "death" ) );
		if ( deathPanel )
		{
			deathPanel->SetDeathStats( m_deathStats );
		}
	}
	else if ( player && player->GetTeamNumber() == TEAM_SURVIVOR )
	{
		LoadControlSettings("Resource/UI/SpectatorSurvivor.res", 0, 0, pConditions );
		GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( "DeathPanelClose" );
	}
	else
	{
		LoadControlSettings("Resource/UI/Spectator.res", 0, 0, pConditions );
		GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( "DeathPanelClose" );
	}

	if ( pConditions )
	{
		pConditions->deleteThis();
	}

	BaseClass::ApplySchemeSettings( pScheme );

	vgui::Label *playerLabel = dynamic_cast< Label * >(FindChildByName( "playerlabel" ));
	if ( playerLabel )
	{
		playerLabel->SetFont( pScheme->GetFont( "SpectatorTarget", true ) );
		playerLabel->SetVisible( false );
		TextImage *image = playerLabel->GetTextImage();
		if ( image )
		{
			HFont hFallbackFont = scheme()->GetIScheme( GetScheme() )->GetFont( "DefaultVerySmallFallBack", false );
			if ( INVALID_FONT != hFallbackFont )
			{
				image->SetUseFallbackFont( true, hFallbackFont );
			}
		}
	}

	if ( !CTerrorGameRules::AllowSurvivorRescue() )
	{
		SetControlVisible( "RescueMessage", false );
	}
	else
	{
		SetControlVisible( "RescueMessage", true );
	}
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorSpectatorGUI::NeedsUpdate( void )
{
	C_TerrorPlayer *pLocalPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( pLocalPlayer && pLocalPlayer->IsAlive() )
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorSpectatorGUI::Update( void )
{
	if ( m_pScoreboard == NULL )
	{
		m_pScoreboard = GetFullscreenViewPortInterface()->FindPanelByName( PANEL_SCOREBOARD );
		Assert( m_pScoreboard );
	}

	if ( m_pScoreboard->IsVisible() != m_bScoreboardVisible )
	{
		m_bScoreboardVisible = m_pScoreboard->IsVisible();

		SetControlVisible( "SkullIcon", !m_bScoreboardVisible );
		SetControlVisible( "DeathMessage", !m_bScoreboardVisible );
		SetControlVisible( "RescueMessage", !m_bScoreboardVisible );

	}

	if ( CTerrorGameRules::IsSurvivalMode() || ( CTerrorGameRules::IsScavengeMode() && TerrorGameRules() && !TerrorGameRules()->IsInIntro() ) )
	{
		SetControlVisible( "SkullIcon", false );
		SetControlVisible( "DeathMessage", false );
		SetControlVisible( "RescueMessage", false );
	}

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( localPlayer )
	{
		if ( m_lastSpecTeam != localPlayer->GetTeamNumber() )
		{
			m_lastSpecTeam = localPlayer->GetTeamNumber();
			InvalidateLayout( true, true );
		}

		if ( TerrorPlayerResource() )
		{
			bool show = TerrorPlayerResource()->IsWaitingForSurvivorTeamReady() && TerrorPlayerResource()->GetTimeUntilSurvivorTeamIsReady() >= 0;
			SetControlVisible( "Seconds_1", show );
			SetControlVisible( "Seconds_2", show );
			SetControlVisible( "Countdown", show );
			SetControlString( "Countdown", VarArgs( "%d", TerrorPlayerResource()->GetTimeUntilSurvivorTeamIsReady() ) );
		}
		int specMode = localPlayer->GetObserverMode();
		C_BaseEntity *specTarget = localPlayer->GetObserverTarget();

		if ( specTarget && specTarget->IsDormant() )
		{
			specTarget = NULL;
		}

		if ( specMode != OBS_MODE_CHASE && specMode != OBS_MODE_IN_EYE )
		{
			specTarget = NULL;
		}

		UpdatePlayerLabel( specMode, specTarget );
		UpdateRescueLabel();

		m_lastSpecMode = specMode;
		m_lastSpecTarget = specTarget;

		if ( m_lastSpecTeam == TEAM_ZOMBIE )
		{
			if ( localPlayer->GetTimeUntilBecomingGhost() < 0 && localPlayer->GetDistanceUntilBecomingGhost() < 0 && localPlayer->GetGhostSpawnState() == GHOST_SPAWN_VALID && localPlayer->GetScrimmageType() != SCRIMMAGE_SPHERE )
			{
				SetControlString( "InfectedState", "" );
			}
			else if ( localPlayer->State_Get() != STATE_OBSERVER_MODE )
			{
				SetControlString( "InfectedState", "" );
			}
			else
			{
				int spawnState = localPlayer->GetGhostSpawnState();
				switch ( spawnState )
				{
				case GHOST_SPAWN_VALID:
					break;  // show distance/time remaining
				case GHOST_SPAWN_PAUSED_IN_TANK_BATTLE:
					SetControlString( "InfectedState", "#L4D_pz_tank_battle" );
					return; // deciding on the tank offer
				case GHOST_SPAWN_PAUSED_DEBUGGING:
					SetControlString( "InfectedState", "Spawning has been disabled..." );
					return;
				case GHOST_SPAWN_PAUSED_IN_FINALE_AREA:
					SetControlString( "InfectedState", "#L4D_pz_finale_setup" );
					return;
				case GHOST_SPAWN_PAUSED_FINALE_BETWEEN_WAVES:
					SetControlString( "InfectedState", "#L4D_pz_finale_wave" );
					return;
				case GHOST_SPAWN_PAUSED_MISSION_OVER:
					SetControlString( "InfectedState", "#L4D_pz_survivors_escaped" );
					return;
				case GHOST_SPAWN_PAUSED_IN_START_AREA:
					SetControlString( "InfectedState", "#L4D_pz_waiting_for_survivors" );
					return;
				}

				// Show time until ghost for dead PZs 
				const int feetLeft = localPlayer->GetSurvivorLiveOfScrimageDistance();
				if ( (localPlayer->GetScrimmageType() == SCRIMMAGE_LINE && feetLeft >= 0) || localPlayer->GetScrimmageType() == SCRIMMAGE_SPHERE )
				{
					wchar_t numbers[32];
					g_pVGuiLocalize->ConvertANSIToUnicode( VarArgs( "%d", feetLeft ), numbers, sizeof( numbers ) );

					wchar_t *formatStr = g_pVGuiLocalize->Find( "L4D_pz_scrimmage_wait" );
					if ( !formatStr || feetLeft <= 0)
					{
						SetControlString( "InfectedState", "" );
					}
					else
					{
						wchar_t string[128];
						g_pVGuiLocalize->ConstructString( string, sizeof( string ), formatStr, 1, numbers );
						SetControlString( "InfectedState", string );
					}
					return;
				}

				const int timeLeft = localPlayer->GetTimeUntilBecomingGhost();
				if ( timeLeft > 1 )
				{
					wchar_t numbers[32];
					g_pVGuiLocalize->ConvertANSIToUnicode( VarArgs( "%d", timeLeft ), numbers, sizeof( numbers ) );

					wchar_t *formatStr = g_pVGuiLocalize->Find( "L4D_pz_spawn_countdown" );
					if ( !formatStr )
					{
						SetControlString( "InfectedState", "" );
					}
					else
					{
						wchar_t string[128];
						g_pVGuiLocalize->ConstructString( string, sizeof( string ), formatStr, 1, numbers );
						SetControlString( "InfectedState", string );
					}
				}
				else if ( timeLeft == 1 )
				{
					SetControlString( "InfectedState", "#L4D_pz_spawn_countdown_single" );
				}
				else
				{
					SetControlString( "InfectedState", "#L4D_pz_spawn_spawning" );
				}
			}
		}
	}
}
	
void CTerrorSpectatorGUI::UpdateRescueLabel( void )
{
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer )
		return;

	if ( localPlayer->GetTeamNumber() == TEAM_SPECTATOR )
	{
		SetDialogVariable( "rescuemsg", "" );
	}
	else if ( TerrorPlayerResource() && TerrorPlayerResource()->IsFinale() )
	{
		SetDialogVariable( "rescuemsg", g_pVGuiLocalize->Find( "#L4D_Scenario_Finale_Death_Message" ) );
	}
	else 
	{
		bool bLivingHumans = false;
		bool bPotentialRescuers = false;
		for ( int i=1; i<=gpGlobals->maxClients; ++i )
		{
			C_TerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
			if ( !player || player == localPlayer )
				continue;

			if ( player->IsDormant() || player->GetTeamNumber() != TEAM_SURVIVOR )
				continue;

			if ( player->IsAlive() )
			{
				if ( !player->IsBot() )
				{
					bLivingHumans = true;
				}
				if ( !player->IsIncapacitated() )
				{
					bPotentialRescuers = true;
				}
			}
		}

		// To have a chance of rescue we need at least one living human player, 
		// and at least one survivor on his/her feet to revive incaps
		if ( bLivingHumans && bPotentialRescuers )
		{
			if ( !CTerrorGameRules::AllowSurvivorRescue() )
			{
				SetDialogVariable( "rescuemsg", "" );
			}
			else
			{
				SetDialogVariable( "rescuemsg", g_pVGuiLocalize->Find( "#L4D_Instructor_notify_awaiting_rescue" ) );
			}			
		}
		else
		{
			SetDialogVariable( "rescuemsg", g_pVGuiLocalize->Find( "#L4D_Scenario_Survivors_Dead" ) );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
