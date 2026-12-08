//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "takeovermenus.h"
#include <keyvalues.h>
#include "clientterrorplayer.h"
#include <vgui_controls/cvartogglecheckbutton.h>
#include "vgui/ilocalize.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


extern ConVar gameui_ingame_menu_active;


using namespace vgui;

//--------------------------------------------------------------------------------------------------------
CTakeoverBar::CTakeoverBar( IViewPort *pViewPort ) : CTerrorViewportPanel( pViewPort, PANEL_TAKEOVER_SURVIVOR_BAR )
{
	m_pFireMessage = new vgui::Label( this, "FireMessage", "" );
	m_pFireBind = new CBindPanel( this, "FireBind" );

	if ( m_pFireBind )
	{
		m_pFireBind->AddActionSignalTarget( this );
	}

	m_survivorCharacter = INVALID_SURVIVOR_CHARACTER;
	m_pLastSpectatedPlayer = NULL;

	g_pKeyBindingListenerMgr->AddListenerForBinding( this, "+attack" );
}


//--------------------------------------------------------------------------------------------------------
CTakeoverBar::~CTakeoverBar()
{
	g_pKeyBindingListenerMgr->RemoveListener( this );
}

void CTakeoverBar::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "Resource/UI/TakeoverSurvivorBar.res" );
	
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( localPlayer && localPlayer->GetTeamNumber() != TEAM_UNASSIGNED )
	{
		SetControlString( "SpectatorTitle", "#L4D_s_team_join_takeover_title" );
	}

	if ( m_pFireBind )
	{
		ASSERT_LOCAL_PLAYER_RESOLVABLE();
		m_pFireBind->SetBind( "+attack", GET_ACTIVE_SPLITSCREEN_SLOT() );
	}
	
	ForceRecalcBinding();
}

//--------------------------------------------------------------------------------------------------------
void CTakeoverBar::PerformLayout( void )
{
	BaseClass::PerformLayout();

	if ( m_pFireBind && m_pFireMessage )
	{
		int bx, by, bw, bt;
		m_pFireBind->InvalidateLayout( true );
		m_pFireBind->GetBounds( bx, by, bw, bt );

		int tx, ty, tw, tt, cw, ct;
		m_pFireMessage->GetBounds( tx, ty, tw, tt );
		m_pFireMessage->GetContentSize( cw, ct );
		if ( cw > tw )
		{
			m_pFireMessage->SetBounds( tx, tw, cw, tt );
			m_pFireMessage->InvalidateLayout();
		}

		int startXPos = ( GetWide() - cw - bw ) / 2;
		if ( startXPos < 0 )
		{
			startXPos = 0;
		}

		m_pFireBind->SetPos( startXPos, by );
		m_pFireMessage->SetPos( startXPos + bw, ty );
	}
}

//--------------------------------------------------------------------------------------------------------
void CTakeoverBar::Update( void )
{
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer )
	{
		return;
	}

	C_TerrorPlayer *spectatedPlayer = C_TerrorPlayer::GetLocalOrSpectatedTerrorPlayer();
	if ( m_openMenuTimer.IsElapsed() )
	{
		// If we're no longer spectating our bot, close the menu
		if ( localPlayer )
		{
			if ( localPlayer->IsAlive() )
			{
				Close();
			}
			else
			{
				if ( !spectatedPlayer || ( !spectatedPlayer->IsBot() && spectatedPlayer != localPlayer ) )
				{
					Close();
				}
			}
		}
	}

	if ( spectatedPlayer != m_pLastSpectatedPlayer )
	{
 		wchar_t buf[ 256 ];
		if ( spectatedPlayer == localPlayer )
		{
			// "Press to play"
			Q_wcsncpy( buf, g_pVGuiLocalize->FindSafe( "#L4D_Zombie_UI_Press_Fire_To_Play" ), sizeof( buf ) );
		}
		else
		{
			// "Press to play as %s1"
			wchar_t paramText[ 256 ];
			g_pVGuiLocalize->ConvertANSIToUnicode( spectatedPlayer->GetCharacterDisplayName(), paramText, sizeof( paramText ) );
 			g_pVGuiLocalize->ConstructString( buf, sizeof(buf), g_pVGuiLocalize->Find( "#L4D_s_bot_control_subtitle" ), 1, paramText );
		}

		ACTIVE_SPLITSCREEN_PLAYER_GUARD( vgui::ipanel()->GetMessageContextId( GetVPanel() ) );
		SetControlString( "FireMessage", buf );

		m_pLastSpectatedPlayer = spectatedPlayer;

		InvalidateLayout();
	}
}


//--------------------------------------------------------------------------------------------------------
void CTakeoverBar::OnKeyBindingChanged( int nSplitScreenSlot, ButtonCode_t buttonCode, char const *pchKeyName, char const *pchNewBinding )
{
	ForceRecalcBinding();
}


//--------------------------------------------------------------------------------------------------------
void CTakeoverBar::ForceRecalcBinding( void )
{
	// force a recalc of the takeover message
	m_pLastSpectatedPlayer = NULL;
}

//--------------------------------------------------------------------------------------------------------
bool CTakeoverBar::NeedsUpdate( void )
{
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer )
	{
		return false;
	}

	// The instant we become who we want to be, close the menu
	if ( localPlayer->IsAlive() && localPlayer->GetTeamNumber() == TEAM_SURVIVOR && localPlayer->GetCharacter() == m_survivorCharacter )
	{
		return true;
	}

	if ( m_openMenuTimer.IsElapsed() )
	{
		return true;
	}

	C_TerrorPlayer *spectatedPlayer = C_TerrorPlayer::GetLocalOrSpectatedTerrorPlayer();
	if ( spectatedPlayer != m_pLastSpectatedPlayer )
	{
		return true;
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
void CTakeoverBar::ShowPanel( bool bShow )
{
	if ( BaseClass::IsVisible() == bShow )
		return;

	SetVisible( bShow );
	SetMouseInputEnabled( false );
	SetKeyBoardInputEnabled( false );
	Update();
}

bool CTakeoverBar::IsVisible( void )
{
	if ( gameui_ingame_menu_active.GetBool() )
	{
		return false;
	}

	return BaseClass::IsVisible();
}


//--------------------------------------------------------------------------------------------------------
void CTakeoverBar::SetData( KeyValues *data )
{
	m_survivorCharacter = (SurvivorCharacterType)data->GetInt( "character" );
	m_openMenuTimer.Start( 1.0f );
}

//-----------------------------------------------------------------------------------------------------------------------------
void CTakeoverBar::OnCommand( const char *command )
{
	CEG_PROTECT_VIRTUAL( CTakeoverBar_OnCommand );

	if( !Q_stricmp( "KeyChanged", command ) )
	{
		ForceRecalcBinding();
	}

	BaseClass::OnCommand( command );
}
