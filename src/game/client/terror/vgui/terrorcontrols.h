//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#ifndef TERROR_CONTROLS_H
#define TERROR_CONTROLS_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/button.h>
#include <vgui_controls/richtext.h>
#include <vgui_controls/scrollbar.h>
#include "roundedcorner.h"
#include <vgui/ivgui.h>
#include <vgui_controls/imagepanel.h>

//--------------------------------------------------------------------------------------------------------
class RoundedButton : public vgui::Button
{
private:
	DECLARE_CLASS_SIMPLE( RoundedButton, vgui::Button );

public:
	RoundedButton( vgui::Panel *parent, const char *panelName, const char *text, Panel *pActionSignalTarget=NULL, const char *pCmd=NULL );
	virtual ~RoundedButton();

protected:

	virtual void PaintBackground( void );
	virtual void PaintBorder( void );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	void UpdateCorners( void );
	RoundedCorner *m_corner[ RoundedCorner::NUM_QUADRANTS ];

	Color m_defaultFgColor;
	Color m_defaultBgColor;
	Color m_armedFgColor;
	Color m_armedBgColor;
	Color m_depressedFgColor;
	Color m_depressedBgColor;

	CPanelAnimationVar( int, m_cornerRadius, "corner_radius", "10" );
	CPanelAnimationVar( int, m_borderWidth, "border_width", "2" );
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CTerrorRichText : public vgui::RichText
{
public:
	DECLARE_CLASS_SIMPLE( CTerrorRichText, vgui::RichText );

	CTerrorRichText( vgui::Panel *parent, const char *panelName );

	virtual void ApplySettings( KeyValues *inResourceData );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void SetText( const char *text );
	virtual void SetText( const wchar_t *text );

private:
	char		m_szFont[64];
	char		m_szColor[64];
};


//--------------------------------------------------------------------------------------------------------
class L4DButton : public vgui::Button
{
private:
	DECLARE_CLASS_SIMPLE( L4DButton, vgui::Button );

public:
	L4DButton( vgui::Panel *parent, const char *panelName, const char *text, Panel *pActionSignalTarget=NULL, const char *pCmd=NULL );
	virtual ~L4DButton();

protected:
	virtual void ApplySettings( KeyValues * inResourceData );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void Paint( void );
	virtual void PaintBackground( void );

private:
	vgui::HFont	m_hTextFont;
	vgui::HFont	m_hTextBlurFont;
};

#endif // TERROR_CONTROLS_H
