// Copyright (c) 2007 Turtle Rock Studios, Inc.

#include "nonsteamserverhistory.h"
#include "engineinterface.h"
#include "tier1/keyvalues.h"
#include "tier1/convar.h"
#include "filesystem.h"
#include "vgui_controls/button.h"
#include "vgui_controls/combobox.h"
#include "fmtstr.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


using namespace vgui;

#define SERVER_HISTORY_SIZE 10

//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CNonSteamServerHistoryDialog::CNonSteamServerHistoryDialog( vgui::Panel *parent, const char *name ) : BaseClass( parent, name )
{
	Button *button = new Button( this, "RunButton", "RunButton" );
	button->SetCommand( new KeyValues("ConnectToServer") );

	m_pServerCombo = new ComboBox( this, "ServerCombo", 5, true );
	KeyValues *servers = new KeyValues( "RecentServers" );
	servers->LoadFromFile( g_pFullFileSystem, "cfg/RecentServers.txt", "MOD" );
	for ( int i=1; i<=SERVER_HISTORY_SIZE; ++i )
	{
		CFmtStrN< 4 > key( "%d", i );
		const char *value = servers->GetString( key.Access(), "" );
		if ( *value )
		{
			m_pServerCombo->AddItem( value, NULL );
		}
	}
	servers->deleteThis();
	m_pServerCombo->ActivateItemByRow( 0 );

	SetSizeable( false );
	SetDeleteSelfOnClose( true );

	LoadControlSettings("Resource/ServerHistory.res");
}

//-----------------------------------------------------------------------------
// Purpose: Launches the benchmark
//-----------------------------------------------------------------------------
void CNonSteamServerHistoryDialog::ConnectToServer( void )
{
	int activeItem = m_pServerCombo->GetActiveItem();
	char buf[64];
	buf[0] = 0;
	if ( activeItem >= 0 )
	{
		wchar_t wbuf[64];
		m_pServerCombo->GetText( wbuf, sizeof( wbuf ) );
		V_UnicodeToUTF8( wbuf, buf, sizeof( buf ) );
	}

	if ( *buf == 0 )
	{
		Close();
		return;
	}

	KeyValues *servers = new KeyValues( "RecentServers" );
	servers->SetString( "1", buf );
	int historyNum = 2;
	for ( int row=0; row<m_pServerCombo->GetItemCount(); ++row )
	{
		int rowID = m_pServerCombo->GetItemIDFromRow( row );

		char rowText[64];
		m_pServerCombo->GetItemText( rowID, rowText, sizeof( rowText ) );
		if ( V_stricmp( rowText, buf ) == 0 )
		{
			continue;
		}

		CFmtStrN< 4 > key( "%d", historyNum++ );
		servers->SetString( key.Access(), rowText );
	}
	servers->SaveToFile( g_pFullFileSystem, "cfg/RecentServers.txt", "MOD" );
	servers->deleteThis();

	// launch the map
	engine->ClientCmd("disconnect\n");
	engine->ClientCmd("wait\n");
	engine->ClientCmd("wait\n");
	CFmtStr command( "connect %s\n", buf );
	engine->ClientCmd( command.Access() );

	// close this dialog
	Close();
}

