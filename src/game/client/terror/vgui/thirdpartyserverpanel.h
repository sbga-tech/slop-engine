//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#ifndef THIRD_PARTY_SERVER_PANEL_H
#define THIRD_PARTY_SERVER_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/editablepanel.h>
#include "terrorshared.h"
#include "terrorviewportpanel.h"
#include "gameeventlistener.h"
#include "terrorcontrols.h"
#include <vgui_controls/html.h>

//--------------------------------------------------------------------------------------------------------
// Third party server panel that can be embedded in any panel
class CThirdPartyServerPanel : public vgui::EditablePanel, public CGameEventListener
{
	DECLARE_CLASS_SIMPLE( CThirdPartyServerPanel, vgui::EditablePanel );
public:
	CThirdPartyServerPanel( vgui::Panel *parent, const char *panelName );
	virtual ~CThirdPartyServerPanel();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void FireGameEvent( IGameEvent *gameEvent );
	void		 Update( void );
	virtual void OnThink();
	virtual bool IsVisible ( void );

private:
	char				m_hostname[128];
	CTerrorRichText		*m_pTextMessage;
	vgui::HTML			*m_pHTMLMessage;
	vgui::Label			*m_pHostnameLabel;
	bool				m_bNeedsCheckPostStringTable;

	CPanelAnimationVar( bool, m_bEmbedded, "embedded", "0" );
};

#endif // THIRD_PARTY_SERVER_PANEL_H
