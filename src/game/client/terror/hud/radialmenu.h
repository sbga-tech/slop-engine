// RadialMenu.h
// Copyright (c) 2006 Turtle Rock Studios, Inc.

#ifndef RADIALMENU_H
#define RADIALMENU_H
#ifdef _WIN32
#pragma once
#endif

#include "terrorpanels.h"
#include <vgui_controls/frame.h>
#include <game/client/iviewport.h>

class CRadialButton;

//--------------------------------------------------------------------------------------------------------
/**
 * Viewport panel that gives us a simple rosetta menu
 */
class CRadialMenu : public vgui::Frame, public IViewPortPanel
{
private:
	DECLARE_CLASS_SIMPLE( CRadialMenu, vgui::Frame );

public:
	CRadialMenu(IViewPort *pViewPort);
	virtual ~CRadialMenu();

	virtual void SetData( KeyValues *data );
	virtual KeyValues *GetData( void ) { return NULL; }
	bool		 IsFading( void ) { return IsVisible() && m_fading; }
	void		 StartFade( void );
	void		 ChooseArmedButton( void );

	virtual const char *GetName( void ) { return PANEL_RADIAL_MENU; }
	virtual void Reset( void ) {}
	virtual void Update( void );
	virtual bool NeedsUpdate( void ) { return false; }
	virtual bool HasInputElements( void ) { return true; }
	virtual void ShowPanel( bool bShow );

	// both vgui::Frame and IViewPortPanel define these, so explicitly define them here as passthroughs to vgui
	vgui::VPANEL GetVPanel( void ) { return BaseClass::GetVPanel(); }
	virtual bool IsVisible() { return BaseClass::IsVisible(); }
	virtual void SetParent( vgui::VPANEL parent ) { BaseClass::SetParent( parent ); }
	virtual bool WantsBackgroundBlurred( void ) { return false; }

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void Paint( void );
	virtual void OnCommand( const char *command );
	virtual vgui::Panel *CreateControlByName( const char *controlName );
	virtual void OnThink( void );
#ifdef POSIX
	virtual void OnMousePressed( vgui::MouseCode code );
#endif
	void OnCursorEnteredButton( int x, int y, CRadialButton *button );

	enum ButtonDir
	{
		CENTER = 0,
		NORTH,
		NORTH_EAST,
		EAST,
		SOUTH_EAST,
		SOUTH,
		SOUTH_WEST,
		WEST,
		NORTH_WEST,
		NUM_BUTTON_DIRS
	};

protected:
	IViewPort	*m_pViewPort;

	void SendCommand( const char *commandStr ) const;
	const char *ButtonNameFromDir( ButtonDir dir );
	ButtonDir DirFromButtonName( const char * name );
	CRadialButton *m_buttons[NUM_BUTTON_DIRS];	// same order as vgui::Label::Alignment
	ButtonDir m_armedButtonDir;
	void SetArmedButtonDir( ButtonDir dir );
	void UpdateButtonBounds( void );

	void HandleControlSettings();

	int m_cursorX;
	int m_cursorY;

	bool m_fading;
	float m_fadeStart;

	Color m_lineColor;

	KeyValues *m_resource;
	KeyValues *m_menuData;

	int m_minButtonX;
	int m_minButtonY;
	int m_maxButtonX;
	int m_maxButtonY;
};


void OpenRadialMenu( const char *menuName );
void CloseRadialMenu( const char *menuName, bool sendCommand = false );
bool IsRadialMenuOpen( const char *menuName, bool includeFadingOut );


#endif // RADIALMENU_H
