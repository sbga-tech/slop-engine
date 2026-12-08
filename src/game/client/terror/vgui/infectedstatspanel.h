// InfectedStatsPanel.h
// Copyright (c) 2008 Turtle Rock Studios, Inc.

#ifndef INFECTED_STATS_PANEL_H
#define INFECTED_STATS_PANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/editablepanel.h>
#include "vgui_avatarimage.h"
#include "survivorstatspanel.h"


//--------------------------------------------------------------------------------------------------------
class InfectedStatsPanel : public BasePlayerStatsPanel
{
	DECLARE_CLASS_SIMPLE( InfectedStatsPanel, BasePlayerStatsPanel );
	CAvatarImagePanel *m_avatarPanel;

public:
	InfectedStatsPanel( vgui::Panel *parent, const char *name, const char *resourceFilename );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	//BasePlayerStatsPanel
	virtual int GetPlayerIndex( void ) { return m_iPlayerIndex; }
	virtual void Update( KeyValues *playerInfo );
	virtual void SetSelected( bool bSelected );

private:
	const char *m_resourceFilename;

	int m_iPlayerIndex;
};


#endif // INFECTED_STATS_PANEL_H