//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#ifndef TERRORVIEWPORTPANEL_H
#define TERRORVIEWPORTPANEL_H
#ifdef _WIN32
#pragma once
#endif

#include "terrorpanels.h"
#include <vgui_controls/frame.h>
#include <game/client/iviewport.h>

class CBaseHudChat;

//--------------------------------------------------------------------------------------------------------
// Basic functionality for a vgui::Frame-based viewport panel
class CTerrorViewportPanel : public vgui::Frame, public IViewPortPanel
{
private:
	DECLARE_CLASS_SIMPLE( CTerrorViewportPanel, vgui::Frame );

public:
	CTerrorViewportPanel( IViewPort *pViewPort, const char *panelName );
	~CTerrorViewportPanel();

	virtual void SetData( KeyValues *data ) {}
	virtual void Reset( void ) {};
	virtual void Update( void );
	virtual bool NeedsUpdate( void ) { return false; }
	virtual bool HasInputElements( void ) { return true; }
	virtual bool IsInputMouseOnly( void ) const { return false; }
	virtual void ShowPanel( bool bShow );

	virtual void OnThink( void );

	// both vgui::Frame and IViewPortPanel define these, so explicitly define them here as passthroughs to vgui
	virtual const char *GetName( void ) { return BaseClass::GetName(); }
	vgui::VPANEL GetVPanel( void ) { return BaseClass::GetVPanel(); }
	virtual bool IsVisible( void ) { return BaseClass::IsVisible(); }
	virtual void SetParent( vgui::VPANEL parent ) { BaseClass::SetParent( parent ); }
	virtual void SetParent(Panel *newParent) { BaseClass::SetParent( newParent ); }
	virtual bool WantsBackgroundBlurred( void ) { return false; }

protected:
	// VGUI2 override
	virtual void OnCommand( const char *command);
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	void UpdateControlFocus( void );
	IViewPort	*m_pViewPort;
	CBaseHudChat *m_pChatElement;
	bool m_isChatWindowOpen;
};


#endif // TERRORVIEWPORTPANEL_H
