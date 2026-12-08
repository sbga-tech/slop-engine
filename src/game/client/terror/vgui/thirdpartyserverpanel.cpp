//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "thirdpartyserverpanel.h"
#include "hud.h" // for gengfuncs
#include <vgui_controls/imagepanel.h>
#include <vgui_controls/button.h>
#include <vgui/ilocalize.h>
#include <cdll_client_int.h>
#include <networkstringtabledefs.h>
#include "terrorgamerules.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

extern void AddSubKeyNamed( KeyValues *pKeys, const char *pszName );

using namespace vgui;
extern INetworkStringTable *g_pStringTableInfoPanel;

DECLARE_BUILD_FACTORY( CThirdPartyServerPanel );

//--------------------------------------------------------------------------------------------------------
CThirdPartyServerPanel::CThirdPartyServerPanel( vgui::Panel *parent, const char *panelName ) : BaseClass( parent, panelName )
{
	ListenForGameEvent( "server_spawn" );
	ListenForGameEvent( "hostname_changed" );

#if defined( ENABLE_CHROMEHTMLWINDOW )
	m_pHTMLMessage = new HTML(this,"HTMLMessage");
#else
	m_pHTMLMessage = NULL;
#endif

	m_pTextMessage = NULL;
	m_pHostnameLabel = NULL;
	m_hostname[0] = NULL;
	m_bNeedsCheckPostStringTable = false;
}


//--------------------------------------------------------------------------------------------------------
CThirdPartyServerPanel::~CThirdPartyServerPanel()
{
}

//--------------------------------------------------------------------------------------------------------
void CThirdPartyServerPanel::FireGameEvent( IGameEvent *gameEvent )
{
	if ( Q_strcmp(gameEvent->GetName(), "server_spawn") == 0 || Q_strcmp(gameEvent->GetName(), "hostname_changed") == 0 )
	{
		const char *hostname = gameEvent->GetString( "hostname" );
		V_strncpy( m_hostname, hostname, sizeof( m_hostname ) );
		m_bNeedsCheckPostStringTable = true;
		Update();
		return;
	}
}

//--------------------------------------------------------------------------------------------------------
void CThirdPartyServerPanel::ApplySchemeSettings(IScheme *pScheme)
{
	KeyValues *pConditions = NULL;
	if ( m_bEmbedded )
	{
		pConditions = new KeyValues( "conditions" );
		if ( pConditions )
		{
			AddSubKeyNamed( pConditions, "if_embedded" );
		}
	}
	LoadControlSettings("Resource/UI/ThirdPartyServerPanel.res", 0, 0, pConditions );
	if ( pConditions )
	{
		pConditions->deleteThis();
	}

	BaseClass::ApplySchemeSettings(pScheme);

	// No background
	SetPaintBackgroundType( 0 );
	SetPaintBackgroundEnabled( false );

	m_pHostnameLabel = dynamic_cast<vgui::Label*>( FindChildByName("HostnameLabel") );
	m_pTextMessage = dynamic_cast<CTerrorRichText*>( FindChildByName("TerrorTextMessage") );
	if ( m_pTextMessage )
	{
		m_pTextMessage->SetUnusedScrollbarInvisible( false );
		m_pTextMessage->SetDrawTextOnly();
	}

	if ( m_pHTMLMessage )
		m_pHTMLMessage->SetScrollbarsEnabled( false );

	Update();
}

bool CThirdPartyServerPanel::IsVisible( void )
{
	if ( TerrorGameRules() == NULL )
		return BaseClass::IsVisible();

	return TerrorGameRules()->IsDedicatedServer();
}

//--------------------------------------------------------------------------------------------------------
void CThirdPartyServerPanel::Update( void )
{
	if ( TerrorGameRules() )
	{
		SetDialogVariable( "rank", VarArgs(" #%d", TerrorGameRules()->GetServerRank() ) );
		SetDialogVariable( "playercount", VarArgs("%d", TerrorGameRules()->GetServerPlayerCount() ) );
	}

	if ( m_pTextMessage && m_pHTMLMessage && m_pHostnameLabel )
	{
		if ( g_pStringTableInfoPanel )
		{
			m_bNeedsCheckPostStringTable = false;

			const char *data = NULL;
			int length = 0;

			int index = g_pStringTableInfoPanel->FindStringIndex( "hostfile" );
			if ( index != ::INVALID_STRING_INDEX )
			{
				data = (const char *)g_pStringTableInfoPanel->GetStringUserData( index, &length );
				if ( data && data[0] )
				{
					// is this a web URL ?
					if ( !Q_strncmp( data, "http://", 7 ) )
					{
						m_pTextMessage->SetVisible( false );
						m_pHTMLMessage->SetVisible( true );
						m_pHTMLMessage->OpenURL( data, "" );
					}
					else
					{
						m_pTextMessage->SetVisible( true );
						m_pHTMLMessage->SetVisible( false );
						m_pTextMessage->SetText( data );
						m_pTextMessage->GotoTextStart();
					}

					m_pHostnameLabel->SetVisible( false );
					return;
				}
			}
		}

		// No host file. Fall back to just displaying the hostname.
		if ( m_hostname[0] )
		{
			SetDialogVariable( "hostname", m_hostname );
		}
		else
		{
			SetDialogVariable( "hostname", "#L4D_Default_Hostname" );
		}

		m_pHostnameLabel->SetVisible( true );
		m_pTextMessage->SetVisible( false );
		m_pHTMLMessage->SetVisible( false );
	}
}

//--------------------------------------------------------------------------------------------------------
void CThirdPartyServerPanel::OnThink()
{
	if ( m_bNeedsCheckPostStringTable && g_pStringTableInfoPanel )
	{
		Update();
	}

	BaseClass::OnThink();
}
