//--------------------------------------------------------------------------------------------------------
// YardLinePanel.cpp
// Copyright (c) 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "c_vguiscreen.h"
#include "vgui_controls/label.h"
#include <vgui/ivgui.h>
#include "clientterrorplayer.h"
#include "ienginevgui.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


using namespace vgui;

//--------------------------------------------------------------------------------------------------------
class CYardLinePanel : public CVGuiScreenPanel
{
	DECLARE_CLASS( CYardLinePanel, CVGuiScreenPanel );

public:
	CYardLinePanel( vgui::Panel *parent, const char *panelName );
	~CYardLinePanel();
	virtual bool Init( KeyValues* pKeyValues, VGuiScreenInitData_t* pInitData );
	virtual void OnTick( void );

	C_TerrorPlayer *GetOwningPlayer( void );

	virtual void ApplySchemeSettings( IScheme *pScheme );

private:
	vgui::Label *m_pLabel;
};


DECLARE_VGUI_SCREEN_FACTORY( CYardLinePanel, "yard_line_panel" );


//--------------------------------------------------------------------------------------------------------
CYardLinePanel::CYardLinePanel( vgui::Panel *parent, const char *panelName )
	: BaseClass( parent, "CYardLinePanel", vgui::scheme()->LoadSchemeFromFileEx( enginevgui->GetPanel( PANEL_CLIENTDLL ), "resource/ClientScheme.res", "ClientScheme" ) ) 
{
	m_pLabel = new vgui::Label( this, "YardLineLabel", "" );
}


//--------------------------------------------------------------------------------------------------------
CYardLinePanel::~CYardLinePanel()
{
}


//--------------------------------------------------------------------------------------------------------
void CYardLinePanel::ApplySchemeSettings( IScheme *pScheme )
{
	if ( pScheme )
	{
		m_pLabel->SetFont( pScheme->GetFont( "HudNumbers", true ) );
	}
}


//--------------------------------------------------------------------------------------------------------
bool CYardLinePanel::Init( KeyValues* pKeyValues, VGuiScreenInitData_t* pInitData )
{
	// Make sure we get ticked...
	vgui::ivgui()->AddTickSignal( GetVPanel() );

	if ( !BaseClass::Init( pKeyValues, pInitData ) )
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
C_TerrorPlayer *CYardLinePanel::GetOwningPlayer( void )
{
	return ToTerrorPlayer( GetEntity() );
}


//--------------------------------------------------------------------------------------------------------
void CYardLinePanel::OnTick( void )
{
	BaseClass::OnTick();

	C_TerrorPlayer *pPlayer = GetOwningPlayer();
	if ( !pPlayer )
	{
		SetVisible( false );
		return;
	}

	SetVisible( true );

	SetBgColor( Color( 0, 0, 0, 0 ) );
	m_pLabel->SetBgColor( Color( 0, 0, 0, 0 ) );
	m_pLabel->SetFgColor( Color( 0, 255, 0, pPlayer->GetYardLineAlpha( this ) ) );
	m_pLabel->SetText( VarArgs( "%d >", 10 + 10 * pPlayer->GetYardLineNumber( this ) ) );
}

