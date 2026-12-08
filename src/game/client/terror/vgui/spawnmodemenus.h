//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#ifndef SPAWN_MODE_MENUS_H
#define SPAWN_MODE_MENUS_H
#ifdef _WIN32
#pragma once
#endif

#include "terrorviewportpanel.h"
#include <vgui_controls/button.h>

#include <vgui/keycode.h>
#include <utlvector.h>

#include "terrorpanels.h"
#include "terrorshared.h"
#include "vgui/keycode.h"
#include "bindpanel.h"


//--------------------------------------------------------------------------------------------------------
class CSpawnBaseMenu : public CTerrorViewportPanel
{
private:
	DECLARE_CLASS_SIMPLE( CSpawnBaseMenu, CTerrorViewportPanel );

public:
	CSpawnBaseMenu( IViewPort *pViewPort, const char *name );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void PerformLayout( void );
	virtual void OnCommand( const char *command );
	virtual void ShowPanel( bool bShow );
	virtual bool CanReplace( const char *panelName ) const; // returns true if this panel can appear on top of the given panel
	virtual bool CanBeReopened( void ) const; // returns true if this panel can be re-opened after being hidden by another panel
	virtual void OnThink( void );
	virtual bool HasInputElements( void ) { return false; }
	virtual void SetVisible( bool state );
	virtual bool IsVisible( void );
	virtual const char *GetResFileName ( void ){ return ""; }

	virtual bool HandleKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding );
	
protected:
	virtual void InitPanelPointers( void );
	
protected:
	ZombieClassType m_zombieClass;

	vgui::Panel	*m_pBackground;
	CBindPanel	*m_pContinueBind;
	vgui::Label *m_pContinueLabel;

	vgui::PHandle m_hScoreboard;
	vgui::PHandle m_hFullscreenScores;
	vgui::PHandle m_hVersusResults;
	vgui::PHandle m_hScavengeScores;
	vgui::PHandle m_hZombiePanel;
	vgui::PHandle m_hVotePanel;
	vgui::PHandle m_hTeamMenu;

	CPanelAnimationVarAliasType( int, m_iPadding, "padding", "4", "proportional_int" );
};

//--------------------------------------------------------------------------------------------------------
class CSpawnModeMenu : public CSpawnBaseMenu
{
private:
	DECLARE_CLASS_SIMPLE( CSpawnModeMenu, CSpawnBaseMenu );

public:
	CSpawnModeMenu( IViewPort *pViewPort, const char *name );

	virtual const char *GetName( void ) { return PANEL_SPAWNMODE; }
	virtual void OnCommand( const char *command );
	virtual const char *GetResFileName ( void ){ return "Resource/UI/SpawnModeMenu.res"; }
};

//--------------------------------------------------------------------------------------------------------
class CSpawnHunterMenu : public CSpawnBaseMenu
{
private:
	DECLARE_CLASS_SIMPLE( CSpawnHunterMenu, CSpawnBaseMenu );

public:
	CSpawnHunterMenu( IViewPort *pViewPort, const char *name );

	virtual const char *GetName( void ) { return PANEL_SPAWNHUNTER; }
	virtual const char *GetResFileName ( void ){ return "Resource/UI/SpawnHunterMenu.res"; }

private:
	CBindPanel	*m_pActionOneBind;
	vgui::Label *m_pActionOneLabel;
	CBindPanel	*m_pActionTwoBind;
	vgui::Label *m_pActionTwoLabel;
};


//--------------------------------------------------------------------------------------------------------
class CSpawnSpitterMenu : public CSpawnBaseMenu
{
private:
	DECLARE_CLASS_SIMPLE( CSpawnSpitterMenu, CSpawnBaseMenu );

public:
	CSpawnSpitterMenu( IViewPort *pViewPort, const char *name );

	virtual const char *GetName( void ) { return PANEL_SPAWNSPITTER; }
	virtual const char *GetResFileName ( void ){ return "Resource/UI/SpawnSpitterMenu.res"; }

private:
	CBindPanel	*m_pActionOneBind;
	vgui::Label *m_pActionOneLabel;
	CBindPanel	*m_pActionTwoBind;
	vgui::Label *m_pActionTwoLabel;
};


//--------------------------------------------------------------------------------------------------------
class CSpawnJockeyMenu : public CSpawnBaseMenu
{
private:
	DECLARE_CLASS_SIMPLE( CSpawnJockeyMenu, CSpawnBaseMenu );

public:
	CSpawnJockeyMenu( IViewPort *pViewPort, const char *name );

	virtual const char *GetName( void ) { return PANEL_SPAWNJOCKEY; }
	virtual const char *GetResFileName ( void ){ return "Resource/UI/SpawnJockeyMenu.res"; }

private:
	CBindPanel	*m_pActionOneBind;
	vgui::Label *m_pActionOneLabel;
	CBindPanel	*m_pActionTwoBind;
	vgui::Label *m_pActionTwoLabel;
};


//--------------------------------------------------------------------------------------------------------
class CSpawnChargerMenu : public CSpawnBaseMenu
{
private:
	DECLARE_CLASS_SIMPLE( CSpawnChargerMenu, CSpawnBaseMenu );

public:
	CSpawnChargerMenu( IViewPort *pViewPort, const char *name );

	virtual const char *GetName( void ) { return PANEL_SPAWNCHARGER; }
	virtual const char *GetResFileName ( void ){ return "Resource/UI/SpawnChargerMenu.res"; }

private:
	CBindPanel	*m_pActionOneBind;
	vgui::Label *m_pActionOneLabel;
	CBindPanel	*m_pActionTwoBind;
	vgui::Label *m_pActionTwoLabel;
};

//--------------------------------------------------------------------------------------------------------
class CSpawnSmokerMenu : public CSpawnBaseMenu
{
private:
	DECLARE_CLASS_SIMPLE( CSpawnSmokerMenu, CSpawnBaseMenu );

public:
	CSpawnSmokerMenu( IViewPort *pViewPort, const char *name );

	virtual const char *GetName( void ) { return PANEL_SPAWNSMOKER; }
	virtual const char *GetResFileName ( void ){ return "Resource/UI/SpawnSmokerMenu.res"; }

private:
	CBindPanel	*m_pActionOneBind;
	vgui::Label *m_pActionOneLabel;
	CBindPanel	*m_pActionTwoBind;
	vgui::Label *m_pActionTwoLabel;
};

//--------------------------------------------------------------------------------------------------------
class CSpawnBoomerMenu : public CSpawnBaseMenu
{
private:
	DECLARE_CLASS_SIMPLE( CSpawnBoomerMenu, CSpawnBaseMenu );

public:
	CSpawnBoomerMenu( IViewPort *pViewPort, const char *name );

	virtual const char *GetName( void ) { return PANEL_SPAWNBOOMER; }
	virtual const char *GetResFileName ( void ){ return "Resource/UI/SpawnBoomerMenu.res"; }

private:
	CBindPanel	*m_pActionOneBind;
	vgui::Label *m_pActionOneLabel;
	CBindPanel	*m_pActionTwoBind;
	vgui::Label *m_pActionTwoLabel;
};

//--------------------------------------------------------------------------------------------------------
class CSpawnModeBar : public CTerrorViewportPanel
{
private:
	DECLARE_CLASS_SIMPLE( CSpawnModeBar, CTerrorViewportPanel );

public:
	CSpawnModeBar( IViewPort *pViewPort );

	virtual void ShowPanel( bool bShow );
	virtual void SetData( KeyValues *data );
	virtual bool HasInputElements( void ) { return false; }

private:
	ZombieClassType m_zombieClass;
};

#endif // SPAWN_MODE_MENUS_H
