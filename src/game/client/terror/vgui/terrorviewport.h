//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#ifndef TERRORVIEWPORT_H
#define TERRORVIEWPORT_H

#include "terrorshared.h"
#include "baseviewport.h"


//--------------------------------------------------------------------------------------------------------
class TerrorViewport : public CBaseViewport
{

private:
	DECLARE_CLASS_SIMPLE( TerrorViewport, CBaseViewport );

public:

	IViewPortPanel* CreatePanelByName(const char *szPanelName);
	void CreateDefaultPanels( void );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	virtual void ShowBackGround(bool bShow) 
	{
		m_pBackGround->SetVisible( false );	// L4D menus paint their own backgrounds
	}

private:
	void CenterWindow( vgui::Frame *win );

};

//--------------------------------------------------------------------------------------------------------
class FullscreenTerrorViewport : public TerrorViewport
{
private:
	DECLARE_CLASS_SIMPLE( FullscreenTerrorViewport, TerrorViewport );

public:
	virtual void CreateDefaultPanels( void );

	virtual IViewPortPanel* CreatePanelByName(const char *szPanelName);

private:
	virtual void InitViewportSingletons( void );
};


#endif // TERRORVIEWPORT_H
