//--------------------------------------------------------------------------------------------------------
// TerrorTextWindow.h
// Copyright 2006 Turtle Rock Studios, Inc.

#ifndef TERROR_TEXT_WINDOW_H
#define TERROR_TEXT_WINDOW_H
#ifdef _WIN32
#pragma once
#endif

#include "cstriketextwindow.h"
#include "terrorcontrols.h"

//--------------------------------------------------------------------------------------------------------
/**
 * Terror-specific ext window class for MOTD display
 */
class CTerrorTextWindow : public CCSTextWindow
{
private:
	DECLARE_CLASS_SIMPLE( CTerrorTextWindow, CCSTextWindow );

public:
	CTerrorTextWindow(IViewPort *pViewPort);
	virtual ~CTerrorTextWindow();

	virtual void Update();
	virtual void Reset( void );
	virtual void UpdateContents( void );
	virtual void ShowText( const char *text );
	virtual void OnCommand( const char *command);

	void		 ApplySchemeSettings( vgui::IScheme *pScheme );
	
private:
	CTerrorRichText		*m_pTerrorTextMessage;
	L4DButton			*m_pL4DOk;
};

#endif //TERROR_TEXT_WINDOW_H
