//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#ifndef ZOMBIE_INTRO_PANEL_H
#define ZOMBIE_INTRO_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include "terrorviewportpanel.h"
#include <vgui_controls/button.h>

#include <vgui/keycode.h>
#include <utlvector.h>

#include "terrorpanels.h"
#include "terrorshared.h"


//--------------------------------------------------------------------------------------------------------
class CZombieIntroPanel : public CTerrorViewportPanel
{
private:
	DECLARE_CLASS_SIMPLE( CZombieIntroPanel, CTerrorViewportPanel );

public:
	CZombieIntroPanel( IViewPort *pViewPort );
	virtual ~CZombieIntroPanel();

	virtual void Update( void );
	virtual bool NeedsUpdate( void );
	virtual bool HasInputElements( void );
	virtual void ShowPanel( bool bShow );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	MESSAGE_FUNC_CHARPTR( OnMouseover, "Mouseover", panelName );	// called when a panel receives a command

private:
	CountdownTimer m_hintTimer;
};

bool IsZombieIntroPanelOpen( void );

#endif // ZOMBIE_INTRO_PANEL_H
