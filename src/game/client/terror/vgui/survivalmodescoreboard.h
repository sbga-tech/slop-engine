//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
//=====================================================================================//

#ifndef SURVIVAL_MODE_SCOREBOARD_H
#define SURVIVAL_MODE_SCOREBOARD_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/editablepanel.h"
#include "terrorshared.h"
#include "clientterrorplayer.h"
#include "terrorviewportpanel.h"
#include "scoreboardentry.h"


//--------------------------------------------------------------------------------------------------------
// Survival mode scoreboard 
class CSurvivalModeScoreboard : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CSurvivalModeScoreboard, vgui::EditablePanel );

public:
	CSurvivalModeScoreboard( vgui::Panel *parent, const char *panelName );
	virtual ~CSurvivalModeScoreboard();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	void		 Init( void );

#if defined ( _X360 )
	virtual int	HudElementKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding );
#endif

private:

#if defined ( _X360 )
	void MoveSelection( bool bMoveDown );
	bool CanViewGamerCard( int iSelectedPlayer, int iLocalPlayer );
	int GetSelectedPlayerIndex( void );
	void ShowGamerCardForSelectedPlayer( void );
#endif
	
	int m_iSelectedItem;
	CScoreboardEntry *m_pSurvivorPanels[NUM_SURVIVOR_CHARACTERS];
};

//--------------------------------------------------------------------------------------------------------
// Fullscreen wrapper
class CFullscreenSurvivalModeScoreboard : public CTerrorViewportPanel
{
	DECLARE_CLASS_SIMPLE( CFullscreenSurvivalModeScoreboard, CTerrorViewportPanel );
public:
	CFullscreenSurvivalModeScoreboard( IViewPort *pViewPort );
	virtual ~CFullscreenSurvivalModeScoreboard();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual bool HasInputElements( void ) { return false; }
	virtual void ShowPanel( bool bShow );

#if defined ( _X360 )
	virtual int	HudElementKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding );
#endif

private:
	CSurvivalModeScoreboard *m_pScorePanel;
};

//--------------------------------------------------------------------------------------------------------
// Survival mode Shutdown panel.
// Explains why a server needs to shut down when the last non-idle survivor leaves.
class CSurvivalModeShutdown : public CTerrorViewportPanel
{
	DECLARE_CLASS_SIMPLE( CSurvivalModeShutdown, CTerrorViewportPanel );
public:
	CSurvivalModeShutdown( IViewPort *pViewPort );
	virtual ~CSurvivalModeShutdown();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual bool HasInputElements( void ) { return false; }
};

#endif // SURVIVAL_MODE_SCOREBOARD_H
