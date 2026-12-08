//--------------------------------------------------------------------------------------------------------
// KeybindLabel.h
// Copyright 2006 Turtle Rock Studios, Inc.

#ifndef KEYBIND_LABEL_H
#define KEYBIND_LABEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/label.h>
#include <vgui/ischeme.h>

//--------------------------------------------------------------------------------------------------------
class KeybindLabel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( KeybindLabel, vgui::Panel );

public:
	KeybindLabel( vgui::Panel *parent, const char *panelName );

	void SetKeybindString( const wchar_t *format, const char *command );

	// Set how the content aligns itself within the label
	// alignment code, used to determine how the images are layed out within the Label
	enum Alignment
	{
		a_invalid = -1,
		a_northwest = 0,
		a_north,
		a_northeast,
		a_west,
		a_center,
		a_east,
		a_southwest,
		a_south,
		a_southeast,
	};

	const char *AlignmentToString( Alignment alignment );
	Alignment StringToAlignment( const char *alignment );

	virtual void GetSettings( KeyValues *outResourceData );
	virtual void ApplySettings( KeyValues *inResourceData );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void PerformLayout( void );

private:
	Alignment m_alignment;
	vgui::Label *m_preKeybind;
	vgui::Label *m_keybind;
	vgui::Label *m_postKeybind;
	Color		m_TextColor;
	Color		m_KeyColor;
};


#endif //KEYBIND_LABEL_H
