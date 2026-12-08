// DeathPanel.h
// Copyright (c) 2007 Turtle Rock Studios, Inc.

#ifndef DEATH_PANEL_H
#define DEATH_PANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/editablepanel.h>

//--------------------------------------------------------------------------------------------------------
class DeathPanel : public vgui::EditablePanel
{
public:
	DECLARE_CLASS_SIMPLE( DeathPanel, vgui::EditablePanel );

	DeathPanel( Panel *parent, const char *name );
	virtual ~DeathPanel();

	void SetDeathStats( KeyValues *data );

	virtual void SetVisible( bool state );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnThink( void );

private:
	void UpdateRankings( void );
	void PopulatePZDeathPanels( void );
	void PopulateHunterDeathPanels( void );
	void PopulateSmokerDeathPanels( void );
	void PopulateBoomerDeathPanels( void );
	void PopulateTankDeathPanels( void );
	KeyValues *m_deathStats;
	IntervalTimer m_rankingTimer;
};


#endif // DEATH_PANEL_H