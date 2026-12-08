// PersonalStatsSummary.h
// A summary of your personal stats, available during intial connection, and from the main menu
// Copyright (c) 2009 Turtle Rock Studios, Inc.

#ifndef PERSONAL_STATS_SUMMARY_H
#define PERSONAL_STATS_SUMMARY_H

#ifdef _WIN32
#pragma once
#endif

#include <game/client/iviewport.h>
#include <vgui_controls/frame.h>
#include <vgui_controls/label.h>
#include <vgui_controls/button.h>
#include "igameevents.h"
#include "award.h"

class CPersonalStatsSummaryPanel : public vgui::EditablePanel
{
private:
	DECLARE_CLASS_SIMPLE( CPersonalStatsSummaryPanel, vgui::EditablePanel );

public:
	CPersonalStatsSummaryPanel();	 
	virtual ~CPersonalStatsSummaryPanel();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	void ShowModal( void );
	virtual void OnThink( void );

private:
	void SetBackgroundImage( const char *prefix );

	MESSAGE_FUNC( OnLoadedIntoGame, "LoadedIntoGame" );
	MESSAGE_FUNC( OnDisconnectedFromGame, "DisconnectedFromGame" );
	MESSAGE_FUNC( OnShownByGameUI, "ShownByGameUI" );
	MESSAGE_FUNC_CHARPTR( OnProgressLevelName, "ProgressLevelName", levelName );

	KeyValues *m_pResourceKV;
};


CPersonalStatsSummaryPanel *PersonalStatsSummaryPanel( void );
void DestroyPersonalStatsSummaryPanel( void );


#endif // PERSONAL_STATS_SUMMARY_H