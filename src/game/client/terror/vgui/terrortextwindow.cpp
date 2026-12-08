//--------------------------------------------------------------------------------------------------------
// TerrorTextWindow.cpp
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "terrortextwindow.h"
#include "terrorcontrols.h"
#include "keybindlabel.h"
#include <filesystem.h>
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"
#include "terrorgamerules.h"
#include "steam/steam_api.h"

using namespace vgui;


//--------------------------------------------------------------------------------------------------------
CTerrorTextWindow::CTerrorTextWindow( IViewPort *pViewPort ) : CCSTextWindow( pViewPort )
{
	m_pTerrorTextMessage = new CTerrorRichText( this, "TerrorTextMessage" );

#if !defined( _X360 )
	if ( m_pHTMLMessage )
	{
		m_pHTMLMessage->GetVerticalScrollBar()->UseImages( "scroll_up", "scroll_down", "scroll_line", "scroll_box" );
		m_pHTMLMessage->GetHorizontalScrollBar()->UseImages( "scroll_up", "scroll_down", "scroll_line", "scroll_box" );
	}
#else
	m_pHTMLMessage = NULL;
#endif

	m_pL4DOk = NULL;
}


//--------------------------------------------------------------------------------------------------------
CTerrorTextWindow::~CTerrorTextWindow()
{
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTerrorTextWindow::Reset( void )
{
	BaseClass::Reset();
	
}

//--------------------------------------------------------------------------------------------------------
void CTerrorTextWindow::UpdateContents( void )
{
	if ( m_pTerrorTextMessage )
	{
		m_pTerrorTextMessage->SetVisible( false );
	}

	Panel *panel = FindChildByName( "NewsKeyBind", true );

	KeybindLabel *newsKeyLabel = dynamic_cast< KeybindLabel * >(panel);
	if ( newsKeyLabel )
	{
		newsKeyLabel->SetKeybindString( L"#L4D_motd_key_string", "motd" );
	}

	m_pL4DOk = dynamic_cast<L4DButton*>( FindChildByName("L4Dok") );
	if ( m_pL4DOk )
	{
		m_pL4DOk->RequestFocus();
	}

	L4DButton *pJoinGroup = dynamic_cast<L4DButton*>( FindChildByName("JoinSteamGroup") );
	if ( pJoinGroup )
	{
		int nClanAccountID = TerrorGameRules()->GetServerSteamGroup();
		pJoinGroup->SetVisible( nClanAccountID > 0 );
		pJoinGroup->SetMouseInputEnabled( true );
	}

	BaseClass::UpdateContents();
}

//--------------------------------------------------------------------------------------------------------
void CTerrorTextWindow::ShowText( const char *text )
{
	if ( m_pTerrorTextMessage )
	{
		m_pTerrorTextMessage->SetVisible( true );
		m_pTerrorTextMessage->SetText( text );
		m_pTerrorTextMessage->GotoTextStart();
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTerrorTextWindow::ApplySchemeSettings( IScheme *pScheme )
{
	m_pL4DOk = NULL;
	
	BaseClass::ApplySchemeSettings( pScheme );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTerrorTextWindow::Update( void )
{
	BaseClass::Update();

	if ( IsVisible() == false )
		return;

	if ( !m_bMiniMode && m_pL4DOk && !m_pL4DOk->HasFocus() )
	{
		m_pL4DOk->SetMouseInputEnabled( true );
		m_pL4DOk->RequestFocus();
	}	
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTerrorTextWindow::OnCommand( const char *command)
{
	CEG_PROTECT_VIRTUAL( CTerrorTextWindow_OnCommand );

	if ( !Q_strcmp(command, "joinsteamgroup") )
	{
		if ( TerrorGameRules() )
		{
			int nClanAccountID = TerrorGameRules()->GetServerSteamGroup();
			CSteamID steamIDClan( nClanAccountID, 0, steamapicontext->SteamUtils()->GetConnectedUniverse(), k_EAccountTypeClan );
			
			char steamCmd[64];
			Q_snprintf( steamCmd, sizeof( steamCmd ), "steamid/%llu", steamIDClan.ConvertToUint64() );
			steamapicontext->SteamFriends()->ActivateGameOverlay( steamCmd );
		}

		return;
	}

	BaseClass::OnCommand(command);
}

