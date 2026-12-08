//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#ifndef READY_COUNTDOWN_H
#define READY_COUNTDOWN_H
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
class CReadyCountdown : public CTerrorViewportPanel
{
private:
	DECLARE_CLASS_SIMPLE( CReadyCountdown, CTerrorViewportPanel );

public:
	CReadyCountdown( IViewPort *pViewPort );
	virtual ~CReadyCountdown();

	virtual void Update( void );
	virtual bool NeedsUpdate( void );
	virtual bool HasInputElements( void ) { return false; }
	virtual void ShowPanel( bool bShow );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

private:
	vgui::ScalableImagePanel	*m_pBackground;
	vgui::ImagePanel			*m_pBackgroundFill;
	vgui::Label					*m_pSeconds1;
	vgui::Label					*m_pSeconds2;
	vgui::Label					*m_pCountdown;
};


#endif // READY_COUNTDOWN_H
