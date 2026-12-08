#include "cbase.h"
#include "zombieteamdisplay.h"
#include "zombieteamdisplayplayer.h"
#include <vgui/ivgui.h>
#include "c_playerresource.h"
#include "clientterrorplayer.h"
#include "iclientmode.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
DECLARE_HUDELEMENT_FLAGS( CHudZombieTeamDisplay, HUDELEMENT_SS_FULLSCREEN_ONLY );

extern ConVar gameui_ingame_menu_active;
extern ConVar hud_zombieteam;
ConVar hud_zombieteam_showself( "hud_zombieteam_showself", "0", FCVAR_RELEASE, "Show your own status in the zombie team display" );

//--------------------------------------------------------------------------------------------------------
CHudZombieTeamDisplay::CHudZombieTeamDisplay( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, pElementName )
{
	SetParent(  GetFullscreenClientMode()->GetViewport() );

	for ( int i=0;i<MAX_ZOMBIE_TEAM_DISPLAY_PLAYERS;i++ )
	{
		m_pPlayerPanels[i] = new CHudZombieTeamDisplayPlayer( this, "ZombieTeamDisplayPlayer" );
	}

	vgui::ivgui()->AddTickSignal( GetVPanel(), 100 );
}

CHudZombieTeamDisplay::~CHudZombieTeamDisplay()
{
}

//--------------------------------------------------------------------------------------------------------
void CHudZombieTeamDisplay::OnTick()
{
	if ( !g_PR )
		return;

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

	// assign players to panels
	int iCurrentPanel = 0;
	for( int i = 1; i <= gpGlobals->maxClients && iCurrentPanel < MAX_ZOMBIE_TEAM_DISPLAY_PLAYERS ; i++ )
	{
		// no bots
		if ( g_PR->IsFakePlayer( i ) )
			continue;

		C_BasePlayer *player = UTIL_PlayerByIndex( i );
		if ( !player || !player->IsPlayer() )
			continue;

		if ( !g_PR->IsConnected( i ) )
			continue;

		if ( player->GetTeamNumber() != TEAM_ZOMBIE )
			continue;

		if ( player == localPlayer && !hud_zombieteam_showself.GetBool() )
			continue;

		if ( localPlayer->IsSplitScreenPartner( player ) && !hud_zombieteam_showself.GetBool() )
			continue;

		m_pPlayerPanels[iCurrentPanel]->SetPlayerIndex( i );
		iCurrentPanel++;
	}

	// clear any further panels
	for ( int i = iCurrentPanel; i < MAX_ZOMBIE_TEAM_DISPLAY_PLAYERS; i++ )
	{
		m_pPlayerPanels[i]->SetPlayerIndex( 0 );
	}

	// update all the panels
	for ( int i=0;i<MAX_ZOMBIE_TEAM_DISPLAY_PLAYERS;i++ )
	{
		m_pPlayerPanels[i]->Update();
	}
}

//--------------------------------------------------------------------------------------------------------
bool CHudZombieTeamDisplay::ShouldDraw( void )
{
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer )
	{
		return false;
	}

	int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();
	if ( nSlot != -1 )
	{
		// in splitscreen only show this if neither player is a survivor
		FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
		{
			ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );
			localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
			if ( localPlayer && localPlayer->GetTeamNumber() == TEAM_SURVIVOR )
			{
				return false;
			}
		}
	}

	if ( gameui_ingame_menu_active.GetBool() || !hud_zombieteam.GetBool() )
	{
		return false;
	}

	return CHudElement::ShouldDraw();
}

//--------------------------------------------------------------------------------------------------------
void CHudZombieTeamDisplay::PerformLayout()
{
	BaseClass::PerformLayout();

	for ( int i = 0; i < MAX_ZOMBIE_TEAM_DISPLAY_PLAYERS; i++ )
	{
		m_pPlayerPanels[i]->SetPos( m_iHorizPanelSpacing * i, 0 );
	}
}