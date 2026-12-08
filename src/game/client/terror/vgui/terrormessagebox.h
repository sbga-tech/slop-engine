//--------------------------------------------------------------------------------------------------------
// TerrorMessageBox.h
// Copyright 2006 Turtle Rock Studios, Inc.

#ifndef TERROR_MESSAGE_BOX_H
#define TERROR_MESSAGE_BOX_H
#ifdef _WIN32
#pragma once
#endif

#include "terrorpanels.h"
#include "terrorshared.h"
#include "terrorviewportpanel.h"


//--------------------------------------------------------------------------------------------------------
class CTerrorMessageBox : public CTerrorViewportPanel
{
private:
	DECLARE_CLASS_SIMPLE( CTerrorMessageBox, CTerrorViewportPanel );

public:
	CTerrorMessageBox( IViewPort *pViewPort, const char *name );
	virtual ~CTerrorMessageBox();

	virtual const char *GetName( void ) { return PANEL_MESSAGE_BOX; }
	virtual void SetData( KeyValues *data );
	virtual void Update( void );
	virtual bool IsInputMouseOnly( void ) const { return true; }

protected:

	// VGUI2 overrides
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	KeyValues *m_data;
};


class CTerrorInfoWindow : public CTerrorMessageBox
{
public:
	DECLARE_CLASS_SIMPLE( CTerrorInfoWindow, CTerrorMessageBox );
	CTerrorInfoWindow( IViewPort *pViewPort, const char *name );

	virtual bool HasInputElements( void ) { return false; }
	virtual const char *GetName( void ) { return PANEL_INFO_WINDOW; }
};

#endif // TERROR_MESSAGE_BOX_H
