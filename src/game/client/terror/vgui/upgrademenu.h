//--------------------------------------------------------------------------------------------------------
// Copyright 2008 Turtle Rock Studios, Inc.

#ifndef UPGRADE_MENU_H
#define UPGRADE_MENU_H
#ifdef _WIN32
#pragma once
#endif

#include "terrorpanels.h"
#include "terrorshared.h"
#include "clientterrorplayer.h"
#include "transitioningplayer.h"
#include "terrorviewportpanel.h"

//--------------------------------------------------------------------------------------------------------
// Displays the upgrade menu
class CUpgradeMenu : public CTerrorViewportPanel
{
private:
	DECLARE_CLASS_SIMPLE( CUpgradeMenu, CTerrorViewportPanel );
		
public:
	CUpgradeMenu( IViewPort *pViewPort );
	~CUpgradeMenu();

	virtual void SetData( KeyValues *data );

private:
	// VGUI2 override
	virtual void OnCommand( const char *command);
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	void OnUpgradeChanged( void );
	SurvivorUpgradeType m_upgrade;
};

#endif // UPGRADE_MENU_H
