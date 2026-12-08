// TeamDisplay.h
// Copyright (c) 2007 Turtle Rock Studios, Inc.

#ifndef TEAM_DISPLAY_H
#define TEAM_DISPLAY_H

#include <vgui_controls/editablepanel.h>
#include <vgui_controls/imagepanel.h>
#include <vgui_controls/label.h>
#include "hud.h"
#include "hudelement.h"
#include "iclientmode.h"

#define MAX_TEAM_DISPLAY_PLAYERS	4
class TeamDisplayPlayer;

//--------------------------------------------------------------------------------------------------------
class CHudTeamDisplay : public vgui::EditablePanel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudTeamDisplay, vgui::EditablePanel );

	CHudTeamDisplay( const char *pElementName );
	virtual ~CHudTeamDisplay();

	virtual void LevelInit( void );
	virtual void Init( void );
	virtual bool ShouldDraw( void );
	virtual void Reset( void );
	virtual void PerformLayout( void );
	virtual void FireGameEvent( IGameEvent *event );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnTick( void );
	bool IsPlayerVisible( int entIndex ) const;

	MESSAGE_FUNC_PTR( OnPlayerPanelDeleted, "PlayerPanelDeleted", pDeletedPanel );

protected:
	MESSAGE_FUNC_INT_INT( OnScreenSizeChanged, "OnScreenSizeChanged", oldwide, oldtall );

private:
	friend class TeamDisplayPlayer;

	void AddPlayer( int playerIndex );
	void ResetPlayerPanels();

	TeamDisplayPlayer *m_pPlayerPanels[MAX_TEAM_DISPLAY_PLAYERS];

	CUtlVector< TeamDisplayPlayer * > m_players;

	vgui::HPanel m_hScoreboard;

	int			m_iPrevSplitscreenTeam;		// Last team we setup for in splitscreen
};


#endif // TEAM_DISPLAY_H
