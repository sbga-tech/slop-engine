//--------------------------------------------------------------------------------------------------------
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "clientgameui/clientgameuipanel.h"

#include <convar.h>
#include "cdll_int.h"
#include <ienginevgui.h>
#include "filesystem.h"
#include <vgui/isystem.h>
#include "vgui_int.h"
#include "tier0/icommandline.h"

#include <vgui_controls/label.h>
#include <vgui_controls/urllabel.h>
#include <vgui_controls/combobox.h>
#include <vgui/isurface.h>
#include <vgui/ilocalize.h>
#include <vgui_controls/scrollbar.h>
#include <vgui_controls/buildgroup.h>
#include <vgui_controls/imagelist.h>
#include <vgui_controls/textimage.h>
#include <vgui_controls/button.h>
#include <vgui_controls/checkbutton.h>
#include <vgui_controls/frame.h>
#include <vgui/ipanel.h>
#include <vgui/iinput.h>
#include <igameuifuncs.h>
#include <modes.h>
#include "materialsystem/materialsystem_config.h"
#include "cdll_client_int.h"

#include <keyvalues.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


ConVar gameui_ingame_menu_active( "gameui_ingame_menu_active", 0, FCVAR_NONE, "Holds the state of the in game menu. Do not set this manually." );


//--------------------------------------------------------------------------------------------------------
ClientGameUIPanel::ClientGameUIPanel( const char *panelName ) :
	vgui::Frame( NULL, panelName )
{
}


//--------------------------------------------------------------------------------------------------------
void ClientGameUIPanel::ShowWindow( void )
{
	SetVisible( true );
	SetEnabled( true );
	MoveToFront();
	InvalidateLayout();
}


//--------------------------------------------------------------------------------------------------------
class CClientGameUI : public IClientGameUIManager
{
public:
	CClientGameUI() {}
	virtual void Start( void );
	virtual void Update( void );
	virtual void VGui_Shutdown( void );

	virtual void AddPanel( ClientGameUIPanel *panel );
	virtual void ShowPanel( ClientGameUIPanel *panel );

private:
	CUtlVector< ClientGameUIPanel * > m_panels;
};


//--------------------------------------------------------------------------------------------------------
static CClientGameUI s_clientGameUI;
IClientGameUIManager *TheClientGameUI( void )
{
	return &s_clientGameUI;
}


//--------------------------------------------------------------------------------------------------------
void CClientGameUI::Start( void )
{
}


//--------------------------------------------------------------------------------------------------------
void CClientGameUI::Update( void )
{
}


//--------------------------------------------------------------------------------------------------------
void CClientGameUI::AddPanel( ClientGameUIPanel *panel )
{
	if ( m_panels.Find( panel ) != m_panels.InvalidIndex() )
	{
		return; // we already know about this panel
	}

	m_panels.AddToTail( panel );
}


//--------------------------------------------------------------------------------------------------------
void CClientGameUI::ShowPanel( ClientGameUIPanel *panel )
{
	AddPanel( panel );
	panel->SetParent( enginevgui->GetPanel( PANEL_GAMEUIDLL ) );
	panel->ShowWindow();
}


//--------------------------------------------------------------------------------------------------------
void CClientGameUI::VGui_Shutdown( void )
{
	for ( int i=0; i<m_panels.Count(); ++i )
	{
		vgui::Panel *panel = m_panels[i];
		panel->SetParent( (vgui::Panel *)NULL );
		panel->DeletePanel();
		panel = NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
