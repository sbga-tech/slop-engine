//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
//=====================================================================================//

#ifndef SCAVENGE_MODE_SCOREBOARD_H
#define SCAVENGE_MODE_SCOREBOARD_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/editablepanel.h"
#include "terrorshared.h"
#include "clientterrorplayer.h"
#include "terrorviewportpanel.h"
#include "scoreboardentry.h"
#include "terrorgamerules.h"

class CScavengeRoundPanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CScavengeRoundPanel, vgui::EditablePanel );

public:
	CScavengeRoundPanel( vgui::Panel *parent, const char *panelName );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	void SetTeamScore( int iTeam, int nScore );
	void SetTeamScoreColor( int iTeam, const char *pColorName );
	void UpdateScoreColors( int iRoundWinningTeam, int iYourVersusTeam, int iEnemyVersusTeam );

private:
	void SetTeamScoreInternal( const char *pControlName, int nScore );

	vgui::IScheme *m_pScheme;
};

struct scoreAnim_t
{
	int iState;
	float flDuration;
};

//--------------------------------------------------------------------------------------------------------
// Scavenge mode scoreboard 
class CScavengeModeScoreboard : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CScavengeModeScoreboard, vgui::EditablePanel );

public:
	CScavengeModeScoreboard( vgui::Panel *parent, const char *panelName );
	virtual ~CScavengeModeScoreboard();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnTick( void );

	void Init( void );
	void Update( void );

	void StartScoreAnimation( void );
	void UpdateScoreAnimation( void );
	void NextScoreAnimState( void );
	void ShowTieBreakerPanel( void );
	void FinishRound( void );

private:	
	CScavengeRoundPanel *m_pRoundScorePanel;
	CScavengeRoundPanel *m_pFinalScorePanel;

	vgui::Label *m_pYourRoundTimeLabel;
	vgui::Label *m_pEnemyRoundTimeLabel;

	int		m_iYourVersusTeam;
	int		m_iEnemyVersusTeam;
	int		m_nYourRoundWins;
	int		m_nEnemyRoundWins;
	int		m_nYourScore;
	int		m_nEnemyScore;
	float	m_flYourRoundTime;
	float	m_flEnemyRoundTime;

	int		m_nCurrentScore;
	int		m_nTargetScore;
	int		m_iTargetTeam;
	int		m_iAnimationType;

	int		m_iScoreAnimStateIdx;
	int		m_iScoreAnimState;
	float	m_flNextAnimStateTime;
	float	m_flChangeScoreAnimAt;
	float	m_flAnimStartedAt;
	float	m_flAnimInterval;
	float	m_flTimeAnimScale;
	float	m_flNextSoundTime;
	float	m_flSoundInterval;

	scoreAnim_t *m_pActiveScoreAnim;

	const char *m_pReasonString;

	int m_iSelectedItem;
	CScavengeRoundPanel* m_pRoundPanels[MAX_SCAVENGE_ROUNDS + 1];
	vgui::EditablePanel *m_pTieBreakerPanel;
};

//--------------------------------------------------------------------------------------------------------
// Scavenge mode embedded scoreboard for the tab screen
class CScavengeModeEmbeddedScoreboard : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CScavengeModeEmbeddedScoreboard, vgui::EditablePanel );

public:
	CScavengeModeEmbeddedScoreboard( vgui::Panel *parent, const char *panelName );
	virtual ~CScavengeModeEmbeddedScoreboard();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnTick( void );
	void Init( void );

private:	
	CScavengeRoundPanel *m_pFinalScorePanel;

	int		m_iYourVersusTeam;
	int		m_iEnemyVersusTeam;
	int		m_nYourRoundWins;
	int		m_nEnemyRoundWins;
	int		m_nYourScore;
	int		m_nEnemyScore;
	float	m_flYourRoundTime;
	float	m_flEnemyRoundTime;

	CScavengeRoundPanel* m_pRoundPanels[MAX_SCAVENGE_ROUNDS + 1];
};

//--------------------------------------------------------------------------------------------------------
// Fullscreen wrapper
class CFullscreenScavengeModeScoreboard : public CTerrorViewportPanel
{
	DECLARE_CLASS_SIMPLE( CFullscreenScavengeModeScoreboard, CTerrorViewportPanel );
public:
	CFullscreenScavengeModeScoreboard( IViewPort *pViewPort );
	virtual ~CFullscreenScavengeModeScoreboard();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual bool HasInputElements( void ) { return false; }
	virtual void ShowPanel( bool bShow );

private:
	CScavengeModeScoreboard *m_pScorePanel;
};

//--------------------------------------------------------------------------------------------------------
// Scavenge mode Shutdown panel.
// Explains why a server needs to shut down when the last non-idle survivor leaves.
class CScavengeModeShutdown : public CTerrorViewportPanel
{
	DECLARE_CLASS_SIMPLE( CScavengeModeShutdown, CTerrorViewportPanel );
public:
	CScavengeModeShutdown( IViewPort *pViewPort );
	virtual ~CScavengeModeShutdown();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual bool HasInputElements( void ) { return false; }
};

#endif // SCAVENGE_MODE_SCOREBOARD_H
