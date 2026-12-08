#ifndef ZOMBIE_TEAM_DISPLAY_H
#define ZOMBIE_TEAM_DISPLAY_H
#pragma once

#include <vgui_controls/editablepanel.h>
#include "hud.h"
#include "hudelement.h"

class CHudZombieTeamDisplayPlayer;

#define MAX_ZOMBIE_TEAM_DISPLAY_PLAYERS 3

class CHudZombieTeamDisplay : public vgui::EditablePanel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudZombieTeamDisplay, vgui::EditablePanel );
public:
	CHudZombieTeamDisplay( const char *pElementName );
	virtual ~CHudZombieTeamDisplay();

	virtual bool ShouldDraw( void );
	virtual void PerformLayout( void );
	virtual void OnTick( void );

private:
	CHudZombieTeamDisplayPlayer *m_pPlayerPanels[MAX_ZOMBIE_TEAM_DISPLAY_PLAYERS];

	CPanelAnimationVarAliasType( int, m_iHorizPanelSpacing, "HorizPanelSpacing", "140", "proportional_int" );
};

#endif // ZOMBIE_TEAM_DISPLAY_H