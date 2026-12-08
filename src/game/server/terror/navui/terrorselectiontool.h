//--------------------------------------------------------------------------------------------------------
// Copyright 2006 Turtle Rock Studios, Inc.

#ifndef TERRORSELECTIONTOOL_H
#define TERRORSELECTIONTOOL_H

#ifdef SERVER_USES_VGUI

#include "navui/navui.h"
#include "navui/selectiontool.h"
#include "nav.h"
#include "terrornav.h"

class vgui::TextEntry;

//--------------------------------------------------------------------------------------------------------
class TerrorSelectionToolPanel : public SelectionToolPanel
{
	DECLARE_CLASS_SIMPLE( TerrorSelectionToolPanel, SelectionToolPanel );

public:
	TerrorSelectionToolPanel( vgui::Panel *parent, const char *toolName );

	virtual bool IsFloodSelectable( CNavArea *area );

private:
	bool IsAreaMatchingSpawnAttribute( CNavArea *test, const char *attributeName, TerrorNavArea::SpawnAttributeType attribute );

	vgui::TextEntry *m_minLightEntry;
	vgui::TextEntry *m_maxLightEntry;
};

#endif // SERVER_USES_VGUI

#endif // TERRORSELECTIONTOOL_H
