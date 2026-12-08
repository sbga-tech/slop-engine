//--------------------------------------------------------------------------------------------------------
// Copyright 2006 Turtle Rock Studios, Inc.

#ifndef FOGTOOL_H
#define FOGTOOL_H

#ifdef SERVER_USES_VGUI

#include "navui/navui.h"
#include "nav.h"


//--------------------------------------------------------------------------------------------------------
class FogEditToolPanel : public CNavUIToolPanel
{
	DECLARE_CLASS_SIMPLE( FogEditToolPanel, CNavUIToolPanel );

public:
	FogEditToolPanel( vgui::Panel *parent, const char *toolName );

	virtual void Init( void );
	virtual void Shutdown( void );
	virtual void PerformLayout( void );
	virtual void OnThink( void );
	void SetDirty( bool val );
	void QueueSetDirty( bool val );
	virtual void OnCommand( const char *command );

	void LoadFogValuesIntoControls( void );

	MESSAGE_FUNC_PARAMS( OnTextChanged, "TextChanged", data );
	MESSAGE_FUNC_PTR( OnCheckButtonChecked, "CheckButtonChecked", panel );

private:
	vgui::ComboBox *m_fogCombo;
	vgui::CheckButton *m_fogEnabled;
	vgui::CheckButton *m_fogBlend;
	vgui::TextEntry *m_fogPrimaryColor;
	vgui::TextEntry *m_fogSecondaryColor;
	vgui::TextEntry *m_fogDirection;
	vgui::TextEntry *m_fogStart;
	vgui::TextEntry *m_fogEnd;
	vgui::TextEntry *m_fogFarZ;
	bool m_dirty;
	fogparams_t m_cleanFogParams;
	Place m_cleanFogPlace;
	bool m_isDirtyQueued;
	bool m_queuedDirtyVal;
};

#endif // SERVER_USES_VGUI

#endif // FOGTOOL_H
